#ifndef MEDIAPAGE_H
#define MEDIAPAGE_H

#include <QWidget>

#include "hal/audioplayer.h"

class QLabel;
class QListWidget;
class QPushButton;
class QSlider;
class QTimer;

class MediaPage : public QWidget
{
    Q_OBJECT

public:
    explicit MediaPage(QWidget *parent = nullptr);

private slots:
    void playSelected();
    void stopPlayback();
    void onVolumeChanged(int value);
    void applyVolume();
    void onPlaybackFinished();

private:
    AudioPlayer player_;
    QListWidget *list_ = nullptr;
    QPushButton *playButton_ = nullptr;
    QPushButton *stopButton_ = nullptr;
    QSlider *volumeSlider_ = nullptr;
    QLabel *volumeLabel_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QTimer *volumeTimer_ = nullptr;
};

#endif // MEDIAPAGE_H
