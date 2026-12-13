#include "keyboardpage.h"

#include <QFile>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include "hal/hidkeyboard.h"
#include "hal/usbaudio.h"

namespace {
// HID 修饰键位
const quint8 kLeftCtrl = 0x01;
const quint8 kLeftShift = 0x02;
const quint8 kLeftAlt = 0x04;
const quint8 kRightCtrl = 0x10;
const quint8 kRightShift = 0x20;
const quint8 kRightAlt = 0x40;

// 常用 HID 用量码
const quint8 kEsc = 0x29;
const quint8 kBackspace = 0x2A;
const quint8 kTab = 0x2B;
const quint8 kEnter = 0x28;
const quint8 kCaps = 0x39;
const quint8 kSpace = 0x2C;
const quint8 kLeft = 0x50;
const quint8 kUp = 0x52;
const quint8 kDown = 0x51;
const quint8 kRight = 0x4F;
} // namespace

KeyboardPage::KeyboardPage(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 12, 24, 10);
    rootLayout->setSpacing(10);

    // 状态卡片
    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("card"));
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(20, 12, 20, 12);
    cardLayout->setSpacing(6);

    auto *topRow = new QHBoxLayout;
    topRow->setSpacing(12);

    auto *stateBox = new QVBoxLayout;
    stateBox->setSpacing(2);
    stateLabel_ = new QLabel(card);
    stateLabel_->setObjectName(QStringLiteral("uacState"));
    auto *stateSub = new QLabel(tr("USB OTG：HID 键盘 + UAC1 声卡（同一 USB 连接）"), card);
    stateSub->setObjectName(QStringLiteral("cardSub"));
    stateBox->addWidget(stateLabel_);
    stateBox->addWidget(stateSub);

    enableButton_ = new QPushButton(tr("启用 USB"), card);
    enableButton_->setObjectName(QStringLiteral("actionButton"));
    enableButton_->setFixedSize(120, 42);
    disableButton_ = new QPushButton(tr("停用 USB"), card);
    disableButton_->setObjectName(QStringLiteral("actionButton"));
    disableButton_->setFixedSize(120, 42);

    topRow->addLayout(stateBox, 1);
    topRow->addWidget(enableButton_);
    topRow->addWidget(disableButton_);
    cardLayout->addLayout(topRow);

    resultLabel_ = new QLabel(tr("插入 OTG 线并启用后，屏幕按键会实时发送到电脑"), card);
    resultLabel_->setObjectName(QStringLiteral("cardSub"));
    cardLayout->addWidget(resultLabel_);

    card->setFixedHeight(96);
    rootLayout->addWidget(card);

    // 键盘区域（14 列网格）
    grid_ = new QGridLayout;
    grid_->setSpacing(6);
    for (int column = 0; column < 14; ++column)
        grid_->setColumnStretch(column, 1);

    // 第一行：Esc 1..0 - = 退格
    addKey(0, 0, QStringLiteral("Esc"), kEsc);
    const quint8 digits[] = {0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27};
    const char *digitLabels = "1234567890";
    for (int i = 0; i < 10; ++i)
        addKey(0, 1 + i, QString(QLatin1Char(digitLabels[i])), digits[i]);
    addKey(0, 11, QStringLiteral("-"), 0x2D);
    addKey(0, 12, QStringLiteral("="), 0x2E);
    addKey(0, 13, QStringLiteral("退格"), kBackspace);

    // 第二行：Tab、q..p、方括号和反斜杠
    addKey(1, 0, QStringLiteral("Tab"), kTab);
    const quint8 letters1[] = {0x14, 0x1A, 0x08, 0x15, 0x17, 0x1C, 0x18, 0x0C, 0x12, 0x13};
    const char *letters1Labels = "qwertyuiop";
    for (int i = 0; i < 10; ++i)
        addKey(1, 1 + i, QString(QLatin1Char(letters1Labels[i])), letters1[i]);
    addKey(1, 11, QStringLiteral("["), 0x2F);
    addKey(1, 12, QStringLiteral("]"), 0x30);
    addKey(1, 13, QStringLiteral("\\"), 0x31);

    // 第三行：Caps a..l ; ' Enter
    addKey(2, 0, QStringLiteral("Caps"), kCaps);
    const quint8 letters2[] = {0x04, 0x16, 0x07, 0x09, 0x0A, 0x0B, 0x0D, 0x0E, 0x0F};
    const char *letters2Labels = "asdfghjkl";
    for (int i = 0; i < 9; ++i)
        addKey(2, 1 + i, QString(QLatin1Char(letters2Labels[i])), letters2[i]);
    addKey(2, 10, QStringLiteral(";"), 0x33);
    addKey(2, 11, QStringLiteral("'"), 0x34);
    addKey(2, 12, QStringLiteral("Enter"), kEnter, 2);

    // 第四行：Shift z..m , . / Shift
    addModifier(3, 0, QStringLiteral("Shift"), kLeftShift, 2);
    const quint8 letters3[] = {0x1D, 0x1B, 0x06, 0x19, 0x05, 0x11, 0x10};
    const char *letters3Labels = "zxcvbnm";
    for (int i = 0; i < 7; ++i)
        addKey(3, 2 + i, QString(QLatin1Char(letters3Labels[i])), letters3[i]);
    addKey(3, 9, QStringLiteral(","), 0x36);
    addKey(3, 10, QStringLiteral("."), 0x37);
    addKey(3, 11, QStringLiteral("/"), 0x38);
    addModifier(3, 12, QStringLiteral("Shift"), kRightShift, 2);

    // 第五行：Ctrl Alt Space Alt Ctrl 方向键
    addModifier(4, 0, QStringLiteral("Ctrl"), kLeftCtrl);
    addModifier(4, 1, QStringLiteral("Alt"), kLeftAlt);
    addKey(4, 2, QStringLiteral("空格"), kSpace, 6);
    addModifier(4, 8, QStringLiteral("Alt"), kRightAlt);
    addModifier(4, 9, QStringLiteral("Ctrl"), kRightCtrl);
    addKey(4, 10, QStringLiteral("←"), kLeft);
    addKey(4, 11, QStringLiteral("↑"), kUp);
    addKey(4, 12, QStringLiteral("↓"), kDown);
    addKey(4, 13, QStringLiteral("→"), kRight);

    rootLayout->addLayout(grid_, 1);

    auto *hint = new QLabel(tr("按键会实时发送到电脑。Shift / Ctrl / Alt 为粘滞修饰键：按一次亮起，"
                               "再按任意键组合发送后自动复位。"),
                            this);
    hint->setObjectName(QStringLiteral("pageHint"));
    hint->setWordWrap(true);
    rootLayout->addWidget(hint);

    connect(enableButton_, &QPushButton::clicked, this, &KeyboardPage::onEnableClicked);
    connect(disableButton_, &QPushButton::clicked, this, &KeyboardPage::onDisableClicked);

    statusTimer_ = new QTimer(this);
    statusTimer_->setInterval(1000);
    connect(statusTimer_, &QTimer::timeout, this, &KeyboardPage::refreshStatus);
    statusTimer_->start();

    // 修饰键按下后若未继续按其他键，超时自动松开（例如单独按 Shift 切换中英文）
    modifierTimer_ = new QTimer(this);
    modifierTimer_->setSingleShot(true);
    modifierTimer_->setInterval(600);
    connect(modifierTimer_, &QTimer::timeout, this, [this]() {
        HidKeyboard::releaseAll();
        clearModifiers();
        resultLabel_->setText(tr("已松开修饰键"));
    });

    refreshStatus();
}

