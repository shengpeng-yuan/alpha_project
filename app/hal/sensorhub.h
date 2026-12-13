#ifndef SENSORHUB_H
#define SENSORHUB_H

#include <QObject>
#include <QTimer>

#include "hal/ap3216c.h"
#include "hal/icm20608.h"

// 统一轮询 AP3216C 和 ICM20608，向各个页面广播更新
class SensorHub : public QObject
{
    Q_OBJECT

public:
    struct LightData {
        unsigned short ir = 0;
        unsigned short als = 0;
        unsigned short ps = 0;
        double lux = 0;
    };

    struct ImuData {
        double gyro[3] = {0, 0, 0};
        double accel[3] = {0, 0, 0};
        double temp = 0;
        double pitch = 0;
        double roll = 0;
    };

    explicit SensorHub(QObject *parent = nullptr);

    bool lightValid() const { return ap_.isValid(); }
    bool imuValid() const { return icm_.isValid(); }
    const LightData &light() const { return light_; }
    const ImuData &imu() const { return imu_; }

signals:
    void lightUpdated();
    void imuUpdated();

private slots:
    void poll();

private:
    Ap3216c ap_;
    Icm20608 icm_;
    QTimer timer_;
    LightData light_;
    ImuData imu_;
    int tick_ = 0;
};

#endif // SENSORHUB_H
