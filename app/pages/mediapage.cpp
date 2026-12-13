#include "mediapage.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QProcess>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "hal/hidkeyboard.h"
#include "hal/sdcard.h"
#include "hal/usbaudio.h"

namespace {
const char *kAudioSuffixes[] = {"wav", "mp3", "flac", "ogg", "oga"};

bool isAudioFile(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    for (const char *item : kAudioSuffixes) {
        if (suffix == QLatin1String(item))
            return true;
    }
    return false;
}
} // namespace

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
    statusLayout->setContentsMargins(20, 14, 20, 14);
    auto *title = new QLabel(tr("WM8960 音频播放"), statusCard);
    title->setObjectName("cardTitle");
    statusLabel_ = new QLabel(tr("内置音频或 SD 卡曲目"), statusCard);
    statusLabel_->setObjectName("cardSub");
    statusLayout->addWidget(title);
    statusLayout->addWidget(statusLabel_);
    rootLayout->addWidget(statusCard);

    // 三个标签页：内置音频 / SD 卡 / USB 声卡
    tabs_ = new QTabWidget(this);
    tabs_->setObjectName("mediaTabs");

    auto *builtinPage = new QWidget(tabs_);
    setupBuiltinList(builtinPage);
    tabs_->addTab(builtinPage, tr("内置音频"));
    tabs_->addTab(createSdPage(), tr("SD 卡"));
    tabs_->addTab(createUacPage(), tr("USB 声卡"));
    tabs_->addTab(createPcVolumePage(), tr("电脑音量"));
    rootLayout->addWidget(tabs_, 1);

    // 控制区
    auto *controlCard = new QFrame(this);
    controlCard->setObjectName("card");
    auto *controlLayout = new QHBoxLayout(controlCard);
    controlLayout->setContentsMargins(20, 14, 20, 14);
    controlLayout->setSpacing(16);

    playButton_ = new QPushButton(tr("播放"), controlCard);
    playButton_->setObjectName("actionButton");
    playButton_->setMinimumSize(110, 52);

    stopButton_ = new QPushButton(tr("停止"), controlCard);
    stopButton_->setObjectName("actionButton");
    stopButton_->setMinimumSize(110, 52);

    auto *volumeTitle = new QLabel(tr("音量"), controlCard);
    volumeTitle->setObjectName("cardTitle");
    volumeSlider_ = new QSlider(Qt::Horizontal, controlCard);
    volumeSlider_->setRange(0, 100);
    volumeSlider_->setValue(100);
    volumeSlider_->setMinimumWidth(220);
    volumeLabel_ = new QLabel(QStringLiteral("100%"), controlCard);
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
    // 切到 SD 标签时重新检测（开机时卡可能还没挂载）
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int index) {
        if (index == 1)
            refreshSdList();
        else if (index == 2)
            refreshUacStatus();
    });

    volumeTimer_ = new QTimer(this);
    volumeTimer_->setSingleShot(true);
    volumeTimer_->setInterval(150);
    connect(volumeTimer_, &QTimer::timeout, this, &MediaPage::applyVolume);

    uacTimer_ = new QTimer(this);
    uacTimer_->setInterval(2000);
    connect(uacTimer_, &QTimer::timeout, this, &MediaPage::refreshUacStatus);
    uacTimer_->start();

    refreshSdList();
    refreshUacStatus();
}

void MediaPage::setupBuiltinList(QWidget *page)
{
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(6, 6, 6, 6);

    builtinList_ = new QListWidget(page);
    builtinList_->setObjectName("trackList");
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
        auto *item = new QListWidgetItem(QString::fromUtf8(track.title), builtinList_);
        item->setData(Qt::UserRole, soundDir + QLatin1Char('/') + QString::fromLatin1(track.file));
        item->setData(Qt::UserRole + 1, false);
        item->setSizeHint(QSize(0, 48));
    }
    builtinList_->setCurrentRow(0);
    connect(builtinList_, &QListWidget::itemDoubleClicked, this, &MediaPage::playSelected);
    layout->addWidget(builtinList_);
}

