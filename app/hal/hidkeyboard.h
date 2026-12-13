#ifndef HIDKEYBOARD_H
#define HIDKEYBOARD_H

#include <QString>
#include <QtGlobal>

// 通过 configfs HID gadget（/dev/hidg0）把屏幕按键发送到 USB 主机
namespace HidKeyboard {

QString devicePath();

bool devicePresent();
bool gadgetEnabled();
bool hostConnected();

QString stateText();

// modifier 为 HID 修饰键位掩码，usage 为 HID 键盘用量码；发送按下+释放
bool tap(quint8 modifier, quint8 usage);

// 仅发送修饰键按下（保持按住，供 Shift+字母 等组合使用）
bool pressModifiers(quint8 modifier);

// 松开所有按键
bool releaseAll();

// 多媒体控制设备（Consumer Control），用于电脑音量加减/静音
QString consumerDevicePath();
bool consumerTap(quint8 usage);

} // namespace HidKeyboard

#endif // HIDKEYBOARD_H
