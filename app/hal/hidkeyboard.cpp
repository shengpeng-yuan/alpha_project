#include "hidkeyboard.h"

#include <QElapsedTimer>
#include <QFile>
#include <QObject>
#include <QString>

#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

namespace {
const char *kDevice = "/dev/hidg0";
const char *kConsumerDevice = "/dev/hidg1";
const char *kGadgetUdc = "/sys/kernel/config/usb_gadget/alpha_audio/UDC";
const char *kUdcState = "/sys/class/udc/ci_hdrc.0/state";

QString readSmallFile(const char *path)
{
    QFile file(QString::fromLatin1(path));
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromLatin1(file.readAll()).trimmed();
}

bool writeReport(int fd, const unsigned char *report, int length, int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    for (;;) {
        const ssize_t written = ::write(fd, report, length);
        if (written == length)
            return true;
        if (written < 0 && (errno == EAGAIN || errno == EINTR)
            && timer.elapsed() < timeoutMs) {
            ::usleep(1000);
            continue;
        }
        return false;
    }
}
} // namespace

namespace HidKeyboard {

QString devicePath()
{
    return QString::fromLatin1(kDevice);
}

bool devicePresent()
{
    return ::access(kDevice, W_OK) == 0;
}

bool gadgetEnabled()
{
    return !readSmallFile(kGadgetUdc).isEmpty();
}

bool hostConnected()
{
    return readSmallFile(kUdcState) == QStringLiteral("configured");
}

QString stateText()
{
    if (!gadgetEnabled())
        return QObject::tr("USB 未启用（启用后电脑会识别为键盘）");
    if (!hostConnected())
        return QObject::tr("已启用，等待电脑连接…");
    if (!devicePresent())
        return QObject::tr("已连接，HID 设备未就绪");
    return QObject::tr("已连接（电脑可接收按键）");
}

bool tap(quint8 modifier, quint8 usage)
{
    const int fd = ::open(kDevice, O_WRONLY | O_NONBLOCK);
    if (fd < 0)
        return false;

    unsigned char press[8] = {modifier, 0, usage, 0, 0, 0, 0, 0};
    bool ok = writeReport(fd, press, 8, 80);
    if (ok) {
        ::usleep(12000);
        unsigned char release[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        ok = writeReport(fd, release, 8, 80);
    }
    ::close(fd);
    return ok;
}

bool pressModifiers(quint8 modifier)
{
    const int fd = ::open(kDevice, O_WRONLY | O_NONBLOCK);
    if (fd < 0)
        return false;
    unsigned char press[8] = {modifier, 0, 0, 0, 0, 0, 0, 0};
    const bool ok = writeReport(fd, press, 8, 80);
    ::close(fd);
    return ok;
}

bool releaseAll()
{
    const int fd = ::open(kDevice, O_WRONLY | O_NONBLOCK);
    if (fd < 0)
        return false;
    unsigned char release[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    const bool ok = writeReport(fd, release, 8, 80);
    ::close(fd);
    return ok;
}

QString consumerDevicePath()
{
    return QString::fromLatin1(kConsumerDevice);
}

bool consumerTap(quint8 usage)
{
    const int fd = ::open(kConsumerDevice, O_WRONLY | O_NONBLOCK);
    if (fd < 0)
        return false;

    // Consumer Control 报告为 16 位 Usage（低字节在前）
    unsigned char press[2] = {usage, 0};
    bool ok = writeReport(fd, press, 2, 80);
    if (ok) {
        ::usleep(40000);
        unsigned char release[2] = {0, 0};
        ok = writeReport(fd, release, 2, 80);
    }
    ::close(fd);
    return ok;
}

} // namespace HidKeyboard
