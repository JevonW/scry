#include "backend.h"

#include <QStandardPaths>

namespace {
constexpr int kMaxPolls = 8;
constexpr int kPollIntervalMs = 400;
constexpr int kQueryTimeoutMs = 5000;
constexpr int kConnectTimeoutMs = 20000;
}

Backend::Backend(QObject *parent) : QObject(parent) {
    m_queryTimeout.setSingleShot(true);
    m_queryTimeout.setInterval(kQueryTimeoutMs);
    m_connectTimeout.setSingleShot(true);
    m_connectTimeout.setInterval(kConnectTimeoutMs);
    m_pollTimer.setSingleShot(true);
    m_pollTimer.setInterval(kPollIntervalMs);

    connect(&m_query, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        onQueryFinished(code, status);
    });
    connect(&m_query, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) { onQueryError(error); });
    connect(&m_queryTimeout, &QTimer::timeout, this, &Backend::onQueryTimeout);
    connect(&m_connect, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        onConnectFinished(code, status);
    });
    connect(&m_connect, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) { onConnectError(error); });
    connect(&m_connectTimeout, &QTimer::timeout, this, &Backend::onConnectTimeout);
    connect(&m_pollTimer, &QTimer::timeout, this, &Backend::startQuery);
}

Backend::~Backend() {
    m_scanOpen = false;
    m_pollTimer.stop();
    m_queryTimeout.stop();
    m_connectTimeout.stop();
    silence(m_query);
    silence(m_connect);
}

void Backend::setLauncher(std::function<bool(const QString &)> launcher) { m_launcher = std::move(launcher); }

void Backend::setServiceSource(std::function<void()> source) { m_serviceSource = std::move(source); }

void Backend::setToolLookup(std::function<QString(const QString &)> lookup) { m_lookup = std::move(lookup); }

QString Backend::toolPath(const QString &name) const {
    if (m_lookup)
        return m_lookup(name);
    return QStandardPaths::findExecutable(name);
}

QString Backend::missingToolName() const {
    if (toolPath(QStringLiteral("adb")).isEmpty())
        return QStringLiteral("adb");
    if (toolPath(QStringLiteral("scrcpy")).isEmpty())
        return QStringLiteral("scrcpy");
    return {};
}

void Backend::publish() {
    QVariantList model;
    for (const auto &phone : m_phones) {
        model.append(QVariantMap{{QStringLiteral("name"), phone.name},
                                 {QStringLiteral("address"), phone.address},
                                 {QStringLiteral("instance"), phone.instance}});
    }
    m_phonesModel = model;
    if (!m_phones.isEmpty() && m_selected >= m_phones.size())
        m_selected = m_phones.size() - 1;
    if (m_phones.isEmpty())
        m_selected = 0;
    emit updated();
}

void Backend::silence(QProcess &process) {
    if (process.state() == QProcess::NotRunning)
        return;
    process.blockSignals(true);
    process.kill();
    process.waitForFinished(1000);
    process.blockSignals(false);
    process.readAllStandardOutput();
    process.readAllStandardError();
}

void Backend::stopWork() {
    m_scanOpen = false;
    m_pollTimer.stop();
    m_queryTimeout.stop();
    m_connectTimeout.stop();
    silence(m_query);
    silence(m_connect);
}

void Backend::scan() {
    stopWork();
    m_phones.clear();
    m_lastPoll.clear();
    m_hasPoll = false;
    m_autoArmed = true;
    m_polls = 0;
    m_failure.clear();
    m_detail.clear();
    m_serviceError.clear();
    m_targetName.clear();
    m_targetAddress.clear();
    m_selected = 0;

    const QString missing = missingToolName();
    if (!missing.isEmpty()) {
        m_missingTool = missing;
        m_phase = QStringLiteral("missing");
        publish();
        return;
    }
    m_missingTool.clear();
    m_phase = QStringLiteral("scanning");
    m_scanOpen = true;
    publish();
    startQuery();
}

void Backend::startQuery() {
    if (!m_scanOpen || m_query.state() != QProcess::NotRunning)
        return;
    if (m_serviceSource) {
        m_serviceSource();
        return;
    }
    const QString adb = toolPath(QStringLiteral("adb"));
    m_query.start(adb, {QStringLiteral("mdns"), QStringLiteral("services")});
    m_queryTimeout.start();
}

void Backend::noteQueryFailure(const QString &message) {
    if (!m_scanOpen)
        return;
    m_serviceError = message.trimmed();
    ++m_polls;
    if (m_polls >= kMaxPolls) {
        m_scanOpen = false;
        m_phase = QStringLiteral("failed");
        m_failure = QStringLiteral("services");
        m_detail = m_serviceError;
        publish();
        return;
    }
    m_pollTimer.start();
}

void Backend::onQueryTimeout() {
    if (m_query.state() != QProcess::NotRunning)
        m_query.kill();
}

void Backend::onQueryError(QProcess::ProcessError error) {
    if (error != QProcess::FailedToStart)
        return;
    m_queryTimeout.stop();
    noteQueryFailure(m_query.errorString());
}

