#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "discovery.h"
#include "theme.h"
#include "translator.h"

namespace {

const QString kTwoPhones = QStringLiteral(
    "List of discovered mdns services\n"
    "adb-PIXEL8SERIAL1-Ab12Cd\t_adb-tls-connect._tcp\t192.0.2.10:37123\n"
    "adb-LEGACY000001\t_adb._tcp\t192.0.2.20:5555\n"
    "adb-PIXEL8SERIAL1-Zz99Yy\t_adb-tls-pairing._tcp\t192.0.2.10:44000\n"
    "adb-TABLETSERIAL9-Ef34Gh\t_adb-tls-connect._tcp\t192.0.2.44:40111\n");

QString writeLanguage(QTemporaryDir &dir, const QString &language) {
    const QString path = dir.path() + QStringLiteral("/language");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(language.toUtf8() + '\n') < 0)
        qFatal("could not write the language file");
    return path;
}

class WindowFixture {
public:
    QTemporaryDir dir;
    Backend backend;
    Theme theme;
    Translator translator;
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;

    WindowFixture(const QString &language, const QString &services, bool forceSettle, bool highlightSecond = false)
        : theme(dir.path()), translator(writeLanguage(dir, language), QStringLiteral(":/i18n")) {
        qApp->installTranslator(&translator);
        backend.setToolLookup([](const QString &) { return QStringLiteral("/usr/bin/true"); });
        backend.setServiceSource([] {});
        backend.setLauncher([](const QString &) { return true; });
        backend.scan();
        if (forceSettle) {
            backend.ingestServices(services, true);
        } else {
            backend.ingestServices(services, false);
            backend.ingestServices(services, false);
        }
        if (highlightSecond)
            backend.selectNext();

        engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
        engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
        engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
        engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    }

    ~WindowFixture() { qApp->removeTranslator(&translator); }

    bool expose() const {
        if (!window)
            return false;
        window->show();
        return QTest::qWaitForWindowExposed(window);
    }
};

QString textOutside(QQuickWindow *window, const char *where) {
    const auto items = window->findChildren<QQuickItem *>();
    for (auto *item : items) {
        if (!item->isVisible())
            continue;
        if (!QString::fromLatin1(item->metaObject()->className()).contains(QLatin1String("QQuickText")))
            continue;
        const QPointF pos = item->mapToScene(QPointF(0, 0));
        const QRectF rect(pos, QSizeF(item->width(), item->height()));
        if (rect.left() < -1 || rect.right() > window->width() + 1 || rect.top() < -1 || rect.bottom() > window->height() + 1)
            return QStringLiteral("%1 text \"%2\" at %3,%4 %5x%6")
                .arg(QString::fromLatin1(where), item->property("text").toString())
                .arg(rect.left())
                .arg(rect.top())
                .arg(rect.width())
                .arg(rect.height());
    }
    return {};
}

} // namespace

class ScryTests : public QObject {
    Q_OBJECT

private slots:
    void parseKeepsOnlyTlsConnect();
    void parseRejectsBadRows();
    void displayNameDropsRandomSuffix();
    void adbConnectReadsTheText();
    void scrcpyGetsThePort();

    void onePhoneOpensAfterTheListSettles();
    void onePhoneOpensWhenTheWaitRunsOut();
    void severalPhonesWaitForAChoice();
    void noPhonesStaysEmptyUntilTheWaitRunsOut();
    void legacyServiceDoesNotCount();
    void spaceOpensTheSelection();
    void missingToolIsReported();
    void failedLaunchIsReported();

    void themeFallsBack();
    void themeReadsAccent();
    void themeFollowsHyprlandRounding();
    void translatorFallsBackToEnglish();
    void translatorFollowsTheLanguageFile();
    void translatorPicksPluralForms();

    void catalogsCoverVisibleStrings();
    void chooserOpensFromTheKeyboard();
    void chooserRendersInEnglishAndDanish();

private:
    static bool writeFile(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
    }
};

