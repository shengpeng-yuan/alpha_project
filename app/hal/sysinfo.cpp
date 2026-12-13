#include "sysinfo.h"

#include <QFile>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QStringList>

namespace SysInfo {

QString primaryIpv4()
{
    const auto interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &iface : interfaces) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning))
            continue;
        if (flags & QNetworkInterface::IsLoopBack)
            continue;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol)
                return entry.ip().toString();
        }
    }
    return QStringLiteral("未连接");
}

double uptimeSeconds()
{
    QFile file(QStringLiteral("/proc/uptime"));
    if (!file.open(QIODevice::ReadOnly))
        return -1;
    const QStringList fields = QString::fromLatin1(file.readAll()).split(' ');
    bool ok = false;
    const double seconds = fields.value(0).toDouble(&ok);
    return ok ? seconds : -1;
}

double socTempCelsius()
{
    QFile file(QStringLiteral("/sys/class/thermal/thermal_zone0/temp"));
    if (!file.open(QIODevice::ReadOnly))
        return -1;
    bool ok = false;
    const double milliCelsius = QString::fromLatin1(file.readAll()).trimmed().toDouble(&ok);
    return ok ? milliCelsius / 1000.0 : -1;
}

QString formatUptime(double seconds)
{
    if (seconds < 0)
        return QStringLiteral("--");
    const int total = static_cast<int>(seconds);
    const int days = total / 86400;
    const int hours = (total % 86400) / 3600;
    const int minutes = (total % 3600) / 60;
    if (days > 0)
        return QStringLiteral("%1 天 %2 小时").arg(days).arg(hours);
    return QStringLiteral("%1 小时 %2 分").arg(hours).arg(minutes);
}

} // namespace SysInfo
