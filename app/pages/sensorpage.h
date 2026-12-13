#ifndef SENSORPAGE_H
#define SENSORPAGE_H

#include <QVector>
#include <QWidget>

class QFrame;
class QLabel;
class SensorHub;

namespace QtCharts {
class QChartView;
class QLineSeries;
class QValueAxis;
}

class SensorPage : public QWidget
{
    Q_OBJECT

public:
    explicit SensorPage(SensorHub *hub, QWidget *parent = nullptr);

private slots:
    void refresh();

private:
    QFrame *createCard(const QString &title, QWidget *content);
    QFrame *createChartCard(const QString &title, QtCharts::QChartView *view);
    QtCharts::QChartView *createChart(QtCharts::QLineSeries **seriesOut,
                                      QtCharts::QValueAxis **axisYOut,
                                      double yMin, double yMax, const QString &color);
    void appendSample(QVector<double> &history, double value,
                      QtCharts::QLineSeries *series, QtCharts::QValueAxis *axisY,
                      bool autoScale);

    SensorHub *hub_ = nullptr;

    QLabel *lightValue_ = nullptr;
    QLabel *lightSub_ = nullptr;
    QLabel *imuValue_ = nullptr;
    QLabel *imuSub_ = nullptr;

    QtCharts::QLineSeries *alsSeries_ = nullptr;
    QtCharts::QLineSeries *accelSeries_ = nullptr;
    QtCharts::QValueAxis *alsAxisY_ = nullptr;
    QtCharts::QValueAxis *accelAxisY_ = nullptr;
    QVector<double> alsHistory_;
    QVector<double> accelHistory_;
};

#endif // SENSORPAGE_H
