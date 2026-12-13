#include "wifimanager.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>
#include <QTimer>
#include <QtGlobal>

#include <algorithm>

namespace {
const QString kWlanDev = QStringLiteral("wlan0");
const QString kCtrlDir = QStringLiteral("/var/run/wpa_supplicant");

QString fieldValue(const QString &text, const QString &key)
{
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(key + QLatin1Char('=')))
            return trimmed.mid(key.size() + 1);
    }
    return QString();
}

QStringList parseWpaScanResults(const QString &output)
{
    struct Entry {
        QString ssid;
        int signal;
        bool secure;
    };
    QHash<QString, Entry> best;
    QStringList order;

    const QStringList lines = output.split(QLatin1Char('\n'));
    for (int i = 1; i < lines.size(); ++i) {
        const QString &line = lines.at(i);
        if (line.trimmed().isEmpty() || !line.contains(QLatin1Char('\t')))
            continue;
        const QStringList parts = line.split(QLatin1Char('\t'));
        if (parts.size() < 5)
            continue;
        const QString ssid = parts.mid(4).join(QLatin1Char('\t')).trimmed();
        if (ssid.isEmpty())
            continue;
        bool ok = false;
        const int signal = parts.at(2).trimmed().toInt(&ok);
        const bool secure = parts.at(3).contains(QLatin1String("WPA"))
                            || parts.at(3).contains(QLatin1String("WEP"));
        if (!best.contains(ssid)) {
            order << ssid;
            best.insert(ssid, Entry{ssid, ok ? signal : 0, secure});
        } else {
            Entry &e = best[ssid];
            e.signal = qMax(e.signal, ok ? signal : 0);
            e.secure = e.secure || secure;
        }
    }

    QStringList result;
    for (const QString &ssid : order) {
        const Entry e = best.value(ssid);
        result << QStringLiteral("%1\t%2\t%3").arg(e.ssid).arg(e.signal).arg(e.secure ? 1 : 0);
    }
    return result;
}
} // namespace

WifiManager::WifiManager(QObject *parent)
    : QObject(parent)
{
    pollTimer_ = new QTimer(this);
    pollTimer_->setInterval(800);
    connect(pollTimer_, &QTimer::timeout, this, &WifiManager::pollConnection);

    connectTimeout_ = new QTimer(this);
    connectTimeout_->setSingleShot(true);
    connectTimeout_->setInterval(20000);
    connect(connectTimeout_, &QTimer::timeout, this, [this]() {
        if (!connecting_)
            return;
        pollTimer_->stop();
        runCommand(QStringLiteral("/usr/bin/killall"),
                   {QStringLiteral("wpa_supplicant")}, 3000);
        finishConnect(false, tr("连接超时，请检查密码或信号强度"));
    });
}

QString WifiManager::configPath()
{
    const QString dir = QCoreApplication::applicationDirPath() + QStringLiteral("/config");
    QDir().mkpath(dir);
    return dir + QStringLiteral("/wifi.conf");
}

QString WifiManager::runCommand(const QString &program, const QStringList &args,
                                int timeoutMs, int *exitCode)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start(program, args);
    if (!process.waitForStarted(timeoutMs)) {
        if (exitCode)
            *exitCode = -1;
        return QString();
    }
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(500);
        if (exitCode)
            *exitCode = -2;
        return QString::fromUtf8(process.readAllStandardOutput());
    }
    if (exitCode)
        *exitCode = process.exitCode();
    return QString::fromUtf8(process.readAllStandardOutput());
}

QString WifiManager::decodeEscaped(const QString &raw)
{
    QByteArray bytes;
    for (int i = 0; i < raw.size();) {
        if (raw.at(i) == QLatin1Char('\\') && i + 3 < raw.size()
            && raw.at(i + 1) == QLatin1Char('x')) {
            bool ok = false;
            const int value = raw.mid(i + 2, 2).toInt(&ok, 16);
            if (ok) {
                bytes.append(static_cast<char>(value));
                i += 4;
                continue;
            }
        }
        if (raw.at(i) == QLatin1Char('\\') && i + 1 < raw.size()) {
            bytes.append(raw.at(i + 1).toLatin1());
            i += 2;
            continue;
        }
        bytes.append(raw.at(i).toLatin1());
        ++i;
    }
    return QString::fromUtf8(bytes);
}

