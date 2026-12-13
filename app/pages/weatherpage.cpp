#include "weatherpage.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QHBoxLayout>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <cmath>

#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

QT_CHARTS_USE_NAMESPACE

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

enum class IconKind { Sunny, Partly, Cloudy, Fog, Rain, Snow, Thunder };

IconKind iconKind(const QString &code)
{
    static const QSet<QString> snow = {
        QStringLiteral("179"), QStringLiteral("182"), QStringLiteral("227"),
        QStringLiteral("230"), QStringLiteral("323"), QStringLiteral("326"),
        QStringLiteral("329"), QStringLiteral("332"), QStringLiteral("335"),
        QStringLiteral("338"), QStringLiteral("350"), QStringLiteral("362"),
        QStringLiteral("365"), QStringLiteral("368"), QStringLiteral("371"),
        QStringLiteral("374"), QStringLiteral("377"), QStringLiteral("392"),
        QStringLiteral("395")};
    static const QSet<QString> thunder = {
        QStringLiteral("200"), QStringLiteral("386"), QStringLiteral("389")};
    static const QSet<QString> fog = {
        QStringLiteral("143"), QStringLiteral("248"), QStringLiteral("260")};
    static const QSet<QString> cloudy = {
        QStringLiteral("119"), QStringLiteral("122")};

    if (code == QLatin1String("113"))
        return IconKind::Sunny;
    if (code == QLatin1String("116"))
        return IconKind::Partly;
    if (cloudy.contains(code))
        return IconKind::Cloudy;
    if (fog.contains(code))
        return IconKind::Fog;
    if (snow.contains(code))
        return IconKind::Snow;
    if (thunder.contains(code))
        return IconKind::Thunder;
    return IconKind::Rain;
}

void drawSun(QPainter &painter, const QRectF &rect)
{
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#f4c542")));
    const QPointF center = rect.center();
    const double radius = qMin(rect.width(), rect.height()) * 0.24;
    painter.drawEllipse(center, radius, radius);
    QPen pen(QColor(QStringLiteral("#f4c542")));
    pen.setWidthF(3);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    for (int i = 0; i < 8; ++i) {
        const double angle = i * 3.14159265358979323846 / 4.0;
        const QPointF from(center.x() + std::cos(angle) * radius * 1.45,
                           center.y() + std::sin(angle) * radius * 1.45);
        const QPointF to(center.x() + std::cos(angle) * radius * 1.85,
                         center.y() + std::sin(angle) * radius * 1.85);
        painter.drawLine(from, to);
    }
}

void drawCloud(QPainter &painter, const QRectF &rect)
{
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#cfd8e3")));
    const double w = rect.width();
    const double h = rect.height();
    painter.drawEllipse(QRectF(rect.left() + w * 0.10, rect.top() + h * 0.45,
                               w * 0.45, h * 0.35));
    painter.drawEllipse(QRectF(rect.left() + w * 0.32, rect.top() + h * 0.30,
                               w * 0.42, h * 0.45));
    painter.drawEllipse(QRectF(rect.left() + w * 0.48, rect.top() + h * 0.48,
                               w * 0.42, h * 0.32));
    painter.drawRoundedRect(QRectF(rect.left() + w * 0.12, rect.top() + h * 0.58,
                                   w * 0.76, h * 0.22),
                            h * 0.11, h * 0.11);
}

void drawRainLines(QPainter &painter, const QRectF &rect)
{
    QPen pen(QColor(QStringLiteral("#3ea6ff")));
    pen.setWidthF(3);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    const double w = rect.width();
    const double h = rect.height();
    for (int i = 0; i < 3; ++i) {
        const double x = rect.left() + w * (0.30 + 0.18 * i);
        painter.drawLine(QPointF(x, rect.top() + h * 0.80),
                         QPointF(x - w * 0.04, rect.top() + h * 0.97));
    }
}

void drawSnowDots(QPainter &painter, const QRectF &rect)
{
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#e6edf7")));
    const double w = rect.width();
    const double h = rect.height();
    for (int i = 0; i < 3; ++i) {
        const double x = rect.left() + w * (0.32 + 0.18 * i);
        painter.drawEllipse(QPointF(x, rect.top() + h * 0.89), w * 0.035, w * 0.035);
    }
}

