#ifndef PERIPHERALPAGE_H
#define PERIPHERALPAGE_H

#include <QWidget>

#include "hal/backlight.h"
#include "hal/led.h"

class QFrame;
class QLabel;
class QPushButton;
class QSlider;
class QTimer;
class KeyWatcher;

class PeripheralPage : public QWidget
{
    Q_OBJECT

public:
    explicit PeripheralPage(QWidget *parent = nullptr);

private slots:
    void refresh();
    void toggleLed(bool on);
    void beepOnce();
    void onBacklightChanged(int value);
    void onKeyEvent(int code, int value);

private:
    QFrame *createCard(const QString &title, QWidget *content);

    Led led_;
    Led beep_;
    Backlight backlight_;
    KeyWatcher *keyWatcher_ = nullptr;

    QPushButton *ledButton_ = nullptr;
    QPushButton *beepButton_ = nullptr;
    QSlider *backlightSlider_ = nullptr;
    QLabel *backlightValue_ = nullptr;
    QLabel *rtcValue_ = nullptr;
    QLabel *rtcSub_ = nullptr;
    QLabel *keyValue_ = nullptr;
    QLabel *keySub_ = nullptr;
};

#endif // PERIPHERALPAGE_H