void ScryTests::parseKeepsOnlyTlsConnect() {
    const auto phones = parseConnectServices(kTwoPhones);
    QCOMPARE(phones.size(), 2);
    QCOMPARE(phones.at(0).name, QStringLiteral("PIXEL8SERIAL1"));
    QCOMPARE(phones.at(0).address, QStringLiteral("192.0.2.10:37123"));
    QCOMPARE(phones.at(1).name, QStringLiteral("TABLETSERIAL9"));
    QCOMPARE(phones.at(1).address, QStringLiteral("192.0.2.44:40111"));
}

void ScryTests::parseRejectsBadRows() {
    const auto phones = parseConnectServices(QStringLiteral(
        "adb-OKPHONE0001-Ab12Cd _adb-tls-connect._tcp 192.0.2.10:37123\n"
        "adb-BADPORT0001-Ab12Cd _adb-tls-connect._tcp 192.0.2.10:0\n"
        "adb-HUGEPORT001-Ab12Cd _adb-tls-connect._tcp 192.0.2.10:99999\n"
        "adb-NOTANADDRESS-Ab12Cd _adb-tls-connect._tcp nope\n"
        "adb-OKPHONE0001-Zz99Yy _adb-tls-connect._tcp 192.0.2.10:37123\n"));
    QCOMPARE(phones.size(), 1);
    QCOMPARE(phones.at(0).address, QStringLiteral("192.0.2.10:37123"));
}

void ScryTests::displayNameDropsRandomSuffix() {
    QCOMPARE(phoneDisplayName(QStringLiteral("adb-R58EXAMPLE12-r5P9Dp")), QStringLiteral("R58EXAMPLE12"));
    QCOMPARE(phoneDisplayName(QStringLiteral("adb-14141FDF600081-TnSdi9")), QStringLiteral("14141FDF600081"));
    QCOMPARE(phoneDisplayName(QStringLiteral("plain-name")), QStringLiteral("plain-name"));
}

void ScryTests::adbConnectReadsTheText() {
    QVERIFY(adbConnected(QStringLiteral("connected to 192.0.2.10:37123")));
    QVERIFY(adbConnected(QStringLiteral("already connected to 192.0.2.10:37123")));
    QVERIFY(!adbConnected(QStringLiteral("failed to connect to 192.0.2.10:37123")));
    QVERIFY(!adbConnected(QStringLiteral("failed to authenticate to 192.0.2.10:1")));
    QVERIFY(!adbConnected(QStringLiteral("")));
    QVERIFY(!adbConnected(QStringLiteral("connected to 192.0.2.10:1\nfailed to connect")));
}

void ScryTests::scrcpyGetsThePort() {
    QCOMPARE(scrcpyArguments(QStringLiteral("192.0.2.10:37123")),
             QStringList{QStringLiteral("--tcpip=192.0.2.10:37123")});
}

void ScryTests::onePhoneOpensAfterTheListSettles() {
    const QString one = QStringLiteral(
        "List of discovered mdns services\n"
        "adb-PIXEL8SERIAL1-Ab12Cd\t_adb-tls-connect._tcp\t192.0.2.10:37123\n");
    Backend backend;
    backend.setToolLookup([](const QString &) { return QStringLiteral("/usr/bin/true"); });
    backend.setServiceSource([] {});
    backend.setLauncher([](const QString &) { return true; });
    backend.scan();
    backend.ingestServices(one, false);
    QCOMPARE(backend.phase(), QStringLiteral("scanning"));
    QCOMPARE(backend.launches().size(), 0);
    backend.ingestServices(one, false);
    QCOMPARE(backend.phase(), QStringLiteral("opened"));
    QCOMPARE(backend.launches(), QStringList{QStringLiteral("192.0.2.10:37123")});
    QCOMPARE(backend.targetName(), QStringLiteral("PIXEL8SERIAL1"));
}

