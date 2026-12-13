#ifndef AUDIOPLAYER_H
#define AUDIOPLAYER_H

#include <QObject>
#include <QString>

class QProcess;

// 通过 aplay/amixer 控制 WM8960 音频播放和音量
class AudioPlayer : public QObject
{
    Q_OBJECT

public:
    explicit AudioPlayer(QObject *parent = nullptr);
    ~AudioPlayer() override;

    bool play(const QString &filePath);
    void stop();
    bool isPlaying() const;
    void setVolume(int percent);

signals:
    void finished();
    void errorOccurred(const QString &message);

private:
    QProcess *process_ = nullptr;
    bool stopping_ = false;
};

#endif // AUDIOPLAYER_H
