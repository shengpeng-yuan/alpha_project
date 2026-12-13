#include "statusserver.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QSaveFile>
#include <QTimer>

#include "hal/sensorhub.h"
#include "hal/sysinfo.h"
#include "hal/usbaudio.h"

namespace {
const QString kDataDir = QStringLiteral("/run/alpha_www");

QString ipv4Of(const QString &name)
{
    const QNetworkInterface iface = QNetworkInterface::interfaceFromName(name);
    for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
        if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol)
            return entry.ip().toString();
    }
    return QString();
}

double rounded(double value, int digits)
{
    const double factor = digits == 1 ? 10.0 : 100.0;
    return qRound(value * factor) / factor;
}
} // namespace

StatusServer::StatusServer(SensorHub *hub, QObject *parent)
    : QObject(parent)
    , hub_(hub)
{
    QDir().mkpath(kDataDir);
    ensureWebLinks();

    timer_ = new QTimer(this);
    timer_->setInterval(2000);
    connect(timer_, &QTimer::timeout, this, &StatusServer::publish);
    timer_->start();
    publish();
}

QString StatusServer::webRoot()
{
    const QStringList candidates = {
        QStringLiteral("/var/www/localhost/html"),
        QStringLiteral("/usr/share/nginx/html"),
        QStringLiteral("/var/www/html"),
        QStringLiteral("/var/www"),
    };
    for (const QString &path : candidates) {
        if (QFileInfo(path).isDir())
            return path;
    }
    return QString();
}

QString StatusServer::dataDir()
{
    return kDataDir;
}

void StatusServer::ensureWebLinks() const
{
    const QString root = webRoot();
    if (root.isEmpty())
        return;

    auto link = [&root](const QString &name) {
        const QString target = kDataDir + QLatin1Char('/') + name;
        const QString path = root + QLatin1Char('/') + name;
        if (QFileInfo(path).isSymLink() && QFileInfo(path).symLinkTarget() == target)
            return;
        QFile::remove(path);
        QFile::link(target, path);
    };

    link(QStringLiteral("status.html"));
    link(QStringLiteral("status.json"));

    // 首页跳转到状态页，方便直接访问 http://<开发板IP>/
    const QString indexPath = root + QStringLiteral("/index.html");
    const QString indexTarget = kDataDir + QStringLiteral("/index.html");
    QFile index(indexTarget);
    if (index.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        index.write("<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
                    "<meta http-equiv=\"refresh\" content=\"0; url=status.html\">"
                    "<title>Alpha 智能终端</title></head>"
                    "<body><a href=\"status.html\">Alpha 智能终端状态页</a></body></html>");
        index.close();
    }
    if (!(QFileInfo(indexPath).isSymLink()
          && QFileInfo(indexPath).symLinkTarget() == indexTarget)) {
        QFile::remove(indexPath);
        QFile::link(indexTarget, indexPath);
    }
}

void StatusServer::writeFile(const QString &name, const QByteArray &data) const
{
    const QString path = kDataDir + QLatin1Char('/') + name;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(data);
    if (file.commit()) {
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::ReadGroup
                                        | QFileDevice::ReadOther);
    }
}

void StatusServer::publish()
{
    writeFile(QStringLiteral("status.html"), buildHtml().toUtf8());
    writeFile(QStringLiteral("status.json"), buildJson().toUtf8());
}

