#!/bin/bash
# 在虚拟机上交叉编译 Qt 应用
set -e

export PATH=/usr/local/arm/gcc-linaro-4.9.4-2017.01-x86_64_arm-linux-gnueabihf/bin:$PATH

QT_DIR=/home/alientek/qt5.12.9/qt-everywhere-src-5.12.9/arm-qt
PROJ_DIR=/home/alientek/Desktop/alpha_project

cd "$PROJ_DIR/app"
mkdir -p build
cd build

"$QT_DIR/bin/qmake" ../alpha_terminal.pro
make -j4

echo "--- build result ---"
file "$PROJ_DIR/app/build/alpha_terminal"

echo "--- build usb_f_uac1 kernel module ---"
KERNEL_DIR=/home/alientek/alpha/alientek-alpha/kernel-alientek
UTS_RELEASE="$KERNEL_DIR/include/generated/utsrelease.h"
if ! grep -q '4.1.15-g3dc0a4b' "$UTS_RELEASE"; then
    cp -a "$UTS_RELEASE" "$UTS_RELEASE.bak"
    echo '#define UTS_RELEASE "4.1.15-g3dc0a4b"' > "$UTS_RELEASE"
fi
make -C "$KERNEL_DIR" M="$PROJ_DIR/driver/uac1" \
    ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules
ls -l "$PROJ_DIR/driver/uac1/usb_f_uac1.ko"
strings "$PROJ_DIR/driver/uac1/usb_f_uac1.ko" | grep -m1 vermagic || true

echo "--- build usb_f_hid kernel module ---"
make -C "$KERNEL_DIR" M="$PROJ_DIR/driver/hid" \
    ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- modules
ls -l "$PROJ_DIR/driver/hid/usb_f_hid.ko"
strings "$PROJ_DIR/driver/hid/usb_f_hid.ko" | grep -m1 vermagic || true
