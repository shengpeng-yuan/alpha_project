#ifndef MEDIAPAGE_H
#define MEDIAPAGE_H

#include <QWidget>

#include "hal/audioplayer.h"

class QLabel;
class QListWidget;
class QListWidgetItem;
class QProcess;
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
    void onUacToggle();
    void refreshUacStatus();

private:
    void setupBuiltinList(QWidget *page);
    QWidget *createSdPage();
    QWidget *createUacPage();
    QWidget *createPcVolumePage();
    void sendPcVolume(quint8 usage, const QString &name);
    void loadSdDirectory(const QString &dir);
    void playFile(const QString &path, const QString &title);
    void runUacScript(bool enable);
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
    QLabel *uacStatusLabel_ = nullptr;
    QLabel *uacFormatLabel_ = nullptr;
    QPushButton *uacToggleButton_ = nullptr;
    QLabel *pcVolumeStatus_ = nullptr;
    QTimer *uacTimer_ = nullptr;
    QProcess *uacProcess_ = nullptr;
    bool uacBusy_ = false;
    QString sdRoot_;
    QString sdCurrentDir_;
    QString pendingPlayPath_;
    QString pendingPlayTitle_;
};

#endif // MEDIAPAGE_H
