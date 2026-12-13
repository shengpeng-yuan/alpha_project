#ifndef AP3216C_H
#define AP3216C_H

// 出厂内核的 ap3216c 驱动以 misc 设备 + ioctl 提供数据
class Ap3216c
{
public:
    Ap3216c();
    ~Ap3216c();

    bool isValid() const { return fd_ >= 0; }
    bool read(unsigned short &ir, unsigned short &als, unsigned short &ps);

private:
    int fd_ = -1;
};

#endif // AP3216C_H
