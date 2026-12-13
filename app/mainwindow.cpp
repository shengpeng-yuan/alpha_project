#include "mainwindow.h"

#include <QButtonGroup>
#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "hal/sensorhub.h"
#include "hal/statusserver.h"
#include "pages/dashboardpage.h"
#include "pages/keyboardpage.h"
#include "pages/mediapage.h"
#include "pages/networkpage.h"
#include "pages/peripheralpage.h"
#include "pages/sensorpage.h"
#include "pages/weatherpage.h"
MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // 顶部状态栏
    auto *topBar = new QFrame(this);
    topBar->setObjectName("topBar");
    topBar->setFixedHeight(56);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(24, 0, 24, 0);

    auto *title = new QLabel(tr("Alpha 智能终端"), topBar);
    title->setObjectName("appTitle");
    clockLabel_ = new QLabel(topBar);
    clockLabel_->setObjectName("clockLabel");

    topLayout->addWidget(title);
    topLayout->addStretch();
    topLayout->addWidget(clockLabel_);
    rootLayout->addWidget(topBar);

    // 页面容器
    stack_ = new QStackedWidget(this);
    hub_ = new SensorHub(this);
    stack_->addWidget(new DashboardPage(hub_, stack_));
    stack_->addWidget(new SensorPage(hub_, stack_));
    stack_->addWidget(new MediaPage(stack_));
    stack_->addWidget(new PeripheralPage(stack_));
    stack_->addWidget(new KeyboardPage(stack_));
    stack_->addWidget(new WeatherPage(stack_));
    stack_->addWidget(new NetworkPage(stack_));
    rootLayout->addWidget(stack_, 1);

    // 周期发布状态页到 /run/alpha_www，由板载 nginx 提供 HTTP 访问
    new StatusServer(hub_, this);

    // 底部导航
    auto *navBar = new QFrame(this);
    navBar->setFixedHeight(84);
    auto *navLayout = new QHBoxLayout(navBar);
    navLayout->setContentsMargins(20, 10, 20, 10);
    navLayout->setSpacing(14);

    auto *group = new QButtonGroup(this);
    group->setExclusive(true);

    QPushButton *buttons[] = {
        addNavButton(navBar, tr("仪表盘"), 0),
        addNavButton(navBar, tr("传感器"), 1),
        addNavButton(navBar, tr("媒体"), 2),
        addNavButton(navBar, tr("外设"), 3),
        addNavButton(navBar, tr("键盘"), 4),
        addNavButton(navBar, tr("天气"), 5),
        addNavButton(navBar, tr("网络"), 6),
    };
    for (QPushButton *button : buttons) {
        group->addButton(button);
        navLayout->addWidget(button);
    }
    buttons[0]->setChecked(true);
    rootLayout->addWidget(navBar);

    // 时钟
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::updateClock);
    timer->start(1000);
    updateClock();

}

QPushButton *MainWindow::addNavButton(QWidget *parent, const QString &text, int pageIndex)
{
    auto *button = new QPushButton(text, parent);
    button->setObjectName("navButton");
    button->setCheckable(true);
    button->setMinimumHeight(56);
    button->setProperty("pageIndex", pageIndex);
    connect(button, &QPushButton::clicked, this, [this, pageIndex]() { switchPage(pageIndex); });
    return button;
}

void MainWindow::switchPage(int index)
{
    if (index >= 0 && index < stack_->count())
        stack_->setCurrentIndex(index);
}

void MainWindow::updateClock()
{
    clockLabel_->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd  HH:mm:ss"));
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Escape:
        close();
        break;
    case Qt::Key_1:
        switchPage(0);
        break;
    case Qt::Key_2:
        switchPage(1);
        break;
    case Qt::Key_3:
        switchPage(2);
        break;
    case Qt::Key_4:
        switchPage(3);
        break;
    case Qt::Key_5:
        switchPage(4);
        break;
    case Qt::Key_6:
        switchPage(5);
        break;
    case Qt::Key_7:
        switchPage(6);
        break;
    default:
        QWidget::keyPressEvent(event);
    }
}
