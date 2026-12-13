#include "audioplayer.h"

#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QUrl>

AudioPlayer::AudioPlayer(QObject *parent)
    : QObject(parent)
{
    // 打开板载扬声器功放（出厂默认 Speaker AC/DC 为 0，等于关闭功放）
    QProcess::execute(QStringLiteral("/usr/bin/amixer"),
                      {QStringLiteral("-c"), QStringLiteral("0"),
                       QStringLiteral("sset"), QStringLiteral("Speaker AC"), QStringLiteral("5")});
    QProcess::execute(QStringLiteral("/usr/bin/amixer"),
                      {QStringLiteral("-c"), QStringLiteral("0"),
                       QStringLiteral("sset"), QStringLiteral("Speaker DC"), QStringLiteral("5")});
    // 确保左右输出混音器打开 DAC 通路
    QProcess::execute(QStringLiteral("/usr/bin/amixer"),
                      {QStringLiteral("-c"), QStringLiteral("0"), QStringLiteral("cset"),
                       QStringLiteral("name=Left Output Mixer PCM Playback Switch"),
                       QStringLiteral("on")});
    QProcess::execute(QStringLiteral("/usr/bin/amixer"),
                      {QStringLiteral("-c"), QStringLiteral("0"), QStringLiteral("cset"),
                       QStringLiteral("name=Right Output Mixer PCM Playback Switch"),
                       QStringLiteral("on")});

    setVolume(100);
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
    // 子进程日志直接输出到应用日志，避免管道缓冲区塞满
    process_->setProcessChannelMode(QProcess::ForwardedChannels);
    stopping_ = false;
    connect(process_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus status) {
                const bool failed = !stopping_
                                    && (status != QProcess::NormalExit || code != 0);
                if (process_) {
                    process_->deleteLater();
                    process_ = nullptr;
                }
                if (failed)
                    emit errorOccurred(tr("播放失败（退出码 %1）").arg(code));
                emit finished();
            });
    connect(process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            emit errorOccurred(tr("播放器启动失败"));
    });

    const QString suffix = QFileInfo(filePath).suffix().toLower();
    if (suffix == QStringLiteral("wav")) {
        process_->start(QStringLiteral("/usr/bin/aplay"),
                        {QStringLiteral("-D"), QStringLiteral("plughw:0,0"), filePath});
    } else {
        // MP3/FLAC/OGG 等交给 GStreamer playbin
        const QString uri = QStringLiteral("uri=")
                            + QUrl::fromLocalFile(filePath).toString(QUrl::FullyEncoded);
        process_->start(QStringLiteral("/usr/bin/gst-launch-1.0"),
                        {QStringLiteral("-q"), QStringLiteral("playbin"), uri});
    }
    if (!process_->waitForStarted(2000)) {
        process_->deleteLater();
        process_ = nullptr;
        emit errorOccurred(tr("播放器启动失败"));
        return false;
    }
    return true;
}

void AudioPlayer::stop()
{
    if (!process_)
        return;
    stopping_ = true;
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
