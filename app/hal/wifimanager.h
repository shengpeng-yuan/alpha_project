#ifndef WIFIMANAGER_H
#define WIFIMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;
class QTimer;

// 通过 wpa_supplicant(WEXT) + udhcpc 管理板载 RTL8188EUS WiFi
class WifiManager : public QObject
{
    Q_OBJECT

public:
    struct Status {
        bool available = false;  // 是否存在 wlan0
        bool connected = false;
        bool connecting = false;
        QString ssid;
        QString ip;
        QString rawState;
    };

    explicit WifiManager(QObject *parent = nullptr);

    Status status() const;
    QString stateText(const Status &status) const;
    bool isBusy() const { return busy_; }

    void scan();
    void connectTo(const QString &ssid, const QString &password);
    void disconnectNetwork();

signals:
    // 每项格式：ssid\tsignal\secure(0/1)
    void scanFinished(const QStringList &networks);
    void scanFailed(const QString &message);
    void connectResult(bool ok, const QString &message);
    void statusChanged();

private:
    void prepareInterface();
    void finishScan();
    void startSupplicant(const QString &ssid, const QString &password, bool secure);
    void pollConnection();
    void runDhcp();
    void finishConnect(bool ok, const QString &message);

    static QString runCommand(const QString &program, const QStringList &args,
                              int timeoutMs, int *exitCode = nullptr);
    static QString configPath();
    static QStringList parseIwlist(const QString &output);
    static QString decodeEscaped(const QString &raw);

    bool busy_ = false;
    bool connecting_ = false;
    int pollElapsedMs_ = 0;
    QString pendingSsid_;
    QProcess *scanProcess_ = nullptr;
    QTimer *scanTimeout_ = nullptr;
    QTimer *pollTimer_ = nullptr;
    QTimer *connectTimeout_ = nullptr;
};

#endif // WIFIMANAGER_H
