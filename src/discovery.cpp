#include "discovery.h"

#include <QRegularExpression>
#include <QSet>

QList<Phone> parseConnectServices(const QString &mdnsOutput) {
    QList<Phone> phones;
    QSet<QString> seen;
    static const QRegularExpression line(
        QStringLiteral(R"(^(\S+)\s+_adb-tls-connect\._tcp\s+([0-9]+\.[0-9]+\.[0-9]+\.[0-9]+):([0-9]+)\s*$)"));
    for (const QString &raw : mdnsOutput.split(QLatin1Char('\n'))) {
        const auto match = line.match(raw.trimmed());
        if (!match.hasMatch())
            continue;
        bool portOk = false;
        const int port = match.captured(3).toInt(&portOk);
        if (!portOk || port < 1 || port > 65535)
            continue;
        const QString address = match.captured(2) + QLatin1Char(':') + QString::number(port);
        if (seen.contains(address))
            continue;
        seen.insert(address);
        Phone phone;
        phone.instance = match.captured(1);
        phone.address = address;
        phone.name = phoneDisplayName(phone.instance);
        phones.append(phone);
    }
    return phones;
}

QString phoneDisplayName(const QString &instance) {
    QString name = instance;
    if (name.startsWith(QLatin1String("adb-")))
        name.remove(0, 4);
    static const QRegularExpression suffix(QStringLiteral("-[A-Za-z0-9]{6}$"));
    name.remove(suffix);
    return name.isEmpty() ? instance : name;
}

bool adbConnected(const QString &output) {
    const QString text = output.toLower();
    if (text.contains(QLatin1String("failed")) || text.contains(QLatin1String("error"))
        || text.contains(QLatin1String("cannot")))
        return false;
    return text.contains(QLatin1String("connected to"));
}

QStringList scrcpyArguments(const QString &address) {
    return {QStringLiteral("--tcpip=") + address};
}
