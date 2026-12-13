#include "rtc.h"

#include <cstring>

#include <fcntl.h>
#include <linux/rtc.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace Rtc {

QDateTime readTime()
{
    const char *devices[] = {"/dev/rtc0", "/dev/rtc"};
    for (const char *path : devices) {
        const int fd = ::open(path, O_RDONLY);
        if (fd < 0)
            continue;
        struct rtc_time tm;
        std::memset(&tm, 0, sizeof(tm));
        const int ret = ::ioctl(fd, RTC_RD_TIME, &tm);
        ::close(fd);
        if (ret != 0)
            continue;
        const QDate date(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
        const QTime time(tm.tm_hour, tm.tm_min, tm.tm_sec);
        if (date.isValid() && time.isValid()) {
            // RTC 以 UTC 存储，界面按本地时区显示
            return QDateTime(date, time, Qt::UTC).toLocalTime();
        }
    }
    return QDateTime();
}

} // namespace Rtc