void ScryTests::onePhoneOpensWhenTheWaitRunsOut() {
    const QString one = QStringLiteral("adb-ONLYONE12345-Ab12Cd _adb-tls-connect._tcp 10.0.0.8:5555\n");
    Backend backend;
    backend.setToolLookup([](const QString &) { return QStringLiteral("/usr/bin/true"); });
    backend.setServiceSource([] {});
    backend.setLauncher([](const QString &) { return true; });
    backend.scan();
    backend.ingestServices(one, true);
    QCOMPARE(backend.launches(), QStringList{QStringLiteral("10.0.0.8:5555")});
}

void ScryTests::severalPhonesWaitForAChoice() {
    Backend backend;
    backend.setToolLookup([](const QString &) { return QStringLiteral("/usr/bin/true"); });
    backend.setServiceSource([] {});
    backend.setLauncher([](const QString &) { return true; });
    backend.scan();
    backend.ingestServices(kTwoPhones, false);
    backend.ingestServices(kTwoPhones, false);
    QCOMPARE(backend.phase(), QStringLiteral("choose"));
    QVERIFY(backend.launches().isEmpty());
    QCOMPARE(backend.phones().size(), 2);
    backend.selectNext();
    backend.selectNext();
    QCOMPARE(backend.selected(), 1);
    backend.selectPrevious();
    QCOMPARE(backend.selected(), 0);
    backend.openIndex(1);
    QCOMPARE(backend.launches(), QStringList{QStringLiteral("192.0.2.44:40111")});
    QCOMPARE(backend.phase(), QStringLiteral("opened"));
    backend.openIndex(9);
    QCOMPARE(backend.launches().size(), 1);
}

void ScryTests::noPhonesStaysEmptyUntilTheWaitRunsOut() {
    Backend backend;
    backend.setToolLookup([](const QString &) { return QStringLiteral("/usr/bin/true"); });
    backend.setServiceSource([] {});
    backend.setLauncher([](const QString &) { return true; });
    backend.scan();
    backend.ingestServices(QStringLiteral("List of discovered mdns services\n"), false);
    QCOMPARE(backend.phase(), QStringLiteral("scanning"));
    backend.ingestServices(QStringLiteral("List of discovered mdns services\n"), true);
    QCOMPARE(backend.phase(), QStringLiteral("empty"));
    QVERIFY(backend.launches().isEmpty());
    backend.primaryAction();
    QCOMPARE(backend.phase(), QStringLiteral("scanning"));
}

void ScryTests::legacyServiceDoesNotCount() {
    const QString legacy = QStringLiteral(
        "adb-LEGACY000001\t_adb._tcp\t192.0.2.20:5555\n"
        "adb-PAIRINGCODE1-Ab12Cd\t_adb-tls-pairing._tcp\t192.0.2.20:44000\n");
    Backend backend;
    backend.setToolLookup([](const QString &) { return QStringLiteral("/usr/bin/true"); });
    backend.setServiceSource([] {});
    backend.setLauncher([](const QString &) { return true; });
    backend.scan();
    backend.ingestServices(legacy, true);
    QCOMPARE(backend.phase(), QStringLiteral("empty"));
}

void ScryTests::spaceOpensTheSelection() {
    Backend backend;
    backend.setToolLookup([](const QString &) { return QStringLiteral("/usr/bin/true"); });
    backend.setServiceSource([] {});
    backend.setLauncher([](const QString &) { return true; });
    backend.scan();
    backend.ingestServices(kTwoPhones, true);
    backend.selectNext();
    backend.primaryAction();
    QCOMPARE(backend.launches(), QStringList{QStringLiteral("192.0.2.44:40111")});
}

