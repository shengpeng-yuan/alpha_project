#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>

class QLabel;
class QPushButton;
class QStackedWidget;
class SensorHub;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    void switchPage(int index);
    QPushButton *addNavButton(QWidget *parent, const QString &text, int pageIndex);
    void updateClock();

    QLabel *clockLabel_ = nullptr;
    QStackedWidget *stack_ = nullptr;
    SensorHub *hub_ = nullptr;
};

#endif // MAINWINDOW_H
