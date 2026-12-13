#include "weatherpage.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace {
QString weatherDescZh(const QString &code, const QString &fallback)
{
    static const QHash<QString, QString> descriptions = {
        {QStringLiteral("113"), QStringLiteral("晴")},
        {QStringLiteral("116"), QStringLiteral("多云")},
        {QStringLiteral("119"), QStringLiteral("阴")},
        {QStringLiteral("122"), QStringLiteral("阴")},
        {QStringLiteral("143"), QStringLiteral("雾")},
        {QStringLiteral("176"), QStringLiteral("局部有雨")},
        {QStringLiteral("179"), QStringLiteral("局部有雪")},
        {QStringLiteral("182"), QStringLiteral("雨夹雪")},
        {QStringLiteral("185"), QStringLiteral("冻雨")},
        {QStringLiteral("200"), QStringLiteral("雷阵雨")},
        {QStringLiteral("227"), QStringLiteral("风雪")},
        {QStringLiteral("230"), QStringLiteral("暴风雪")},
        {QStringLiteral("248"), QStringLiteral("雾")},
        {QStringLiteral("260"), QStringLiteral("冻雾")},
        {QStringLiteral("263"), QStringLiteral("小毛毛雨")},
        {QStringLiteral("266"), QStringLiteral("毛毛雨")},
        {QStringLiteral("281"), QStringLiteral("冻毛毛雨")},
        {QStringLiteral("284"), QStringLiteral("强冻毛毛雨")},
        {QStringLiteral("293"), QStringLiteral("小雨")},
        {QStringLiteral("296"), QStringLiteral("小雨")},
        {QStringLiteral("299"), QStringLiteral("中雨")},
        {QStringLiteral("302"), QStringLiteral("中雨")},
        {QStringLiteral("305"), QStringLiteral("大雨")},
        {QStringLiteral("308"), QStringLiteral("大雨")},
        {QStringLiteral("311"), QStringLiteral("小雨")},
        {QStringLiteral("314"), QStringLiteral("中雨")},
        {QStringLiteral("317"), QStringLiteral("小雨")},
        {QStringLiteral("320"), QStringLiteral("中雨")},
        {QStringLiteral("323"), QStringLiteral("小雪")},
        {QStringLiteral("326"), QStringLiteral("小雪")},
        {QStringLiteral("329"), QStringLiteral("中雪")},
        {QStringLiteral("332"), QStringLiteral("中雪")},
        {QStringLiteral("335"), QStringLiteral("大雪")},
        {QStringLiteral("338"), QStringLiteral("大雪")},
        {QStringLiteral("350"), QStringLiteral("冰粒")},
        {QStringLiteral("353"), QStringLiteral("小雨")},
        {QStringLiteral("356"), QStringLiteral("中雨")},
        {QStringLiteral("359"), QStringLiteral("大雨")},
        {QStringLiteral("362"), QStringLiteral("雨夹雪")},
        {QStringLiteral("365"), QStringLiteral("雨夹雪")},
        {QStringLiteral("368"), QStringLiteral("小雪")},
        {QStringLiteral("371"), QStringLiteral("中雪")},
        {QStringLiteral("374"), QStringLiteral("冰粒")},
        {QStringLiteral("377"), QStringLiteral("冰粒")},
        {QStringLiteral("386"), QStringLiteral("雷阵雨")},
        {QStringLiteral("389"), QStringLiteral("雷雨")},
        {QStringLiteral("392"), QStringLiteral("雷雪")},
        {QStringLiteral("395"), QStringLiteral("雷雪")},
    };
    return descriptions.value(code, fallback);
}

QString hourText(const QString &raw)
{
    QString value = raw;
    while (value.size() < 4)
        value.prepend(QLatin1Char('0'));
    return value.left(2) + QStringLiteral(":") + value.mid(2, 2);
}
} // namespace