void KeyboardPage::addKey(int row, int column, const QString &label, quint8 usage, int span)
{
    auto *button = new QPushButton(label, this);
    button->setObjectName(QStringLiteral("keyButton"));
    button->setMinimumHeight(52);
    button->setFocusPolicy(Qt::NoFocus);
    connect(button, &QPushButton::clicked, this, [this, usage]() { sendKey(usage); });
    grid_->addWidget(button, row, column, 1, span);
}

void KeyboardPage::addModifier(int row, int column, const QString &label, quint8 bit, int span)
{
    auto *button = new QPushButton(label, this);
    button->setObjectName(QStringLiteral("keyButton"));
    button->setMinimumHeight(52);
    button->setCheckable(true);
    button->setFocusPolicy(Qt::NoFocus);
    connect(button, &QPushButton::toggled, this, [this, bit](bool checked) {
        if (checked)
            modifiers_ |= bit;
        else
            modifiers_ &= ~bit;

        if (modifiers_ != 0) {
            // 立刻按下修饰键；若随后没有按其他键，超时后自动松开（单独 Shift 可切换中英文）
            HidKeyboard::pressModifiers(modifiers_);
            modifierTimer_->start();
        } else {
            HidKeyboard::releaseAll();
            modifierTimer_->stop();
        }
    });
    modifierButtons_.insert(bit, button);
    grid_->addWidget(button, row, column, 1, span);
}

