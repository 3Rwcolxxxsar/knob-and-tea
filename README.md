<div align="center">
  
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/knob-tea-header-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="assets/knob-tea-header-light.svg">
  <img src="assets/knob-tea-header-light.svg" alt="Knob &amp; Tea — pixel-art teapot and cup on a wooden tea stand" width="760">
</picture>

<img src="https://readme-typing-svg.demolab.com?font=Georgia&size=20&pause=1500&color=8C9A76&center=true&vCenter=true&width=500&lines=A+moment+of+stillness.;Turn.+Pour.+Breathe." alt="Typing SVG">
  
![Platform](https://img.shields.io/badge/Platform-ESP32--S3-656D66?style=flat-square&labelColor=30363D)
![Framework](https://img.shields.io/badge/Framework-ESP--IDF-656D66?style=flat-square&labelColor=30363D)
![Category](https://img.shields.io/badge/Category-Interactive%20Art-656D66?style=flat-square&labelColor=30363D)
![Status](https://img.shields.io/badge/Status-In%20Development-8C9A76?style=flat-square&labelColor=30363D)

<!-- Keep these links. Translations will automatically update with the README. -->
<a href="https://zdoc.app/de/3Rwcolxxxsar/knob-and-tea">Deutsch</a> | 
<a href="https://zdoc.app/en/3Rwcolxxxsar/knob-and-tea">English</a> | 
<a href="https://zdoc.app/es/3Rwcolxxxsar/knob-and-tea">Español</a> | 
<a href="https://zdoc.app/fr/3Rwcolxxxsar/knob-and-tea">Français</a> | 
<a href="https://zdoc.app/ja/3Rwcolxxxsar/knob-and-tea">日本語</a> | 
<a href="https://zdoc.app/ko/3Rwcolxxxsar/knob-and-tea">한국어</a> | 
<a href="https://zdoc.app/pt/3Rwcolxxxsar/knob-and-tea">Português</a> | 
<a href="https://zdoc.app/ru/3Rwcolxxxsar/knob-and-tea">Русский</a>

<h3>An interactive digital tea ritual powered by ESP32-S3,<br>
with rotary controls, touch interaction and real-time animation.</h3>

<p>
  <strong>将东方茶艺融入数字交互。</strong><br>
  转动旋钮，体验注水、分茶与高冲；滑动屏幕，从不同角度观察茶具与水流。
</p>

</div>

\
\
\
*基于 v1.5.0 代码生成的电脑端预览。动画在 ESP32-S3 设备端实时绘制，无需联网。*

## Overview
本项目的硬件方案基于鱼鹰光电的[`ESP32-S3 Demo板`](https://github.com/osptek/devboard-esp32s3_demo)，配合AMOLED转接板使用，显示屏是[`2.14寸480*480 AMOLED`](https://github.com/osptek/display-tft-3.95inch-480x480)，全程无需额外焊接。软件使用鱼鹰光电的在线平台烧录。
交互使用`ESP32-S3 Demo板`上的[`EC11 旋转编码器`](https://docs.espressif.com/projects/esp-iot-solution/zh_CN/latest/input_device/knob.html)（按下、旋转）

<details>
<summary><b>EC11 交互能力与官方组件</b></summary>

以下说明常见 A/B 两相增量式 EC11 的硬件能力及可扩展交互，本项目已实现的操作见 [Basic Controls](#basic-controls)。按压相关交互要求具体型号带独立按键，且按键信号已接入 GPIO；每圈脉冲数、机械定位格数和按键配置以实际型号规格为准，可参考 [Alps Alpine EC11E 系列规格](https://tech.alpsalpine.com/e/products/category/encorders/sub/01/series/ec11e/)。

#### 可直接实现：基础输入采集

| 交互 | 信号与边界 |
| --- | --- |
| 顺时针 / 逆时针旋转、相对增减步数 | 根据 A/B 两相变化解码方向并累计计数；仍需消抖与正确解码，机械一格与软件一步的对应关系需按型号和解码方式确定。 |
| 按下 / 松开 | 读取独立按键的开关状态；仅适用于带按键且已接线的型号，仍需消抖。 |

#### 需软件组合识别

| 交互 | 识别方式 |
| --- | --- |
| 单击、双击、多击 | 对按下 / 松开序列计数，并判断点击间隔；可使用 `espressif/button` 的相应事件。 |
| 短按、长按、持续按住 | 根据按压持续时间及阈值识别；可使用 `espressif/button` 的长按事件。 |
| 按住旋转、长按后旋转 | 应用层组合按键状态、按压时长与旋转事件；需要协调点击、长按与旋转的事件优先级。 |
| 快转 / 慢转、快速粗调 / 慢速细调 | 根据单位时间内的计数或相邻事件间隔估算转速，再映射调整步长；精度受采样和丢脉冲影响。 |
| 连续转动、反向回拧、停止转动 | 根据方向、累计增量与无新旋转事件的超时判断；停转需要软件定义等待时长。 |
| 数值上限 / 下限、相对计数回零 | 使用软件计数与范围判断；`knob` 提供计数限值及回零事件，这里的零位是软件计数零点。 |

#### 无法仅靠普通 EC11 直接实现

| 交互或能力 | 所需的额外硬件或条件 |
| --- | --- |
| 仅触摸旋钮、滑动、多点触控、悬停 | 需要电容触摸、触控屏或其他传感器。 |
| 感知按压力度、区分轻压 / 重压、连续测量按压深度 | 普通按键只提供开 / 关状态，需要压力或位移传感器。 |
| 侧推、摇杆倾斜、提拉检测 | 需要相应的多向开关、专用机构或传感器。 |
| 上电即获知绝对角度、物理零位，或跟踪断电期间的转动 | 增量脉冲只反映相对变化，需要绝对式编码器或额外基准及检测方案。 |
| 主动震动、可编程阻尼、主动回弹、可变机械限位 | 需要电机或其他执行器及驱动控制；EC11 自带的固定机械段落感不能由软件改变，软件数值限位也不会阻止旋钮继续转动。 |

上述软件组合和硬件扩展属于能力参考，当前固件的实际支持范围以 [Basic Controls](#basic-controls) 为准。

#### 乐鑫官方软件组件

| 组件 | 用途 | 官方链接 |
| --- | --- | --- |
| `espressif/knob` | A/B 两相软件解码，提供左右旋转、计数上 / 下限与计数回零事件。 | [组件注册表](https://components.espressif.com/components/espressif/knob) · [源码](https://github.com/espressif/esp-iot-solution/tree/master/components/knob) · [文档](https://docs.espressif.com/projects/esp-iot-solution/zh_CN/latest/input_device/knob.html) |
| `espressif/button` | 处理独立按键，支持按下、松开、单击、双击、多击及长按等事件；与旋转组合的手势由应用层实现。 | [组件注册表](https://components.espressif.com/components/espressif/button) · [源码](https://github.com/espressif/esp-iot-solution/tree/master/components/button) · [文档](https://docs.espressif.com/projects/esp-iot-solution/zh_CN/latest/input_device/button.html) |

`knob` 是低速软件解码方案，官方文档给出的适用范围为每秒少于 30 个脉冲，且不保证脉冲计数 100% 准确。需要更快或更精确的计数时，可使用 ESP32-S3 的[硬件 PCNT](https://docs.espressif.com/projects/esp-idf/zh_CN/v5.5.5/esp32s3/api-reference/peripherals/pcnt.html)，并按实际信号配置滤波与解码。以上组件作为开发参考，接入时需选择兼容版本并验证；此处仅补充文档。

</details>


## New Features

<h3>v1.5.0&nbsp;
  <img src= 'https://img.shields.io/badge/LATEST-8C9A76?style=flat-square' alt='latest' height='16'>
  <br>
<h6><sub>Nov 30, 2026</sub></h6>
</h3>

- **High Pour · 高冲倒茶**<br>
  通过连续转动旋钮，使茶壶由近杯低位逐渐过渡至高位倒茶，回拧旋钮即可收壶。

- **Water & Ripples · 水流与涟漪**<br>
  实时呈现茶水流动、滴漏及液面涟漪，液体状态随操作变化。

- **Interactive View · 交互视角**<br>
  通过触控拖动改变观察角度，从不同视角体验茶艺场景。

- **Water State · 水量状态**<br>
  在注水与分茶场景之间切换时保留当前水量。

## Basic Controls

| Interaction                 | Action     |
| --------------------------- | ---------- |
| 转动旋钮 · Rotate               | 控制注水与分茶    |
| 分茶时继续转动 · Continue Rotating | 从低位倒茶过渡至高冲 |
| 回拧旋钮 · Reverse              | 收壶         |
| 短按旋钮 · Short Press          | 切换注水与分茶场景  |
| 轻点屏幕 · Tap                  | 切换注水与分茶场景  |
| 拖动屏幕 · Drag                 | 改变观察视角     |
| 长按旋钮约 0.8 秒 · Long Press    | 重置当前场景     |
| 静止长按屏幕 · Touch & Hold       | 重置当前场景     |

设备默认进入装有茶水的分茶场景。

## Hardware

### Bill of Materials

| Component | Model                             |
| --------- | --------------------------------- |
| 开发板       | OSPTEK ESP32-S3-Display Demo V2.0 |
| 屏幕        | AM214Q480480LK2                   |
| 转接板       | ADP-AMOLED-200-QSPI-24P-V2.0      |
| 交互输入      | 带按键的旋转编码器                         |
| 电源        | USB 5V                            |

以上为本项目采用的采购组合。

### Hardware Specifications

| Specification     | Details                      |
| ----------------- | ---------------------------- |
| MCU               | ESP32-S3                     |
| Flash             | 16 MiB                       |
| PSRAM             | 8 MiB Octal PSRAM            |
| Display           | 2.14-inch AMOLED             |
| Resolution        | 480 × 480                    |
| Display Driver    | ST7801N                      |
| Display Interface | QSPI                         |
| Touch Controller  | CST9220                      |
| Input             | Rotary Encoder & Touchscreen |

其他 ESP32-S3 开发板与显示屏可能需要重新适配驱动及引脚配置。

硬件引脚配置见 [main/main.c](main/main.c)。

旋钮按键默认使用 GPIO45，也可以通过 `menuconfig → Tea Ritual hardware` 切换至 GPIO46，请以实际硬件接线为准。

## Software

| Dependency        | Version |
| ----------------- | ------- |
| ESP-IDF           | 5.5.5   |
| LVGL              | 9.4.0   |
| esp_lvgl_adapter  | 0.7.9   |
| CST9220 Component | 0.1.2   |

完整的依赖及版本信息见 [idf_component.yml](main/idf_component.yml) 与 [dependencies.lock](dependencies.lock)。

### Performance

当前版本设备实测帧率约为 **5.94–8.09 FPS**，实际表现随场景与渲染复杂度变化。

## Getting Started

### 1. Clone the Repository

macOS 用户请提前安装 Git 与 Python 3.10–3.13。

```bash
git clone https://github.com/3Rwcolxxxsar/knob-and-tea.git
cd knob-and-tea
```

### 2. Build the Firmware

运行项目提供的编译脚本：

```bash
bash build.command
```

首次运行需要联网下载 ESP-IDF、工具链及相关组件。

编译完成后，将在项目根目录生成：

```text
tea-ritual-v1.5.0-480x480-0x0.bin
```

该脚本仅生成固件，不会自动烧录至设备。

### 3. Flash the Firmware

将开发板连接至电脑，使用支持 ESP32-S3 的烧录工具写入生成的完整合并镜像。

| Parameter     | Value                             |
| ------------- | --------------------------------- |
| Target        | ESP32-S3                          |
| Firmware      | tea-ritual-v1.5.0-480x480-0x0.bin |
| Flash Address | 0x0                               |

**Important:** 该 `.bin` 文件为完整合并镜像，烧录地址为 `0x0`，而非 `0x10000`。

### 4. Build with ESP-IDF

如果已经安装并启用 ESP-IDF 5.5.5，也可以直接使用 ESP-IDF 编译及烧录：

```bash
idf.py -B build-lvgl -DTEA_BENCHMARK=OFF build
```

将 `PORT` 替换为实际串口：

```bash
idf.py -B build-lvgl -p PORT flash monitor
```

### 5. Enjoy Your Tea

烧录完成后退出串口工具，按下开发板的 RST / RESET 按键启动。

设备正常运行时，仅需通过 USB 提供 5V 电源，无需连接电脑或网络。

## Project Structure

```text
knob-and-tea/
├── assets/                  # 项目展示素材
├── components/
│   └── esp_lcd_st7801/      # ST7801 显示驱动
├── main/                    # 主程序与交互动画
├── tests/                   # 电脑端测试
├── tools/                   # 截图、预览与性能测量工具
├── build.command            # macOS 编译脚本
├── capture.command          # 截图相关脚本
├── CMakeLists.txt
├── dependencies.lock
├── partitions.csv
├── sdkconfig
├── sdkconfig.defaults
├── LICENSE-OSPTEK.txt
└── README.md
```

[tests/](tests/) 包含 40 项电脑端测试。

[tools/](tools/) 提供设备 Canvas 截图、性能测量及电脑端预览工具。其中串口截图脚本依赖 `pyserial`，目前适用于 macOS / Linux。

# Roadmap

<details>
<summary><b>Phase 1 — Prototype · 4/4</b></summary> <br>

- [x] 基础茶艺场景与茶壶动画
- [x] ESP32-S3 硬件适配
- [x] AMOLED 显示驱动适配
- [x] 固件编译与设备端运行

</details>

<details open>
<summary><b>Phase 2 — Interaction · 6/7</b></summary>

- [x] 物理旋钮交互
- [x] 屏幕触控交互
- [x] 水流、滴漏与涟漪效果
- [x] 高冲倒茶动画
- [x] 水量状态管理
- [x] 多角度观察与场景重置
- [ ] 注水与分茶场景流畅切换

</details>

<details open>
<summary><b>Phase 3 — Refinement · 0/6</b></summary>

- [ ] 优化动画渲染性能
- [ ] 改进液体运动与物理表现
- [ ] 探索更多茶具与茶艺场景
- [ ] 设计独立的设备外壳
- [ ] 探索环境音效与交互反馈
- [ ] 探索 DIY Kit 与完整设备方案
</details>

## Feedback

欢迎通过 [GitHub Issues](https://github.com/3Rwcolxxxsar/knob-and-tea/issues) 分享使用体验、提交 Bug 或提出新的交互创意。

如果你完成了自己的非商业 DIY 版本，也欢迎分享你的作品。

## Acknowledgements

- **Zongze Chen** — 原作品 Knob and Tea 的视觉与交互灵感。[Original Video](https://www.instagram.com/reel/DerUQ3QOd0v/) · [Project Archive](https://memorabl.es/work/knob-and-tea)
- **OSPTEK / 鱼鹰光电** — 提供 AMOLED 显示屏相关驱动
- **Espressif & LVGL** — 提供嵌入式开发框架与图形库。

本项目是参考原作品效果实现的非官方版本，与原作者不存在官方合作或授权背书关系。

</details>

<details open>
<summary><h2>License</h2></summary>
This is a source-available project for personal learning, experimentation and non-commercial DIY.

### Original Software<br>
本项目作者有权授权的原创软件代码采用 [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0)。
在遵守许可证条款的前提下，欢迎个人学习、非商业使用、修改与分享。

### Original Assets<br>
本项目作者有权授权的原创图片、展示素材及文档采用 [CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/)，另有声明的内容除外。

### Third-party Materials<br>
第三方代码及组件继续遵循各自的许可证。

- OSPTEK 相关材料：[CC BY 4.0](LICENSE-OSPTEK.txt)
- 第三方显示驱动：遵循对应文件中的 Apache-2.0 许可声明
- 其他依赖：遵循各自的许可证

原作品的视频、图片及其他第三方艺术素材不属于本项目重新授权的范围。

### Commercial Use<br>
Commercial rights to the author's original contributions are reserved. Separate permission is required for commercial use not permitted by the applicable licenses.

未经单独授权，不得将本项目受非商业许可约束的原创内容用于商业产品、批量生产、固件销售或其他超出许可证允许范围的商业活动。
</details>
---


**Made with curiosity, code and a cup of tea.** 🍵
