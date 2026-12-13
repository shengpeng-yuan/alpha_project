#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QStringList>

#include <cstdio>
#include <cstring>
#include <unistd.h>

#include "hal/ap3216c.h"
#include "hal/icm20608.h"
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    // 命令行自检模式：不需要图形界面，方便 SSH 下验证传感器
    if (argc > 1 && std::strcmp(argv[1], "--sensor-test") == 0) {
        Ap3216c ap;
        Icm20608 icm;
        std::printf("ap3216c valid=%d  icm20608 valid=%d\n", ap.isValid(), icm.isValid());
        for (int i = 0; i < 5; ++i) {
            unsigned short ir = 0, als = 0, ps = 0;
            if (ap.read(ir, als, ps))
                std::printf("AP  ir=%u als=%u ps=%u\n", ir, als, ps);

            Icm20608::Sample sample;
            if (icm.read(sample))
                std::printf("ICM ax=%.2f ay=%.2f az=%.2f  gx=%.1f gy=%.1f gz=%.1f  temp=%.1f\n",
                            sample.accel[0], sample.accel[1], sample.accel[2],
                            sample.gyro[0], sample.gyro[1], sample.gyro[2], sample.temp);
            ::usleep(200 * 1000);
        }
        return 0;
    }

    QApplication app(argc, argv);
    app.setApplicationName("alpha_terminal");

    // 目标板自带思源黑体，桌面调试时回退到系统可用中文字体
    QString family = "SourceHanSansCN";
    const QStringList families = QFontDatabase().families();
    if (!families.contains(family)) {
        family = app.font().family();
        for (const QString &name : families) {
            if (name.contains("Source Han Sans", Qt::CaseInsensitive)
                || name.contains("WenQuanYi", Qt::CaseInsensitive)
                || name.contains("AR PL", Qt::CaseInsensitive)) {
                family = name;
                break;
            }
        }
    }

    QFont font(family);
    font.setPointSize(11);
    app.setFont(font);

    app.setStyleSheet(R"(
        QWidget {
            background: #0e131a;
            color: #e6edf7;
        }
        QFrame#topBar {
            background: #151d28;
            border-bottom: 1px solid #24303f;
        }
        QLabel#appTitle {
            font-size: 20px;
            font-weight: bold;
            color: #e6edf7;
        }
        QLabel#clockLabel {
            font-size: 16px;
            color: #9fb2c8;
        }
        QFrame#card {
            background: #18212e;
            border: 1px solid #24303f;
            border-radius: 12px;
        }
        QLabel#cardTitle {
            color: #8fa3b8;
            font-size: 14px;
        }
        QLabel#cardValue {
            color: #ffffff;
            font-size: 30px;
            font-weight: bold;
        }
        QLabel#cardSub {
            color: #6f8299;
            font-size: 13px;
        }
        QPushButton#navButton {
            background: #151d28;
            border: none;
            color: #8fa3b8;
            font-size: 17px;
            padding: 12px 0;
            border-radius: 10px;
        }
        QPushButton#navButton:checked {
            background: #1f6feb;
            color: #ffffff;
        }
        QPushButton#actionButton {
            background: #1f6feb;
            border: none;
            border-radius: 8px;
            color: #ffffff;
            font-size: 16px;
        }
        QPushButton#actionButton:checked {
            background: #2ea043;
        }
        QPushButton#actionButton:disabled {
            background: #2a3442;
            color: #6f8299;
        }
        QSlider::groove:horizontal {
            height: 8px;
            background: #24303f;
            border-radius: 4px;
        }
        QSlider::sub-page:horizontal {
            background: #1f6feb;
            border-radius: 4px;
        }
        QSlider::handle:horizontal {
            width: 24px;
            margin: -8px 0;
            border-radius: 12px;
            background: #3ea6ff;
        }
        QLabel#pageTitle {
            font-size: 26px;
            font-weight: bold;
            color: #ffffff;
        }
        QLabel#pageHint {
            font-size: 16px;
            color: #8fa3b8;
        }
    )");

    MainWindow window;
    window.showFullScreen();
    return app.exec();
}
