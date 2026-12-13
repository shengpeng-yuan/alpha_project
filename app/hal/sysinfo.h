#ifndef SYSINFO_H
#define SYSINFO_H

#include <QString>

namespace SysInfo {

// 第一个非回环 IPv4 地址，没有则返回 "未连接"
QString primaryIpv4();

// 系统运行时长（秒），读取 /proc/uptime
double uptimeSeconds();

// SoC 温度（摄氏度），读取 thermal_zone，失败返回 -1
double socTempCelsius();

QString formatUptime(double seconds);

// 根文件系统剩余/总容量（GB 字符串），失败返回 "--"
QString diskFreeText();
QString diskTotalText();

} // namespace SysInfo

#endif // SYSINFO_H