void drawThunder(QPainter &painter, const QRectF &rect)
{
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#f4c542")));
    const double w = rect.width();
    const double h = rect.height();
    QPainterPath bolt;
    bolt.moveTo(rect.left() + w * 0.52, rect.top() + h * 0.66);
    bolt.lineTo(rect.left() + w * 0.42, rect.top() + h * 0.86);
    bolt.lineTo(rect.left() + w * 0.50, rect.top() + h * 0.86);
    bolt.lineTo(rect.left() + w * 0.44, rect.top() + h * 1.00);
    bolt.lineTo(rect.left() + w * 0.62, rect.top() + h * 0.80);
    bolt.lineTo(rect.left() + w * 0.53, rect.top() + h * 0.80);
    bolt.lineTo(rect.left() + w * 0.60, rect.top() + h * 0.66);
    bolt.closeSubpath();
    painter.drawPath(bolt);
}

void drawFogLines(QPainter &painter, const QRectF &rect)
{
    QPen pen(QColor(QStringLiteral("#8fa3b8")));
    pen.setWidthF(5);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    const double w = rect.width();
    const double h = rect.height();
    for (int i = 0; i < 3; ++i) {
        const double y = rect.top() + h * (0.45 + 0.16 * i);
        const double left = rect.left() + w * (0.18 + 0.06 * i);
        painter.drawLine(QPointF(left, y), QPointF(rect.right() - w * 0.14, y));
    }
}

void paintWeatherIcon(QPainter &painter, const QRectF &rect, const QString &code)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QRectF area = rect.adjusted(8, 8, -8, -8);
    switch (iconKind(code)) {
    case IconKind::Sunny:
        drawSun(painter, area);
        break;
    case IconKind::Partly:
        drawSun(painter, area.adjusted(0, 0, -area.width() * 0.25, -area.height() * 0.25));
        drawCloud(painter, area.adjusted(area.width() * 0.08, area.height() * 0.22,
                                         0, 0));
        break;
    case IconKind::Cloudy:
        drawCloud(painter, area);
        break;
    case IconKind::Fog:
        drawFogLines(painter, area);
        break;
    case IconKind::Rain:
        drawCloud(painter, area.adjusted(0, -area.height() * 0.12, 0,
                                         -area.height() * 0.10));
        drawRainLines(painter, area);
        break;
    case IconKind::Snow:
        drawCloud(painter, area.adjusted(0, -area.height() * 0.12, 0,
                                         -area.height() * 0.10));
        drawSnowDots(painter, area);
        break;
    case IconKind::Thunder:
        drawCloud(painter, area.adjusted(0, -area.height() * 0.12, 0,
                                         -area.height() * 0.10));
        drawThunder(painter, area);
        break;
    }
    painter.restore();
}
} // namespace

WeatherIconWidget::WeatherIconWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(64, 64);
}

void WeatherIconWidget::setCode(const QString &code)
{
    code_ = code;
    update();
}

void WeatherIconWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    paintWeatherIcon(painter, rect(), code_);
}

DayCard::DayCard(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("dayCard"));
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(14, 10, 14, 10);
    layout->setSpacing(10);

    icon_ = new WeatherIconWidget(this);
    icon_->setFixedSize(56, 56);
    auto *textLayout = new QVBoxLayout;
    textLayout->setSpacing(2);
    dateLabel_ = new QLabel(this);
    dateLabel_->setStyleSheet(QStringLiteral("font-size:16px;font-weight:bold;color:#e6edf7;"));
    descLabel_ = new QLabel(this);
    descLabel_->setObjectName(QStringLiteral("cardSub"));
    rangeLabel_ = new QLabel(this);
    rangeLabel_->setStyleSheet(QStringLiteral("font-size:15px;color:#8fa3b8;"));
    textLayout->addWidget(dateLabel_);
    textLayout->addWidget(descLabel_);
    textLayout->addWidget(rangeLabel_);
    layout->addWidget(icon_);
    layout->addLayout(textLayout, 1);
    setCursor(Qt::PointingHandCursor);
    setStyleSheet(QStringLiteral("QFrame#dayCard { background:#18212e; border:1px solid #24303f;"
                                 " border-radius:10px; }"));
}

void DayCard::setDay(const QString &dateText, const QString &desc, const QString &range,
                     const QString &code, bool selected)
{
    dateLabel_->setText(dateText);
    descLabel_->setText(desc);
    rangeLabel_->setText(range);
    icon_->setCode(code);
    setStyleSheet(QStringLiteral("QFrame#dayCard { background:%1; border:1px solid %2;"
                                 " border-radius:10px; }")
                      .arg(selected ? QStringLiteral("#1b2c44") : QStringLiteral("#18212e"),
                           selected ? QStringLiteral("#1f6feb") : QStringLiteral("#24303f")));
}

void DayCard::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && onClick)
        onClick();
    QFrame::mouseReleaseEvent(event);
}