void ScryTests::missingToolIsReported() {
    Backend backend;
    backend.setToolLookup([](const QString &name) {
        return name == QLatin1String("adb") ? QString() : QStringLiteral("/usr/bin/scrcpy");
    });
    backend.setLauncher([](const QString &) { return true; });
    backend.scan();
    QCOMPARE(backend.phase(), QStringLiteral("missing"));
    QCOMPARE(backend.missingTool(), QStringLiteral("adb"));

    Backend noMirror;
    noMirror.setToolLookup([](const QString &name) {
        return name == QLatin1String("scrcpy") ? QString() : QStringLiteral("/usr/bin/adb");
    });
    noMirror.scan();
    QCOMPARE(noMirror.phase(), QStringLiteral("missing"));
    QCOMPARE(noMirror.missingTool(), QStringLiteral("scrcpy"));
}

void ScryTests::failedLaunchIsReported() {
    Backend backend;
    backend.setToolLookup([](const QString &) { return QStringLiteral("/usr/bin/true"); });
    backend.setServiceSource([] {});
    backend.setLauncher([](const QString &) { return false; });
    backend.scan();
    backend.ingestServices(kTwoPhones, true);
    backend.openIndex(0);
    QCOMPARE(backend.phase(), QStringLiteral("failed"));
    QCOMPARE(backend.failure(), QStringLiteral("start"));
    QVERIFY(backend.launches().isEmpty());
}

void ScryTests::themeFallsBack() {
    QTemporaryDir dir;
    Theme theme(dir.path());
    QCOMPARE(theme.accent(), QString("#FFD60A"));
    QCOMPARE(theme.accentForeground(), QString("black"));
}

void ScryTests::themeReadsAccent() {
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("theme")));
    QVERIFY(writeFile(dir.path() + QStringLiteral("/theme/colors.toml"), "accent = \"#112233\"\n"));
    Theme theme(dir.path());
    QCOMPARE(theme.accent(), QString("#112233"));
    QCOMPARE(theme.accentForeground(), QString("white"));
}

