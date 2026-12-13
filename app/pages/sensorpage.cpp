#include "sensorpage.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>

#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

#include "hal/sensorhub.h"

QT_CHARTS_USE_NAMESPACE

SensorPage::SensorPage(SensorHub *hub, QWidget *parent)
    : QWidget(parent)
    , hub_(hub)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 12);
    rootLayout->setSpacing(14);

    // 数值卡片
    auto *topLayout = new QHBoxLayout;
    topLayout->setSpacing(14);

    auto *lightBox = new QWidget(this);
    auto *lightLayout = new QVBoxLayout(lightBox);
    lightLayout->setContentsMargins(0, 0, 0, 0);
    lightValue_ = new QLabel(lightBox);
    lightValue_->setObjectName("cardValue");
    lightSub_ = new QLabel(lightBox);
    lightSub_->setObjectName("cardSub");
    lightLayout->addWidget(lightValue_);
    lightLayout->addWidget(lightSub_);
    topLayout->addWidget(createCard(tr("环境光（AP3216C）"), lightBox), 1);

    auto *imuBox = new QWidget(this);
    auto *imuLayout = new QVBoxLayout(imuBox);
    imuLayout->setContentsMargins(0, 0, 0, 0);
    imuValue_ = new QLabel(imuBox);
    imuValue_->setObjectName("cardValue");
    imuSub_ = new QLabel(imuBox);
    imuSub_->setObjectName("cardSub");
    imuLayout->addWidget(imuValue_);
    imuLayout->addWidget(imuSub_);
    topLayout->addWidget(createCard(tr("姿态（ICM20608）"), imuBox), 1);

    rootLayout->addLayout(topLayout);

    // 曲线
    auto *chartLayout = new QHBoxLayout;
    chartLayout->setSpacing(14);

    auto *alsView = createChart(&alsSeries_, &alsAxisY_, 0, 1000, QStringLiteral("#3ea6ff"));
    chartLayout->addWidget(createChartCard(tr("环境光曲线（lx）"), alsView), 1);

    auto *accelView = createChart(&accelSeries_, &accelAxisY_, -2, 2, QStringLiteral("#2ea043"));
    chartLayout->addWidget(createChartCard(tr("加速度 Z（g）"), accelView), 1);

    rootLayout->addLayout(chartLayout, 1);

    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &SensorPage::refresh);
    timer->start(200);
    refresh();
}

QFrame *SensorPage::createCard(const QString &title, QWidget *content)
{
    auto *card = new QFrame(this);
    card->setObjectName("card");

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(8);

    auto *titleLabel = new QLabel(title, card);
    titleLabel->setObjectName("cardTitle");

    layout->addWidget(titleLabel);
    layout->addStretch();
    layout->addWidget(content);
    return card;
}

QFrame *SensorPage::createChartCard(const QString &title, QChartView *view)
{
    auto *card = new QFrame(this);
    card->setObjectName("card");

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(6);

    auto *titleLabel = new QLabel(title, card);
    titleLabel->setObjectName("cardTitle");

    layout->addWidget(titleLabel);
    layout->addWidget(view, 1);
    return card;
}

QChartView *SensorPage::createChart(QLineSeries **seriesOut, QValueAxis **axisYOut,
                                    double yMin, double yMax, const QString &color)
{
    auto *chart = new QChart;
    chart->setTheme(QChart::ChartThemeDark);
    chart->setBackgroundVisible(false);
    chart->setPlotAreaBackgroundVisible(false);
    chart->legend()->hide();
    chart->setAnimationOptions(QChart::NoAnimation);
    chart->setMargins(QMargins(6, 6, 6, 6));

    auto *series = new QLineSeries(chart);
    QPen pen{QColor(color)};
    pen.setWidth(2);
    series->setPen(pen);
    chart->addSeries(series);

    auto *axisX = new QValueAxis(chart);
    axisX->setRange(0, 99);
    axisX->setVisible(false);

    auto *axisY = new QValueAxis(chart);
    axisY->setRange(yMin, yMax);
    axisY->setLabelsColor(QColor("#8fa3b8"));
    axisY->setGridLineColor(QColor("#24303f"));
    axisY->setLinePenColor(QColor("#24303f"));

    chart->addAxis(axisX, Qt::AlignBottom);
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisX);
    series->attachAxis(axisY);

    auto *view = new QChartView(chart, this);
    view->setRenderHint(QPainter::Antialiasing, false);
    view->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    view->setMinimumHeight(200);

    *seriesOut = series;
    *axisYOut = axisY;
    return view;
}

void SensorPage::appendSample(QVector<double> &history, double value, QLineSeries *series,
                              QValueAxis *axisY, bool autoScale)
{
    history.append(value);
    while (history.size() > 100)
        history.removeFirst();

    QVector<QPointF> points;
    points.reserve(history.size());
    double maxValue = 0;
    for (int i = 0; i < history.size(); ++i) {
        points.append(QPointF(i, history.at(i)));
        maxValue = qMax(maxValue, history.at(i));
    }
    series->replace(points);

    if (autoScale)
        axisY->setRange(0, qMax(1000.0, maxValue * 1.15));
}

void SensorPage::refresh()
{
    if (hub_->lightValid()) {
        const SensorHub::LightData &light = hub_->light();
        lightValue_->setText(QStringLiteral("%1 lx").arg(light.lux, 0, 'f', 0));
        lightSub_->setText(tr("ALS %1   PS %2   IR %3")
                               .arg(light.als)
                               .arg(light.ps)
                               .arg(light.ir));
        appendSample(alsHistory_, light.lux, alsSeries_, alsAxisY_, true);
    } else {
        lightValue_->setText(tr("未检测到"));
        lightSub_->setText(QStringLiteral("/dev/ap3216c"));
    }

    if (hub_->imuValid()) {
        const SensorHub::ImuData &imu = hub_->imu();
        imuValue_->setText(tr("P %1°   R %2°")
                               .arg(imu.pitch, 0, 'f', 0)
                               .arg(imu.roll, 0, 'f', 0));
        imuSub_->setText(tr("ax %1  ay %2  az %3 g   %4 ℃")
                             .arg(imu.accel[0], 0, 'f', 2)
                             .arg(imu.accel[1], 0, 'f', 2)
                             .arg(imu.accel[2], 0, 'f', 2)
                             .arg(imu.temp, 0, 'f', 1));
        appendSample(accelHistory_, imu.accel[2], accelSeries_, accelAxisY_, false);
    } else {
        imuValue_->setText(tr("未检测到"));
        imuSub_->setText(QStringLiteral("/dev/icm20608"));
    }
}