WeatherPage::WeatherPage(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 14, 24, 10);
    rootLayout->setSpacing(10);

    // 城市选择
    auto *cityCard = new QFrame(this);
    cityCard->setObjectName(QStringLiteral("card"));
    auto *cityLayout = new QHBoxLayout(cityCard);
    cityLayout->setContentsMargins(20, 10, 20, 10);
    cityLayout->setSpacing(12);

    auto *cityTitle = new QLabel(tr("城市"), cityCard);
    cityTitle->setObjectName(QStringLiteral("cardTitle"));

    cityBox_ = new QComboBox(cityCard);
    cityBox_->setObjectName(QStringLiteral("cityBox"));
    cityBox_->setMinimumHeight(38);
    cityBox_->setMinimumWidth(220);
    const struct {
        const char *name;
        const char *query;
    } cities[] = {
        {"自动定位", ""},      {"北京", "Beijing"},   {"上海", "Shanghai"},
        {"广州", "Guangzhou"}, {"深圳", "Shenzhen"},  {"杭州", "Hangzhou"},
        {"南京", "Nanjing"},   {"成都", "Chengdu"},   {"重庆", "Chongqing"},
        {"武汉", "Wuhan"},     {"西安", "Xi'an"},     {"天津", "Tianjin"},
        {"苏州", "Suzhou"},    {"香港", "Hong Kong"}, {"台北", "Taipei"},
        {"东京", "Tokyo"},     {"伦敦", "London"},    {"纽约", "New York"},
    };
    for (const auto &city : cities)
        cityBox_->addItem(QString::fromUtf8(city.name), QString::fromUtf8(city.query));

    locateButton_ = new QPushButton(tr("自动定位"), cityCard);
    locateButton_->setObjectName(QStringLiteral("smallButton"));
    locateButton_->setMinimumSize(110, 38);
    refreshButton_ = new QPushButton(tr("刷新"), cityCard);
    refreshButton_->setObjectName(QStringLiteral("actionButton"));
    refreshButton_->setMinimumSize(110, 38);

    cityLayout->addWidget(cityTitle);
    cityLayout->addWidget(cityBox_);
    cityLayout->addWidget(locateButton_);
    cityLayout->addWidget(refreshButton_);
    cityLayout->addStretch();
    cityCard->setFixedHeight(66);
    rootLayout->addWidget(cityCard);

    // 当前天气 + 温度曲线
    auto *contentRow = new QHBoxLayout;
    contentRow->setSpacing(12);

    auto *currentCard = new QFrame(this);
    currentCard->setObjectName(QStringLiteral("card"));
    currentCard->setFixedWidth(300);
    auto *currentLayout = new QVBoxLayout(currentCard);
    currentLayout->setContentsMargins(16, 10, 16, 10);
    currentLayout->setSpacing(2);
    currentIcon_ = new WeatherIconWidget(currentCard);
    currentIcon_->setFixedSize(96, 96);
    currentTemp_ = new QLabel(QStringLiteral("--°C"), currentCard);
    currentTemp_->setStyleSheet(
        QStringLiteral("font-size:40px;font-weight:bold;color:#ffffff;"));
    currentDesc_ = new QLabel(tr("获取中…"), currentCard);
    currentDesc_->setStyleSheet(QStringLiteral("font-size:16px;color:#e6edf7;"));
    currentDetail_ = new QLabel(QStringLiteral("--"), currentCard);
    currentDetail_->setObjectName(QStringLiteral("cardSub"));
    currentLayout->addWidget(currentIcon_, 0, Qt::AlignHCenter);
    currentLayout->addWidget(currentTemp_, 0, Qt::AlignHCenter);
    currentLayout->addWidget(currentDesc_, 0, Qt::AlignHCenter);
    currentLayout->addWidget(currentDetail_, 0, Qt::AlignHCenter);
    contentRow->addWidget(currentCard);

    auto *chartCard = new QFrame(this);
    chartCard->setObjectName(QStringLiteral("card"));
    auto *chartLayout = new QVBoxLayout(chartCard);
    chartLayout->setContentsMargins(12, 10, 12, 8);
    chartLayout->setSpacing(4);
    auto *chartTitle = new QLabel(tr("逐时温度 / 降雨概率"), chartCard);
    chartTitle->setObjectName(QStringLiteral("cardTitle"));

    auto *chart = new QChart;
    chart->setTheme(QChart::ChartThemeDark);
    chart->setBackgroundVisible(false);
    chart->setPlotAreaBackgroundVisible(false);
    chart->legend()->hide();
    chart->setAnimationOptions(QChart::NoAnimation);
    chart->setMargins(QMargins(4, 4, 4, 4));

    tempSeries_ = new QLineSeries(chart);
    QPen tempPen(QColor(QStringLiteral("#3ea6ff")));
    tempPen.setWidth(2);
    tempSeries_->setPen(tempPen);
    rainSeries_ = new QLineSeries(chart);
    QPen rainPen(QColor(QStringLiteral("#2ea043")));
    rainPen.setWidth(2);
    rainPen.setStyle(Qt::DashLine);
    rainSeries_->setPen(rainPen);
    chart->addSeries(tempSeries_);
    chart->addSeries(rainSeries_);

    hourAxis_ = new QValueAxis(chart);
    hourAxis_->setRange(0, 7);
    hourAxis_->setTickCount(8);
    hourAxis_->setLabelsColor(QColor(QStringLiteral("#8fa3b8")));
    hourAxis_->setGridLineColor(QColor(QStringLiteral("#24303f")));
    hourAxis_->setLinePenColor(QColor(QStringLiteral("#24303f")));
    tempAxis_ = new QValueAxis(chart);
    tempAxis_->setRange(0, 40);
    tempAxis_->setLabelsColor(QColor(QStringLiteral("#3ea6ff")));
    tempAxis_->setGridLineColor(QColor(QStringLiteral("#24303f")));
    tempAxis_->setLinePenColor(QColor(QStringLiteral("#3ea6ff")));
    rainAxis_ = new QValueAxis(chart);
    rainAxis_->setRange(0, 100);
    rainAxis_->setLabelsColor(QColor(QStringLiteral("#2ea043")));
    rainAxis_->setLinePenColor(QColor(QStringLiteral("#2ea043")));

    chart->addAxis(hourAxis_, Qt::AlignBottom);
    chart->addAxis(tempAxis_, Qt::AlignLeft);
    chart->addAxis(rainAxis_, Qt::AlignRight);
    tempSeries_->attachAxis(hourAxis_);
    tempSeries_->attachAxis(tempAxis_);
    rainSeries_->attachAxis(hourAxis_);
    rainSeries_->attachAxis(rainAxis_);

    chartView_ = new QChartView(chart, chartCard);
    chartView_->setRenderHint(QPainter::Antialiasing, true);
    chartView_->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    chartView_->setMinimumHeight(150);
    chartLayout->addWidget(chartTitle);
    chartLayout->addWidget(chartView_, 1);
    contentRow->addWidget(chartCard, 1);

    rootLayout->addLayout(contentRow, 1);

    // 未来三天
    auto *daysRow = new QHBoxLayout;
    daysRow->setSpacing(12);
    for (int i = 0; i < 3; ++i) {
        dayCards_[i] = new DayCard(this);
        dayCards_[i]->setMinimumHeight(102);
        dayCards_[i]->onClick = [this, i]() { selectDay(i); };
        daysRow->addWidget(dayCards_[i], 1);
    }
    rootLayout->addLayout(daysRow);

    statusLabel_ = new QLabel(tr("数据来源 wttr.in · 点击下方卡片切换日期"), this);
    statusLabel_->setObjectName(QStringLiteral("pageHint"));
    rootLayout->addWidget(statusLabel_);

    connect(cityBox_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &WeatherPage::onCityChanged);
    connect(refreshButton_, &QPushButton::clicked, this, &WeatherPage::fetchWeather);
    connect(locateButton_, &QPushButton::clicked, this, &WeatherPage::locateCity);

    manager_ = new QNetworkAccessManager(this);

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

    QTimer::singleShot(500, this, &WeatherPage::fetchWeather);
}

