#ifndef NETWORKPAGE_H
#define NETWORKPAGE_H

#include <QWidget>

class QLabel;
class QListWidget;
class QListWidgetItem;
class QNetworkAccessManager;
class QPushButton;
class QTimer;
class WifiManager;

class NetworkPage : public QWidget
{
    Q_OBJECT

public:
    explicit NetworkPage(QWidget *parent = nullptr);

private slots:
    void startScan();
    void handleScanFinished(const QStringList &networks);
    void handleScanFailed(const QString &message);
    void handleItemClicked(QListWidgetItem *item);
    void handleConnectResult(bool ok, const QString &message);
    void refreshStatus();
    void syncNetworkTime();

private:
    WifiManager *wifi_ = nullptr;
    QLabel *stateLabel_ = nullptr;
    QLabel *detailLabel_ = nullptr;
    QLabel *resultLabel_ = nullptr;
    QPushButton *scanButton_ = nullptr;
    QPushButton *disconnectButton_ = nullptr;
    QPushButton *ntpButton_ = nullptr;
    QListWidget *networkList_ = nullptr;
    QTimer *statusTimer_ = nullptr;
    QNetworkAccessManager *timeManager_ = nullptr;
};

#endif // NETWORKPAGE_H
