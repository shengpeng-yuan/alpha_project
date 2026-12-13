# Alpha 智能终端 —— 项目接手指南

> 面向刚加入项目的同学。按本指南从零搭好环境、跑通一遍「改代码 → 编译 → 部署 → 验证 → 提交」，
> 再读完「架构」和「关键子系统」两章，就可以独立接需求了。
> 文档中的路径/账号与当前开发机、编译虚拟机、开发板保持一致。

---

## 0. 五分钟跑通（TL;DR）

前提：已拿到开发板、已连好屏幕/触摸、板子已接入和电脑同一个路由器，编译虚拟机可用。

```powershell
# 1) 本地(Windows) -> 编译虚拟机 同步 + 交叉编译
python scripts/sync_to_vm.py --build

# 2) 虚拟机 -> 开发板 部署并启动
python scripts/deploy_to_board.py --board-ip 192.168.0.112 --run

# 3) 看日志
ssh root@192.168.0.112 "tail -f /tmp/alpha_terminal.log"
```

改动只在 `app/` 下时，第 1 步会顺带重编内核模块（很快）；只改内核模块时也走同一条命令。

| 角色 | 地址 | 账号 / 密码 | 用途 |
| --- | --- | --- | --- |
| 开发板 | 192.168.0.112（DHCP，可能变化） | root / 123456 | 运行目标 |
| 编译虚拟机 | `vm.alpha`（SSH 别名） | alientek / 123456 | 交叉编译 Qt 与内核模块 |
| 本地开发机 | Windows，仓库 `d:\WorkBench\alpha_project` | — | 写代码、跑部署脚本 |

> 密码目前硬编码在 [scripts/sync_to_vm.py](../scripts/sync_to_vm.py) 和
> [scripts/deploy_to_board.py](../scripts/deploy_to_board.py) 里，属于内网实验环境，勿外传。

---

## 1. 项目是什么

在正点原子 **i.MX6ULL Alpha** 开发板上，用 **Qt Widgets** 写一个覆盖板载外设的桌面终端：

| 页面 | 功能 |
| --- | --- |
| 仪表盘 | 时间、环境光、姿态、存储、网络、SoC 温度、运行时长 |
| 传感器 | AP3216C 环境光 + ICM20608 六轴，实时曲线 |
| 媒体 | 内置音频、SD 卡浏览播放、USB 声卡开关、控制电脑音量 |
| 外设 | LED、蜂鸣器、背光、RTC、板载按键自检 |
| 键盘 | 屏幕键盘，通过 USB HID 把按键实时输入到电脑 |
| 天气 | wttr.in 数据，矢量图标 + 未来三天卡片 + 温度/降雨曲线 |
| 网络 | WiFi 扫描/连接、HTTP 对时 |

同时板子还能当电脑的 **USB 声卡 + USB 键盘**（UAC1 + HID 复合设备），以及通过
**nginx 提供 HTTP 状态页**。

### 里程碑（git 历史即需求清单）

```
e4726d1 M12: 修正主机音量到 WM8960 的衰减曲线
58e659a M12: 修复 UAC1 在复合设备中无声的问题
2b9dd96 M12: UAC1 主机音量/静音同步到 WM8960 mixer
1ff01e4 M11: 天气页改为可视化界面，增强电脑音量按键
6475ebd M10: 天气页面、电脑音量控制、统一播放音量
d3a2581 M9: 修复复合 HID 后声卡不被识别
73e2bcf M9: 修饰键改为按下后超时自动松开
01a30d4 M9: 启用 USB 时重新绑定 gadget
53b3694 M9: 屏幕键盘通过 USB HID 输出到电脑
a8e0167 M8: 板端 HTTP 状态页（nginx + 2 秒刷新）
2d1c2c7 M7: 新增网络页（WiFi 扫描/连接 + 网络对时）
0a17007 M6: 修复拔插 OTG 后重新启用卡死
813442c M6: 修复拔插 OTG 后系统卡死
0912fc1 M6: 修复 UDC 解绑后 PCM 泄漏，重排 USB 声卡页面布局
35ca385 M6: 修复 USB 声卡停用卡死
bc34248 M6: USB 声卡 UAC1 自动加载与配置项
60b6196 M5: 修复 SD 卡检测与挂载
44994ed M5: 修复喇叭无声，支持 SD 卡浏览与播放
b3a9b01 M5: 媒体页与 WM8960 音频播放
8f8c6da M3: 接入 AP3216C 与 ICM20608，新增传感器实时曲线页
d50737f M2: 新增外设自检页（LED/蜂鸣器/背光/RTC/按键）
e863a34 M1: 搭建 Qt 仪表盘骨架与上板部署链路
```

