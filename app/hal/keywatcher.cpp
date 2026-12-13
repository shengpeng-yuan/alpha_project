#include "keywatcher.h"

#include <QDir>
#include <QFile>
#include <QSocketNotifier>

#include <fcntl.h>
#include <linux/input.h>
#include <unistd.h>

static QString findKeyEventDevice()
{
    const QDir inputDir(QStringLiteral("/sys/class/input"));
    const QStringList entries = inputDir.entryList({QStringLiteral("event*")},
                                                   QDir::Dirs | QDir::NoDotAndDotDot);
    QString fallback;
    for (const QString &entry : entries) {
        QFile nameFile(inputDir.absoluteFilePath(entry) + QStringLiteral("/device/name"));
        if (!nameFile.open(QIODevice::ReadOnly))
            continue;
        const QString name = QString::fromLatin1(nameFile.readAll()).trimmed();
        const QString path = QStringLiteral("/dev/input/") + entry;
        // 优先 gpio_keys，避免选中 snvs-powerkey
        if (name.contains(QStringLiteral("gpio_keys"), Qt::CaseInsensitive)
            || (name.contains(QStringLiteral("gpio"), Qt::CaseInsensitive)
                && name.contains(QStringLiteral("key"), Qt::CaseInsensitive))) {
            return path;
        }
        if (fallback.isEmpty() && name.contains(QStringLiteral("key"), Qt::CaseInsensitive))
            fallback = path;
    }
    return fallback;
}

KeyWatcher::KeyWatcher(QObject *parent)
    : QObject(parent)
{
    devicePath_ = findKeyEventDevice();
    if (devicePath_.isEmpty())
        return;

    fd_ = ::open(devicePath_.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK);
    if (fd_ < 0)
        return;

    notifier_ = new QSocketNotifier(fd_, QSocketNotifier::Read, this);
    connect(notifier_, &QSocketNotifier::activated, this, &KeyWatcher::onReadable);
}

KeyWatcher::~KeyWatcher()
{
    if (fd_ >= 0)
        ::close(fd_);
}

void KeyWatcher::onReadable()
{
    struct input_event event;
    while (::read(fd_, &event, sizeof(event)) == sizeof(event)) {
        if (event.type == EV_KEY)
            emit keyEvent(event.code, event.value);
    }
}
