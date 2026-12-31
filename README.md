<div align="center">

<p>
  <img src="img/cellscope.png" width="150" height="150" alt="CellScope — M5 battery and waveform icon">
</p>
<h1>CellScope</h1>

**M5Stack UserDemo** · StickS3 + HAT 18650C V1.1

[![License: MIT](https://img.shields.io/badge/license-MIT-2da44e)](LICENSE)
[![M5Stack StickS3](https://img.shields.io/badge/M5Stack-StickS3-009FEA)](https://docs.m5stack.com/en/core/StickS3)
[![ESP-IDF 5.5.4](https://img.shields.io/badge/ESP--IDF-5.5.4-e7352c)](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32s3/get-started/index.html)
[![LVGL 9.6.0](https://img.shields.io/badge/LVGL-9.6.0-168eea)](https://components.espressif.com/components/lvgl/lvgl/versions/9.6.0~1)

🌍 **English** | [简体中文](README.zh-CN.md)

CellScope turns a **StickS3** and **HAT 18650C V1.1** into a handheld battery monitor and charger controller.

👉 [Quick start](#quick-start) · [Screenshots](#screenshots) · [Controls](#controls) · [Build and flash](#build-and-flash) · [Changelog](CHANGELOG.md)

</div>

## Overview

### SKU: U080-V11

The HAT 18650C V1.1 comes with a built-in 2200 mAh 18650 Li-ion cell that can power the StickS3 (K150). CellScope runs on the StickS3. It reads cell voltage and net current from the INA226 and controls charging and USB OTG through the AW32257. You can inspect a current spike, check how much energy the cell delivered and compare previous runs on the device.

## Features

- **Live measurements** — View voltage, current, power and estimated charge. Compare the 18650 cell with the StickS3 battery and check the direction of power flow.
- **Waveforms** — Switch between five time windows from 10 seconds to 2 hours. Freeze a trace and move the cursor to read individual samples.
- **Cell history** — Track charge and discharge in mAh and Wh, compare runs and estimate internal resistance. Three cell profiles share a history of 32 reports.
- **Charging and OTG** — Choose a preset or set current and voltage individually. Use the HAT USB-C port as a 5.05 V output in OTG mode.
- **Display and sound** — The BMI270 detects orientation and wake gestures. The ES8311 plays key tones and alerts with adjustable volume. The interface supports English and Simplified Chinese.

## Screenshots

Captured on StickS3, from left to right — startup, navigation through the five main screens, and switching between current, voltage and power traces.

<div align="center">

<p>
  <img src="img/en/startup.gif" width="31%" alt="StickS3 checks the HAT and opens the live monitor">
  <img src="img/en/pages.gif" width="31%" alt="Monitor, trend, session, batteries and cell health">
  <img src="img/en/waveforms.gif" width="31%" alt="Current, voltage and power traces with automatic scaling">
</p>

<p>
  <img src="img/en/monitor-portrait.png" width="21%" alt="Cell voltage, current and power">
  <img src="img/en/current-portrait.png" width="21%" alt="Ten-second current trace">
  <img src="img/en/batteries-portrait.png" width="21%" alt="HAT and StickS3 battery levels">
  <img src="img/en/flow-portrait.png" width="21%" alt="Power flow from the cell to the StickS3">
</p>

</div>

<details>
<summary>More screens · 240 × 135 landscape and 135 × 240 portrait</summary>

<div align="center">

<p>
  <img src="img/en/boot.png" width="31%" alt="HAT startup check">
  <img src="img/en/monitor.png" width="31%" alt="Live monitor">
  <img src="img/en/batteries.png" width="31%" alt="Both batteries">
  <img src="img/en/current.png" width="31%" alt="Current trace">
  <img src="img/en/voltage.png" width="31%" alt="Voltage trace">
  <img src="img/en/power.png" width="31%" alt="Power trace">
  <img src="img/en/session.png" width="31%" alt="Session totals">
  <img src="img/en/health.png" width="31%" alt="Cell health and resistance estimate">
  <img src="img/en/settings.png" width="31%" alt="Quick settings">
</p>
<p>
  <img src="img/en/settings-portrait.png" width="135" alt="Settings in portrait mode">
  <img src="img/en/charger-portrait.png" width="135" alt="Charger in portrait mode">
</p>

</div>

</details>

## Quick start

1. Turn off the StickS3 and slide SW2 on the back of the HAT to the left (off). Align the HAT connector and plug the base into the StickS3. Slide SW2 to the right to power the StickS3 from the built-in cell.
2. Connect the **StickS3 USB-C** port to your computer to [flash the firmware](#build-and-flash). The **HAT USB-C** port handles charging input or OTG output.
3. First boot starts in English. Tap **B** to switch languages and **A** to continue. Keep the default **2200 mAh** for the supplied cell (3.7 V, 8.14 Wh). Tap **B** to adjust the capacity in 100 mAh steps if needed.
4. Tap **A** to view the controls, then hold **B** to save and open the monitor. Subsequent boots use your saved settings.

## Controls

The blue bar represents **A** and the gray bar represents **B**. An underlined icon means hold the button for **850 ms**. On the main screens, tap **A** to advance or hold **A** to return home.

| Screen | Tap B | Hold B |
| --- | --- | --- |
| Monitor | Change the primary reading | Open Settings |
| Trend | Cycle through current, voltage and power | Set the time window, filter or pause |
| Session | Switch between mAh and Wh | Clear session totals and traces |
| Batteries | Inspect power paths, charge history and diagnostics | Open Settings |
| Analyzer | Browse health, lifetime totals, tests, reports, comparisons and profiles | Perform the underlined action |

Press **A + B** on a trace to freeze or resume it. While frozen, tap **A** to move back or **B** to move forward. On the monitor, the battery, lightning bolt and check mark indicate estimated runtime, time to the charge target and the last charge duration, respectively.

Open **Settings → More → System** to check the firmware version, hardware and storage. Review the selected scope before holding **B** to confirm a reset. A factory reset clears all profiles, reports, settings and calibration data and restarts the setup guide.

## Charging and OTG

<div align="center">
<p>
  <img src="img/en/settings.gif" width="46%" alt="Opening Settings, selecting Charger and returning home">
  <img src="img/en/charger.png" width="46%" alt="Charger with a saved 4.20 V target, charging and OTG off">
</p>
</div>

Hold **B** on the monitor to open **Settings**. Tap **A** to highlight **Charger**, then **B** to enter. In the menu, **A** moves down and **B** changes the selected value.

- **Charging** starts off. The initial limits are **546 mA and 4.10 V**. The screenshots show a saved 4.20 V target. Set the voltage from 3.90 to 4.20 V in 20 mV steps. Choose 546, 682 or 955 mA within the cell's ratings. The highest setting below the HAT's **1 A** rating is **955 mA**. CellScope stops charging if the INA226 measures more than 1 A flowing into the cell.
- **USB OTG** starts off. Disable charging and unplug the input cable from the HAT. Select **USB OTG**, tap **B**, then hold **B** to confirm. Tap **B** during startup to cancel. OTG draws power from the cell.

### Reading the measurements

Positive current means discharge and negative current means charge. CellScope combines coulomb counting with resting voltage and optional resistance compensation. At 4.20 V, the gauge waits for sustained charge completion before showing 100%. Lower targets have a separate limit-reached state. The StickS3 battery's full state is an estimate.

After two qualifying discharge cycles, CellScope uses learned capacity to estimate charge and remaining time. Battery health compares usable capacity down to 3.30 V with rated capacity. The resistance estimate includes contact resistance. Use a reference meter for calibration. For discharge tests, use an external load with independent cutoff protection and monitor cell temperature externally.

## Related Link

- [Document & Datasheet](https://docs.m5stack.com/en/hat/Hat_18650C_v1.1) — HAT 18650C V1.1 (U080-V11)
- [StickS3 (K150)](https://docs.m5stack.com/en/core/StickS3)
- [INA226 current and voltage monitor](https://www.ti.com/lit/ds/symlink/ina226.pdf)
- [AW32257 charger and boost converter](https://doc.awinic.com/doc/202311/e1bf1d63-1a92-4bd2-9043-6357d7e236de.pdf)

## Required Libraries:

Use [ESP-IDF 5.5.4 for ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32s3/get-started/index.html). The ESP-IDF Component Manager installs the following components on the first build.

- [lvgl/lvgl 9.6.0~1](https://components.espressif.com/components/lvgl/lvgl/versions/9.6.0~1) — Display and animations
- [espressif/bmi270 1.1.0](https://components.espressif.com/components/espressif/bmi270/versions/1.1.0) — Motion sensor driver

## Build and flash

For a first installation, download the [merged firmware BIN](firmware/Hat-18650C-V1.1_StickS3_CellScope_M5UserDemo_V1.0.bin) and verify its [SHA-256 checksum](firmware/SHA256SUMS). Select **ESP32-S3, DIO, 80 MHz, 8 MB** and flash at `0x0`. This clears saved settings and calibration.

Open an ESP-IDF terminal in the project root. Replace `COM3` with the StickS3 serial port.

~~~powershell
idf.py build
idf.py -p COM3 flash monitor
~~~

Use the commands above for upgrades to preserve settings and history. The application starts at `0x10000` and the 256 KiB history partition starts at `0x310000`.

### Development

- Start with `main/app_main.c` for initialization and `app/ui/render.c` for screen dispatch. Device drivers and storage live in `main/`. Register new application sources in `app/sources.cmake`.
- The build uses the Noto Sans SC subset in `app/assets/han.c`. When adding Chinese text, check that the subset includes each new character.
- Set the release version in the first heading of [CHANGELOG.md](CHANGELOG.md) using `# CellScope VX.Y.Z`. The application image is `build/CellScope.bin`.

## License

- CellScope for M5Stack HAT 18650C V1.1 — [MIT](LICENSE)

### Third-party licenses

The [third-party notices](THIRD_PARTY_NOTICES.txt) include the upstream copyright notices and license texts. The Noto Sans SC license accompanies the font subset.

| Component | Use | License |
| --- | --- | --- |
| ESP-IDF 5.5.4 | Framework, drivers and bootloader | Apache-2.0, with the exceptions listed below |
| Espressif bmi270 1.1.0 | IMU driver | Apache-2.0 |
| Espressif sensor_hub 0.1.5, i2c_bus 1.5.2, cmake_utilities 0.5.3 | Transitive and build dependencies | Apache-2.0 |
| Bosch Sensortec BMI270 SensorAPI | Sensor configuration data | BSD-3-Clause |
| FreeRTOS Kernel 10.5.1, Xtensa port and HAL headers | Scheduling and processor support | MIT |
| Mbed TLS 3.6.5 | Platform support in ESP-IDF | Apache-2.0 (upstream also offers GPL-2.0-or-later) |
| Linaro UBSan handlers | ESP-IDF runtime support | BSD-2-Clause |
| LVGL 9.6.0~1 | Display and animation | MIT |
| TLSF 3.1 | Memory allocation in ESP-IDF and LVGL | BSD-3-Clause |
| mpaland/printf, gre/bezier-easing | LVGL formatting and easing | MIT |
| Montserrat Medium, Font Awesome 5 Free | LVGL text and icon glyphs | SIL OFL 1.1 |
| Noto Sans SC | Chinese glyphs | [SIL OFL 1.1](app/assets/OFL-NotoSansSC.txt) |
| Newlib libc and libm | C runtime and math | Per-file terms in COPYING.NEWLIB, notices §12 |
| GCC 14.2.0 libgcc and libstdc++ | Compiler runtime | GPL-3.0-or-later with GCC Runtime Library Exception 3.1 |
| Pillow | Font generation tool | MIT-CMU |
| actions/checkout v4, jidicula/clang-format-action v4.10.2 | CI workflow | MIT |