### 约定

- **每完成一个功能就提交一次**，commit message 以 `Mx: 简述` 开头（M = milestone）。
- 不在板子上直接改代码；所有改动进 git，通过脚本部署。
- 板端日志统一写 `/tmp/alpha_terminal.log`。

---

## 2. 硬件与软件环境

### 2.1 开发板

| 项目 | 说明 |
| --- | --- |
| SoC | i.MX6ULL（Cortex-A7 单核） |
| 内存 | 512 MB DDR3（`free` 显示 total ≈ 495 MiB） |
| 存储 | 8 GB eMMC，根分区约 7 GB，剩余约 6 GB |
| 屏幕 | 1024x600，16bpp，`/dev/fb0` |
| 触摸 | goodix 电容屏，`/dev/input/event1`（运行时脚本会自动探测） |
| 音频 | WM8960 codec：板载喇叭 + 耳机口，ALSA card 0 |
| WiFi | RTL8188EUS，`wlan0` |
| 有线 | `eth0` / `eth1`（默认路由走 `eth1`），DHCP |
| OTG | `ci_hdrc.0`，用于 UAC1 + HID 复合设备 |

### 2.2 软件版本

| 项目 | 版本 / 路径 |
| --- | --- |
| 板端系统 | Freescale i.MX Release Distro 4.1.15-2.1.0（出厂系统） |
| 内核 | `4.1.15-g3dc0a4b`（模块 vermagic 必须匹配） |
| Qt | 5.12.9（Widgets + Charts + Network） |
| 交叉工具链 | `/usr/local/arm/gcc-linaro-4.9.4-2017.01-x86_64_arm-linux-gnueabihf` |
| Qt 安装目录（虚拟机） | `/home/alientek/qt5.12.9/qt-everywhere-src-5.12.9/arm-qt` |
| 内核源码（虚拟机） | `/home/alientek/alpha/alientek-alpha/kernel-alientek` |
| 虚拟机项目目录 | `/home/alientek/Desktop/alpha_project` |
| 板端程序目录 | `/root/alpha_terminal` |

---

## 3. 仓库结构

