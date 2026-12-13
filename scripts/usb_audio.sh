#!/bin/sh
# USB 声卡（UAC1）管理脚本
# 用法: usb_audio.sh enable|disable|autostart|status
APP_DIR=/root/alpha_terminal
KREL=$(uname -r)
CFG="$APP_DIR/config/uac.conf"
G=/sys/kernel/config/usb_gadget/alpha_audio
UDC=ci_hdrc.0

ensure_cfg() {
    if [ ! -f "$CFG" ]; then
        mkdir -p "$APP_DIR/config"
        {
            echo "ENABLED=1"
            echo "RATE=48000"
            echo "CHANNELS=2"
        } > "$CFG"
    fi
}

set_enabled() {
    ensure_cfg
    sed -i "s/^ENABLED=.*/ENABLED=$1/" "$CFG"
}

load_modules() {
    [ -d /sys/module/configfs ] || /sbin/insmod "/lib/modules/$KREL/kernel/fs/configfs/configfs.ko" 2>/dev/null
    [ -d /sys/module/libcomposite ] || /sbin/insmod "/lib/modules/$KREL/kernel/drivers/usb/gadget/libcomposite.ko" 2>/dev/null
    [ -d /sys/module/usb_f_uac1 ] || /sbin/insmod "$APP_DIR/usb_f_uac1.ko" 2>/dev/null
    /bin/mount -t configfs none /sys/kernel/config 2>/dev/null
}

setup_gadget() {
    load_modules
    if [ ! -d "$G" ]; then
        mkdir -p "$G"
        echo 0x1d6b > "$G/idVendor"
        echo 0x0104 > "$G/idProduct"
        mkdir -p "$G/strings/0x409"
        echo Alpha > "$G/strings/0x409/manufacturer"
        echo "Alpha USB Audio" > "$G/strings/0x409/product"
        echo 12345678 > "$G/strings/0x409/serialnumber"
        mkdir -p "$G/configs/c.1/strings/0x409"
        echo UAC1 > "$G/configs/c.1/strings/0x409/configuration"
        mkdir -p "$G/functions/uac1.0"
        ln -s "$G/functions/uac1.0" "$G/configs/c.1/" 2>/dev/null
    fi
}

bind_udc() {
    [ -e "/sys/class/udc/$UDC" ] || return 1
    [ -n "$(cat "$G/UDC" 2>/dev/null)" ] && return 0
    echo "$UDC" > "$G/UDC"
}

unbind_udc() {
    [ -e "$G/UDC" ] && echo "" > "$G/UDC" 2>/dev/null
}

case "$1" in
    enable)
        setup_gadget
        if bind_udc; then set_enabled 1; exit 0; fi
        exit 1
        ;;
    disable)
        unbind_udc
        set_enabled 0
        ;;
    autostart)
        ensure_cfg
        . "$CFG"
        if [ "$ENABLED" = "1" ]; then
            setup_gadget
            bind_udc
        fi
        ;;
    status)
        bound=$(cat "$G/UDC" 2>/dev/null)
        state=$(cat "/sys/class/udc/$UDC/state" 2>/dev/null)
        if [ -n "$bound" ]; then
            echo "enabled:$state"
        else
            echo "disabled"
        fi
        ;;
    *)
        echo "usage: $0 enable|disable|autostart|status"
        exit 2
        ;;
esac
