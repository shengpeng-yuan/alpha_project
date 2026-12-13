#include "dashboardpage.h"

#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>

#include "hal/sensorhub.h"
#include "hal/sysinfo.h"

DashboardPage::DashboardPage(SensorHub *hub, QWidget *parent)
    : QWidget(parent)
    , hub_(hub)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 12);
    rootLayout->setSpacing(14);

    auto *grid = new QGridLayout;
    grid->setSpacing(14);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(14);
    for (int column = 0; column < 3; ++column)
        grid->setColumnStretch(column, 1);

    // 第一行
    timeValue_ = addCard(grid, 0, 0, tr("当前时间"), "--:--:--", "--");
    timeSub_ = qobject_cast<QLabel *>(timeValue_->parentWidget()->findChild<QLabel *>("cardSub"));

    addCard(grid, 0, 1, tr("环境光"), "-- lx", tr("AP3216C 待接入"));
    lightValue_ = qobject_cast<QLabel *>(grid->itemAtPosition(0, 1)->widget()
                                             ->findChild<QLabel *>("cardValue"));
    lightSub_ = qobject_cast<QLabel *>(grid->itemAtPosition(0, 1)->widget()
                                           ->findChild<QLabel *>("cardSub"));

    addCard(grid, 0, 2, tr("姿态"), "--°", tr("ICM20608 待接入"));
    poseValue_ = qobject_cast<QLabel *>(grid->itemAtPosition(0, 2)->widget()
                                            ->findChild<QLabel *>("cardValue"));
    poseSub_ = qobject_cast<QLabel *>(grid->itemAtPosition(0, 2)->widget()
                                          ->findChild<QLabel *>("cardSub"));

    // 第二行
    storageValue_ = addCard(grid, 1, 0, tr("存储"), "--", tr("--"));
    storageSub_ = qobject_cast<QLabel *>(storageValue_->parentWidget()->findChild<QLabel *>("cardSub"));

    netValue_ = addCard(grid, 1, 1, tr("网络"), "--", tr("未连接"));
    netSub_ = qobject_cast<QLabel *>(netValue_->parentWidget()->findChild<QLabel *>("cardSub"));

    sysValue_ = addCard(grid, 1, 2, tr("系统"), "--", tr("--"));
    sysSub_ = qobject_cast<QLabel *>(sysValue_->parentWidget()->findChild<QLabel *>("cardSub"));

    rootLayout->addLayout(grid, 1);

    connect(hub_, &SensorHub::lightUpdated, this, &DashboardPage::updateLight);
    connect(hub_, &SensorHub::imuUpdated, this, &DashboardPage::updateImu);
    updateLight();
    updateImu();

    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &DashboardPage::refresh);
    timer->start(1000);
    refresh();
}

QLabel *DashboardPage::addCard(QGridLayout *grid, int row, int column, const QString &title,
                               const QString &value, const QString &sub)
{
    auto *card = new QFrame(this);
    card->setObjectName("card");

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(6);

    auto *titleLabel = new QLabel(title, card);
    titleLabel->setObjectName("cardTitle");

    auto *valueLabel = new QLabel(value, card);
    valueLabel->setObjectName("cardValue");

    auto *subLabel = new QLabel(sub, card);
    subLabel->setObjectName("cardSub");

    layout->addWidget(titleLabel);
    layout->addStretch();
    layout->addWidget(valueLabel);
    layout->addWidget(subLabel);

    grid->addWidget(card, row, column);
    return valueLabel;
}

void DashboardPage::refresh()
{
    const QDateTime now = QDateTime::currentDateTime();
    timeValue_->setText(now.toString("HH:mm:ss"));
    timeSub_->setText(now.toString("yyyy-MM-dd  dddd"));

    const QString ip = SysInfo::primaryIpv4();
    netValue_->setText(ip);
    netSub_->setText(ip == QStringLiteral("未连接") ? tr("网线 / WiFi 未就绪") : tr("已联网"));

    const double temp = SysInfo::socTempCelsius();
    sysValue_->setText(temp >= 0 ? QStringLiteral("%1 ℃").arg(temp, 0, 'f', 1)
                                 : QStringLiteral("-- ℃"));
    sysSub_->setText(tr("运行 %1").arg(SysInfo::formatUptime(SysInfo::uptimeSeconds())));

    storageValue_->setText(SysInfo::diskFreeText());
    storageSub_->setText(tr("共 %1").arg(SysInfo::diskTotalText()));
}

void DashboardPage::updateLight()
{
    if (!hub_->lightValid()) {
        lightValue_->setText(QStringLiteral("-- lx"));
        lightSub_->setText(tr("未检测到 AP3216C"));
        return;
    }
    const SensorHub::LightData &light = hub_->light();
    lightValue_->setText(QStringLiteral("%1 lx").arg(light.lux, 0, 'f', 0));
    lightSub_->setText(tr("ALS %1   PS %2").arg(light.als).arg(light.ps));
}

void DashboardPage::updateImu()
{
    if (!hub_->imuValid()) {
        poseValue_->setText(QStringLiteral("--°"));
        poseSub_->setText(tr("未检测到 ICM20608"));
        return;
    }
    const SensorHub::ImuData &imu = hub_->imu();
    poseValue_->setText(tr("P %1°  R %2°")
                            .arg(imu.pitch, 0, 'f', 0)
                            .arg(imu.roll, 0, 'f', 0));
    poseSub_->setText(tr("az %1 g   %2 ℃")
                          .arg(imu.accel[2], 0, 'f', 2)
                          .arg(imu.temp, 0, 'f', 1));
}