void WeatherPage::onCityChanged()
{
    QDir().mkpath(QCoreApplication::applicationDirPath() + QStringLiteral("/config"));
    QSettings settings(QCoreApplication::applicationDirPath()
                           + QStringLiteral("/config/weather.ini"),
                       QSettings::IniFormat);
    settings.setValue(QStringLiteral("city"), cityBox_->currentData().toString());
    fetchWeather();
}

void WeatherPage::locateCity()
{
    const int index = cityBox_->findData(QString());
    if (index >= 0)
        cityBox_->setCurrentIndex(index);
    fetchWeather();
}

void WeatherPage::selectDay(int day)
{
    selectedDay_ = qBound(0, day, 2);
    updateView();
}

void WeatherPage::fetchWeather()
{
    const QString city = cityBox_->currentData().toString();
    QString url = QStringLiteral("http://wttr.in/");
    if (!city.isEmpty())
        url += QString::fromLatin1(QUrl::toPercentEncoding(city));
    url += QStringLiteral("?format=j1");

    statusLabel_->setText(tr("正在获取 %1 的天气…").arg(cityBox_->currentText()));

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
        if (root.value(QStringLiteral("current_condition")).toArray().isEmpty()
            || root.value(QStringLiteral("weather")).toArray().isEmpty()) {
            statusLabel_->setText(tr("天气数据解析失败，请稍后重试"));
            return;
        }

        selectedDay_ = 0;
        updateView();
        statusLabel_->setText(tr("更新于 %1 · 数据来源 wttr.in")
                                  .arg(QDateTime::currentDateTime().toString(
                                      QStringLiteral("HH:mm:ss"))));
    });
}

