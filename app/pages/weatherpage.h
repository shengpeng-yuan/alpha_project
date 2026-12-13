#ifndef WEATHERPAGE_H
#define WEATHERPAGE_H

#include <QByteArray>
#include <QFrame>
#include <QVector>
#include <QWidget>

#include <functional>

class QComboBox;
class QLabel;
class QNetworkAccessManager;
class QPushButton;

namespace QtCharts {
class QChartView;
class QLineSeries;
class QValueAxis;
}

// 天气图标（矢量绘制）
class WeatherIconWidget : public QWidget
{
public:
    explicit WeatherIconWidget(QWidget *parent = nullptr);
    void setCode(const QString &code);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString code_;
};

// 未来三天预报卡片（可点击选择）
class DayCard : public QFrame
{
public:
    explicit DayCard(QWidget *parent = nullptr);
    void setDay(const QString &dateText, const QString &desc, const QString &range,
                const QString &code, bool selected);
    std::function<void()> onClick;

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QLabel *dateLabel_ = nullptr;
    QLabel *descLabel_ = nullptr;
    QLabel *rangeLabel_ = nullptr;
    WeatherIconWidget *icon_ = nullptr;
};

class WeatherPage : public QWidget
{
    Q_OBJECT

public:
    explicit WeatherPage(QWidget *parent = nullptr);

private slots:
    void fetchWeather();
    void onCityChanged();
    void locateCity();

private:
    void selectDay(int day);
    void updateView();

    QComboBox *cityBox_ = nullptr;
    QPushButton *locateButton_ = nullptr;
    QPushButton *refreshButton_ = nullptr;
    WeatherIconWidget *currentIcon_ = nullptr;
    QLabel *currentTemp_ = nullptr;
    QLabel *currentDesc_ = nullptr;
    QLabel *currentDetail_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    DayCard *dayCards_[3] = {nullptr, nullptr, nullptr};
    QtCharts::QChartView *chartView_ = nullptr;
    QtCharts::QLineSeries *tempSeries_ = nullptr;
    QtCharts::QLineSeries *rainSeries_ = nullptr;
    QtCharts::QValueAxis *tempAxis_ = nullptr;
    QtCharts::QValueAxis *rainAxis_ = nullptr;
    QtCharts::QValueAxis *hourAxis_ = nullptr;
    QNetworkAccessManager *manager_ = nullptr;
    QByteArray payload_;
    int selectedDay_ = 0;
};

#endif // WEATHERPAGE_H
