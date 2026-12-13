#ifndef KEYWATCHER_H
#define KEYWATCHER_H

#include <QObject>
#include <QString>

class QSocketNotifier;

// 监听板载按键（gpio-keys）的 input 事件
class KeyWatcher : public QObject
{
    Q_OBJECT

public:
    explicit KeyWatcher(QObject *parent = nullptr);
    ~KeyWatcher() override;

    bool isValid() const { return fd_ >= 0; }
    QString devicePath() const { return devicePath_; }

signals:
    void keyEvent(int code, int value); // value: 1 按下, 0 松开, 2 长按重复

private slots:
    void onReadable();

private:
    int fd_ = -1;
    QSocketNotifier *notifier_ = nullptr;
    QString devicePath_;
};

#endif // KEYWATCHER_H
