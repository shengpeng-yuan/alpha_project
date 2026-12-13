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
    [ -d /sys/module/usb_f_hid ] || /sbin/insmod "$APP_DIR/usb_f_hid.ko" 2>/dev/null
    /bin/mount -t configfs none /sys/kernel/config 2>/dev/null
}

write_hid_report_desc() {
    printf '\005\001\011\006\241\001\005\007\031\340\051\347\025\000\045\001\165\001\225\010\201\002\225\001\165\010\201\001\225\005\165\001\005\010\031\001\051\005\221\002\225\001\165\003\221\001\225\006\165\010\025\000\045\145\005\007\031\000\051\145\201\000\300' \
        > "$G/functions/hid.usb0/report_desc"
}

write_consumer_report_desc() {
    printf '\005\014\011\001\241\001\025\000\046\377\003\031\000\052\377\003\165\020\225\001\201\000\300' \
        > "$G/functions/hid.usb1/report_desc"
}

# ensure_hid <实例名> <protocol> <subclass> <report_length> <描述符生成函数>
# 已存在但属性不匹配时重建（configfs 只允许在未 link 时修改属性）
ensure_hid() {
    name=$1; proto=$2; sub=$3; len=$4; desc_fn=$5
    d="$G/functions/$name"
    if [ -d "$d" ]; then
        if [ "$(cat "$d/protocol" 2>/dev/null)" != "$proto" ] \
            || [ "$(cat "$d/subclass" 2>/dev/null)" != "$sub" ] \
            || [ "$(cat "$d/report_length" 2>/dev/null)" != "$len" ]; then
            rm -f "$G/configs/c.1/$name"
            rmdir "$d" 2>/dev/null
        fi
    fi
    if [ ! -d "$d" ]; then
        mkdir -p "$d"
        echo "$proto" > "$d/protocol"
        echo "$sub" > "$d/subclass"
        echo "$len" > "$d/report_length"
        $desc_fn
    fi
    [ -s "$d/report_desc" ] || $desc_fn
    [ -L "$G/configs/c.1/$name" ] || ln -s "$d" "$G/configs/c.1/" 2>/dev/null
}

setup_gadget() {
    load_modules
    if [ ! -d "$G" ]; then
        mkdir -p "$G"
        echo 0x1d6b > "$G/idVendor"
        echo 0x0104 > "$G/idProduct"
        mkdir -p "$G/strings/0x409"
        echo Alpha > "$G/strings/0x409/manufacturer"
        echo "Alpha USB Audio+Keyboard" > "$G/strings/0x409/product"
        echo ALPHA-UAC1-HID-A > "$G/strings/0x409/serialnumber"
        mkdir -p "$G/configs/c.1/strings/0x409"
        echo UAC1 > "$G/configs/c.1/strings/0x409/configuration"
    fi

    # 固定更新产品/序列号：序列号变化会让 Windows 重新读取复合设备描述符，
    # 避免旧的音频设备缓存导致声卡不识别
    if [ -d "$G/strings/0x409" ]; then
        echo "Alpha USB Audio+Keyboard" > "$G/strings/0x409/product"
        echo ALPHA-UAC1-HID-A > "$G/strings/0x409/serialnumber"
    fi

    # UAC1 声卡功能
    if [ ! -d "$G/functions/uac1.0" ]; then
        mkdir -p "$G/functions/uac1.0"
    fi
    [ -L "$G/configs/c.1/uac1.0" ] || ln -s "$G/functions/uac1.0" "$G/configs/c.1/" 2>/dev/null

    # HID 键盘：通用 HID（0/0）在 Windows 复合设备上兼容性更好
    ensure_hid hid.usb0 0 0 8 write_hid_report_desc

    # HID 多媒体控制（Consumer Control）：16 位 Usage 报告，用于电脑音量/静音
    ensure_hid hid.usb1 0 0 2 write_consumer_report_desc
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
        # 先解绑再重新绑定，确保新增的 HID 功能也会生效
        unbind_udc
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
