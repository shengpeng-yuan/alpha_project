#include "led.h"

#include <QDir>
#include <QFile>

Led::Led(const QString &preferredName)
{
    const QDir ledsDir(QStringLiteral("/sys/class/leds"));
    const QStringList entries = ledsDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);

    // 优先使用指定名字，找不到就退回第一个不是 beep 的 LED
    QString selected;
    if (entries.contains(preferredName)) {
        selected = preferredName;
    } else {
        for (const QString &entry : entries) {
            if (entry != QStringLiteral("beep")) {
                selected = entry;
                break;
            }
        }
    }
    if (!selected.isEmpty())
        basePath_ = ledsDir.absoluteFilePath(selected);
    name_ = selected;
}

void Led::setTriggerNone()
{
    if (basePath_.isEmpty())
        return;
    QFile file(basePath_ + QStringLiteral("/trigger"));
    if (file.open(QIODevice::WriteOnly))
        file.write("none\n");
}

void Led::setBrightness(int value)
{
    if (basePath_.isEmpty())
        return;
    QFile file(basePath_ + QStringLiteral("/brightness"));
    if (file.open(QIODevice::WriteOnly))
        file.write(QByteArray::number(value) + "\n");
}

int Led::maxBrightness() const
{
    if (basePath_.isEmpty())
        return 1;
    QFile file(basePath_ + QStringLiteral("/max_brightness"));
    if (!file.open(QIODevice::ReadOnly))
        return 1;
    bool ok = false;
    const int value = QString::fromLatin1(file.readAll()).trimmed().toInt(&ok);
    return ok && value > 0 ? value : 1;
}
