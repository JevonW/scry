#pragma once

#include "discovery.h"

#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantList>

#include <functional>

// Phases: scanning, empty, choose, opening, opened, missing, failed.
// One settled `_adb-tls-connect._tcp` service opens scrcpy. More than one
// waits for a choice. The scan settles when two polls agree, or when the
// wait runs out, because the first mDNS reading often arrives before a
// second phone does.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString phase READ phase NOTIFY updated)
    Q_PROPERTY(QVariantList phones READ phones NOTIFY updated)
    Q_PROPERTY(int selected READ selected NOTIFY updated)
    Q_PROPERTY(QString targetName READ targetName NOTIFY updated)
    Q_PROPERTY(QString detail READ detail NOTIFY updated)
    Q_PROPERTY(QString failure READ failure NOTIFY updated)
    Q_PROPERTY(QString missingTool READ missingTool NOTIFY updated)

public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend() override;

    QString phase() const { return m_phase; }
    QVariantList phones() const { return m_phonesModel; }
    int selected() const { return m_selected; }
    QString targetName() const { return m_targetName; }
    QString detail() const { return m_detail; }
    QString failure() const { return m_failure; }
    QString missingTool() const { return m_missingTool; }
    QStringList launches() const { return m_launches; }

    Q_INVOKABLE void scan();
    Q_INVOKABLE void primaryAction();
    Q_INVOKABLE void openSelected();
    Q_INVOKABLE void openIndex(int index);
    Q_INVOKABLE void selectPrevious();
    Q_INVOKABLE void selectNext();

    // Tests feed `adb mdns services` output here. `timedOut` settles a scan
    // that has not yet seen the same non-empty list twice.
    void ingestServices(const QString &output, bool timedOut);
    void setLauncher(std::function<bool(const QString &address)> launcher);
    void setServiceSource(std::function<void()> source);
    void setToolLookup(std::function<QString(const QString &name)> lookup);

signals:
    void updated();

private:
    void publish();
    void stopWork();
    void silence(QProcess &process);
    void startQuery();
    void beginOpen(int index);
    void noteQueryFailure(const QString &message);
    QString toolPath(const QString &name) const;
    QString missingToolName() const;
    void onQueryFinished(int code, QProcess::ExitStatus status);
    void onQueryError(QProcess::ProcessError error);
    void onQueryTimeout();
    void onConnectFinished(int code, QProcess::ExitStatus status);
    void onConnectError(QProcess::ProcessError error);
    void onConnectTimeout();

    QString m_phase = QStringLiteral("scanning");
    QList<Phone> m_phones;
    QList<Phone> m_lastPoll;
    bool m_hasPoll = false;
    bool m_scanOpen = false;
    bool m_autoArmed = true;
    int m_polls = 0;
    int m_selected = 0;
    QVariantList m_phonesModel;
    QString m_targetName;
    QString m_targetAddress;
    QString m_detail;
    QString m_failure;
    QString m_missingTool;
    QString m_serviceError;
    QStringList m_launches;
    std::function<bool(const QString &)> m_launcher;
    std::function<void()> m_serviceSource;
    std::function<QString(const QString &)> m_lookup;
    QProcess m_query;
    QProcess m_connect;
    QTimer m_queryTimeout;
    QTimer m_connectTimeout;
    QTimer m_pollTimer;
};
