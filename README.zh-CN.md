<div align="center">

<p>
  <img src="img/cellscope.png" width="150" height="150" alt="CellScope — M5 电芯与波形图标">
</p>
<h1>CellScope</h1>

**M5Stack UserDemo** · StickS3 + HAT 18650C V1.1

[![License: MIT](https://img.shields.io/badge/license-MIT-2da44e)](LICENSE)
[![M5Stack StickS3](https://img.shields.io/badge/M5Stack-StickS3-009FEA)](https://docs.m5stack.com/zh_CN/core/StickS3)
[![ESP-IDF 5.5.4](https://img.shields.io/badge/ESP--IDF-5.5.4-e7352c)](https://docs.espressif.com/projects/esp-idf/zh_CN/v5.5.4/esp32s3/get-started/index.html)
[![LVGL 9.6.0](https://img.shields.io/badge/LVGL-9.6.0-168eea)](https://components.espressif.com/components/lvgl/lvgl/versions/9.6.0~1)

🌍 [English](README.md) | **简体中文**

CellScope 是一款运行在 **StickS3** 上的便携式电池监测与充电管理工具，配合 **HAT 18650C V1.1** 使用。

👉 [快速上手](#快速上手) · [实机界面](#实机界面) · [按键操作](#按键操作) · [编译与烧录](#编译与烧录) · [更新日志](CHANGELOG.md)

</div>

## 产品概览

### SKU: U080-V11

HAT 18650C V1.1 内置一节 2200 mAh 的 18650 锂离子电芯，可为 StickS3（K150）供电。CellScope 通过 INA226 采集电芯电压和净电流，通过 AW32257 控制充电和 USB OTG。你可以直接在 StickS3 上查看电流峰值、统计本次放电量，或对比不同周期的测试结果。

## 主要功能

- **实时监测** — 查看电压、电流、功率和估算电量，对比 18650 电芯与 StickS3 内置电池的电量，查看供电方向。
- **波形分析** — 提供 10 秒至 2 小时共五档时间窗，支持冻结波形、移动游标和读取采样值。
- **电芯档案** — 按 mAh 和 Wh 统计充放电量，对比历史记录，估算电芯内阻。三组电芯档案共用 32 条历史记录。
- **充电与 OTG** — 可选用预设或单独调节充电电流和电压。开启 OTG 后，电池帽的 USB-C 口可对外输出 5.05 V。
- **显示与声音** — BMI270 支持自动横竖屏和手势唤醒，ES8311 播放按键与告警提示音，音量可调。界面支持简体中文和英文。

## 实机界面

以下画面均采集自 StickS3。从左到右依次展示开机动画、五个主页面的切换，以及电流、电压和功率波形的切换。

<div align="center">

<p>
  <img src="img/zh-CN/startup.gif" width="31%" alt="StickS3 检测电池帽并进入监测主页">
  <img src="img/zh-CN/pages.gif" width="31%" alt="依次切换主页、波形、本次统计、双电池和电芯健康">
  <img src="img/zh-CN/waveforms.gif" width="31%" alt="电流、电压和功率波形自动缩放">
</p>

<p>
  <img src="img/zh-CN/monitor-portrait.png" width="21%" alt="电芯电压、电流与功率">
  <img src="img/zh-CN/current-portrait.png" width="21%" alt="最近 10 秒的电流波形">
  <img src="img/zh-CN/batteries-portrait.png" width="21%" alt="电池帽及 StickS3 的剩余电量">
  <img src="img/zh-CN/flow-portrait.png" width="21%" alt="从电芯到 StickS3 的供电路径">
</p>

</div>

<details>
<summary>查看更多界面 · 横屏 240 × 135，竖屏 135 × 240</summary>

<div align="center">

<p>
  <img src="img/zh-CN/boot.png" width="31%" alt="开机检测电池帽">
  <img src="img/zh-CN/monitor.png" width="31%" alt="实时监测">
  <img src="img/zh-CN/batteries.png" width="31%" alt="双电池电量">
  <img src="img/zh-CN/current.png" width="31%" alt="电流波形">
  <img src="img/zh-CN/voltage.png" width="31%" alt="电压波形">
  <img src="img/zh-CN/power.png" width="31%" alt="功率波形">
  <img src="img/zh-CN/session.png" width="31%" alt="本次统计">
  <img src="img/zh-CN/health.png" width="31%" alt="电芯健康与内阻估算">
  <img src="img/zh-CN/settings.png" width="31%" alt="快捷设置">
</p>
<p>
  <img src="img/zh-CN/settings-portrait.png" width="135" alt="竖屏快捷设置">
  <img src="img/zh-CN/charger-portrait.png" width="135" alt="竖屏充电管理">
</p>

</div>

</details>

## 快速上手

1. 关闭 StickS3，将电池帽背面的 SW2 开关拨至左侧（关闭）。对准 StickS3 的 HAT 接口插入电池底座，再将 SW2 拨至右侧，即可由内置电芯为主机供电。
2. 通过 **StickS3 的 USB-C 口**连接电脑并[烧录固件](#编译与烧录)。**电池帽的 USB-C 口**用于充电输入或 OTG 输出。
3. 首次开机默认英文。短按 **B** 切换到简体中文，短按 **A** 进入标称容量设置。原装电芯（3.7 V、8.14 Wh）使用默认值 **2200 mAh** 即可。如需调整，每短按一次 **B** 增加 100 mAh。
4. 短按 **A** 查看按键说明，再长按 **B** 保存并进入主页。后续开机会直接使用已保存的设置。

## 按键操作

底部蓝条对应 **A 键**，右下灰条对应 **B 键**。带下划线的图标表示长按 **850 ms**。浏览主页面时，短按 **A** 翻页，长按 **A** 回到主页。

| 页面 | 短按 B | 长按 B |
| --- | --- | --- |
| 主页 | 轮换主读数 | 打开快捷设置 |
| 波形 | 切换电流、电压和功率 | 设置时间窗、滤波或暂停 |
| 本次统计 | 切换 mAh 和 Wh | 清除本次统计与波形 |
| 双电池 | 查看供电路径、充电记录和诊断信息 | 打开快捷设置 |
| 电芯分析 | 浏览健康、累计、测试、报告、对比和档案 | 执行下划线图标对应的操作 |

在波形页同时按 **A + B** 可冻结或恢复波形。冻结后，短按 **A** 向前回看，短按 **B** 向后移动。主页时间旁的电池、闪电和对勾图标分别表示预计续航、充电至目标的剩余时间和上次充电耗时。

进入 **快捷设置 → 更多设置 → 系统管理**，可查看固件版本、硬件自检结果和存储状态。执行重置时，先核对清除范围，再长按 **B** 确认。恢复出厂设置会清除全部档案、报告、设置和校准数据，并重新进入首次使用引导。

## 充电与 OTG

<div align="center">
<p>
  <img src="img/zh-CN/settings.gif" width="46%" alt="从主页进入快捷设置和充电管理，再返回主页">
  <img src="img/zh-CN/charger.png" width="46%" alt="已保存的充电目标为 4.20 V，充电与 OTG 均关闭">
</p>
</div>

在主页长按 **B** 打开 **快捷设置**，短按 **A** 选中 **充电管理**，再短按 **B** 进入。菜单中短按 **A** 下移，短按 **B** 修改当前选项。

- **充电使能**在开机时关闭。首次使用的默认参数为 **546 mA、4.10 V**，图中 4.20 V 是实机已保存的设置。目标电压可在 3.90–4.20 V 之间按 20 mV 步进调节。请根据电芯规格选择 546、682 或 955 mA。电池帽标称最大充电电流为 **1 A**，对应的最高可选档位为 **955 mA**。INA226 检测到流入电芯的净电流超过 1 A 时，系统会关闭充电。
- **USB OTG** 在开机时关闭。先关闭充电并拔掉电池帽的输入线，选中 **USB OTG** 后短按 **B**，再长按 **B** 确认。升压启动期间可短按 **B** 取消。开启后由电芯向外部设备供电。

### 如何理解测量值

正电流表示放电，负电流表示充电。CellScope 结合库仑积分和静置电压估算电量，支持内阻补偿。目标为 4.20 V 时，充电完成状态持续稳定后才显示 100%。目标低于 4.20 V 时，界面单独显示“已达上限”。StickS3 内置电池的满电状态由算法估算。

完成两次符合条件的放电后，系统会用学习到的容量估算电量和剩余时间。电芯健康度按放至 3.30 V 时的可用容量与标称容量之比计算。内阻估算包含接触电阻，测量校准需要参考仪表。进行放电测试时，请使用具备独立截止保护的外部负载，并在外部监测电芯温度。

## 相关链接

- [产品文档与数据手册](https://docs.m5stack.com/zh_CN/hat/Hat_18650C_v1.1) — HAT 18650C V1.1（U080-V11）
- [StickS3（K150）硬件说明](https://docs.m5stack.com/zh_CN/core/StickS3)
- [INA226 电流与电压监测芯片](https://www.ti.com/lit/ds/symlink/ina226.pdf)
- [AW32257 充电与升压芯片](https://doc.awinic.com/doc/202311/e1bf1d63-1a92-4bd2-9043-6357d7e236de.pdf)

## 依赖库

使用 [ESP-IDF 5.5.4（ESP32-S3）](https://docs.espressif.com/projects/esp-idf/zh_CN/v5.5.4/esp32s3/get-started/index.html) 开发。首次编译时，ESP-IDF 组件管理器会自动安装以下组件。

- [lvgl/lvgl 9.6.0~1](https://components.espressif.com/components/lvgl/lvgl/versions/9.6.0~1) — 界面绘制与动画
- [espressif/bmi270 1.1.0](https://components.espressif.com/components/espressif/bmi270/versions/1.1.0) — 惯性传感器驱动

## 编译与烧录

首次安装可下载[全量固件 BIN](firmware/Hat-18650C-V1.1_StickS3_CellScope_M5UserDemo_V1.0.bin)，核对 [SHA-256 校验值](firmware/SHA256SUMS)。烧录工具选择 **ESP32-S3、DIO、80 MHz、8 MB**，从 `0x0` 写入。全量烧录会清除已保存的设置和校准参数。

在 ESP-IDF 终端中进入工程根目录，将 `COM3` 替换为 StickS3 的实际串口。

~~~powershell
idf.py build
idf.py -p COM3 flash monitor
~~~

升级时使用上述分段烧录命令，可保留设置与历史记录。应用分区从 `0x10000` 开始，历史分区从 `0x310000` 开始，大小为 256 KiB。

### 二次开发

- 从 `main/app_main.c` 查看初始化流程，从 `app/ui/render.c` 定位各个页面。硬件驱动和存储逻辑位于 `main/`。新增应用层源文件后，在 `app/sources.cmake` 中登记。
- 编译时直接使用 `app/assets/han.c` 中的 Noto Sans SC 字体子集。新增中文文案时，请检查字库是否覆盖新增汉字。
- [CHANGELOG.md](CHANGELOG.md) 的首行标题决定固件版本，格式为 `# CellScope VX.Y.Z`。编译生成的应用镜像位于 `build/CellScope.bin`。

## 许可证

- CellScope for M5Stack HAT 18650C V1.1 — [MIT](LICENSE)

### 第三方开源许可

[第三方许可与署名](THIRD_PARTY_NOTICES.txt) 收录了上游项目的版权声明和许可原文。Noto Sans SC 的许可原文随中文字库提供。

| 组件 | 用途 | 许可证 |
| --- | --- | --- |
| ESP-IDF 5.5.4 | 开发框架、驱动和引导程序 | Apache-2.0，部分组件适用下列独立许可 |
| Espressif bmi270 1.1.0 | 惯性传感器驱动 | Apache-2.0 |
| Espressif sensor_hub 0.1.5、i2c_bus 1.5.2、cmake_utilities 0.5.3 | 间接依赖和构建工具 | Apache-2.0 |
| Bosch Sensortec BMI270 SensorAPI | 传感器配置数据 | BSD-3-Clause |
| FreeRTOS Kernel 10.5.1、Xtensa 移植层及 HAL 头文件 | 任务调度和处理器支持 | MIT |
| Mbed TLS 3.6.5 | ESP-IDF 平台支持 | Apache-2.0（上游也提供 GPL-2.0-or-later 选项） |
| Linaro UBSan 处理程序 | ESP-IDF 运行时支持 | BSD-2-Clause |
| LVGL 9.6.0~1 | 界面绘制与动画 | MIT |
| TLSF 3.1 | ESP-IDF 和 LVGL 内存分配 | BSD-3-Clause |
| mpaland/printf、gre/bezier-easing | LVGL 文本格式化与动画缓动 | MIT |
| Montserrat Medium、Font Awesome 5 Free | LVGL 文字和图标字形 | SIL OFL 1.1 |
| Noto Sans SC | 中文字形 | [SIL OFL 1.1](app/assets/OFL-NotoSansSC.txt) |
| Newlib libc 和 libm | C 运行库与数学库 | 各文件分别授权，见许可汇编第 12 节 COPYING.NEWLIB |
| GCC 14.2.0 libgcc 和 libstdc++ | 编译器运行库 | GPL-3.0-or-later，附 GCC 运行库例外 3.1 |
| Pillow | 字库生成工具 | MIT-CMU |
| actions/checkout v4, jidicula/clang-format-action v4.10.2 | 持续集成 | MIT |
