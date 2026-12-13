#include "peripheralpage.h"

#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

#include <linux/input.h>

#include "hal/keywatcher.h"
#include "hal/rtc.h"

static QString keyName(int code)
{
    switch (code) {
    case KEY_ENTER:
        return QStringLiteral("KEY_ENTER");
    case KEY_1:
        return QStringLiteral("KEY_1");
    case KEY_2:
        return QStringLiteral("KEY_2");
    case KEY_3:
        return QStringLiteral("KEY_3");
    default:
        return QStringLiteral("KEY_%1").arg(code);
    }
}

PeripheralPage::PeripheralPage(QWidget *parent)
    : QWidget(parent)
    , led_(QStringLiteral("sys-led"))
    , beep_(QStringLiteral("beep"))
{
    led_.setTriggerNone();
    beep_.setTriggerNone();
    beep_.setBrightness(0);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 12);
    rootLayout->setSpacing(14);

    auto *grid = new QGridLayout;
    grid->setSpacing(14);
    for (int column = 0; column < 3; ++column)
        grid->setColumnStretch(column, 1);

    // LED
    ledButton_ = new QPushButton(tr("点亮 LED"), this);
    ledButton_->setObjectName("actionButton");
    ledButton_->setCheckable(true);
    ledButton_->setMinimumHeight(56);
    ledButton_->setEnabled(led_.isValid());
    connect(ledButton_, &QPushButton::toggled, this, &PeripheralPage::toggleLed);
    grid->addWidget(createCard(tr("LED（sys-led）"), ledButton_), 0, 0);

    // 蜂鸣器
    beepButton_ = new QPushButton(tr("响 200 ms"), this);
    beepButton_->setObjectName("actionButton");
    beepButton_->setMinimumHeight(56);
    beepButton_->setEnabled(beep_.isValid());
    connect(beepButton_, &QPushButton::clicked, this, &PeripheralPage::beepOnce);
    grid->addWidget(createCard(tr("蜂鸣器"), beepButton_), 0, 1);

    // 背光
    auto *backlightBox = new QWidget(this);
    auto *backlightLayout = new QVBoxLayout(backlightBox);
    backlightLayout->setContentsMargins(0, 0, 0, 0);
    backlightLayout->setSpacing(10);
    backlightSlider_ = new QSlider(Qt::Horizontal, backlightBox);
    backlightSlider_->setRange(0, qMax(1, backlight_.maxBrightness()));
    backlightSlider_->setValue(backlight_.brightness());
    backlightValue_ = new QLabel(backlightBox);
    backlightValue_->setObjectName("cardSub");
    backlightLayout->addWidget(backlightSlider_);
    backlightLayout->addWidget(backlightValue_);
    connect(backlightSlider_, &QSlider::valueChanged, this, &PeripheralPage::onBacklightChanged);
    onBacklightChanged(backlightSlider_->value());
    grid->addWidget(createCard(tr("背光（PWM）"), backlightBox), 0, 2);

    // RTC
    auto *rtcBox = new QWidget(this);
    auto *rtcLayout = new QVBoxLayout(rtcBox);
    rtcLayout->setContentsMargins(0, 0, 0, 0);
    rtcValue_ = new QLabel(QStringLiteral("--:--:--"), rtcBox);
    rtcValue_->setObjectName("cardValue");
    rtcSub_ = new QLabel(rtcBox);
    rtcSub_->setObjectName("cardSub");
    rtcLayout->addWidget(rtcValue_);
    rtcLayout->addWidget(rtcSub_);
    grid->addWidget(createCard(tr("RTC（/dev/rtc0）"), rtcBox), 1, 0);

    // 按键
    auto *keyBox = new QWidget(this);
    auto *keyLayout = new QVBoxLayout(keyBox);
    keyLayout->setContentsMargins(0, 0, 0, 0);
    keyValue_ = new QLabel(QStringLiteral("等待按键"), keyBox);
    keyValue_->setObjectName("cardValue");
    keySub_ = new QLabel(keyBox);
    keySub_->setObjectName("cardSub");
    keyLayout->addWidget(keyValue_);
    keyLayout->addWidget(keySub_);
    grid->addWidget(createCard(tr("按键（gpio-keys）"), keyBox), 1, 1, 1, 2);

    rootLayout->addLayout(grid, 1);

    auto *hint = new QLabel(tr("M2：LED / 蜂鸣器 / 背光 / RTC / 按键已接入。板卡未引出 ADC 接口，不实现 ADC。"),
                            this);
    hint->setObjectName("pageHint");
    hint->setWordWrap(true);
    rootLayout->addWidget(hint);

    keyWatcher_ = new KeyWatcher(this);
    connect(keyWatcher_, &KeyWatcher::keyEvent, this, &PeripheralPage::onKeyEvent);
    if (keyWatcher_->isValid())
        keySub_->setText(tr("%1 已监听").arg(keyWatcher_->devicePath()));
    else
        keySub_->setText(tr("未找到 gpio-keys 设备"));

    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &PeripheralPage::refresh);
    timer->start(1000);
    refresh();
}

QFrame *PeripheralPage::createCard(const QString &title, QWidget *content)
{
    auto *card = new QFrame(this);
    card->setObjectName("card");

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(10);

    auto *titleLabel = new QLabel(title, card);
    titleLabel->setObjectName("cardTitle");

    layout->addWidget(titleLabel);
    layout->addStretch();
    layout->addWidget(content);
    return card;
}

void PeripheralPage::toggleLed(bool on)
{
    led_.setBrightness(on ? led_.maxBrightness() : 0);
    ledButton_->setText(on ? tr("熄灭 LED") : tr("点亮 LED"));
}

void PeripheralPage::beepOnce()
{
    beep_.setBrightness(255);
    QTimer::singleShot(200, this, [this]() { beep_.setBrightness(0); });
}

void PeripheralPage::onBacklightChanged(int value)
{
    backlight_.setBrightness(value);
    backlightValue_->setText(tr("亮度 %1 / %2").arg(value).arg(backlight_.maxBrightness()));
}

void PeripheralPage::refresh()
{
    const QDateTime rtc = Rtc::readTime();
    if (rtc.isValid()) {
        rtcValue_->setText(rtc.toString("HH:mm:ss"));
        rtcSub_->setText(rtc.toString("yyyy-MM-dd  dddd"));
    } else {
        rtcValue_->setText(QStringLiteral("--:--:--"));
        rtcSub_->setText(tr("读取 RTC 失败"));
    }
}

void PeripheralPage::onKeyEvent(int code, int value)
{
    QString state;
    if (value == 0)
        state = tr("松开");
    else if (value == 1)
        state = tr("按下");
    else
        state = tr("长按重复");

    keyValue_->setText(keyName(code));
    keySub_->setText(tr("code=%1  %2").arg(code).arg(state));
}