void Backend::onQueryFinished(int code, QProcess::ExitStatus status) {
    m_queryTimeout.stop();
    const QString out = QString::fromUtf8(m_query.readAllStandardOutput());
    const QString err = QString::fromUtf8(m_query.readAllStandardError());
    if (!m_scanOpen)
        return;
    if (code != 0 || status != QProcess::NormalExit) {
        noteQueryFailure(err.isEmpty() ? out : err);
        return;
    }
    ++m_polls;
    ingestServices(out, m_polls >= kMaxPolls);
    if (m_scanOpen)
        m_pollTimer.start();
}

void Backend::ingestServices(const QString &output, bool timedOut) {
    if (!m_scanOpen)
        return;
    const QList<Phone> phones = parseConnectServices(output);
    const bool same = m_hasPoll && phones == m_lastPoll;
    m_lastPoll = phones;
    m_hasPoll = true;
    m_phones = phones;
    // An empty list has to wait out the polls: a phone often appears a moment
    // after adb starts. A non-empty list that repeats is complete enough to act on.
    const bool settled = timedOut || (same && !phones.isEmpty());
    if (!settled) {
        m_phase = QStringLiteral("scanning");
        publish();
        return;
    }
    m_scanOpen = false;
    if (phones.size() == 1 && m_autoArmed) {
        m_autoArmed = false;
        beginOpen(0);
        return;
    }
    m_autoArmed = false;
    m_phase = phones.isEmpty() ? QStringLiteral("empty") : QStringLiteral("choose");
    m_failure.clear();
    publish();
}

void Backend::beginOpen(int index) {
    if (m_phase == QLatin1String("opening"))
        return;
    if (index < 0 || index >= m_phones.size())
        return;
    m_scanOpen = false;
    m_pollTimer.stop();
    m_selected = index;
    m_targetName = m_phones.at(index).name;
    m_targetAddress = m_phones.at(index).address;
    m_phase = QStringLiteral("opening");
    m_failure.clear();
    m_detail.clear();
    publish();

    if (m_launcher) {
        const bool ok = m_launcher(m_targetAddress);
        if (ok) {
            m_launches.append(m_targetAddress);
            m_phase = QStringLiteral("opened");
        } else {
            m_failure = QStringLiteral("start");
            m_phase = QStringLiteral("failed");
        }
        publish();
        return;
    }

    const QString adb = toolPath(QStringLiteral("adb"));
    m_connect.start(adb, {QStringLiteral("connect"), m_targetAddress});
    m_connectTimeout.start();
}

void Backend::onConnectTimeout() {
    if (m_connect.state() != QProcess::NotRunning)
        m_connect.kill();
}

void Backend::onConnectError(QProcess::ProcessError error) {
    if (error != QProcess::FailedToStart || m_phase != QLatin1String("opening"))
        return;
    m_connectTimeout.stop();
    m_failure = QStringLiteral("start");
    m_detail = m_connect.errorString();
    m_phase = QStringLiteral("failed");
    publish();
}

void Backend::onConnectFinished(int code, QProcess::ExitStatus status) {
    m_connectTimeout.stop();
    const QString out = QString::fromUtf8(m_connect.readAllStandardOutput());
    const QString err = QString::fromUtf8(m_connect.readAllStandardError());
    if (m_phase != QLatin1String("opening"))
        return;
    const QString combined = (out + QLatin1Char('\n') + err).trimmed();
    // A refused or unpaired phone still makes adb exit 0, so trust the text.
    if (status != QProcess::NormalExit || code != 0 || !adbConnected(combined)) {
        m_failure = QStringLiteral("connect");
        m_detail = combined;
        m_phase = QStringLiteral("failed");
        publish();
        return;
    }

    const QString scrcpy = toolPath(QStringLiteral("scrcpy"));
    // Detached so quitting Scry leaves the mirror running. adb connect already
    // happened, which is where a missing pairing shows up in this window.
    if (scrcpy.isEmpty() || !QProcess::startDetached(scrcpy, scrcpyArguments(m_targetAddress))) {
        m_failure = QStringLiteral("start");
        m_detail.clear();
        m_phase = QStringLiteral("failed");
        publish();
        return;
    }
    m_launches.append(m_targetAddress);
    m_failure.clear();
    m_detail.clear();
    m_phase = QStringLiteral("opened");
    publish();
}

void Backend::openIndex(int index) {
    if (m_phase == QLatin1String("opening"))
        return;
    if (index < 0 || index >= m_phones.size())
        return;
    m_autoArmed = false;
    beginOpen(index);
}

void Backend::openSelected() {
    if (m_phones.isEmpty()) {
        scan();
        return;
    }
    openIndex(m_selected);
}

void Backend::primaryAction() {
    if (m_phase == QLatin1String("opening"))
        return;
    // Space opens a phone that is already on screen, including one that
    // appeared while the scan is still waiting to see if another shows up.
    if (!m_phones.isEmpty()) {
        openSelected();
        return;
    }
    if (m_phase == QLatin1String("scanning"))
        return;
    scan();
}

void Backend::selectPrevious() {
    if (m_selected <= 0)
        return;
    --m_selected;
    publish();
}

void Backend::selectNext() {
    if (m_selected + 1 >= m_phones.size())
        return;
    ++m_selected;
    publish();
}