```
alpha_project/
├── app/                          # Qt 应用
│   ├── alpha_terminal.pro        # qmake 工程（新增文件要同步加进来）
│   ├── main.cpp                  # 入口：字体、QSS、命令行自检
│   ├── mainwindow.{h,cpp}        # 顶部状态栏 + 7 页 QStackedWidget + 底部导航
│   ├── hal/                      # 硬件抽象层（只碰设备节点/命令行）
│   │   ├── sysinfo.*             # IPv4、uptime、SoC 温度、磁盘
│   │   ├── led.*                 # /sys/class/leds（sys-led / beep）
│   │   ├── backlight.*           # 背光亮度
│   │   ├── rtc.*                 # /dev/rtc0
│   │   ├── keywatcher.*          # 板载按键 input 事件
│   │   ├── ap3216c.*             # 环境光（misc + ioctl）
│   │   ├── icm20608.*            # 六轴（GPIO 软件 SPI）
│   │   ├── sensorhub.*           # 统一轮询 + 广播
│   │   ├── audioplayer.*         # aplay / gst-launch / amixer
│   │   ├── sdcard.*              # SD 卡探测与挂载
│   │   ├── usbaudio.*            # USB 声卡状态与控制（调用脚本）
│   │   ├── wifimanager.*         # wpa_supplicant + udhcpc
│   │   ├── statusserver.*        # 写 /run/alpha_www 状态页
│   │   └── hidkeyboard.*         # /dev/hidg0、/dev/hidg1
│   ├── pages/                    # 7 个页面
│   └── assets/sounds/            # 提示音 wav
├── driver/
│   ├── uac1/                     # USB 音频功能驱动（usb_f_uac1.ko 源码）
│   └── hid/                      # USB HID 功能驱动（usb_f_hid.ko 源码）
├── scripts/
│   ├── build.sh                  # 虚拟机内：交叉编译 Qt + 两个内核模块
│   ├── sync_to_vm.py             # 本地 -> 虚拟机 同步（可选 --build）
│   ├── deploy_to_board.py        # 虚拟机 -> 开发板 部署（可选 --run）
│   ├── run_on_board.sh           # 板端启动脚本（环境变量 + 触摸探测）
│   ├── usb_audio.sh              # 板端 USB gadget 管理（enable/disable/...）
│   └── capture_fb.py             # 抓 framebuffer 成 PNG，便于远程看界面
└── docs/ONBOARDING.md            # 本文档
```

> `app/build/`、`*.ko`、`*.o` 等构建产物已在 `.gitignore` 中忽略。

---

## 4. 从零搭建开发环境

### 4.1 编译虚拟机

1. 安装交叉工具链到 `/usr/local/arm/gcc-linaro-4.9.4-2017.01-x86_64_arm-linux-gnueabihf`，
   并确认 `arm-linux-gnueabihf-gcc -v` 可用。
2. 准备 Qt 5.12.9 的 arm 交叉编译产物（`.../arm-qt`，含 qmake、Charts、Network）。
3. 准备内核源码（`/home/alientek/alpha/alientek-alpha/kernel-alientek`），
   已包含 `include/generated/` 与 `Module.symvers`，否则模块无法编译。
4. `/home/alientek/Desktop/alpha_project` 是**工作副本**（不含 `.git`），由
   `sync_to_vm.py` 从 Windows 覆盖同步。

### 4.2 SSH 免交互

所有脚本用 `paramiko` 走密码登录，不依赖本机 SSH 配置：

- `vm.alpha` 需要在 Windows 的 `hosts` 或 DNS 中解析到虚拟机 IP；
- 板子是 dropbear 2015，只支持 `ssh-rsa` + `diffie-hellman-group14-sha1`，
  脚本里已针对新版 paramiko 做了兼容处理（见 [deploy_to_board.py](../scripts/deploy_to_board.py) 顶部）。

### 4.3 常见环境坑

| 现象 | 原因 | 处理 |
| --- | --- | --- |
| 模块 insmod 报 `invalid module format` | 内核 `UTS_RELEASE` 与板子不一致 | [build.sh](../scripts/build.sh) 会把 `include/generated/utsrelease.h` 强制改为 `4.1.15-g3dc0a4b` 再编译 |
| 部署后板子没变化 | 只同步了虚拟机、没重新部署 | 先 `sync_to_vm.py --build`，再 `deploy_to_board.py` |
| 板子 IP 变了 | DHCP 租约变化 | 用路由器管理页或板子仪表盘的「网络」卡片确认；建议在路由器上给板子做静态绑定 |

---

## 5. 日常开发流程

### 5.1 改代码 → 同步 → 编译

```powershell
python scripts/sync_to_vm.py            # 只同步
python scripts/sync_to_vm.py --build    # 同步并交叉编译
```

`build.sh` 做了三件事：

