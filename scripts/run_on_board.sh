#!/bin/sh
# 开发板运行脚本：自动识别触摸设备并启动 Qt 应用
APP_DIR=/root/alpha_terminal

# SSH 非登录 shell 的 PATH 可能没有 /sbin，insmod/lsmod 会找不到
export PATH=/sbin:/usr/sbin:/bin:/usr/bin:$PATH

export QT_QPA_PLATFORM=linuxfb:fb=/dev/fb0
export QT_QPA_PLATFORM_PLUGIN_PATH=/usr/lib/plugins/platforms
export QT_QPA_GENERIC_PLUGINS=evdevtouch:/dev/input/event1
export QT_QPA_FONTDIR=/usr/share/fonts/ttf
export TZ=CST-8

# 根据 input 设备名自动找触摸屏
for ev in /dev/input/event*; do
    name=$(cat "/sys/class/input/$(basename "$ev")/device/name" 2>/dev/null)
    case "$name" in
        *[Ff][Tt]5*|*[Gg]oodix*|*[Tt]ouch*)
            export QT_QPA_GENERIC_PLUGINS="evdevtouch:$ev"
            echo "touch device: $ev ($name)"
            break
            ;;
    esac
done

# 关闭控制台光标闪烁对 framebuffer 的干扰
echo 0 > /sys/class/graphics/fbcon/cursor_blink 2>/dev/null

# 按配置决定是否开机自动建立 USB 声卡
if [ -x "$APP_DIR/usb_audio.sh" ]; then
    "$APP_DIR/usb_audio.sh" autostart >/dev/null 2>&1
fi

exec "$APP_DIR/alpha_terminal"
