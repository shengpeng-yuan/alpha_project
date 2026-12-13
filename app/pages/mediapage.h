#ifndef MEDIAPAGE_H
#define MEDIAPAGE_H

#include <QWidget>

#include "hal/audioplayer.h"

class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSlider;
class QTabWidget;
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
    void refreshSdList();
    void goSdUp();
    void onSdDoubleClicked(QListWidgetItem *item);

private:
    void setupBuiltinList(QWidget *page);
    QWidget *createSdPage();
    void loadSdDirectory(const QString &dir);
    void playFile(const QString &path, const QString &title);
    QListWidgetItem *currentItem() const;
    bool itemIsDir(QListWidgetItem *item) const;

    AudioPlayer player_;
    QTabWidget *tabs_ = nullptr;
    QListWidget *builtinList_ = nullptr;
    QListWidget *sdList_ = nullptr;
    QLabel *sdPathLabel_ = nullptr;
    QPushButton *sdUpButton_ = nullptr;
    QPushButton *sdRefreshButton_ = nullptr;
    QPushButton *playButton_ = nullptr;
    QPushButton *stopButton_ = nullptr;
    QSlider *volumeSlider_ = nullptr;
    QLabel *volumeLabel_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QTimer *volumeTimer_ = nullptr;
    QString sdRoot_;
    QString sdCurrentDir_;
};

#endif // MEDIAPAGE_H