1. `qmake ../alpha_terminal.pro && make -j4` → `app/build/alpha_terminal`
2. 编译 `driver/uac1` → `usb_f_uac1.ko`
3. 编译 `driver/hid` → `usb_f_hid.ko`

### 5.2 部署到板子

```powershell
python scripts/deploy_to_board.py --board-ip 192.168.0.112          # 只部署
python scripts/deploy_to_board.py --board-ip 192.168.0.112 --run    # 部署并启动
```

部署脚本会：停掉旧进程 → 上传 `alpha_terminal`、两个 `.ko`、两个 `.sh`、提示音 →
校验字节数 → 可选启动。板端目录：`/root/alpha_terminal/`。

### 5.3 板端手动运行 / 调试

```sh
ssh root@192.168.0.112
pkill alpha_terminal                          # 先停掉开机自启的实例，避免抢屏幕
/root/alpha_terminal/run_on_board.sh          # 前台运行，Ctrl+C 退出
tail -f /tmp/alpha_terminal.log               # 开机自启时的日志
```

`run_on_board.sh` 负责：设置 `QT_QPA_PLATFORM=linuxfb`、字体目录、`TZ=CST-8`、
自动探测触摸 event、关光标闪烁、按 `config/uac.conf` 决定是否自动建立 USB gadget。

### 5.4 提交

```powershell
git add app/pages/xxx.cpp
git commit -m "M13: 新增 xxx 功能" -m "说明为什么这么改"
```

提交前自测：应用能启动、目标页面能用、`dmesg` 无新增报错。

---

## 6. 应用架构

### 6.1 启动流程（[app/main.cpp](../app/main.cpp)）

1. 强制 locale 为 UTF-8（板子系统是 POSIX，否则中文文件名乱码）。
2. 命令行自检模式（不需要图形界面）：
   - `--sd-test`：打印 SD 挂载点和前 10 个条目
   - `--sensor-test`：各读 5 次环境光/六轴
   - `--audio-test [wav]`：播放提示音后退出
3. 正常启动：设置字体（优先 `SourceHanSansCN`）、加载全局 QSS、创建 `MainWindow`。

### 6.2 主窗口（[app/mainwindow.cpp](../app/mainwindow.cpp)）

- 顶部 56px 状态栏（标题 + 每秒刷新的时钟）
- 中间 `QStackedWidget`：仪表盘/传感器/媒体/外设/键盘/天气/网络
- 底部 84px 导航按钮；键盘 `1`~`7` 切页，`Esc` 退出
- 同时创建 `SensorHub`（全局唯一轮询器）和 `StatusServer`（状态页发布）

### 6.3 数据流

```
AP3216C/ICM20608 ──> SensorHub(定时轮询) ──信号──> DashboardPage / SensorPage
                                        └──> StatusServer ──每2秒──> /run/alpha_www/status.{html,json}
                                                                     └─ 软链到 nginx 站点目录
```

新增页面时：在 `mainwindow.cpp` 里 `addWidget`、加导航按钮、更新 `alpha_terminal.pro` 的
`SOURCES/HEADERS`。

---

## 7. 关键子系统

### 7.1 显示与触摸

- 平台插件：`linuxfb:fb=/dev/fb0`；Qt 平台插件目录 `/usr/lib/plugins/platforms`。
- 触摸：`QT_QPA_GENERIC_PLUGINS=evdevtouch:<event>`，启动脚本按设备名匹配
  `FT5/Goodix/Touch` 自动选择。
- 出厂系统自带 Qt 演示程序 `/opt/QDesktop` 会抢屏幕，`/etc/rc.local` 里已注释掉，
  并在启动我们程序前 `killall psplash`。
- 远程看界面：`python scripts/capture_fb.py` 抓 framebuffer 生成 PNG。

### 7.2 音频（WM8960）

ALSA card 0 的关键控件（`amixer -c 0 controls`）：