WeatherPage::WeatherPage(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 16, 24, 12);
    rootLayout->setSpacing(10);

    // 城市选择
    auto *cityCard = new QFrame(this);
    cityCard->setObjectName(QStringLiteral("card"));
    auto *cityLayout = new QHBoxLayout(cityCard);
    cityLayout->setContentsMargins(20, 12, 20, 12);
    cityLayout->setSpacing(12);

    auto *cityTitle = new QLabel(tr("城市"), cityCard);
    cityTitle->setObjectName(QStringLiteral("cardTitle"));

    cityBox_ = new QComboBox(cityCard);
    cityBox_->setObjectName(QStringLiteral("cityBox"));
    cityBox_->setMinimumHeight(40);
    cityBox_->setMinimumWidth(220);
    const struct {
        const char *name;
        const char *query;
    } cities[] = {
        {"自动定位", ""},   {"北京", "Beijing"},  {"上海", "Shanghai"},
        {"广州", "Guangzhou"}, {"深圳", "Shenzhen"}, {"杭州", "Hangzhou"},
        {"南京", "Nanjing"},  {"成都", "Chengdu"}, {"重庆", "Chongqing"},
        {"武汉", "Wuhan"},    {"西安", "Xi'an"},   {"天津", "Tianjin"},
        {"苏州", "Suzhou"},   {"香港", "Hong Kong"}, {"台北", "Taipei"},
        {"东京", "Tokyo"},    {"伦敦", "London"},  {"纽约", "New York"},
    };
    for (const auto &city : cities)
        cityBox_->addItem(QString::fromUtf8(city.name), QString::fromUtf8(city.query));

    locateButton_ = new QPushButton(tr("自动定位"), cityCard);
    locateButton_->setObjectName(QStringLiteral("smallButton"));
    locateButton_->setMinimumSize(110, 40);
    refreshButton_ = new QPushButton(tr("刷新"), cityCard);
    refreshButton_->setObjectName(QStringLiteral("actionButton"));
    refreshButton_->setMinimumSize(110, 40);

    cityLayout->addWidget(cityTitle);
    cityLayout->addWidget(cityBox_);
    cityLayout->addWidget(locateButton_);
    cityLayout->addWidget(refreshButton_);
    cityLayout->addStretch();
    cityCard->setFixedHeight(76);
    rootLayout->addWidget(cityCard);

    // 日期选择
    auto *dayRow = new QHBoxLayout;
    dayRow->setSpacing(12);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    const char *dayNames[] = {"今天", "明天", "后天"};
    for (int i = 0; i < 3; ++i) {
        dayButtons_[i] = new QPushButton(tr(dayNames[i]), this);
        dayButtons_[i]->setObjectName(QStringLiteral("smallButton"));
        dayButtons_[i]->setCheckable(true);
        dayButtons_[i]->setMinimumHeight(44);
        group->addButton(dayButtons_[i], i);
        dayRow->addWidget(dayButtons_[i], 1);
    }
    dayButtons_[0]->setChecked(true);
    rootLayout->addLayout(dayRow);

    summaryLabel_ = new QLabel(tr("正在获取天气…"), this);
    summaryLabel_->setObjectName(QStringLiteral("uacState"));
    rootLayout->addWidget(summaryLabel_);

    forecastList_ = new QListWidget(this);
    forecastList_->setObjectName(QStringLiteral("trackList"));
    rootLayout->addWidget(forecastList_, 1);

    statusLabel_ = new QLabel(tr("数据来源 wttr.in；可选择城市并查看今天/明天/后天的逐时预报。"), this);
    statusLabel_->setObjectName(QStringLiteral("pageHint"));
    statusLabel_->setWordWrap(true);
    rootLayout->addWidget(statusLabel_);

    connect(cityBox_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &WeatherPage::onCityChanged);
    connect(refreshButton_, &QPushButton::clicked, this, &WeatherPage::fetchWeather);
    connect(locateButton_, &QPushButton::clicked, this, &WeatherPage::locateCity);
    connect(group, QOverload<int>::of(&QButtonGroup::buttonClicked),
            this, &WeatherPage::onDayClicked);

    manager_ = new QNetworkAccessManager(this);
    loadSettings();
    QTimer::singleShot(500, this, &WeatherPage::fetchWeather);
}

void WeatherPage::loadSettings()
{
    QSettings settings(QCoreApplication::applicationDirPath()
                           + QStringLiteral("/config/weather.ini"),
                       QSettings::IniFormat);
    const QString city = settings.value(QStringLiteral("city")).toString();
    const int index = cityBox_->findData(city);
    if (index >= 0) {
        cityBox_->blockSignals(true);
        cityBox_->setCurrentIndex(index);
        cityBox_->blockSignals(false);
    }
}

void WeatherPage::saveSettings() const
{
    QDir().mkpath(QCoreApplication::applicationDirPath() + QStringLiteral("/config"));
    QSettings settings(QCoreApplication::applicationDirPath()
                           + QStringLiteral("/config/weather.ini"),
                       QSettings::IniFormat);
    settings.setValue(QStringLiteral("city"), cityBox_->currentData().toString());
}

void WeatherPage::onCityChanged()
{
    saveSettings();
    fetchWeather();
}

void WeatherPage::locateCity()
{
    const int index = cityBox_->findData(QString());
    if (index >= 0)
        cityBox_->setCurrentIndex(index);
    fetchWeather();
}

void WeatherPage::onDayClicked()
{
    for (int i = 0; i < 3; ++i) {
        if (dayButtons_[i]->isChecked()) {
            selectedDay_ = i;
            break;
        }
    }
    updateDayView();
}

