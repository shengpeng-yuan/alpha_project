#ifndef KEYBOARDPAGE_H
#define KEYBOARDPAGE_H

#include <QMap>
#include <QWidget>

class QGridLayout;
class QLabel;
class QPushButton;
class QProcess;
class QTimer;

class KeyboardPage : public QWidget
{
    Q_OBJECT

public:
    explicit KeyboardPage(QWidget *parent = nullptr);

private slots:
    void refreshStatus();
    void onEnableClicked();
    void onDisableClicked();

private:
    void addKey(int row, int column, const QString &label, quint8 usage, int span = 1);
    void addModifier(int row, int column, const QString &label, quint8 bit, int span = 1);
    void sendKey(quint8 usage);
    void clearModifiers();
    void runGadgetScript(bool enable);

    quint8 modifiers_ = 0;
    QLabel *stateLabel_ = nullptr;
    QLabel *resultLabel_ = nullptr;
    QPushButton *enableButton_ = nullptr;
    QPushButton *disableButton_ = nullptr;
    QMap<quint8, QPushButton *> modifierButtons_;
    QGridLayout *grid_ = nullptr;
    QTimer *statusTimer_ = nullptr;
    QTimer *modifierTimer_ = nullptr;
    QProcess *process_ = nullptr;
    bool busy_ = false;
};

#endif // KEYBOARDPAGE_H
