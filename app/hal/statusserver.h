#ifndef STATUSSERVER_H
#define STATUSSERVER_H

#include <QByteArray>
#include <QObject>
#include <QString>

class SensorHub;
class QTimer;

// 周期性把设备状态发布为 HTML/JSON，由板载 nginx（/var/www/localhost/html）提供访问
class StatusServer : public QObject
{
    Q_OBJECT

public:
    explicit StatusServer(SensorHub *hub, QObject *parent = nullptr);

    static QString webRoot();
    static QString dataDir();

private slots:
    void publish();

private:
    QString buildHtml() const;
    QString buildJson() const;
    void writeFile(const QString &name, const QByteArray &data) const;
    void ensureWebLinks() const;

    SensorHub *hub_ = nullptr;
    QTimer *timer_ = nullptr;
};

#endif // STATUSSERVER_H
