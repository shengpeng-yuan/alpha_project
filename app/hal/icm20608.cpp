#include "icm20608.h"

#include <cstring>

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

namespace {
constexpr uint32_t kIomuxcBase = 0x020E0000;
constexpr uint32_t kGpio1Base = 0x0209C000;
constexpr size_t kMapSize = 0x1000;

constexpr int kPinCs = 20;   // UART2_TX_DATA ALT5 = GPIO1_IO20
constexpr int kPinSclk = 21; // UART2_RX_DATA ALT5 = GPIO1_IO21
constexpr int kPinMosi = 22; // UART2_CTS_B  ALT5 = GPIO1_IO22
constexpr int kPinMiso = 23; // UART2_RTS_B  ALT5 = GPIO1_IO23

// IOMUXC 管脚 mux 寄存器偏移
constexpr int kMuxCs = 0x94;
constexpr int kMuxSclk = 0x98;
constexpr int kMuxMosi = 0x9C;
constexpr int kMuxMiso = 0xA0;

constexpr uint8_t kRegAccelXoutH = 0x3B;
constexpr uint8_t kRegPwrMgmt1 = 0x6B;
constexpr uint8_t kRegWhoAmI = 0x75;

void delayLoop()
{
    for (volatile int i = 0; i < 100; ++i)
        ;
}
} // namespace

Icm20608::Icm20608()
{
    fd_ = ::open("/dev/mem", O_RDWR | O_SYNC);
    if (fd_ < 0)
        return;

    iomuxMap_ = mmap(nullptr, kMapSize, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, kIomuxcBase);
    gpioMap_ = mmap(nullptr, kMapSize, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, kGpio1Base);
    if (iomuxMap_ == MAP_FAILED || gpioMap_ == MAP_FAILED)
        return;

    iomux_ = static_cast<volatile uint32_t *>(iomuxMap_);
    gpio_ = static_cast<volatile uint32_t *>(gpioMap_);

    valid_ = initialize();
}

Icm20608::~Icm20608()
{
    if (gpio_)
        gpio_[0] |= (1u << kPinCs); // 退出时保持 CS 高
    if (iomuxMap_ && iomuxMap_ != MAP_FAILED)
        munmap(iomuxMap_, kMapSize);
    if (gpioMap_ && gpioMap_ != MAP_FAILED)
        munmap(gpioMap_, kMapSize);
    if (fd_ >= 0)
        ::close(fd_);
}

void Icm20608::setMux(int offset, int mode)
{
    iomux_[offset / 4] = static_cast<uint32_t>(mode);
}

void Icm20608::setDirection(int bit, bool output)
{
    if (output)
        gpio_[1] |= (1u << bit);
    else
        gpio_[1] &= ~(1u << bit);
}

void Icm20608::writeBit(int bit, int value)
{
    if (value)
        gpio_[0] |= (1u << bit);
    else
        gpio_[0] &= ~(1u << bit);
}

int Icm20608::readBit(int bit)
{
    return (gpio_[2] >> bit) & 1u;
}

void Icm20608::csLow()
{
    writeBit(kPinCs, 0);
}

void Icm20608::csHigh()
{
    writeBit(kPinCs, 1);
}

uint8_t Icm20608::transfer(uint8_t out)
{
    uint8_t in = 0;
    for (int i = 7; i >= 0; --i) {
        writeBit(kPinMosi, (out >> i) & 1);
        delayLoop();
        writeBit(kPinSclk, 1);
        delayLoop();
        in = static_cast<uint8_t>((in << 1) | readBit(kPinMiso));
        writeBit(kPinSclk, 0);
        delayLoop();
    }
    return in;
}

void Icm20608::writeReg(uint8_t reg, uint8_t value)
{
    csLow();
    delayLoop();
    transfer(reg & ~0x80);
    transfer(value);
    csHigh();
    delayLoop();
}

uint8_t Icm20608::readReg(uint8_t reg)
{
    csLow();
    delayLoop();
    transfer(static_cast<uint8_t>(reg | 0x80));
    const uint8_t value = transfer(0x00);
    csHigh();
    delayLoop();
    return value;
}

bool Icm20608::initialize()
{
    // 四根线切到 GPIO
    setMux(kMuxCs, 5);
    setMux(kMuxSclk, 5);
    setMux(kMuxMosi, 5);
    setMux(kMuxMiso, 5);

    setDirection(kPinMiso, false);
    setDirection(kPinCs, true);
    setDirection(kPinSclk, true);
    setDirection(kPinMosi, true);
    csHigh();
    writeBit(kPinSclk, 0);

    const uint8_t id = readReg(kRegWhoAmI);
    if (id != 0xAF && id != 0xAE)
        return false;

    writeReg(kRegPwrMgmt1, 0x80);
    usleep(50 * 1000);
    writeReg(kRegPwrMgmt1, 0x01);
    usleep(50 * 1000);

    writeReg(0x19, 0x00); // SMPLRT_DIV
    writeReg(0x1B, 0x18); // GYRO_CONFIG ±2000dps
    writeReg(0x1C, 0x18); // ACCEL_CONFIG ±16g
    writeReg(0x1A, 0x04); // CONFIG
    writeReg(0x1D, 0x04); // ACCEL_CONFIG2
    writeReg(0x6C, 0x00); // PWR_MGMT_2
    writeReg(0x1E, 0x00); // LP_MODE_CFG
    writeReg(0x23, 0x00); // FIFO_EN
    return true;
}

bool Icm20608::read(Sample &sample)
{
    if (!valid_)
        return false;

    uint8_t data[14] = {0};
    csLow();
    delayLoop();
    transfer(static_cast<uint8_t>(kRegAccelXoutH | 0x80));
    for (int i = 0; i < 14; ++i)
        data[i] = transfer(0x00);
    csHigh();
    delayLoop();

    const int16_t accelX = static_cast<int16_t>((data[0] << 8) | data[1]);
    const int16_t accelY = static_cast<int16_t>((data[2] << 8) | data[3]);
    const int16_t accelZ = static_cast<int16_t>((data[4] << 8) | data[5]);
    const int16_t temp = static_cast<int16_t>((data[6] << 8) | data[7]);
    const int16_t gyroX = static_cast<int16_t>((data[8] << 8) | data[9]);
    const int16_t gyroY = static_cast<int16_t>((data[10] << 8) | data[11]);
    const int16_t gyroZ = static_cast<int16_t>((data[12] << 8) | data[13]);

    sample.accel[0] = accelX / 2048.0;
    sample.accel[1] = accelY / 2048.0;
    sample.accel[2] = accelZ / 2048.0;
    sample.gyro[0] = gyroX / 16.4;
    sample.gyro[1] = gyroY / 16.4;
    sample.gyro[2] = gyroZ / 16.4;
    sample.temp = (temp - 25) / 326.8 + 25;
    return true;
}
