#include "sdcard.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>
#include <QTextStream>

namespace {
const QString kMountPoint = QStringLiteral("/mnt/sdcard");

QString baseBlock(const QString &device)
{
    // /dev/mmcblk1p2 -> mmcblk1
    QString name = QFileInfo(device).fileName();
    static const QRegularExpression partSuffix(QStringLiteral("p\\d+$"));
    name.remove(partSuffix);
    return name;
}

QString rootDevice()
{
    QFile file(QStringLiteral("/proc/mounts"));
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QStringList fields = in.readLine().split(QLatin1Char(' '));
        if (fields.size() >= 2 && fields.at(1) == QStringLiteral("/"))
            return fields.at(0);
    }
    return QString();
}

QString mountedAt(const QString &device)
{
    QFile file(QStringLiteral("/proc/mounts"));
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QStringList fields = in.readLine().split(QLatin1Char(' '));
        if (fields.size() >= 2 && fields.at(0) == device) {
            QString point = fields.at(1);
            point.replace(QStringLiteral("\\040"), QStringLiteral(" "));
            return point;
        }
    }
    return QString();
}

QStringList partitionsOf(const QString &block)
{
    QStringList result;
    const QDir dev(QStringLiteral("/dev"));
    const QStringList entries = dev.entryList({block + QStringLiteral("p*")}, QDir::System | QDir::Files);
    QStringList sorted = entries;
    sorted.sort();
    for (const QString &entry : sorted)
        result.append(QStringLiteral("/dev/") + entry);
    return result;
}
} // namespace

QString SdCard::mountPoint()
{
    const QString root = rootDevice();
    const QString rootBlock = baseBlock(root);
    if (rootBlock.isEmpty())
        return QString();

    const QDir sysBlock(QStringLiteral("/sys/block"));
    const QStringList blocks = sysBlock.entryList({QStringLiteral("mmcblk*")},
                                                  QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &block : blocks) {
        if (block == rootBlock)
            continue;

        const QStringList parts = partitionsOf(block);
        QList<QString> candidates;
        if (parts.isEmpty()) {
            // 整盘格式化（无分区表）的情况
            candidates.append(QStringLiteral("/dev/") + block);
        } else {
            for (const QString &part : parts)
                candidates.append(part);
        }

        // 已经挂载就直接用现成挂载点
        for (const QString &part : candidates) {
            const QString point = mountedAt(part);
            if (!point.isEmpty())
                return point;
        }

        // 尝试自动挂载第一个候选分区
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