QWidget *MediaPage::createSdPage()
{
    auto *page = new QWidget(tabs_);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    auto *topBar = new QHBoxLayout;
    sdPathLabel_ = new QLabel(page);
    sdPathLabel_->setObjectName("cardSub");
    sdPathLabel_->setWordWrap(false);

    sdUpButton_ = new QPushButton(tr("上一级"), page);
    sdUpButton_->setObjectName("smallButton");
    sdUpButton_->setMinimumHeight(38);
    sdRefreshButton_ = new QPushButton(tr("刷新"), page);
    sdRefreshButton_->setObjectName("smallButton");
    sdRefreshButton_->setMinimumHeight(38);

    topBar->addWidget(sdPathLabel_, 1);
    topBar->addWidget(sdUpButton_);
    topBar->addWidget(sdRefreshButton_);
    layout->addLayout(topBar);

    sdList_ = new QListWidget(page);
    sdList_->setObjectName("trackList");
    layout->addWidget(sdList_, 1);

    connect(sdUpButton_, &QPushButton::clicked, this, &MediaPage::goSdUp);
    connect(sdRefreshButton_, &QPushButton::clicked, this, &MediaPage::refreshSdList);
    connect(sdList_, &QListWidget::itemDoubleClicked, this, &MediaPage::onSdDoubleClicked);
    return page;
}

QWidget *MediaPage::createUacPage()
{
    auto *page = new QWidget(tabs_);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 10, 14, 10);
    layout->setSpacing(8);

    // 第一行：状态信息（左） + 启用/停用按钮（右）
    auto *topRow = new QHBoxLayout;
    topRow->setSpacing(12);

    auto *stateBox = new QVBoxLayout;
    stateBox->setSpacing(2);
    uacStatusLabel_ = new QLabel(page);
    uacStatusLabel_->setObjectName("uacState");
    uacFormatLabel_ = new QLabel(page);
    uacFormatLabel_->setObjectName("cardSub");
    stateBox->addWidget(uacStatusLabel_);
    stateBox->addWidget(uacFormatLabel_);

    uacToggleButton_ = new QPushButton(page);
    uacToggleButton_->setObjectName("actionButton");
    uacToggleButton_->setFixedSize(150, 44);

    topRow->addLayout(stateBox, 1);
    topRow->addWidget(uacToggleButton_);
    layout->addLayout(topRow);

    layout->addStretch();

    auto *hint = new QLabel(tr("启用后电脑音频从开发板喇叭/耳机输出；播放本地音乐前会自动停用 USB 声卡，避免设备占用冲突。"
                               "音量统一使用底部主音量滑块控制。"),
                            page);
    hint->setObjectName("pageHint");
    hint->setWordWrap(true);
    layout->addWidget(hint);

    connect(uacToggleButton_, &QPushButton::clicked, this, &MediaPage::onUacToggle);
    return page;
}

QWidget *MediaPage::createPcVolumePage()
{
    auto *page = new QWidget(tabs_);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(12);

    auto *title = new QLabel(tr("电脑多媒体音量"), page);
    title->setObjectName("cardTitle");
    auto *sub = new QLabel(tr("通过 USB HID 向电脑发送音量加减 / 静音按键，"
                              "需先在「USB 声卡」页启用 USB 连接。"),
                           page);
    sub->setObjectName("cardSub");
    sub->setWordWrap(true);
    layout->addWidget(title);
    layout->addWidget(sub);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(16);

    auto *down = new QPushButton(tr("音量 -"), page);
    down->setObjectName("actionButton");
    down->setMinimumSize(220, 76);
    auto *mute = new QPushButton(tr("静  音"), page);
    mute->setObjectName("actionButton");
    mute->setMinimumSize(220, 76);
    auto *up = new QPushButton(tr("音量 +"), page);
    up->setObjectName("actionButton");
    up->setMinimumSize(220, 76);
    buttons->addWidget(down);
    buttons->addWidget(mute);
    buttons->addWidget(up);
    layout->addLayout(buttons);

    pcVolumeStatus_ = new QLabel(tr("未发送"), page);
    pcVolumeStatus_->setObjectName("uacState");
    layout->addWidget(pcVolumeStatus_);
    layout->addStretch();

    connect(down, &QPushButton::clicked, this,
            [this]() { sendPcVolume(0xEA, tr("音量 -")); });
    connect(mute, &QPushButton::clicked, this,
            [this]() { sendPcVolume(0xE2, tr("静音")); });
    connect(up, &QPushButton::clicked, this,
            [this]() { sendPcVolume(0xE9, tr("音量 +")); });
    return page;
}

