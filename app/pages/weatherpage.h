#ifndef WEATHERPAGE_H
#define WEATHERPAGE_H

#include <QByteArray>
#include <QWidget>

class QComboBox;
class QLabel;
class QListWidget;
class QNetworkAccessManager;
class QPushButton;

class WeatherPage : public QWidget
{
    Q_OBJECT

public:
    explicit WeatherPage(QWidget *parent = nullptr);

private slots:
    void fetchWeather();
    void onCityChanged();
    void onDayClicked();
    void locateCity();

private:
    void updateDayView();
    void loadSettings();
    void saveSettings() const;

    QComboBox *cityBox_ = nullptr;
    QPushButton *locateButton_ = nullptr;
    QPushButton *refreshButton_ = nullptr;
    QPushButton *dayButtons_[3] = {nullptr, nullptr, nullptr};
    QLabel *summaryLabel_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QListWidget *forecastList_ = nullptr;
    QNetworkAccessManager *manager_ = nullptr;
    QByteArray payload_;
    int selectedDay_ = 0;
};

#endif // WEATHERPAGE_H
