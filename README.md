# U080-V11 HAT 18650C UserDemo

This project is an ESP32-S3 battery monitoring and boost-mode demo for the
M5Stack HAT 18650C. It uses M5Unified, LVGL 9.5, and M5GFX to render a compact
technology-style interface with live readings and animated visual effects.

## Features

- Displays HAT battery percentage, voltage, current, and power.
- Displays charging status, boost mode, and the host battery level.
- Animates the battery ring, orbiting particles, center glow, and neon borders.
- Shows the included color black-hole image in the parameter panel. The image
  itself remains static.
- Applies display-only charging compensation to reduce inflated VBAT and host
  battery readings.
- Samples the HAT over I2C at 100 kHz, reports consecutive read failures and
  recovery on the serial port, and reinitializes INA226/AW32257 after the HAT is
  unplugged and connected again.
- Starts in portrait orientation by default.

## Hardware and Software

- Target: M5Stack-StickS3
- Framework: Arduino
- Display stack: M5GFX and LVGL 9.5
- Dependencies: M5Unified 0.2.25 and M5Hat-18650C
- HAT I2C pins: SDA GPIO 8, SCL GPIO 0
- Display rotations: Rotation 0 and 2 are portrait; Rotation 1 and 3 are
  landscape.

## Build

Run these commands from the project directory:

```bash
pio run -e M5Stack-StickS3
pio run -e M5Stack-StickS3 -t upload
pio device monitor -b 115200
```

The current rotation is not stored in non-volatile memory. After a reboot the
device returns to Rotation 0 portrait mode.

## Button Controls

| Action | Function |
| --- | --- |
| Short press A | Cycle the charge current: 496 mA, 868 mA, and 992 mA |
| Short press B | Toggle BOOST / CHARGE MODE. The change is blocked while charging or when the battery voltage is too low. |
| Hold A or B for about 700 ms | Cycle the display direction: Rotation `0 -> 1 -> 2 -> 3 -> 0` |

Holding a button stops the existing animations, rebuilds the layout for the new
resolution, and starts the animations again. A hold event does not also trigger
the corresponding short-press action.

## Display Layout

- Portrait mode uses a smaller title font so the header does not overlap.
- The host battery percentage is right-aligned immediately to the left of the
  five-cell battery icon, with the complete group kept at the upper-right.
- The portrait footer uses two rows: charging status and mode on the first row,
  and the current setting on the second row.
- The battery ring panel is reduced in portrait mode to leave room for the
  two-row footer.

## Display Compensation

- During normal charging, the HAT VBAT display is reduced by about 0.1 V to
  counter the observed charging offset. The compensation is released near
  4.18 V so the display can still reach the full-charge voltage.
- During normal host-battery charging, the displayed percentage is reduced by
  about 5%. The correction is released at 95% and above so the indicator can
  still reach 100%.
- These adjustments affect the presentation only. Raw readings remain in use
  for low-voltage protection and boost-mode safety checks.

## Project Structure

- `src/main.cpp`: application state, sampling, buttons, UI, and animations.
- `src/lvgl_port_m5stack.cpp/.hpp`: LVGL and M5GFX display port and rotation.
- `include/black_hole_image.h`: embedded black-hole image resource.
- `platformio.ini`: PlatformIO build settings and dependency versions.
