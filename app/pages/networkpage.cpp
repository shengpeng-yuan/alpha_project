#include "networkpage.h"

#include <QDateTime>
#include <QDebug>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "hal/sysinfo.h"
#include "hal/wifimanager.h"

namespace {

// 简单的屏幕键盘，用于在没有物理键盘时输入 WiFi 密码
class OnScreenKeyboard : public QDialog
{
public:
    OnScreenKeyboard(const QString &ssid, QWidget *parent)
        : QDialog(parent)
    {
        setObjectName(QStringLiteral("passDialog"));
        setModal(true);
        setFixedSize(980, 560);

        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(26, 18, 26, 18);
        layout->setSpacing(10);

        auto *title = new QLabel(QStringLiteral("输入 WiFi 密码"), this);
        title->setObjectName(QStringLiteral("dialogTitle"));
        auto *subtitle = new QLabel(QStringLiteral("网络：%1").arg(ssid), this);
        subtitle->setObjectName(QStringLiteral("cardSub"));
        layout->addWidget(title);
        layout->addWidget(subtitle);

        edit_ = new QLineEdit(this);
        edit_->setObjectName(QStringLiteral("passEdit"));
        edit_->setEchoMode(QLineEdit::Password);
        edit_->setMinimumHeight(52);
        edit_->setFocusPolicy(Qt::NoFocus);
        layout->addWidget(edit_);

        auto *grid = new QGridLayout;
        grid->setSpacing(6);
        for (int column = 0; column < 10; ++column)
            grid->setColumnStretch(column, 1);

        auto makeKey = [this, grid](int row, int column, const QString &label,
                                    const QString &insert, int span = 1) {
            auto *button = new QPushButton(label, this);
            button->setObjectName(QStringLiteral("smallButton"));
            button->setMinimumSize(80, 46);
            button->setFocusPolicy(Qt::NoFocus);
            connect(button, &QPushButton::clicked, this,
                    [this, insert]() { edit_->insert(insert); });
            grid->addWidget(button, row, column, 1, span);
            return button;
        };

        const char *digits = "1234567890";
        for (int i = 0; i < 10; ++i)
            makeKey(0, i, QString(QLatin1Char(digits[i])), QString(QLatin1Char(digits[i])));

        auto addLetterRow = [&](int row, const QString &letters, int startColumn = 0) {
            for (int i = 0; i < letters.size(); ++i) {
                const QChar ch = letters.at(i);
                auto *button = new QPushButton(QString(ch), this);
                button->setObjectName(QStringLiteral("smallButton"));
                button->setMinimumSize(80, 46);
                button->setFocusPolicy(Qt::NoFocus);
                connect(button, &QPushButton::clicked, this, [this, ch]() {
                    edit_->insert(shift_ ? ch.toUpper() : ch);
                });
                grid->addWidget(button, row, startColumn + i);
            }
        };
        addLetterRow(1, QStringLiteral("qwertyuiop"));
        addLetterRow(2, QStringLiteral("asdfghjkl"));

        auto *backspace = new QPushButton(QStringLiteral("退格"), this);
        backspace->setObjectName(QStringLiteral("smallButton"));
        backspace->setMinimumSize(80, 46);
        backspace->setFocusPolicy(Qt::NoFocus);
        connect(backspace, &QPushButton::clicked, this, [this]() { edit_->backspace(); });
        grid->addWidget(backspace, 2, 9);

        addLetterRow(3, QStringLiteral("zxcvbnm"));
        makeKey(3, 7, QStringLiteral("@"), QStringLiteral("@"));
        makeKey(3, 8, QStringLiteral("."), QStringLiteral("."));
        makeKey(3, 9, QStringLiteral("_"), QStringLiteral("_"));

        auto *shift = new QPushButton(QStringLiteral("Shift"), this);
        shift->setObjectName(QStringLiteral("smallButton"));
        shift->setMinimumSize(80, 46);
        shift->setCheckable(true);
        shift->setFocusPolicy(Qt::NoFocus);
        connect(shift, &QPushButton::toggled, this, [this](bool on) { shift_ = on; });
        grid->addWidget(shift, 4, 0, 1, 2);

        const char *symbols[] = {"!", "#", "%", "&", "*", "(", ")", "+", "-"};
        for (int i = 0; i < 9; ++i)
            makeKey(4, 2 + i, QString::fromLatin1(symbols[i]), QString::fromLatin1(symbols[i]));

        layout->addLayout(grid);

        auto *buttons = new QHBoxLayout;
        buttons->setSpacing(12);
        buttons->addStretch();

        auto *space = new QPushButton(QStringLiteral("空格"), this);
        space->setObjectName(QStringLiteral("smallButton"));
        space->setMinimumSize(120, 48);
        space->setFocusPolicy(Qt::NoFocus);
        connect(space, &QPushButton::clicked, this, [this]() { edit_->insert(QStringLiteral(" ")); });
        buttons->addWidget(space);

        auto *clear = new QPushButton(QStringLiteral("清空"), this);
        clear->setObjectName(QStringLiteral("smallButton"));
        clear->setMinimumSize(100, 48);
        clear->setFocusPolicy(Qt::NoFocus);
        connect(clear, &QPushButton::clicked, this, [this]() { edit_->clear(); });
        buttons->addWidget(clear);

        auto *cancel = new QPushButton(QStringLiteral("取消"), this);
        cancel->setObjectName(QStringLiteral("smallButton"));
        cancel->setMinimumSize(120, 48);
        cancel->setFocusPolicy(Qt::NoFocus);
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        buttons->addWidget(cancel);

        auto *ok = new QPushButton(QStringLiteral("连接"), this);
        ok->setObjectName(QStringLiteral("actionButton"));
        ok->setMinimumSize(150, 48);
        ok->setFocusPolicy(Qt::NoFocus);
        connect(ok, &QPushButton::clicked, this, &QDialog::accept);
        buttons->addWidget(ok);

        layout->addLayout(buttons);
    }

