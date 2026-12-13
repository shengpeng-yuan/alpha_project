#include "mediapage.h"

#include <QCoreApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

MediaPage::MediaPage(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 12);
    rootLayout->setSpacing(14);

    // 状态卡片
    auto *statusCard = new QFrame(this);
    statusCard->setObjectName("card");
    auto *statusLayout = new QVBoxLayout(statusCard);
    statusLayout->setContentsMargins(20, 16, 20, 16);
    auto *title = new QLabel(tr("WM8960 音频播放"), statusCard);
    title->setObjectName("cardTitle");
    statusLabel_ = new QLabel(tr("选择曲目后点击播放"), statusCard);
    statusLabel_->setObjectName("cardSub");
    statusLayout->addWidget(title);
    statusLayout->addWidget(statusLabel_);
    rootLayout->addWidget(statusCard);

    // 曲目列表
    list_ = new QListWidget(this);
    list_->setObjectName("trackList");
    const QString soundDir = QCoreApplication::applicationDirPath()
                             + QStringLiteral("/assets/sounds");
    const struct {
        const char *title;
        const char *file;
    } tracks[] = {
        {"提示音（短促双音）", "prompt.wav"},
        {"旋律（C 大调琶音）", "melody.wav"},
        {"告警音（三连响）", "alarm.wav"},
    };
    for (const auto &track : tracks) {
        auto *item = new QListWidgetItem(QString::fromUtf8(track.title), list_);
        item->setData(Qt::UserRole, soundDir + QLatin1Char('/') + QString::fromLatin1(track.file));
        item->setSizeHint(QSize(0, 52));
    }
    list_->setCurrentRow(0);
    list_->setStyleSheet(QString());
    connect(list_, &QListWidget::itemDoubleClicked, this, &MediaPage::playSelected);
    rootLayout->addWidget(list_, 1);

    // 控制区
    auto *controlCard = new QFrame(this);
    controlCard->setObjectName("card");
    auto *controlLayout = new QHBoxLayout(controlCard);
    controlLayout->setContentsMargins(20, 14, 20, 14);
    controlLayout->setSpacing(16);

    playButton_ = new QPushButton(tr("播放"), controlCard);
    playButton_->setObjectName("actionButton");
    playButton_->setMinimumSize(120, 56);

    stopButton_ = new QPushButton(tr("停止"), controlCard);
    stopButton_->setObjectName("actionButton");
    stopButton_->setMinimumSize(120, 56);

    auto *volumeTitle = new QLabel(tr("音量"), controlCard);
    volumeTitle->setObjectName("cardTitle");
    volumeSlider_ = new QSlider(Qt::Horizontal, controlCard);
    volumeSlider_->setRange(0, 100);
    volumeSlider_->setValue(80);
    volumeSlider_->setMinimumWidth(240);
    volumeLabel_ = new QLabel(QStringLiteral("80%"), controlCard);
    volumeLabel_->setObjectName("cardSub");

    controlLayout->addWidget(playButton_);
    controlLayout->addWidget(stopButton_);
    controlLayout->addSpacing(20);
    controlLayout->addWidget(volumeTitle);
    controlLayout->addWidget(volumeSlider_, 1);
    controlLayout->addWidget(volumeLabel_);
    rootLayout->addWidget(controlCard);

    connect(playButton_, &QPushButton::clicked, this, &MediaPage::playSelected);
    connect(stopButton_, &QPushButton::clicked, this, &MediaPage::stopPlayback);
    connect(volumeSlider_, &QSlider::valueChanged, this, &MediaPage::onVolumeChanged);
    connect(&player_, &AudioPlayer::finished, this, &MediaPage::onPlaybackFinished);
    connect(&player_, &AudioPlayer::errorOccurred, this, [this](const QString &message) {
        statusLabel_->setText(message);
    });

    volumeTimer_ = new QTimer(this);
    volumeTimer_->setSingleShot(true);
    volumeTimer_->setInterval(150);
    connect(volumeTimer_, &QTimer::timeout, this, &MediaPage::applyVolume);
}

void MediaPage::playSelected()
{
    QListWidgetItem *item = list_->currentItem();
    if (!item)
        return;
    stopPlayback();
    if (player_.play(item->data(Qt::UserRole).toString()))
        statusLabel_->setText(tr("正在播放：%1").arg(item->text()));
}

void MediaPage::stopPlayback()
{
    player_.stop();
    statusLabel_->setText(tr("已停止"));
}

void MediaPage::onVolumeChanged(int value)
{
    volumeLabel_->setText(QStringLiteral("%1%").arg(value));
    volumeTimer_->start();
}

void MediaPage::applyVolume()
{
    player_.setVolume(volumeSlider_->value());
}

void MediaPage::onPlaybackFinished()
{
    if (!player_.isPlaying())
        statusLabel_->setText(tr("播放结束"));
}