void ScryTests::themeFollowsHyprlandRounding() {
    QTemporaryDir dir;
    const QString response = dir.filePath(QStringLiteral("response.json"));
    const QString command = dir.filePath(QStringLiteral("hyprctl"));
    QVERIFY(writeFile(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n"));
    QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    QVERIFY(writeFile(response, "{\"int\":0}"));

    Theme theme(dir.path(), nullptr, command);
    QCOMPARE(theme.radius(), 0);
    QVERIFY(writeFile(response, "{\"int\":6}"));
    QTRY_COMPARE(theme.radius(), 6);
}

void ScryTests::translatorFallsBackToEnglish() {
    QTemporaryDir dir;
    Translator translator(dir.path() + QStringLiteral("/language"), dir.path());
    QCOMPARE(translator.language(), QStringLiteral("en"));
    QVERIFY(translator.translate("Main", "Save").isNull());
}

void ScryTests::translatorFollowsTheLanguageFile() {
    QTemporaryDir dir;
    QVERIFY(writeFile(dir.path() + QStringLiteral("/language"), "pt-BR\n"));
    QVERIFY(writeFile(dir.path() + QStringLiteral("/pt.json"), R"({"Save": "Guardar", "Open": "Abrir"})"));
    QVERIFY(writeFile(dir.path() + QStringLiteral("/pt-BR.json"), R"({"Save": "Salvar"})"));

    Translator translator(dir.path() + QStringLiteral("/language"), dir.path());
    QCOMPARE(translator.language(), QStringLiteral("pt-BR"));
    QCOMPARE(translator.translate("Main", "Save"), QStringLiteral("Salvar"));
    QCOMPARE(translator.translate("Main", "Open"), QStringLiteral("Abrir"));
    QVERIFY(translator.translate("Main", "Quit").isNull());
}

void ScryTests::translatorPicksPluralForms() {
    QTemporaryDir dir;
    QVERIFY(writeFile(dir.path() + QStringLiteral("/language"), "ru\n"));
    QVERIFY(writeFile(dir.path() + QStringLiteral("/en.json"),
                      R"({"%n clips": {"one": "%n clip", "other": "%n clips"}})"));
    QVERIFY(writeFile(dir.path() + QStringLiteral("/ru.json"),
                      R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

    Translator translator(dir.path() + QStringLiteral("/language"), dir.path());
    QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QStringLiteral("%n клип"));
    QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QStringLiteral("%n клипа"));
    QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QStringLiteral("%n клипов"));
    QCOMPARE(Translator::pluralCategory("ar", 11), QStringLiteral("many"));
    QCOMPARE(Translator::pluralCategory("ja", 1), QStringLiteral("other"));
}

void ScryTests::catalogsCoverVisibleStrings() {
    const QString root = QStringLiteral(SCRY_SOURCE_DIR);
    QStringList sources;
    for (const auto &name : {QStringLiteral("Main.qml"), QStringLiteral("HelpOverlay.qml"), QStringLiteral("PhoneRow.qml")}) {
        QFile file(root + QStringLiteral("/src/") + name);
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(file.fileName()));
        sources.append(QString::fromUtf8(file.readAll()));
    }
    QSet<QString> keys;
    const QRegularExpression call(QStringLiteral("qsTr\\(\"([^\"]*)\""));
    for (const auto &source : sources) {
        auto it = call.globalMatch(source);
        while (it.hasNext())
            keys.insert(it.next().captured(1));
    }
    QVERIFY(keys.contains(QStringLiteral("Choose a phone")));
    QVERIFY(keys.contains(QStringLiteral("%n phones")));

    const QDir i18n(root + QStringLiteral("/src/i18n"));
    const auto files = i18n.entryList({QStringLiteral("*.json")}, QDir::Files);
    QVERIFY(files.contains(QStringLiteral("en.json")));
    QVERIFY(files.contains(QStringLiteral("da.json")));
    QCOMPARE(files.size(), 50);

    QFile desktop(root + QStringLiteral("/pkgbuild/scry.desktop"));
    QVERIFY(desktop.open(QIODevice::ReadOnly));
    const QString desktopText = QString::fromUtf8(desktop.readAll());

    for (const auto &fileName : files) {
        const QString code = QFileInfo(fileName).completeBaseName();
        QFile file(i18n.filePath(fileName));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto object = QJsonDocument::fromJson(file.readAll()).object();
        QVERIFY2(QFile(QStringLiteral(":/i18n/") + fileName).exists(), qPrintable(fileName));
        if (code == QLatin1String("en")) {
            QVERIFY(object.value(QStringLiteral("%n phones")).isObject());
            continue;
        }
        for (const auto &key : keys) {
            QVERIFY2(object.contains(key), qPrintable(code + QLatin1String(" missing ") + key));
            const auto value = object.value(key);
            if (key.startsWith(QLatin1String("%n"))) {
                QVERIFY2(value.isObject() && !value.toObject().value(QStringLiteral("other")).toString().isEmpty(),
                         qPrintable(code));
            } else {
                QVERIFY2(value.isString() && !value.toString().isEmpty(), qPrintable(code + QLatin1Char(' ') + key));
            }
        }
        const QString desktopCode = QString(code).replace(QLatin1Char('-'), QLatin1Char('_'));
        QVERIFY2(desktopText.contains(QStringLiteral("Comment[%1]=").arg(desktopCode)), qPrintable(code));
        QVERIFY2(desktopText.contains(QStringLiteral("Name[%1]=Scry").arg(desktopCode)), qPrintable(code));
    }

    QTemporaryDir dir;
    QVERIFY(writeFile(dir.path() + QStringLiteral("/language"), "da\n"));
    Translator translator(dir.path() + QStringLiteral("/language"), QStringLiteral(":/i18n"));
    QCOMPARE(translator.language(), QStringLiteral("da"));
    QCOMPARE(translator.translate("Main", "Choose a phone"), QStringLiteral("Vælg en telefon"));
}

