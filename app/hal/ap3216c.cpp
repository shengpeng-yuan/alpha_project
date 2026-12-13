#include "ap3216c.h"

#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

// 与出厂内核 include/linux/ap3216c.h 中的定义保持一致
#define AP3216C_IOCTL_BASE 'D'
#define AP3216C_GET_IR _IOR(AP3216C_IOCTL_BASE, 0, unsigned short)
#define AP3216C_GET_ALS _IOR(AP3216C_IOCTL_BASE, 1, unsigned short)
#define AP3216C_GET_PS _IOR(AP3216C_IOCTL_BASE, 2, unsigned short)

Ap3216c::Ap3216c()
{
    fd_ = ::open("/dev/ap3216c", O_RDWR);
}

Ap3216c::~Ap3216c()
{
    if (fd_ >= 0)
        ::close(fd_);
}

bool Ap3216c::read(unsigned short &ir, unsigned short &als, unsigned short &ps)
{
    if (fd_ < 0)
        return false;

    unsigned short irValue = 0;
    unsigned short alsValue = 0;
    unsigned short psValue = 0;

    if (::ioctl(fd_, AP3216C_GET_IR, &irValue) < 0)
        return false;
    if (::ioctl(fd_, AP3216C_GET_ALS, &alsValue) < 0)
        return false;
    if (::ioctl(fd_, AP3216C_GET_PS, &psValue) < 0)
        return false;

    ir = irValue;
    als = alsValue;
    ps = psValue;
    return true;
}