void WeatherPage::fetchWeather()
{
    const QString city = cityBox_->currentData().toString();
    QString url = QStringLiteral("http://wttr.in/");
    if (!city.isEmpty())
        url += QString::fromLatin1(QUrl::toPercentEncoding(city));
    url += QStringLiteral("?format=j1");

    summaryLabel_->setText(tr("正在获取 %1 的天气…").arg(cityBox_->currentText()));
    statusLabel_->setText(tr("正在请求 wttr.in …"));

    QNetworkRequest request{QUrl(url)};
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    QNetworkReply *reply = manager_->get(request);
    QTimer::singleShot(12000, reply, [reply]() {
        if (reply->isRunning())
            reply->abort();
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            statusLabel_->setText(tr("获取失败：%1").arg(reply->errorString()));
            return;
        }

        payload_ = reply->readAll();
        const QJsonObject root = QJsonDocument::fromJson(payload_).object();
        const QJsonArray conditions = root.value(QStringLiteral("current_condition")).toArray();
        const QJsonArray days = root.value(QStringLiteral("weather")).toArray();
        if (conditions.isEmpty() || days.isEmpty()) {
            statusLabel_->setText(tr("天气数据解析失败，请稍后重试"));
            return;
        }

        // 更新日期按钮文字（今天/明天/后天 + 月日）
        const QString dayNames[3] = {tr("今天"), tr("明天"), tr("后天")};
        for (int i = 0; i < 3 && i < days.size(); ++i) {
            const QString date = days.at(i).toObject().value(QStringLiteral("date")).toString();
            const QDate parsed = QDate::fromString(date, QStringLiteral("yyyy-MM-dd"));
            dayButtons_[i]->setText(parsed.isValid()
                                        ? QStringLiteral("%1 %2").arg(
                                              dayNames[i],
                                              parsed.toString(QStringLiteral("M-d")))
                                        : dayNames[i]);
        }

        selectedDay_ = 0;
        dayButtons_[0]->setChecked(true);
        updateDayView();
        qInfo("weather: %s", qPrintable(summaryLabel_->text()));
        statusLabel_->setText(tr("更新于 %1 · 数据来源 wttr.in")
                                  .arg(QDateTime::currentDateTime().toString(
                                      QStringLiteral("HH:mm:ss"))));
    });
}

void WeatherPage::updateDayView()
{
    forecastList_->clear();
    const QJsonObject root = QJsonDocument::fromJson(payload_).object();
    const QJsonArray conditions = root.value(QStringLiteral("current_condition")).toArray();
    const QJsonArray days = root.value(QStringLiteral("weather")).toArray();
    if (conditions.isEmpty() || days.size() <= selectedDay_)
        return;

    const QJsonObject current = conditions.at(0).toObject();
    const QString nowTemp = current.value(QStringLiteral("temp_C")).toString();
    const QString humidity = current.value(QStringLiteral("humidity")).toString();
    const QString wind = current.value(QStringLiteral("windspeedKmph")).toString();
    const QString currentCode = current.value(QStringLiteral("weatherCode")).toString();
    const QString currentDesc = current.value(QStringLiteral("weatherDesc"))
                                    .toArray().at(0).toObject()
                                    .value(QStringLiteral("value")).toString();

    QString cityName = cityBox_->currentText();
    const QJsonArray areas = root.value(QStringLiteral("nearest_area")).toArray();
    if (!areas.isEmpty()) {
        const QString area = areas.at(0).toObject().value(QStringLiteral("areaName"))
                                 .toArray().at(0).toObject()
                                 .value(QStringLiteral("value")).toString();
        if (!area.isEmpty())
            cityName = area;
    }

    const QJsonObject day = days.at(selectedDay_).toObject();
    const QString maxTemp = day.value(QStringLiteral("maxtempC")).toString();
    const QString minTemp = day.value(QStringLiteral("mintempC")).toString();

    summaryLabel_->setText(tr("%1 · %2 %3°C · %4 ~ %5°C · 湿度 %6% · 风 %7 km/h")
                               .arg(cityName, weatherDescZh(currentCode, currentDesc),
                                    nowTemp, minTemp, maxTemp, humidity, wind));

    const QJsonArray hourly = day.value(QStringLiteral("hourly")).toArray();
    for (const QJsonValue &value : hourly) {
        const QJsonObject slot = value.toObject();
        const QString code = slot.value(QStringLiteral("weatherCode")).toString();
        const QString fallback = slot.value(QStringLiteral("weatherDesc"))
                                     .toArray().at(0).toObject()
                                     .value(QStringLiteral("value")).toString();
        auto *item = new QListWidgetItem(
            tr("%1    %2°C    %3    降雨 %4%    风 %5 km/h")
                .arg(hourText(slot.value(QStringLiteral("time")).toString()),
                     slot.value(QStringLiteral("tempC")).toString(),
                     weatherDescZh(code, fallback),
                     slot.value(QStringLiteral("chanceofrain")).toString(),
                     slot.value(QStringLiteral("windspeedKmph")).toString()),
            forecastList_);
        item->setSizeHint(QSize(0, 40));
    }
}
