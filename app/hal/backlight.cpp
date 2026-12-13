#include "backlight.h"

#include <QDir>
#include <QFile>

Backlight::Backlight()
{
    const QDir dir(QStringLiteral("/sys/class/backlight"));
    const QStringList entries = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    if (!entries.isEmpty())
        basePath_ = dir.absoluteFilePath(entries.first());
}

int Backlight::maxBrightness() const
{
    if (basePath_.isEmpty())
        return 0;
    QFile file(basePath_ + QStringLiteral("/max_brightness"));
    if (!file.open(QIODevice::ReadOnly))
        return 0;
    return QString::fromLatin1(file.readAll()).trimmed().toInt();
}

int Backlight::brightness() const
{
    if (basePath_.isEmpty())
        return 0;
    QFile file(basePath_ + QStringLiteral("/brightness"));
    if (!file.open(QIODevice::ReadOnly))
        return 0;
    return QString::fromLatin1(file.readAll()).trimmed().toInt();
}

void Backlight::setBrightness(int value)
{
    if (basePath_.isEmpty())
        return;
    QFile file(basePath_ + QStringLiteral("/brightness"));
    if (file.open(QIODevice::WriteOnly))
        file.write(QByteArray::number(value) + "\n");
}