    QString password() const { return edit_->text(); }

private:
    QLineEdit *edit_ = nullptr;
    bool shift_ = false;
};

} // namespace

NetworkPage::NetworkPage(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 16, 24, 12);
    rootLayout->setSpacing(12);

    wifi_ = new WifiManager(this);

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
    detailLabel_ = new QLabel(card);
    detailLabel_->setObjectName(QStringLiteral("cardSub"));
    stateBox->addWidget(stateLabel_);
    stateBox->addWidget(detailLabel_);

    scanButton_ = new QPushButton(tr("扫描网络"), card);
    scanButton_->setObjectName(QStringLiteral("actionButton"));
    scanButton_->setFixedSize(130, 44);
    disconnectButton_ = new QPushButton(tr("断开连接"), card);
    disconnectButton_->setObjectName(QStringLiteral("actionButton"));
    disconnectButton_->setFixedSize(130, 44);
    ntpButton_ = new QPushButton(tr("网络对时"), card);
    ntpButton_->setObjectName(QStringLiteral("actionButton"));
    ntpButton_->setFixedSize(130, 44);

    topRow->addLayout(stateBox, 1);
    topRow->addWidget(scanButton_);
    topRow->addWidget(disconnectButton_);
    topRow->addWidget(ntpButton_);
    cardLayout->addLayout(topRow);

    resultLabel_ = new QLabel(tr("点击扫描网络，选择要连接的 WiFi"), card);
    resultLabel_->setObjectName(QStringLiteral("cardSub"));
    cardLayout->addWidget(resultLabel_);

    // 固定高度，避免列表内容过多时把卡片压扁、控件溢出遮挡列表点击
    card->setFixedHeight(96);
    rootLayout->addWidget(card);

    networkList_ = new QListWidget(this);
    networkList_->setObjectName(QStringLiteral("trackList"));
    networkList_->setMinimumHeight(0);
    networkList_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    rootLayout->addWidget(networkList_, 1);

    auto *hint = new QLabel(tr("RTL8188EUS（wlan0）：加密网络需输入密码；连接成功后由 udhcpc 自动获取 IP。"
                               "「网络对时」通过 HTTP Date 校准系统时间并写入 RTC。"
                               "设备状态网页：http://%1/status.html")
                                .arg(SysInfo::primaryIpv4()),
                            this);
    hint->setObjectName(QStringLiteral("pageHint"));
    hint->setWordWrap(true);
    rootLayout->addWidget(hint);

    connect(scanButton_, &QPushButton::clicked, this, &NetworkPage::startScan);
    connect(disconnectButton_, &QPushButton::clicked, this, [this]() {
        wifi_->disconnectNetwork();
        resultLabel_->setText(tr("已断开 WiFi"));
        refreshStatus();
    });
    connect(ntpButton_, &QPushButton::clicked, this, &NetworkPage::syncNetworkTime);
    connect(networkList_, &QListWidget::itemPressed, this, &NetworkPage::handleItemClicked);

    connect(wifi_, &WifiManager::scanFinished, this, &NetworkPage::handleScanFinished);
    connect(wifi_, &WifiManager::scanFailed, this, &NetworkPage::handleScanFailed);
    connect(wifi_, &WifiManager::connectResult, this, &NetworkPage::handleConnectResult);
    connect(wifi_, &WifiManager::statusChanged, this, &NetworkPage::refreshStatus);

    statusTimer_ = new QTimer(this);
    statusTimer_->setInterval(2000);
    connect(statusTimer_, &QTimer::timeout, this, &NetworkPage::refreshStatus);
    statusTimer_->start();

    refreshStatus();
}

