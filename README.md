# 东方茶艺 · Knob & Tea

运行在 ESP32-S3 上的茶艺交互动画。转动旋钮倒茶，滑动屏幕改变视角；茶具、水流、滴漏和涟漪由设备实时绘制。

![旋钮控制的倒茶过程](assets/preview.png)

*本项目 1.5.0 代码生成的电脑端预览。设备实测约 5.94–8.09 FPS，随场景变化。*

## 操作

- **旋转旋钮**：控制注水、分茶；分茶时继续转动可从近杯低位过渡到高冲，回拧收壶。
- **轻点屏幕 / 短按旋钮**：切换注水与分茶，保留水量。
- **拖动屏幕**：改变观察角度。
- **长按旋钮约 0.8 秒 / 静止长按屏幕**：重置当前场景、水量和视角。

开机进入装有茶水的分茶场景。体验空壶注水时，先切到注水，再长按重置。水量不会在场景切换时自动补满。液体使用简化模型，并非完整流体仿真。

## 硬件与依赖

已验证配置：ESP32-S3、16 MiB Flash、8 MiB 八线 PSRAM，2.14 英寸 480 × 480 AMOLED，ST7801N 显示驱动、CST9220 触摸和带按键的旋转编码器。

初稿使用的采购组合为鱼鹰光电 ESP32-S3-Display Demo 板 V2.0、ADP-AMOLED-200-QSPI-24P-V2.0 转接板与 AM214Q480480LK2 屏幕。其他板卡需按 [main/main.c](main/main.c) 适配引脚；旋钮按键默认 GPIO45，可在 `menuconfig → Tea Ritual hardware` 改为 GPIO46，请以实际接线为准。

软件：**ESP-IDF 5.5.5、LVGL 9.4.0、esp_lvgl_adapter 0.7.9、CST9220 组件 0.1.2**。依赖版本见 [组件清单](main/idf_component.yml) 与 [dependencies.lock](dependencies.lock)。

## 编译与烧录

macOS 安装 Git 和 Python 3.10–3.13 后：

```bash
git clone https://github.com/3Rwcolxxxsar/knob-and-tea.git
cd knob-and-tea
bash build.command
```

脚本首次运行会下载工具链和组件，只编译、不自动烧录。生成的 `tea-ritual-v1.5.0-480x480-0x0.bin` 是完整合并镜像，**烧录地址为 `0x0`，不要写入 `0x10000`**。

如果已经安装并启用 ESP-IDF 5.5.5，也可在项目根目录执行，将 `PORT` 替换为实际串口：

```bash
idf.py -B build-lvgl -DTEA_BENCHMARK=OFF build
idf.py -B build-lvgl -p PORT flash monitor
```

烧录后退出串口工具，按 RST / RESET 启动。正常运行只需 USB 口提供 5 V 电源，无需电脑或网络。

[tests/](tests/) 包含 40 项电脑端测试；[tools/](tools/) 提供设备 Canvas 截图、性能测量和预览工具。串口截图脚本需要 pyserial，当前适用于 macOS / Linux。

## 致谢与许可

- 视觉和交互参考 [Knob and Tea 原作视频](https://www.instagram.com/reel/DerUQ3QOd0v/)；[作品索引](https://memorabl.es/work/knob-and-tea)署名为 Zongze Chen。本项目是参考其效果实现的版本，并非官方移植。
- 显示驱动与初始化沿用 [OSPTEK 原厂示例](https://github.com/osptek/display-amoled-2.14inch-480x480/tree/cc75d4ba82c3fe4c334872a4d7b40f1596d9719f/examples/esp32s3-idf5_st7801-qspi-480x480_osptek-boot-anim_lvgl9-te)，示例动画替换为本项目茶艺场景。保留 [OSPTEK CC BY 4.0 声明](LICENSE-OSPTEK.txt)及驱动文件的 Apache-2.0 声明与许可文件。
- 感谢 Espressif 与 LVGL 社区提供基础组件。

**本项目原创部分的许可证尚未确定。** 第三方组件按各自许可证处理；原作视频仅作为参考链接，不随本项目重新授权。