| 控件 | 范围 | 说明 |
| --- | --- | --- |
| `Playback Volume` | 0~255（0.5 dB/档，255=0 dB） | DAC 数字音量 |
| `Speaker Playback Volume` | 0~127（1 dB/档，127=0 dB） | 板载喇叭 |
| `Headphone Playback Volume` | 0~127（1 dB/档，127=0 dB） | 耳机 |
| `Speaker AC Volume` / `Speaker DC Volume` | 0~5 | 喇叭功放使能（出厂是 0=关闭） |
| `Left/Right Output Mixer PCM Playback Switch` | on/off | PCM 通路 |

[app/hal/audioplayer.cpp](../app/hal/audioplayer.cpp)：

- 构造时打开功放、打开 PCM 通路、音量设 100%；
- `play()`：wav 用 `aplay -D plughw:0,0`，其他格式交给 `gst-launch-1.0 playbin`；
- `setVolume(percent)`：`amixer sset Speaker|Headphone|Playback <n>% unmute`。

> 注意：USB 声卡启用时，gadget 会独占 `/dev/snd/pcmC0D0p`，此时板子本地播放会失败，
> 这是当前架构的已知限制（见第 10 章）。

### 7.3 USB 复合设备（UAC1 声卡 + HID 键盘）

#### 组成

- configfs gadget：`/sys/kernel/config/usb_gadget/alpha_audio`，UDC `ci_hdrc.0`
- 功能：`uac1.0`（[driver/uac1](../driver/uac1)）、`hid.usb0`（8 字节键盘）、
  `hid.usb1`（2 字节 Consumer Control）
- VID/PID：`0x1d6b/0x0104`，产品名 `Alpha USB Audio+Keyboard`，序列号 `ALPHA-UAC1-HID-A`
- 板端脚本：[scripts/usb_audio.sh](../scripts/usb_audio.sh)
  - `enable`：先解绑 UDC，重建 gadget，再绑定（**新增功能必须解绑重绑才生效**）
  - `disable`：解绑 UDC，并把 `config/uac.conf` 的 `ENABLED` 置 0
  - `autostart`：开机时按配置自动建立
  - `status`：输出 `enabled:<udc state>` 或 `disabled`

#### UAC1 驱动要点（[driver/uac1/f_uac1.c](../driver/uac1/f_uac1.c)、[u_uac1.c](../driver/uac1/u_uac1.c)）

- 不是标准 `u_audio` 新框架，而是老式实现：直接打开
  `/dev/snd/pcmC0D0p`、`/dev/snd/controlC0`，把 USB 收到的 PCM 写进 WM8960。
- 主机音量/静音（Feature Unit `SET_CUR`）到达时：
  - 数值缓存在 `con->data[]` 供 `GET_CUR/MIN/MAX/RES` 回读；
  - 通过工作队列（`schedule_work`）借已打开的 control 句柄调
    `SNDRV_CTL_IOCTL_ELEM_WRITE`，把衰减量按 1 dB/档写到
    `Speaker/Headphone Playback Volume`；静音或音量拉到最低时写 0。
  - **不能在 USB 完成回调里直接写 mixer**：那里是原子上下文，且
    `snd_ctl_elem_write` 未导出、调用会睡眠。
- `f_audio_set_alt` 必须与 `as_interface_alt_1_desc.bInterfaceNumber` 比较：
  复合设备里 AS 接口号由链接顺序动态分配（可能是 3），硬编码 1 会导致主机切 alt=1
  时音频端点不使能、**完全无声**（M12 踩过）。
- 拔线时 `f_audio_disable` 必须保持空实现：它可能在自旋锁上下文被调用，不能睡眠；
  资源统一在 `f_audio_unbind`（进程上下文）里释放。
- 缓冲区所有权：`copy_buf` 入队后必须置空，`req_list` 统一管理请求，
  否则重绑定时会 double free/UAF（表现为卡死）。

