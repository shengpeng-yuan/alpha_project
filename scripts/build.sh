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
