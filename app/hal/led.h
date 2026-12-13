#ifndef LED_H
#define LED_H

#include <QString>

// 通过 /sys/class/leds 控制板载 LED（sys-led / beep 都是以 LED 形式注册的）
class Led
{
public:
    explicit Led(const QString &preferredName);

    bool isValid() const { return !basePath_.isEmpty(); }
    QString name() const { return name_; }

    void setTriggerNone();
    void setBrightness(int value);
    int maxBrightness() const;

private:
    QString name_;
    QString basePath_;
};

#endif // LED_H