#### HID 键盘（[app/hal/hidkeyboard.cpp](../app/hal/hidkeyboard.cpp)）

- `/dev/hidg0`：8 字节标准键盘报告（修饰键 + 6 个用量码）；
- `/dev/hidg1`：2 字节 Consumer Control（音量 `0xE9/0xEA`、静音 `0xE2`）；
- 写入用 `O_NONBLOCK` + `QElapsedTimer` 重试；`tap()` 按下 ~12ms 后释放，
  `consumerTap()` 按下 ~40ms；
- 修饰键（Shift/Ctrl/Alt）是「粘滞」的：点击即按下，600ms 无操作自动全部松开。

#### 已踩过的坑（改动 USB 相关代码前必读）

1. **Windows 缓存**：VID/PID/序列号不变时，Windows 会复用旧的复合设备描述符。
   改描述符后必须改序列号（如 `ALPHA-UAC1-HID-A` → `-B`）。
2. **gadget 已绑定后新增 function 不生效**：`enable` 必须先 `unbind_udc`。
3. **接口号动态分配**：不要硬编码接口号（见上）。
4. **音量曲线**：Speaker/Headphone 是 1 dB/档，按百分比线性写会掉得极快，
   必须按 dB 衰减换算。
5. `/sys/class/udc/ci_hdrc.0/state` 在旧内核上有时滞后（显示 `addressed`），
   判断设备是否真的工作可以看 `dmesg` 是否有 `hidg: in req complete status=0`，
   或看 `/proc/asound/card0/pcm0p/sub0/status` 是否 `RUNNING`。

### 7.4 传感器

- **AP3216C**：出厂内核以 misc 设备 + ioctl 提供数据，用户态直接 `read()` 结构体。
- **ICM20608**：出厂设备树把 ECSPI3 片选配成了 GPIO，内核 SPI 控制器无法选中芯片，
  所以 [icm20608.cpp](../app/hal/icm20608.cpp) 用 `/dev/mem` 直接操作 IOMUX/GPIO
  模拟 SPI 时序（CS/SCLK/MOSI/MISO）。读到的原始值换算成 °/s、g、°C 和 Pitch/Roll。
- `SensorHub` 统一 100ms 轮询并 `lightUpdated/imuUpdated` 广播，页面只订阅信号；
  传感器无效时页面显示 `--`，不影响其他功能。

### 7.5 SD 卡

- 逻辑在 [app/hal/sdcard.cpp](../app/hal/sdcard.cpp)：遍历 `mmcblk0..3`，
  跳过根文件系统所在块设备；已挂载则复用挂载点，否则挂到 `/mnt/sdcard`。
- FAT32 用 `mount -t vfat -o iocharset=utf8`，避免中文文件名乱码；失败再尝试自动识别。
- 媒体页「SD 卡」页签可浏览目录、双击播放；支持 wav 与 GStreamer 能解的各种格式。

### 7.6 WiFi 与网络

- 出厂系统里 connman 会托管 WiFi，和本程序冲突，所以
  [wifimanager.cpp](../app/hal/wifimanager.cpp) 先 `connmanctl disable wifi`。
- 扫描：`iwlist wlan0 scan`（失败回退 `wpa_cli scan_results`）；
  连接：写 `config/wifi.conf` → 启动 `wpa_supplicant -c config/wifi.conf -Dwext` →
  `wpa_cli` 轮询状态 → 连上后 `udhcpc` 取 IP。
- 网络页「网络对时」：请求 `http://www.baidu.com/` 读响应头 `Date`，
  用 `date -s` 设置系统时间，再 `hwclock -w -u` 写入 RTC。
- 板子默认路由走 `eth1`；WiFi 与有线同时存在时注意路由优先级。

### 7.7 天气

