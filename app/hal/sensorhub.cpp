#include "sensorhub.h"

#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;
}

SensorHub::SensorHub(QObject *parent)
    : QObject(parent)
{
    connect(&timer_, &QTimer::timeout, this, &SensorHub::poll);
    timer_.start(100);
    poll();
}

void SensorHub::poll()
{
    // IMU 每 100ms 读一次
    if (icm_.isValid()) {
        Icm20608::Sample sample;
        if (icm_.read(sample)) {
            for (int i = 0; i < 3; ++i) {
                imu_.gyro[i] = sample.gyro[i];
                imu_.accel[i] = sample.accel[i];
            }
            imu_.temp = sample.temp;

            const double ax = imu_.accel[0];
            const double ay = imu_.accel[1];
            const double az = imu_.accel[2];
            imu_.pitch = std::atan2(-ax, std::sqrt(ay * ay + az * az)) * 180.0 / kPi;
            imu_.roll = std::atan2(ay, az) * 180.0 / kPi;
            emit imuUpdated();
        }
    }

    // 环境光每 500ms 读一次
    if (++tick_ >= 5) {
        tick_ = 0;
        if (ap_.isValid()) {
            unsigned short ir = 0, als = 0, ps = 0;
            if (ap_.read(ir, als, ps)) {
                light_.ir = ir;
                light_.als = als;
                light_.ps = ps;
                light_.lux = als * 0.35; // 数据手册粗略换算
                emit lightUpdated();
            }
        }
    }
}
