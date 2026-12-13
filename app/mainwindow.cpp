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

#include "pages/dashboardpage.h"
#include "pages/peripheralpage.h"
#include "pages/placeholderpage.h"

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
    stack_->addWidget(new DashboardPage(stack_));
    stack_->addWidget(new PlaceholderPage(tr("传感器"),
                                          tr("M3 阶段实现：AP3216C 环境光 / ICM20608 六轴实时曲线"),
                                          stack_));
    stack_->addWidget(new PlaceholderPage(tr("媒体"),
                                          tr("M5 阶段实现：WM8960 音频播放、音量调节与提示音"),
                                          stack_));
    stack_->addWidget(new PeripheralPage(stack_));
    rootLayout->addWidget(stack_, 1);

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
    default:
        QWidget::keyPressEvent(event);
    }
}
