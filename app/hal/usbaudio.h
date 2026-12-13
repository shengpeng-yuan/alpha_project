#ifndef USBAUDIO_H
#define USBAUDIO_H

#include <QString>

// USB 声卡（UAC1）状态与控制，实际配置由 usb_audio.sh 完成
namespace UsbAudio {

QString scriptPath();
bool setEnabled(bool enabled);
bool isEnabled();
bool canDisableSafely();
QString stateText();
QString formatText();

} // namespace UsbAudio

#endif // USBAUDIO_H