QString StatusServer::buildHtml() const
{
    const QString time = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    const double uptime = SysInfo::uptimeSeconds();
    const double temp = SysInfo::socTempCelsius();
    const QString ipEth = !ipv4Of(QStringLiteral("eth1")).isEmpty()
                              ? ipv4Of(QStringLiteral("eth1"))
                              : ipv4Of(QStringLiteral("eth0"));
    const QString ipWlan = ipv4Of(QStringLiteral("wlan0"));

    QString light;
    if (hub_ && hub_->lightValid()) {
        const SensorHub::LightData &data = hub_->light();
        light = QStringLiteral("ALS %1 · %2 lx").arg(data.als).arg(data.lux, 0, 'f', 1);
    } else {
        light = tr("传感器未接入");
    }

    QString pose;
    if (hub_ && hub_->imuValid()) {
        const SensorHub::ImuData &data = hub_->imu();
        pose = QStringLiteral("Pitch %1° · Roll %2°")
                   .arg(data.pitch, 0, 'f', 1)
                   .arg(data.roll, 0, 'f', 1);
    } else {
        pose = tr("传感器未接入");
    }

    const QString usbAudio = UsbAudio::isEnabled() ? tr("已启用") : tr("未启用");

    QString html;
    html += QStringLiteral(
        "<!DOCTYPE html><html lang=\"zh-CN\"><head><meta charset=\"utf-8\">"
        "<meta http-equiv=\"refresh\" content=\"2\">"
        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
        "<title>Alpha 智能终端</title><style>"
        "body{margin:0;padding:24px;background:#0b131c;color:#e6edf7;"
        "font-family:'Microsoft YaHei',sans-serif;}"
        "h1{font-size:22px;margin:0 0 4px;}"
        ".time{color:#8fa3b8;font-size:14px;margin:0 0 18px;}"
        ".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:14px;}"
        ".card{background:#18212e;border:1px solid #24303f;border-radius:12px;padding:14px 16px;}"
        ".k{color:#8fa3b8;font-size:13px;}"
        ".v{font-size:22px;font-weight:bold;margin-top:6px;}"
        ".s{color:#6f8299;font-size:13px;margin-top:4px;}"
        ".foot{margin-top:20px;color:#6f8299;font-size:13px;}"
        "a{color:#3ea6ff;}"
        "</style></head><body><h1>Alpha 智能终端</h1>");

    html += QStringLiteral("<p class=\"time\">%1</p><div class=\"grid\">").arg(time);
    html += QStringLiteral("<div class=\"card\"><div class=\"k\">网络</div><div class=\"v\">%1</div>"
                           "<div class=\"s\">wlan0：%2</div></div>")
                .arg(ipEth.isEmpty() ? tr("未连接") : ipEth,
                     ipWlan.isEmpty() ? tr("未连接") : ipWlan);
    html += QStringLiteral("<div class=\"card\"><div class=\"k\">运行时长</div><div class=\"v\">%1</div></div>")
                .arg(SysInfo::formatUptime(uptime));
    html += QStringLiteral("<div class=\"card\"><div class=\"k\">SoC 温度</div><div class=\"v\">%1 °C</div></div>")
                .arg(temp < 0 ? QStringLiteral("--") : QString::number(temp, 'f', 1));
    html += QStringLiteral("<div class=\"card\"><div class=\"k\">存储</div><div class=\"v\">%1</div>"
                           "<div class=\"s\">总计 %2</div></div>")
                .arg(SysInfo::diskFreeText(), SysInfo::diskTotalText());
    html += QStringLiteral("<div class=\"card\"><div class=\"k\">环境光（AP3216C）</div><div class=\"v\">%1</div></div>")
                .arg(light);
    html += QStringLiteral("<div class=\"card\"><div class=\"k\">姿态（ICM20608）</div><div class=\"v\">%1</div></div>")
                .arg(pose);
    html += QStringLiteral("<div class=\"card\"><div class=\"k\">USB 声卡</div><div class=\"v\">%1</div></div>")
                .arg(usbAudio);
    html += QStringLiteral("<div class=\"card\"><div class=\"k\">数据接口</div><div class=\"v\">"
                           "<a href=\"/status.json\">status.json</a></div></div>"
                           "</div><p class=\"foot\">页面每 2 秒自动刷新 · 由板载 nginx 提供</p>"
                           "</body></html>");
    return html;
}

QString StatusServer::buildJson() const
{
    QJsonObject root;
    root.insert(QStringLiteral("time"),
                QDateTime::currentDateTime().toString(Qt::ISODate));
    root.insert(QStringLiteral("uptime"), SysInfo::uptimeSeconds());
    root.insert(QStringLiteral("temp_c"), rounded(SysInfo::socTempCelsius(), 1));
    root.insert(QStringLiteral("disk_free"), SysInfo::diskFreeText());
    root.insert(QStringLiteral("disk_total"), SysInfo::diskTotalText());
    root.insert(QStringLiteral("eth"), ipv4Of(QStringLiteral("eth1")).isEmpty()
                                            ? ipv4Of(QStringLiteral("eth0"))
                                            : ipv4Of(QStringLiteral("eth1")));
    root.insert(QStringLiteral("wlan0"), ipv4Of(QStringLiteral("wlan0")));
    root.insert(QStringLiteral("usb_audio"), UsbAudio::isEnabled());

    if (hub_ && hub_->lightValid()) {
        QJsonObject light;
        light.insert(QStringLiteral("als"), static_cast<int>(hub_->light().als));
        light.insert(QStringLiteral("lux"), rounded(hub_->light().lux, 1));
        root.insert(QStringLiteral("light"), light);
    }
    if (hub_ && hub_->imuValid()) {
        QJsonObject imu;
        imu.insert(QStringLiteral("pitch"), rounded(hub_->imu().pitch, 1));
        imu.insert(QStringLiteral("roll"), rounded(hub_->imu().roll, 1));
        imu.insert(QStringLiteral("temp"), rounded(hub_->imu().temp, 1));
        root.insert(QStringLiteral("imu"), imu);
    }

    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}