void MediaPage::sendPcVolume(quint8 usage, const QString &name)
{
    if (!HidKeyboard::gadgetEnabled()) {
        pcVolumeStatus_->setText(tr("请先启用 USB 连接"));
        return;
    }
    if (!HidKeyboard::consumerTap(usage)) {
        pcVolumeStatus_->setText(tr("发送失败：电脑未识别多媒体控制设备"));
        return;
    }
    pcVolumeStatus_->setText(tr("已发送：%1").arg(name));
}

void MediaPage::refreshSdList()
{
    sdRoot_ = SdCard::mountPoint();
    if (sdRoot_.isEmpty()) {
        sdCurrentDir_.clear();
        sdList_->clear();
        sdPathLabel_->setText(tr("未检测到 SD 卡（未挂载或格式不支持）"));
        return;
    }
    loadSdDirectory(sdRoot_);
}

void MediaPage::loadSdDirectory(const QString &dir)
{
    if (sdRoot_.isEmpty())
        return;

    QDir target(dir);
    if (!target.exists())
        target.setPath(sdRoot_);
    sdCurrentDir_ = target.absolutePath();

    sdPathLabel_->setText(sdCurrentDir_);
    sdList_->clear();

    if (sdCurrentDir_ != sdRoot_) {
        auto *up = new QListWidgetItem(tr("[上一级]"), sdList_);
        up->setData(Qt::UserRole, QFileInfo(sdCurrentDir_).dir().absolutePath());
        up->setData(Qt::UserRole + 1, true);
        up->setSizeHint(QSize(0, 48));
    }

    const QFileInfoList entries = target.entryInfoList(
        QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot, QDir::DirsFirst | QDir::Name);
    for (const QFileInfo &entry : entries) {
        if (entry.isFile() && !isAudioFile(entry.absoluteFilePath()))
            continue;
        auto *item = new QListWidgetItem(entry.isDir()
                                             ? tr("[目录] %1").arg(entry.fileName())
                                             : entry.fileName(),
                                         sdList_);
        item->setData(Qt::UserRole, entry.absoluteFilePath());
        item->setData(Qt::UserRole + 1, entry.isDir());
        item->setSizeHint(QSize(0, 44));
    }

    if (sdList_->count() > 0 && sdCurrentDir_ == sdRoot_)
        sdList_->setCurrentRow(0);
}

void MediaPage::goSdUp()
{
    if (sdRoot_.isEmpty() || sdCurrentDir_ == sdRoot_)
        return;
    loadSdDirectory(QFileInfo(sdCurrentDir_).dir().absolutePath());
}

bool MediaPage::itemIsDir(QListWidgetItem *item) const
{
    return item && item->data(Qt::UserRole + 1).toBool();
}

QListWidgetItem *MediaPage::currentItem() const
{
    if (tabs_->currentIndex() == 0)
        return builtinList_->currentItem();
    if (tabs_->currentIndex() == 1)
        return sdList_->currentItem();
    return nullptr;
}

void MediaPage::onSdDoubleClicked(QListWidgetItem *item)
{
    if (!item)
        return;
    const QString path = item->data(Qt::UserRole).toString();
    if (itemIsDir(item))
        loadSdDirectory(path);
    else
        playFile(path, item->text());
}

