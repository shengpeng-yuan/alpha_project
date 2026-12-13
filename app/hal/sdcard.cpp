#include "sdcard.h"

#include <QDir>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>

#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

namespace {
const QString kMountPoint = QStringLiteral("/mnt/sdcard");

QString baseBlock(const QString &name)
{
    // mmcblk1p2 -> mmcblk1
    QString result = name;
    static const QRegularExpression partSuffix(QStringLiteral("p\\d+$"));
    result.remove(partSuffix);
    return result;
}

QString rootBlock()
{
    struct stat st;
    if (::stat("/", &st) != 0)
        return QString();

    const unsigned int rootMajor = major(st.st_dev);
    const unsigned int rootMinor = minor(st.st_dev);

    FILE *file = std::fopen("/proc/partitions", "r");
    if (!file)
        return QString();

    char line[256];
    char name[64];
    unsigned int fileMajor = 0;
    unsigned int fileMinor = 0;
    unsigned long blocks = 0;
    QString result;
    while (std::fgets(line, sizeof(line), file)) {
        if (std::sscanf(line, " %u %u %lu %63s", &fileMajor, &fileMinor, &blocks, name) == 4) {
            if (fileMajor == rootMajor && fileMinor == rootMinor) {
                result = baseBlock(QString::fromLatin1(name));
                break;
            }
        }
    }
    std::fclose(file);
    return result;
}

QString mountedAt(const QString &device)
{
    FILE *file = std::fopen("/proc/mounts", "r");
    if (!file)
        return QString();

    const QByteArray deviceBytes = device.toLocal8Bit();
    char line[1024];
    char devField[256];
    char mountPoint[256];
    QString result;
    while (std::fgets(line, sizeof(line), file)) {
        if (std::sscanf(line, "%255s %255s", devField, mountPoint) == 2
            && std::strcmp(devField, deviceBytes.constData()) == 0) {
            result = QString::fromLocal8Bit(mountPoint);
            result.replace(QStringLiteral("\\040"), QStringLiteral(" "));
            break;
        }
    }
    std::fclose(file);
    return result;
}

QStringList partitionsOf(const QString &block)
{
    QStringList result;
    for (int i = 1; i <= 4; ++i) {
        const QString device = QStringLiteral("/dev/%1p%2").arg(block).arg(i);
        if (::access(device.toLocal8Bit().constData(), F_OK) == 0)
            result.append(device);
    }
    return result;
}
} // namespace

QString SdCard::mountPoint()
{
    const QString root = rootBlock();

    // 板子上最多 mmcblk0..3；跳过根文件系统所在的 eMMC
    for (int index = 0; index < 4; ++index) {
        const QString block = QStringLiteral("mmcblk%1").arg(index);
        if (block == root)
            continue;
        if (::access((QStringLiteral("/dev/") + block).toLocal8Bit().constData(), F_OK) != 0)
            continue;

        QStringList candidates = partitionsOf(block);
        if (candidates.isEmpty())
            candidates.append(QStringLiteral("/dev/") + block);

        // 已经挂载就直接用现成挂载点
        for (const QString &part : candidates) {
            const QString point = mountedAt(part);
            if (!point.isEmpty())
                return point;
        }

        if (!QDir().mkpath(kMountPoint))
            continue;
        const QString &part = candidates.first();

        // FAT32 显式指定 utf8，避免中文文件名乱码
        const QStringList vfatArgs = {
            QStringLiteral("-t"), QStringLiteral("vfat"),
            QStringLiteral("-o"), QStringLiteral("iocharset=utf8"),
            part, kMountPoint,
        };
        if (QProcess::execute(QStringLiteral("/bin/mount"), vfatArgs) == 0)
            return kMountPoint;
        if (QProcess::execute(QStringLiteral("/bin/mount"), {part, kMountPoint}) == 0)
            return kMountPoint;
    }
    return QString();
}