void ScryTests::chooserOpensFromTheKeyboard() {
    {
        // One window at a time: ApplicationShortcut fires for every open window.
        WindowFixture fixture(QStringLiteral("en"), kTwoPhones, false);
        QVERIFY(fixture.window);
        QVERIFY(fixture.expose());
        QCOMPARE(fixture.backend.phase(), QStringLiteral("choose"));
        QCOMPARE(fixture.backend.selected(), 0);
        QTest::keyClick(fixture.window, Qt::Key_Down);
        QCOMPARE(fixture.backend.selected(), 1);
        QTest::keyClick(fixture.window, Qt::Key_2);
        QCOMPARE(fixture.backend.phase(), QStringLiteral("opened"));
        QCOMPARE(fixture.backend.launches(), QStringList{QStringLiteral("192.0.2.44:40111")});
        QVERIFY2(textOutside(fixture.window, "english chooser").isEmpty(),
                 qPrintable(textOutside(fixture.window, "english chooser")));
    }

    WindowFixture space(QStringLiteral("en"), kTwoPhones, false);
    QVERIFY(space.expose());
    QTest::keyClick(space.window, Qt::Key_Space);
    QCOMPARE(space.backend.phase(), QStringLiteral("opened"));
    QCOMPARE(space.backend.launches(), QStringList{QStringLiteral("192.0.2.10:37123")});
}

void ScryTests::chooserRendersInEnglishAndDanish() {
    {
        WindowFixture english(QStringLiteral("en"), kTwoPhones, false, true);
        QVERIFY(english.expose());
        const QImage image = english.window->grabWindow();
        QVERIFY(!image.isNull());
        QVERIFY(image.width() >= 440);
        QVERIFY(image.save(QStringLiteral("/tmp/scry-chooser.png")));
        QVERIFY2(textOutside(english.window, "english").isEmpty(), qPrintable(textOutside(english.window, "english")));
    }

    WindowFixture danish(QStringLiteral("da"), kTwoPhones, false, true);
    QVERIFY(danish.expose());
    auto *status = danish.window->findChild<QQuickItem *>(QStringLiteral("statusLine"));
    QVERIFY(status);
    QCOMPARE(status->property("text").toString(), QStringLiteral("Vælg en telefon"));
    const QImage danishImage = danish.window->grabWindow();
    QVERIFY(danishImage.save(QStringLiteral("/tmp/scry-chooser-da.png")));
    QVERIFY2(textOutside(danish.window, "danish chooser").isEmpty(),
             qPrintable(textOutside(danish.window, "danish chooser")));

    QTest::keySequence(danish.window, QKeySequence(QStringLiteral("?")));
    QTRY_VERIFY(danish.window->property("helpVisible").toBool());
    const QImage help = danish.window->grabWindow();
    QVERIFY(help.save(QStringLiteral("/tmp/scry-help-da.png")));
    QVERIFY2(textOutside(danish.window, "danish help").isEmpty(), qPrintable(textOutside(danish.window, "danish help")));
    danish.window->close();

    WindowFixture empty(QStringLiteral("da"), QStringLiteral("List of discovered mdns services\n"), true);
    QVERIFY(empty.expose());
    auto *emptyStatus = empty.window->findChild<QQuickItem *>(QStringLiteral("statusLine"));
    QVERIFY(emptyStatus);
    QCOMPARE(emptyStatus->property("text").toString(),
             QStringLiteral("Ingen telefoner med trådløs fejlfinding blev fundet."));
    QVERIFY(emptyStatus->property("elide").toInt() == Qt::ElideNone);
    QVERIFY(empty.window->grabWindow().save(QStringLiteral("/tmp/scry-empty-da.png")));
    QVERIFY2(textOutside(empty.window, "danish empty").isEmpty(), qPrintable(textOutside(empty.window, "danish empty")));
}

QTEST_MAIN(ScryTests)
#include "scry_tests.moc"