- 数据源 `http://wttr.in/<城市>?format=j1`（JSON），12 秒超时。
- 城市选择持久化在 `config/weather.ini` 的 `[General] city`（`QSettings`）。
- UI 全部矢量绘制：`WeatherIconWidget` 按天气码画晴/多云/阴/雾/雨/雪/雷；
  `DayCard` 是可点击的三天预报卡片；`QChartView` 双 Y 轴画温度和降雨。

### 7.8 HTTP 状态页

- [statusserver.cpp](../app/hal/statusserver.cpp) 每 2 秒生成：
  - `/run/alpha_www/status.html`（自刷新页面）
  - `/run/alpha_www/status.json`（给程序用）
  - `/run/alpha_www/index.html`（跳转）
- 在 `/var/www/localhost/html/` 下建同名软链，由板载 nginx 提供；
  浏览器访问 `http://<板子IP>/status.html`。

---

## 8. 板端系统改动清单（不在 git 里，重装系统必须重做）

| 位置 | 内容 | 作用 |
| --- | --- | --- |
| `/etc/rc.local` | `killall psplash; sleep 1; /root/alpha_terminal/run_on_board.sh >/tmp/alpha_terminal.log 2>&1 &` | 开机自启；同时注释掉 `/opt/QDesktop`（出厂演示程序） |
| `/root/alpha_terminal/` | `alpha_terminal`、两个 `.ko`、两个 `.sh`、`assets/`、`config/` | 程序与资源 |
| `/var/www/localhost/html/` | `status.html`、`status.json`、`index.html` 软链到 `/run/alpha_www` | 状态页 |
| `/etc/wpa_supplicant.conf` | 出厂自带的无线配置（本程序不用它，改用 `config/wifi.conf`） | 仅供参考 |
| nginx | 出厂自带，开机启动 | 状态页服务 |
| `/etc/network/interfaces` | `eth0/eth1/wlan0` 均 DHCP | 网络 |

> `rc.local` 里的 `echo 30000 > /proc/sys/vm/min_free_kbytes` 是出厂保留项，别删。

---

## 9. 调试手册

### 9.1 日志与进程

```sh
tail -f /tmp/alpha_terminal.log        # 应用日志
dmesg | tail -30                       # 内核日志（USB 枚举、音频错误）
ps | grep alpha_terminal               # 是否在跑
```

### 9.2 音频

```sh
amixer -c 0 controls                                    # 所有控件
amixer -c 0 cget name='Speaker Playback Volume'         # 查值
amixer -c 0 sset Speaker 100% unmute                    # 设值
cat /proc/asound/card0/pcm0p/sub0/status                # PREPARED/RUNNING/XRUN
/root/alpha_terminal/alpha_terminal --audio-test        # 播提示音自检
```

### 9.3 USB gadget

```sh
/root/alpha_terminal/usb_audio.sh status
cat /sys/class/udc/ci_hdrc.0/state
ls -l /dev/hidg*                        # hidg0/hidg1 是否存在
cat /sys/kernel/config/usb_gadget/alpha_audio/UDC
lsmod | grep -E 'uac1|hid|composite'
```

### 9.4 传感器 / SD

```sh
/root/alpha_terminal/alpha_terminal --sensor-test
/root/alpha_terminal/alpha_terminal --sd-test
cat /proc/mounts | grep sdcard
```

### 9.5 远程抓屏

```powershell
python scripts/capture_fb.py            # 生成 screen*.png（已在 .gitignore）
```

---

## 10. 常见故障排查

