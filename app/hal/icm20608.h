#ifndef ICM20608_H
#define ICM20608_H

#include <cstdint>

// ICM20608 通过 GPIO 软件 SPI 访问。
// 出厂设备树把 ECSPI3 的片选配成了 GPIO，内核 SPI 控制器无法正常选中芯片，
// 但芯片本身正常，因此这里直接用 /dev/mem 操作 GPIO 完成 SPI 时序。
class Icm20608
{
public:
    struct Sample {
        double gyro[3] = {0, 0, 0};  // °/s
        double accel[3] = {0, 0, 0}; // g
        double temp = 0;             // °C
    };

    Icm20608();
    ~Icm20608();

    bool isValid() const { return valid_; }
    bool read(Sample &sample);

private:
    bool initialize();
    void setMux(int offset, int mode);
    void setDirection(int bit, bool output);
    void writeBit(int bit, int value);
    int readBit(int bit);
    void csLow();
    void csHigh();
    uint8_t transfer(uint8_t out);
    void writeReg(uint8_t reg, uint8_t value);
    uint8_t readReg(uint8_t reg);

    int fd_ = -1;
    void *iomuxMap_ = nullptr;
    void *gpioMap_ = nullptr;
    volatile uint32_t *iomux_ = nullptr;
    volatile uint32_t *gpio_ = nullptr;
    bool valid_ = false;
};

#endif // ICM20608_H