void KeyboardPage::sendKey(quint8 usage)
{
    if (!HidKeyboard::gadgetEnabled()) {
        resultLabel_->setText(tr("请先点「启用 USB」，并在电脑端等待设备识别"));
        return;
    }
    if (!HidKeyboard::devicePresent()) {
        resultLabel_->setText(tr("电脑尚未识别键盘，请检查 OTG 线与「启用 USB」状态"));
        return;
    }

    if (!HidKeyboard::tap(modifiers_, usage)) {
        resultLabel_->setText(tr("发送失败：电脑可能未连接或未识别设备"));
        return;
    }

    resultLabel_->setText(tr("已发送按键（修饰键 0x%1）")
                              .arg(static_cast<int>(modifiers_), 2, 16, QLatin1Char('0')));
    modifierTimer_->stop();
    clearModifiers();
}

void KeyboardPage::clearModifiers()
{
    modifierTimer_->stop();
    modifiers_ = 0;
    for (QPushButton *button : modifierButtons_) {
        QSignalBlocker blocker(button);
        button->setChecked(false);
    }
}

void KeyboardPage::refreshStatus()
{
    stateLabel_->setText(HidKeyboard::stateText());
    const bool enabled = HidKeyboard::gadgetEnabled();
    enableButton_->setEnabled(!busy_ && !enabled);
    disableButton_->setEnabled(!busy_ && enabled);
}

void KeyboardPage::onEnableClicked()
{
    if (busy_)
        return;
    if (!HidKeyboard::devicePresent() && !QFile::exists(UsbAudio::scriptPath())) {
        resultLabel_->setText(tr("找不到 usb_audio.sh，无法启用 USB"));
        return;
    }
    runGadgetScript(true);
}

void KeyboardPage::onDisableClicked()
{
    if (busy_)
        return;
    if (!UsbAudio::canDisableSafely()) {
        resultLabel_->setText(tr("请先拔掉 OTG 线，再停用 USB（避免驱动解绑卡死）"));
        return;
    }
    runGadgetScript(false);
}

void KeyboardPage::runGadgetScript(bool enable)
{
    if (!QFile::exists(UsbAudio::scriptPath()))
        return;

    busy_ = true;
    refreshStatus();
    resultLabel_->setText(enable ? tr("正在启用 USB（键盘 + 声卡）…")
                                 : tr("正在停用 USB…"));

    process_ = new QProcess(this);
    connect(process_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, enable](int code, QProcess::ExitStatus) {
                if (process_) {
                    process_->deleteLater();
                    process_ = nullptr;
                }
                busy_ = false;
                resultLabel_->setText(code == 0
                                          ? (enable ? tr("USB 已启用，等待电脑识别为键盘")
                                                    : tr("USB 已停用"))
                                          : (enable ? tr("USB 启用失败")
                                                    : tr("USB 停用失败")));
                refreshStatus();
            });
    process_->start(QStringLiteral("/bin/sh"),
                    {UsbAudio::scriptPath(),
                     enable ? QStringLiteral("enable") : QStringLiteral("disable")});
}