void WeatherPage::updateView()
{
    const QJsonObject root = QJsonDocument::fromJson(payload_).object();
    const QJsonArray conditions = root.value(QStringLiteral("current_condition")).toArray();
    const QJsonArray weather = root.value(QStringLiteral("weather")).toArray();
    if (conditions.isEmpty() || weather.isEmpty())
        return;

    // 当前天气
    const QJsonObject current = conditions.at(0).toObject();
    const QString code = current.value(QStringLiteral("weatherCode")).toString();
    const QString fallback = current.value(QStringLiteral("weatherDesc"))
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
    currentIcon_->setCode(code);
    currentTemp_->setText(QStringLiteral("%1°C")
                              .arg(current.value(QStringLiteral("temp_C")).toString()));
    currentDesc_->setText(QStringLiteral("%1 · %2")
                              .arg(cityName, weatherDescZh(code, fallback)));
    currentDetail_->setText(tr("湿度 %1% · 风 %2 km/h")
                                .arg(current.value(QStringLiteral("humidity")).toString(),
                                     current.value(QStringLiteral("windspeedKmph")).toString()));

    // 未来三天卡片
    const QString dayNames[3] = {tr("今天"), tr("明天"), tr("后天")};
    for (int i = 0; i < 3 && i < weather.size(); ++i) {
        const QJsonObject day = weather.at(i).toObject();
        const QString date = day.value(QStringLiteral("date")).toString();
        const QDate parsed = QDate::fromString(date, QStringLiteral("yyyy-MM-dd"));
        const QString dateText = parsed.isValid()
                                     ? QStringLiteral("%1  %2").arg(dayNames[i],
                                                                    parsed.toString(
                                                                        QStringLiteral("M-d")))
                                     : dayNames[i];

        const QJsonArray hourly = day.value(QStringLiteral("hourly")).toArray();
        QString dayCode;
        QString dayDesc;
        if (!hourly.isEmpty()) {
            const QJsonObject noon = hourly.at(qMin(4, hourly.size() - 1)).toObject();
            dayCode = noon.value(QStringLiteral("weatherCode")).toString();
            const QString noonFallback = noon.value(QStringLiteral("weatherDesc"))
                                             .toArray().at(0).toObject()
                                             .value(QStringLiteral("value")).toString();
            dayDesc = weatherDescZh(dayCode, noonFallback);
        }
        const QString range = QStringLiteral("%1° ~ %2°")
                                  .arg(day.value(QStringLiteral("mintempC")).toString(),
                                       day.value(QStringLiteral("maxtempC")).toString());
        dayCards_[i]->setDay(dateText, dayDesc, range, dayCode, i == selectedDay_);
    }

    // 选中日期的逐时曲线
    if (selectedDay_ >= weather.size())
        selectedDay_ = 0;
    const QJsonArray hourly = weather.at(selectedDay_).toObject()
                                  .value(QStringLiteral("hourly")).toArray();
    QVector<QPointF> tempPoints;
    QVector<QPointF> rainPoints;
    double minTemp = 100;
    double maxTemp = -100;
    int index = 0;
    for (const QJsonValue &value : hourly) {
        const QJsonObject slot = value.toObject();
        const double temp = slot.value(QStringLiteral("tempC")).toString().toDouble();
        const double rain = slot.value(QStringLiteral("chanceofrain")).toString().toDouble();
        tempPoints.append(QPointF(index, temp));
        rainPoints.append(QPointF(index, rain));
        minTemp = qMin(minTemp, temp);
        maxTemp = qMax(maxTemp, temp);
        ++index;
    }
    tempSeries_->replace(tempPoints);
    rainSeries_->replace(rainPoints);
    if (maxTemp > minTemp) {
        tempAxis_->setRange(qMax(0.0, minTemp - 3.0), maxTemp + 3.0);
    }
}