QStringList WifiManager::parseIwlist(const QString &output)
{
    struct Entry {
        QString ssid;
        int quality;
        bool secure;
    };
    QHash<QString, Entry> best;
    QStringList order;

    QString ssid;
    int quality = -1;
    bool secure = false;
    bool hasCell = false;

    auto flush = [&]() {
        if (hasCell && !ssid.isEmpty()) {
            const int q = quality < 0 ? 0 : quality;
            if (!best.contains(ssid)) {
                order << ssid;
                best.insert(ssid, Entry{ssid, q, secure});
            } else {
                Entry &e = best[ssid];
                e.quality = qMax(e.quality, q);
                e.secure = e.secure || secure;
            }
        }
        ssid.clear();
        quality = -1;
        secure = false;
        hasCell = false;
    };

    for (const QString &line : output.split(QLatin1Char('\n'))) {
        const QString text = line.trimmed();
        if (text.startsWith(QLatin1String("Cell "))) {
            flush();
            hasCell = true;
        } else if (text.startsWith(QLatin1String("ESSID:"))) {
            QString value = text.mid(6);
            if (value.startsWith(QLatin1Char('"')) && value.endsWith(QLatin1Char('"')))
                value = value.mid(1, value.size() - 2);
            ssid = decodeEscaped(value);
        } else if (text.startsWith(QLatin1String("Quality="))) {
            bool ok = false;
            const int value = text.section(QLatin1Char('='), 1)
                                  .section(QLatin1Char('/'), 0, 0)
                                  .toInt(&ok);
            if (ok)
                quality = value;
        } else if (text.startsWith(QLatin1String("Signal level=")) && quality < 0) {
            bool ok = false;
            const int value = text.section(QLatin1Char('='), 1)
                                  .section(QLatin1Char('/'), 0, 0)
                                  .toInt(&ok);
            if (ok)
                quality = value;
        } else if (text.contains(QLatin1String("Encryption key:on"))) {
            secure = true;
        }
    }
    flush();

    QList<Entry> entries;
    for (const QString &name : order)
        entries << best.value(name);
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        return a.quality > b.quality;
    });

    QStringList result;
    for (const Entry &e : entries)
        result << QStringLiteral("%1\t%2\t%3").arg(e.ssid).arg(e.quality).arg(e.secure ? 1 : 0);
    return result;
}

WifiManager::Status WifiManager::status() const
{
    Status result;
    result.available = QFile::exists(QStringLiteral("/sys/class/net/wlan0"));
    if (!result.available)
        return result;

    int code = 0;
    const QString out = runCommand(QStringLiteral("/usr/sbin/wpa_cli"),
                                   {QStringLiteral("-p"), kCtrlDir,
                                    QStringLiteral("-i"), kWlanDev,
                                    QStringLiteral("status")},
                                   1500, &code);
    result.rawState = fieldValue(out, QStringLiteral("wpa_state"));
    result.ssid = fieldValue(out, QStringLiteral("ssid"));
    result.connected = result.rawState == QLatin1String("COMPLETED");
    result.connecting = result.rawState == QLatin1String("SCANNING")
                        || result.rawState == QLatin1String("ASSOCIATING")
                        || result.rawState == QLatin1String("ASSOCIATED")
                        || result.rawState == QLatin1String("4WAY_HANDSHAKE")
                        || result.rawState == QLatin1String("GROUP_HANDSHAKE");

    if (result.connected) {
        const QString cfg = runCommand(QStringLiteral("/sbin/ifconfig"),
                                       {kWlanDev}, 1500);
        const QRegularExpression match(QStringLiteral("inet addr:([0-9.]+)"));
        const auto hit = match.match(cfg);
        if (hit.hasMatch())
            result.ip = hit.captured(1);
    }
    return result;
}

QString WifiManager::stateText(const Status &st) const
{
    if (!st.available)
        return tr("未检测到 WiFi 模块");
    if (st.connected)
        return tr("已连接：%1").arg(st.ssid.isEmpty() ? tr("未知网络") : st.ssid);
    if (st.connecting || connecting_)
        return tr("正在连接…");
    return tr("未连接");
}

void WifiManager::prepareInterface()
{
    if (!QFile::exists(QStringLiteral("/sys/class/net/wlan0")))
        return;
    // 关闭 connman 的 WiFi 托管，避免和本程序的 wpa_supplicant 抢占 wlan0
    runCommand(QStringLiteral("/usr/bin/connmanctl"),
               {QStringLiteral("disable"), QStringLiteral("wifi")}, 5000);
    runCommand(QStringLiteral("/sbin/ifconfig"), {kWlanDev, QStringLiteral("up")}, 3000);
}

void WifiManager::scan()
{
    if (scanProcess_)
        return;
    if (!QFile::exists(QStringLiteral("/sys/class/net/wlan0"))) {
        emit scanFailed(tr("未检测到 WiFi 模块"));
        return;
    }

    prepareInterface();

    scanProcess_ = new QProcess(this);
    scanProcess_->setProcessChannelMode(QProcess::SeparateChannels);
    connect(scanProcess_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int, QProcess::ExitStatus) { finishScan(); });
    scanProcess_->start(QStringLiteral("/sbin/iwlist"),
                        {kWlanDev, QStringLiteral("scan")});

    if (!scanTimeout_) {
        scanTimeout_ = new QTimer(this);
        scanTimeout_->setSingleShot(true);
        scanTimeout_->setInterval(20000);
        connect(scanTimeout_, &QTimer::timeout, this, [this]() {
            if (scanProcess_)
                scanProcess_->kill();
        });
    }
    scanTimeout_->start();
}

