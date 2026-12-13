#ifndef SDCARD_H
#define SDCARD_H

#include <QString>

// 自动查找 SD 卡分区并挂载，返回挂载点；失败返回空字符串。
namespace SdCard {

QString mountPoint();

} // namespace SdCard

#endif // SDCARD_H