void MediaPage::playSelected()
{
    QListWidgetItem *item = currentItem();
    if (!item)
        return;

    const QString path = item->data(Qt::UserRole).toString();
    if (tabs_->currentIndex() == 1 && itemIsDir(item)) {
        loadSdDirectory(path);
        return;
    }
    playFile(path, item->text());
}

void MediaPage::playFile(const QString &path, const QString &title)
{
    // USB 声卡会独占 WM8960 播放设备，本地播放前自动停用
    if (UsbAudio::isEnabled()) {
        if (!UsbAudio::canDisableSafely()) {
            statusLabel_->setText(tr("USB 声卡正被电脑占用，请先拔掉 USB 线再播放本地音乐"));
            return;
        }
        // 停用脚本异步执行，完成后再开始播放，避免 ALSA 设备仍被占用
        pendingPlayPath_ = path;
        pendingPlayTitle_ = title;
        runUacScript(false);
        return;
    }

    stopPlayback();
    if (player_.play(path))
        statusLabel_->setText(tr("正在播放：%1").arg(title));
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

void MediaPage::onUacToggle()
{
    if (uacBusy_)
        return;

    if (UsbAudio::isEnabled()) {
        if (!UsbAudio::canDisableSafely()) {
            statusLabel_->setText(tr("请先拔掉 USB 线，再停用 USB 声卡（避免驱动解绑卡死）"));
            return;
        }
        runUacScript(false);
    } else {
        stopPlayback();
        runUacScript(true);
    }
}

void MediaPage::runUacScript(bool enable)
{
    if (uacBusy_ || !QFile::exists(UsbAudio::scriptPath()))
        return;

    uacBusy_ = true;
    uacToggleButton_->setEnabled(false);
    uacStatusLabel_->setText(enable ? tr("正在启用 USB 声卡...")
                                    : tr("正在停用 USB 声卡..."));

    uacProcess_ = new QProcess(this);
    connect(uacProcess_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, enable](int code, QProcess::ExitStatus) {
                if (uacProcess_) {
                    uacProcess_->deleteLater();
                    uacProcess_ = nullptr;
                }
                uacBusy_ = false;
                uacToggleButton_->setEnabled(true);
                if (code == 0) {
                    statusLabel_->setText(enable ? tr("USB 声卡已启用")
                                                 : tr("USB 声卡已停用"));
                    if (enable)
                        player_.setVolume(volumeSlider_->value());
                } else {
                    statusLabel_->setText(enable ? tr("USB 声卡启用失败")
                                                 : tr("USB 声卡停用失败"));
                }
                refreshUacStatus();

                // 停用是为了播放本地音乐：脚本结束后再启动播放
                if (!enable && !pendingPlayPath_.isEmpty()) {
                    const QString path = pendingPlayPath_;
                    const QString title = pendingPlayTitle_;
                    pendingPlayPath_.clear();
                    pendingPlayTitle_.clear();
                    if (code == 0) {
                        stopPlayback();
                        if (player_.play(path))
                            statusLabel_->setText(tr("正在播放：%1").arg(title));
                    }
                }
            });
    uacProcess_->start(QStringLiteral("/bin/sh"),
                       {UsbAudio::scriptPath(), enable ? QStringLiteral("enable")
                                                       : QStringLiteral("disable")});
}

void MediaPage::refreshUacStatus()
{
    if (uacBusy_ || !uacStatusLabel_ || !uacToggleButton_ || !uacFormatLabel_)
        return;
    const bool enabled = UsbAudio::isEnabled();
    uacStatusLabel_->setText(UsbAudio::stateText());
    uacFormatLabel_->setText(tr("格式：%1（Windows 免驱）").arg(UsbAudio::formatText()));
    uacToggleButton_->setText(enabled ? tr("停用 USB 声卡") : tr("启用 USB 声卡"));
}
