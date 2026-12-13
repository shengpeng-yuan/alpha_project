#include "audioplayer.h"

#include <QFile>
#include <QProcess>

AudioPlayer::AudioPlayer(QObject *parent)
    : QObject(parent)
{
    setVolume(80);
}

AudioPlayer::~AudioPlayer()
{
    stop();
}

bool AudioPlayer::play(const QString &filePath)
{
    stop();

    if (!QFile::exists(filePath)) {
        emit errorOccurred(tr("文件不存在: %1").arg(filePath));
        return false;
    }

    process_ = new QProcess(this);
    connect(process_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int, QProcess::ExitStatus) {
                if (process_) {
                    process_->deleteLater();
                    process_ = nullptr;
                }
                emit finished();
            });

    process_->start(QStringLiteral("/usr/bin/aplay"),
                    {QStringLiteral("-D"), QStringLiteral("plughw:0,0"), filePath});
    if (!process_->waitForStarted(2000)) {
        process_->deleteLater();
        process_ = nullptr;
        emit errorOccurred(tr("aplay 启动失败"));
        return false;
    }
    return true;
}

void AudioPlayer::stop()
{
    if (!process_)
        return;
    process_->kill();
    process_->waitForFinished(1000);
    process_->deleteLater();
    process_ = nullptr;
}

bool AudioPlayer::isPlaying() const
{
    return process_ && process_->state() != QProcess::NotRunning;
}

void AudioPlayer::setVolume(int percent)
{
    const QString value = QString::number(qBound(0, percent, 100)) + QStringLiteral("%");
    const char *controls[] = {"Speaker", "Headphone", "Playback"};
    for (const char *control : controls) {
        QProcess::execute(QStringLiteral("/usr/bin/amixer"),
                          {QStringLiteral("-c"), QStringLiteral("0"), QStringLiteral("sset"),
                           QString::fromLatin1(control), value, QStringLiteral("unmute")});
    }
}