void WifiManager::finishScan()
{
    if (!scanProcess_)
        return;
    scanTimeout_->stop();
    const QString output = QString::fromUtf8(scanProcess_->readAllStandardOutput());
    scanProcess_->deleteLater();
    scanProcess_ = nullptr;

    QStringList networks = parseIwlist(output);
    if (networks.isEmpty()) {
        // iwlist 扫描失败时回退到 wpa_cli（supplicant 已运行时）
        const QString results = runCommand(QStringLiteral("/usr/sbin/wpa_cli"),
                                           {QStringLiteral("-p"), kCtrlDir,
                                            QStringLiteral("-i"), kWlanDev,
                                            QStringLiteral("scan_results")},
                                           3000);
        networks = parseWpaScanResults(results);
    }

    if (networks.isEmpty())
        emit scanFailed(tr("未发现可用网络（请确认 WiFi 天线已连接）"));
    else
        emit scanFinished(networks);
}

void WifiManager::startSupplicant(const QString &ssid, const QString &password, bool secure)
{
    QFile file(configPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        finishConnect(false, tr("无法写入 wpa_supplicant 配置"));
        return;
    }

    auto escape = [](QString value) {
        value.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
        value.replace(QLatin1Char('"'), QLatin1String("\\\""));
        return value;
    };

    QTextStream out(&file);
    out << "ctrl_interface=" << kCtrlDir << "\n";
    out << "ctrl_interface_group=0\n";
    out << "update_config=1\n\n";
    out << "network={\n";
    out << "    ssid=\"" << escape(ssid) << "\"\n";
    if (secure)
        out << "    psk=\"" << escape(password) << "\"\n";
    else
        out << "    key_mgmt=NONE\n";
    out << "}\n";
    out.flush();
    file.close();

    runCommand(QStringLiteral("/usr/bin/killall"),
               {QStringLiteral("wpa_supplicant")}, 3000);
    runCommand(QStringLiteral("/sbin/ifconfig"), {kWlanDev, QStringLiteral("up")}, 3000);

    const bool started = QProcess::startDetached(
        QStringLiteral("/usr/sbin/wpa_supplicant"),
        {QStringLiteral("-B"), QStringLiteral("-i"), kWlanDev,
         QStringLiteral("-c"), configPath(), QStringLiteral("-D"), QStringLiteral("wext")});
    if (!started) {
        finishConnect(false, tr("无法启动 wpa_supplicant"));
        return;
    }

    pollElapsedMs_ = 0;
    pollTimer_->start();
    connectTimeout_->start();
}

void WifiManager::pollConnection()
{
    if (!connecting_)
        return;

    pollElapsedMs_ += pollTimer_->interval();
    const QString out = runCommand(QStringLiteral("/usr/sbin/wpa_cli"),
                                   {QStringLiteral("-p"), kCtrlDir,
                                    QStringLiteral("-i"), kWlanDev,
                                    QStringLiteral("status")},
                                   1500);
    const QString state = fieldValue(out, QStringLiteral("wpa_state"));
    if (state == QLatin1String("COMPLETED")) {
        pollTimer_->stop();
        connectTimeout_->stop();
        emit statusChanged();
        runDhcp();
    } else if (pollElapsedMs_ % 2400 == 0) {
        emit statusChanged();
    }
}

void WifiManager::runDhcp()
{
    QProcess *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, process](int, QProcess::ExitStatus) {
                process->deleteLater();
                finishConnect(true, tr("已连接 %1").arg(pendingSsid_));
            });
    process->start(QStringLiteral("/sbin/udhcpc"),
                   {QStringLiteral("-i"), kWlanDev, QStringLiteral("-b"),
                    QStringLiteral("-q"), QStringLiteral("-n"),
                    QStringLiteral("-t"), QStringLiteral("8")});
    QTimer::singleShot(15000, process, [process]() {
        if (process->state() != QProcess::NotRunning)
            process->kill();
    });
}

void WifiManager::finishConnect(bool ok, const QString &message)
{
    connecting_ = false;
    busy_ = false;
    pollTimer_->stop();
    connectTimeout_->stop();
    emit connectResult(ok, message);
    emit statusChanged();
}

void WifiManager::connectTo(const QString &ssid, const QString &password)
{
    if (busy_ || ssid.isEmpty())
        return;
    if (!QFile::exists(QStringLiteral("/sys/class/net/wlan0"))) {
        emit connectResult(false, tr("未检测到 WiFi 模块"));
        return;
    }

    busy_ = true;
    connecting_ = true;
    pendingSsid_ = ssid;
    emit statusChanged();
    prepareInterface();
    startSupplicant(ssid, password, !password.isEmpty());
}

void WifiManager::disconnectNetwork()
{
    if (busy_)
        return;
    runCommand(QStringLiteral("/usr/bin/killall"),
               {QStringLiteral("wpa_supplicant")}, 3000);
    runCommand(QStringLiteral("/sbin/ifconfig"), {kWlanDev, QStringLiteral("down")}, 3000);
    emit statusChanged();
}