| 现象 | 排查 | 处理 |
| --- | --- | --- |
| 开机黑屏/白屏，和出厂程序抢屏 | `ps \| grep QDesktop` | 确认 `rc.local` 已注释 QDesktop；`killall psplash` |
| 触摸无反应 | `cat /sys/class/input/event1/device/name` | 名称不在匹配规则里时，改 `run_on_board.sh` 的 case |
| 喇叭无声 | `amixer` 看 Speaker AC/DC 是否 5、Mixer PCM 是否 on | 重新执行 `sset` 或重启应用（构造时会打开功放） |
| 插耳机只有一边有声 | 确认 Headphone 左右声道值一致 | `amixer sset Headphone 100% unmute` |
| SD 卡不挂载 | `ls /dev/mmcblk*`、`cat /proc/mounts` | 确认卡是 FAT32；必要时手动 `mount -t vfat -o iocharset=utf8` |
| 电脑识别不到声卡 | 看 `dmesg` 是否有枚举日志；设备管理器是否报错 | 改序列号强制 Windows 重读；`usb_audio.sh enable` |
| 有 OSD 但音量条不动（其他音箱） | 换其他输出设备测试 | 该项目只负责把按键送给 Windows；音箱不支持软件音量时 Windows 也改不动 |
| USB 声卡完全无声 | `cat /proc/asound/.../status` 是否 RUNNING；`dmesg` 有无 `Playback error` | 检查 AS 接口号判断是否正确（见 7.3） |
| 启用/停用 USB 后卡死 | `dmesg` 是否 double free/Oops | 检查 `copy_buf` 所有权、`req_list` 释放、`f_audio_disable` 是否为空实现 |
| 调音量突然无声 | 读 mixer 值是否为 0 | 检查音量映射是否按 dB 换算（见 7.3） |
| 拔 OTG 后本地播放失败 | gadget 是否仍占用 PCM | 停用 USB 声卡后再播放本地文件 |

---

## 11. 已知限制与后续可做

1. **PCM 独占**：USB 声卡启用时 gadget 独占 WM8960 播放设备，板子本地播放不可用。
   可选方案：ALSA `dmix` 插件、或把 gadget 改为新式 `u_audio`（内核 4.1 需移植）。
2. **偶发 XRUN**：`dmesg` 可能出现 `Playback error: -32 (state 4)`，
   目前靠 PREPARE 重试最多 3 次恢复；可调大 `audio_buf_size`/`period_size` 观察。
3. **Consumer 音量键只影响 Windows 默认输出设备**，且设备不支持软件音量时无效，属系统行为。
4. **WiFi 依赖 wpa_supplicant 的 WEXT 路径**，更换系统/驱动后需重测。
5. **天气依赖外网 wttr.in**，无网络时显示上次结果或报错。
6. **板子 IP 是 DHCP**，重装或换路由器后要重新确认。

---

## 12. 接手第一周建议

- [ ] 按第 0 章跑通一次完整部署，能改一行界面文字并看到板上变化
- [ ] 用 `--sensor-test`、`--sd-test`、`--audio-test` 熟悉硬件自检
- [ ] 用 `usb_audio.sh` 启停 USB 声卡，电脑上确认声卡与键盘都正常
- [ ] 打开 `http://<板子IP>/status.html`，对照源码看状态页数据来源
- [ ] 读 [f_uac1.c](../driver/uac1/f_uac1.c) 中音量同步与 set_alt 部分（最容易出问题的两处）
- [ ] 照着「已知限制」挑一条做小改进，按 `Mx:` 规范提交

---

## 13. 术语

| 术语 | 含义 |
| --- | --- |
| UAC1 | USB Audio Class 1.0，板子作为电脑声卡使用的协议 |
| gadget / configfs | Linux USB 设备端框架，通过 `/sys/kernel/config/usb_gadget` 配置 |
| UDC | USB Device Controller，这里指 `ci_hdrc.0`（i.MX6ULL OTG） |
| Feature Unit | UAC1 描述符里的音量/静音功能单元，主机通过它下发 `SET_CUR` |
| AS / AC 接口 | AudioStreaming / AudioControl 两个 USB 音频接口 |
| HID | USB 人机接口设备；本项目用键盘 + Consumer Control 两种报告 |
| HAL | 硬件抽象层，`app/hal/`，负责直接访问设备节点/命令行 |
| linuxfb | Qt 的 framebuffer 平台插件，不依赖 X11/Wayland |
