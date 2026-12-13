#include "usbaudio.h"

#include <QCoreApplication>
#include <QFile>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTextStream>

namespace {
const QString kGadgetDir = QStringLiteral("/sys/kernel/config/usb_gadget/alpha_audio");
const QString kUdcState = QStringLiteral("/sys/class/udc/ci_hdrc.0/state");

QString readSmallFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromLatin1(file.readAll()).trimmed();
}

QString configPath()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/config/uac.conf");
}
} // namespace

QString UsbAudio::scriptPath()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/usb_audio.sh");
}

bool UsbAudio::setEnabled(bool enabled)
{
    if (!QFile::exists(scriptPath()))
        return false;
    return QProcess::execute(QStringLiteral("/bin/sh"),
                             {scriptPath(), enabled ? QStringLiteral("enable")
                                                    : QStringLiteral("disable")})
           == 0;
}

bool UsbAudio::isEnabled()
{
    return !readSmallFile(kGadgetDir + QStringLiteral("/UDC")).isEmpty();
}

bool UsbAudio::canDisableSafely()
{
    // 老 UAC1 驱动在主机连接/传输时解绑容易卡死，只有未连接时才允许停用
    const QString state = readSmallFile(kUdcState);
    return state.isEmpty() || state == QStringLiteral("not attached");
}

QString UsbAudio::stateText()
{
    if (!isEnabled())
        return QObject::tr("未启用");

    const QString state = readSmallFile(kUdcState);
    if (state == QStringLiteral("configured"))
        return QObject::tr("已连接（电脑已识别）");
    if (state == QStringLiteral("suspended"))
        return QObject::tr("已连接（总线挂起）");
    return QObject::tr("已启用（等待电脑连接）");
}

QString UsbAudio::formatText()
{
    int rate = 48000;
    int channels = 2;

    QFile file(configPath());
    if (file.open(QIODevice::ReadOnly)) {
        QTextStream in(&file);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith(QStringLiteral("RATE=")))
                rate = line.mid(5).toInt();
            else if (line.startsWith(QStringLiteral("CHANNELS=")))
                channels = line.mid(9).toInt();
        }
    }
    return QStringLiteral("%1 Hz / 16 bit / %2 声道").arg(rate).arg(channels);
}
