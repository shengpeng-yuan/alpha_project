#ifndef DASHBOARDPAGE_H
#define DASHBOARDPAGE_H

#include <QWidget>

class QGridLayout;
class QLabel;

class DashboardPage : public QWidget
{
    Q_OBJECT

public:
    explicit DashboardPage(QWidget *parent = nullptr);

private slots:
    void refresh();

private:
    QLabel *addCard(QGridLayout *grid, int row, int column, const QString &title,
                    const QString &value, const QString &sub);

    QLabel *timeValue_ = nullptr;
    QLabel *timeSub_ = nullptr;
    QLabel *lightValue_ = nullptr;
    QLabel *poseValue_ = nullptr;
    QLabel *storageValue_ = nullptr;
    QLabel *storageSub_ = nullptr;
    QLabel *netValue_ = nullptr;
    QLabel *netSub_ = nullptr;
    QLabel *sysValue_ = nullptr;
    QLabel *sysSub_ = nullptr;
};

#endif // DASHBOARDPAGE_H
