#pragma once

#include <QList>
#include <QString>
#include <QStringList>

struct Phone {
    QString instance;
    QString name;
    QString address;

    bool operator==(const Phone &other) const
    {
        return instance == other.instance && name == other.name && address == other.address;
    }
};

// `adb mdns services` lists every service the daemon has seen. Wireless
// debugging is only `_adb-tls-connect._tcp`; pairing and legacy tcpip
// advertisements are a different socket and are ignored.
QList<Phone> parseConnectServices(const QString &mdnsOutput);

// Instance names look like `adb-<serial>-<suffix>`. The suffix is minted by
// the mDNS stack and changes when the advertisement restarts, so the row
// shows the serial.
QString phoneDisplayName(const QString &instance);

// `adb connect` exits 0 when the phone refuses, so the text is the result.
bool adbConnected(const QString &output);

// The port is part of the address. Wireless debugging picks a random port,
// and scrcpy's default of 5555 is the legacy socket.
QStringList scrcpyArguments(const QString &address);