void NetworkPage::startScan()
{
    networkList_->clear();
    scanButton_->setEnabled(false);
    resultLabel_->setText(tr("正在扫描，请稍候…"));
    wifi_->scan();
}

void NetworkPage::handleScanFinished(const QStringList &networks)
{
    scanButton_->setEnabled(true);
    networkList_->clear();
    for (const QString &entry : networks) {
        const QStringList fields = entry.split(QLatin1Char('\t'));
        if (fields.size() < 3)
            continue;
        const QString ssid = fields.at(0);
        const int signal = fields.at(1).toInt();
        const bool secure = fields.at(2) == QLatin1String("1");

        auto *item = new QListWidgetItem(
            QStringLiteral("%1    %2%    %3").arg(ssid).arg(signal)
                .arg(secure ? tr("[加密]") : tr("[开放]")),
            networkList_);
        item->setData(Qt::UserRole, ssid);
        item->setData(Qt::UserRole + 1, secure);
        item->setSizeHint(QSize(0, 46));
    }
    resultLabel_->setText(tr("发现 %1 个网络，点击即可连接").arg(networkList_->count()));
    qInfo("wifi: scan finished, %d network(s)", networkList_->count());
}

void NetworkPage::handleScanFailed(const QString &message)
{
    scanButton_->setEnabled(true);
    resultLabel_->setText(message);
}

void NetworkPage::handleItemClicked(QListWidgetItem *item)
{
    if (!item || wifi_->isBusy())
        return;

    const QString ssid = item->data(Qt::UserRole).toString();
    const bool secure = item->data(Qt::UserRole + 1).toBool();

    QString password;
    if (secure) {
        OnScreenKeyboard keyboard(ssid, this);
        if (keyboard.exec() != QDialog::Accepted)
            return;
        password = keyboard.password();
        if (password.isEmpty()) {
            resultLabel_->setText(tr("密码不能为空"));
            return;
        }
    }

    scanButton_->setEnabled(false);
    resultLabel_->setText(tr("正在连接 %1 …").arg(ssid));
    qInfo("wifi: connecting to %s (secure=%d)", qPrintable(ssid), secure ? 1 : 0);
    wifi_->connectTo(ssid, password);
    refreshStatus();
}

void NetworkPage::handleConnectResult(bool, const QString &message)
{
    qInfo("wifi: %s", qPrintable(message));
    resultLabel_->setText(message);
    scanButton_->setEnabled(true);
    refreshStatus();
}

void NetworkPage::refreshStatus()
{
    const WifiManager::Status st = wifi_->status();
    stateLabel_->setText(wifi_->stateText(st));
    detailLabel_->setText(tr("IP：%1    网卡：RTL8188EUS (wlan0)")
                              .arg(st.connected && !st.ip.isEmpty() ? st.ip
                                                                    : QStringLiteral("--")));
    scanButton_->setEnabled(!wifi_->isBusy());
    disconnectButton_->setEnabled(st.connected || st.connecting);
}

void NetworkPage::syncNetworkTime()
{
    if (!timeManager_)
        timeManager_ = new QNetworkAccessManager(this);

    ntpButton_->setEnabled(false);
    resultLabel_->setText(tr("正在获取网络时间…"));

    QNetworkRequest request(QUrl(QStringLiteral("http://www.baidu.com/")));
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    QNetworkReply *reply = timeManager_->head(request);
    QTimer::singleShot(8000, reply, [reply]() {
        if (reply->isRunning())
            reply->abort();
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        ntpButton_->setEnabled(true);

        if (reply->error() != QNetworkReply::NoError) {
            resultLabel_->setText(tr("对时失败：%1").arg(reply->errorString()));
            return;
        }

        const QString header = QString::fromLatin1(reply->rawHeader("Date"));
        QDateTime utc = QDateTime::fromString(
            header, QStringLiteral("ddd, dd MMM yyyy HH:mm:ss 'GMT'"));
        if (!utc.isValid())
            utc = QDateTime::fromString(header, Qt::RFC2822Date);
        if (!utc.isValid()) {
            resultLabel_->setText(tr("对时失败：服务器未返回有效时间"));
            return;
        }

        utc.setTimeSpec(Qt::UTC);
        const QDateTime local = utc.toLocalTime();
        QProcess::execute(QStringLiteral("/bin/date"),
                          {QStringLiteral("-s"),
                           local.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))});
        QProcess::execute(QStringLiteral("/sbin/hwclock"),
                          {QStringLiteral("-w"), QStringLiteral("-u")});

        resultLabel_->setText(tr("对时成功：%1（已写入 RTC）")
                                  .arg(local.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
    });
}
