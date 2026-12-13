#ifndef RTC_H
#define RTC_H

#include <QDateTime>

namespace Rtc {

// 读取 /dev/rtc0 的时间，失败返回无效 QDateTime
QDateTime readTime();

} // namespace Rtc

#endif // RTC_H
