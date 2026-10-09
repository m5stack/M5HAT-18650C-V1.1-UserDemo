/*
 *SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 *SPDX-License-Identifier: MIT
 */

#include <M5Hat_18650C.h>
#include <M5Unified.h>

#include <cmath>

#include "lvgl_port_m5stack.hpp"
#include "black_hole_image.h"

namespace {
constexpr float kLowBatteryVoltage   = 3.30f;
constexpr uint16_t kChargeCurrents[] = {496, 868, 992};
constexpr uint32_t kSamplePeriodMs   = 500;
constexpr uint32_t kToastPeriodMs    = 1800;
constexpr uint8_t kI2cErrorSamples   = 3;

constexpr uint32_t kBackground  = 0x07101C;
constexpr uint32_t kInk         = 0xF8F5FA;
constexpr uint32_t kMuted       = 0xB9B8D1;
constexpr uint32_t kPanel       = 0x111D2D;
constexpr uint32_t kPanelBorder = 0x32627A;
constexpr uint32_t kAccent      = 0x39EAF1;
constexpr uint32_t kTrack       = 0x24445D;
constexpr uint16_t kArcStart    = 135;
constexpr uint16_t kArcEnd      = 405;

constexpr uint32_t kYellow                            = 0xFFD17A;
constexpr uint32_t kBatteryEmpty                      = 0x35404C;
constexpr uint32_t kOrange                            = 0xF29E4C;
constexpr uint32_t kRed                               = 0xF16B6B;
constexpr uint32_t kGreen                             = 0x56D38C;
constexpr uint32_t kMagenta                           = 0xEE5ACB;
constexpr uint32_t kCyan                              = 0x61F5FF;
constexpr float kChargingVoltageDisplayCompensation   = 0.10f;
constexpr int kChargingHostBatteryDisplayCompensation = 5;
constexpr int kHostBatteryCompensationReleaseLevel    = 95;
constexpr float kVoltageCompensationReleaseLevel      = 4.18f;

M5Hat_18650C hat;
bool hatReady = false;
// Start in portrait orientation; long press cycles through rotations 0..3.
uint8_t displayRotation         = 0;
int16_t batteryCenterX          = 49;
int16_t batteryCenterY          = 36;
int16_t sparkleBaseY            = 36;
uint8_t currentLevel            = 1;
uint32_t lastSample             = 0;
uint32_t toastUntil             = 0;
uint8_t consecutiveReadFailures = 0;

lv_obj_t* batteryArc          = nullptr;
lv_obj_t* batteryHaloArc      = nullptr;
lv_obj_t* batteryValue        = nullptr;
lv_obj_t* batteryCaption      = nullptr;
lv_obj_t* voltageValue        = nullptr;
lv_obj_t* currentValue        = nullptr;
lv_obj_t* powerValue          = nullptr;
lv_obj_t* statusDot           = nullptr;
lv_obj_t* statusValue         = nullptr;
lv_obj_t* modeValue           = nullptr;
lv_obj_t* currentSetting      = nullptr;
lv_obj_t* hintValue           = nullptr;
lv_obj_t* hostBatteryValue    = nullptr;
lv_obj_t* hostBatteryCells[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
lv_obj_t* hostBatteryFills[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
lv_obj_t* batterySweep        = nullptr;
lv_obj_t* batterySweepGlow    = nullptr;
lv_obj_t* centerSparkle       = nullptr;
lv_obj_t* orbitParticles[5]   = {nullptr};
int lastHostLevel             = -1;
bool lastHostCharging         = false;

struct BorderLight {
    lv_obj_t* head;
    lv_obj_t* tail;
    int16_t x;
    int16_t y;
    int16_t width;
    int16_t height;
    uint32_t startColor;
    uint32_t endColor;
};

BorderLight borderLights[3];

void createUi();

/** Convert a 24-bit RGB value to the LVGL color type. */
lv_color_t color(uint32_t rgb)
{
    return lv_color_hex(rgb);
}

/** Format a voltage reading, including the invalid-reading placeholder. */
void setVoltageLabel(lv_obj_t* label, float value)
{
    if (isnan(value)) {
        lv_label_set_text(label, "--.-- V");
        return;
    }
    const long centivolts = lroundf(value * 100.0f);
    lv_label_set_text_fmt(label, "%ld.%02ld V", centivolts / 100, labs(centivolts % 100));
}

/** Format a signed value with three decimals and its engineering unit. */
void setSignedUnitLabel(lv_obj_t* label, float value, char unit)
{
    if (isnan(value)) {
        lv_label_set_text_fmt(label, "--.--- %c", unit);
        return;
    }
    const long millivalue = lroundf(value * 1000.0f);
    const long magnitude  = labs(millivalue);
    if (millivalue < 0) {
        lv_label_set_text_fmt(label, "-%ld.%03ld %c", magnitude / 1000, magnitude % 1000, unit);
    } else {
        lv_label_set_text_fmt(label, "%ld.%03ld %c", magnitude / 1000, magnitude % 1000, unit);
    }
}

/** Apply a text color to an LVGL object. */
void setTextColor(lv_obj_t* object, uint32_t rgb)
{
    lv_obj_set_style_text_color(object, color(rgb), LV_PART_MAIN);
}

/** Animation callback for the main battery arc and its halo. */
void animateBatteryValue(void* object, int32_t value)
{
    lv_arc_set_value(static_cast<lv_obj_t*>(object), value);
    lv_arc_set_value(batteryHaloArc, value);
}

/** Rotate the animated highlight sweep around the battery ring. */
void animateSweep(void*, int32_t angle)
{
    lv_arc_set_rotation(batterySweep, angle);
    lv_arc_set_rotation(batterySweepGlow, angle);
}

/** Move and recolor the small center sparkle during its pulse animation. */
void animateCenterSparkle(void* object, int32_t position)
{
    auto* sparkle         = static_cast<lv_obj_t*>(object);
    const lv_color_t tint = lv_color_mix(color(kMagenta), color(kCyan), position * 255 / 64);
    lv_obj_set_y(sparkle, sparkleBaseY + position);
    lv_obj_set_style_bg_color(sparkle, tint, LV_PART_MAIN);
    lv_obj_set_style_shadow_color(sparkle, tint, LV_PART_MAIN);
}

/** Place the decorative particles along their rotating orbits. */
void animateOrbit(void*, int32_t angle)
{
    constexpr int16_t kRadiusX[] = {31, 34, 35, 42, 45};
    constexpr int16_t kRadiusY[] = {31, 34, 35, 30, 32};
    for (int i = 0; i < 5; ++i) {
        const int phase     = i < 3 ? i * 120 : (i - 3) * 180 + 45;
        const float radians = (angle + phase) * 3.1415926f / 180.0f;
        const int16_t x     = static_cast<int16_t>(batteryCenterX + cosf(radians) * kRadiusX[i]);
        const int16_t y     = static_cast<int16_t>(batteryCenterY + sinf(radians) * kRadiusY[i]);
        lv_obj_set_pos(orbitParticles[i], x, y);
    }
}

/** Place one moving neon segment on a rectangular perimeter. */
void placeBorderSegment(lv_obj_t* segment, const BorderLight& light, int32_t distance, int16_t length)
{
    const int32_t perimeter = 2 * (light.width + light.height);
    distance                = (distance % perimeter + perimeter) % perimeter;
    int16_t x;
    int16_t y;
    bool horizontal;
    if (distance < light.width) {
        x          = light.x + distance;
        y          = light.y;
        horizontal = true;
    } else if (distance < light.width + light.height) {
        x          = light.x + light.width - 2;
        y          = light.y + distance - light.width;
        horizontal = false;
    } else if (distance < 2 * light.width + light.height) {
        x          = light.x + 2 * light.width + light.height - distance - 1;
        y          = light.y + light.height - 2;
        horizontal = true;
    } else {
        x          = light.x;
        y          = light.y + perimeter - distance - 1;
        horizontal = false;
    }
    lv_obj_set_size(segment, horizontal ? length : 2, horizontal ? 2 : length);
    lv_obj_set_pos(segment, x - (horizontal ? length / 2 : 0), y - (horizontal ? 0 : length / 2));
}

/** Animate a colored head and tail travelling around a panel border. */
void animateBorder(void* data, int32_t distance)
{
    auto& light             = *static_cast<BorderLight*>(data);
    const int32_t perimeter = 2 * (light.width + light.height);
    distance                = (distance % perimeter + perimeter) % perimeter;
    int32_t blend           = 0;
    if (distance < light.width) {
        blend = distance * 255 / light.width;
    } else if (distance < light.width + light.height) {
        blend = 255;
    } else if (distance < 2 * light.width + light.height) {
        blend = (2 * light.width + light.height - distance) * 255 / light.width;
    }
    const lv_color_t lightColor = lv_color_mix(color(light.endColor), color(light.startColor), blend);
    lv_obj_set_style_bg_color(light.head, lightColor, LV_PART_MAIN);
    lv_obj_set_style_shadow_color(light.head, lightColor, LV_PART_MAIN);
    lv_obj_set_style_bg_color(light.tail, lightColor, LV_PART_MAIN);
    placeBorderSegment(light.tail, light, distance - 10, 5);
    placeBorderSegment(light.head, light, distance, 9);
}

/** Pulse the status indicator shadow opacity. */
void animateStatusGlow(void* object, int32_t opacity)
{
    lv_obj_set_style_shadow_opa(static_cast<lv_obj_t*>(object), static_cast<lv_opa_t>(opacity), LV_PART_MAIN);
}

/** Animate the battery percentage arc toward a new target value. */
void setBatteryValueAnimated(int target)
{
    if (batteryArc == nullptr) return;
    const int current = lv_arc_get_value(batteryArc);
    if (current == target) return;

    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, batteryArc);
    lv_anim_set_exec_cb(&anim, animateBatteryValue);
    lv_anim_set_values(&anim, current, target);
    lv_anim_set_duration(&anim, 420);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_start(&anim);
}

/** Create a styled text label with the project's default typography. */
lv_obj_t* makeLabel(lv_obj_t* parent, const char* text, uint32_t rgb = kInk,
                    const lv_font_t* font = &lv_font_montserrat_14)
{
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    setTextColor(label, rgb);
    lv_obj_set_style_text_letter_space(label, 0, LV_PART_MAIN);
    return label;
}

/** Create a framed, opaque panel at an absolute screen position. */
lv_obj_t* makePanel(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h)
{
    lv_obj_t* panel = lv_obj_create(parent);
    lv_obj_remove_style_all(panel);
    lv_obj_set_pos(panel, x, y);
    lv_obj_set_size(panel, w, h);
    lv_obj_set_style_bg_color(panel, color(kPanel), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(panel, 5, LV_PART_MAIN);
    lv_obj_set_style_border_width(panel, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(panel, color(kPanelBorder), LV_PART_MAIN);
    return panel;
}

/** Create the moving head and tail objects used by a neon border. */
void makeBorderLight(lv_obj_t* screen, BorderLight& light, int16_t x, int16_t y, int16_t width, int16_t height,
                     uint32_t startRgb, uint32_t endRgb)
{
    light      = {nullptr, nullptr, x, y, width, height, startRgb, endRgb};
    light.tail = lv_obj_create(screen);
    lv_obj_remove_style_all(light.tail);
    lv_obj_set_size(light.tail, 5, 2);
    lv_obj_set_style_radius(light.tail, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(light.tail, color(startRgb), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(light.tail, LV_OPA_50, LV_PART_MAIN);
    light.head = lv_obj_create(screen);
    lv_obj_remove_style_all(light.head);
    lv_obj_set_size(light.head, 9, 2);
    lv_obj_set_style_radius(light.head, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(light.head, color(startRgb), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(light.head, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_shadow_color(light.head, color(startRgb), LV_PART_MAIN);
    lv_obj_set_style_shadow_width(light.head, 8, LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(light.head, LV_OPA_80, LV_PART_MAIN);
    placeBorderSegment(light.tail, light, -10, 5);
    placeBorderSegment(light.head, light, 0, 9);
}

/** Create a static horizontal or vertical gradient accent edge. */
void makeGradientEdge(lv_obj_t* screen, int16_t x, int16_t y, int16_t width, int16_t height, uint32_t startRgb,
                      uint32_t endRgb)
{
    lv_obj_t* edge = lv_obj_create(screen);
    lv_obj_remove_style_all(edge);
    lv_obj_set_pos(edge, x, y);
    lv_obj_set_size(edge, width, height);
    lv_obj_set_style_bg_color(edge, color(startRgb), LV_PART_MAIN);
    lv_obj_set_style_bg_grad_color(edge, color(endRgb), LV_PART_MAIN);
    lv_obj_set_style_bg_grad_dir(edge, LV_GRAD_DIR_HOR, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(edge, LV_OPA_COVER, LV_PART_MAIN);
}

/** Create a one-pixel decorative particle or separator mark. */
void makePixel(lv_obj_t* parent, int16_t x, int16_t y, uint32_t rgb, lv_opa_t opacity)
{
    lv_obj_t* pixel = lv_obj_create(parent);
    lv_obj_remove_style_all(pixel);
    lv_obj_set_pos(pixel, x, y);
    lv_obj_set_size(pixel, 1, 1);
    lv_obj_set_style_bg_color(pixel, color(rgb), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(pixel, opacity, LV_PART_MAIN);
}

/** Start all continuous UI animations after a screen is built. */
void startMotion()
{
    lv_anim_t sweep;
    lv_anim_init(&sweep);
    lv_anim_set_var(&sweep, batterySweep);
    lv_anim_set_exec_cb(&sweep, animateSweep);
    lv_anim_set_values(&sweep, 0, 359);
    lv_anim_set_duration(&sweep, 2600);
    lv_anim_set_repeat_count(&sweep, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&sweep, lv_anim_path_linear);
    lv_anim_start(&sweep);

    lv_anim_t orbit;
    lv_anim_init(&orbit);
    lv_anim_set_var(&orbit, orbitParticles[0]);
    lv_anim_set_exec_cb(&orbit, animateOrbit);
    lv_anim_set_values(&orbit, 0, 359);
    lv_anim_set_duration(&orbit, 3600);
    lv_anim_set_repeat_count(&orbit, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&orbit, lv_anim_path_linear);
    lv_anim_start(&orbit);

    lv_anim_t sparkle;
    lv_anim_init(&sparkle);
    lv_anim_set_var(&sparkle, centerSparkle);
    lv_anim_set_exec_cb(&sparkle, animateCenterSparkle);
    lv_anim_set_values(&sparkle, 0, 64);
    lv_anim_set_duration(&sparkle, 1600);
    lv_anim_set_reverse_duration(&sparkle, 1600);
    lv_anim_set_repeat_count(&sparkle, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&sparkle, lv_anim_path_ease_in_out);
    lv_anim_start(&sparkle);

    constexpr uint32_t kBorderDurations[] = {3100, 3900, 5200};
    for (int i = 0; i < 3; ++i) {
        lv_anim_t border;
        lv_anim_init(&border);
        lv_anim_set_var(&border, &borderLights[i]);
        lv_anim_set_exec_cb(&border, animateBorder);
        lv_anim_set_values(&border, 0, 2 * (borderLights[i].width + borderLights[i].height) - 1);
        lv_anim_set_duration(&border, kBorderDurations[i]);
        lv_anim_set_repeat_count(&border, LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_path_cb(&border, lv_anim_path_linear);
        lv_anim_start(&border);
    }

    lv_anim_t glow;
    lv_anim_init(&glow);
    lv_anim_set_var(&glow, statusDot);
    lv_anim_set_exec_cb(&glow, animateStatusGlow);
    lv_anim_set_values(&glow, 40, 190);
    lv_anim_set_duration(&glow, 900);
    lv_anim_set_reverse_duration(&glow, 900);
    lv_anim_set_repeat_count(&glow, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&glow, lv_anim_path_ease_in_out);
    lv_anim_start(&glow);
}

/** Show a temporary message in the footer in place of the current setting. */
void showToast(const char* text, uint32_t rgb)
{
    lv_label_set_text(hintValue, text);
    setTextColor(hintValue, rgb);
    lv_obj_remove_flag(hintValue, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(currentSetting, LV_OBJ_FLAG_HIDDEN);
    toastUntil = millis() + kToastPeriodMs;
}

/** Map the charger enum to the short label used by the UI. */
const char* chargeStateName(aw_chg_stat_t state)
{
    switch (state) {
        case AW_CHG_PROGRESS:
            return "Charger";
        case AW_CHG_DONE:
            return "Full";
        case AW_CHG_FAULT:
            return "Fault";
        case AW_CHG_READY:
        default:
            return "Ready";
    }
}

/** Map the charger enum to its semantic display color. */
uint32_t chargeStateColor(aw_chg_stat_t state)
{
    switch (state) {
        case AW_CHG_PROGRESS:
            return kYellow;
        case AW_CHG_DONE:
            return kGreen;
        case AW_CHG_FAULT:
            return kRed;
        case AW_CHG_READY:
        default:
            return kOrange;
    }
}

/** Refresh charger status, status color, and boost mode labels. */
void updateStatus(aw32257_status_t status)
{
    const uint32_t statusRgb = chargeStateColor(status.stat);
    lv_obj_set_style_bg_color(statusDot, color(statusRgb), LV_PART_MAIN);
    lv_obj_set_style_shadow_color(statusDot, color(statusRgb), LV_PART_MAIN);
    lv_label_set_text(statusValue, chargeStateName(status.stat));
    setTextColor(statusValue, statusRgb);
    lv_label_set_text(modeValue, status.boost ? "BOOST" : "AUTO");
    setTextColor(modeValue, status.boost ? kAccent : kInk);
}

/** Refresh the host battery percentage, color, and five-cell indicator. */
void updateHostPower()
{
    int level = M5.Power.getBatteryLevel();
    if (level < 0) level = 0;
    if (level > 100) level = 100;
    const bool charging = M5.Power.isCharging() == m5::Power_Class::is_charging;
    // Apply the correction in the normal charging range, then release it near
    // full so the indicator can still reach 100% instead of sticking at 95%.
    const int displayLevel =
        charging && level < kHostBatteryCompensationReleaseLevel
            ? (level > kChargingHostBatteryDisplayCompensation ? level - kChargingHostBatteryDisplayCompensation : 0)
            : level;
    if (displayLevel != lastHostLevel || charging != lastHostCharging) {
        if (displayLevel != lastHostLevel) {
            lv_label_set_text_fmt(hostBatteryValue, "%d%%", displayLevel);
        }
        lv_obj_set_style_text_color(hostBatteryValue, color(charging ? kGreen : kYellow), LV_PART_MAIN);
        for (int i = 0; i < 5; ++i) {
            int cellLevel = displayLevel - i * 20;
            if (cellLevel < 0) cellLevel = 0;
            if (cellLevel > 20) cellLevel = 20;
            const int fillWidth = (cellLevel * 3 + 10) / 20;
            lv_obj_set_style_bg_color(hostBatteryFills[i], color(charging ? kGreen : kYellow), LV_PART_MAIN);
            lv_obj_set_width(hostBatteryFills[i], fillWidth);
            if (fillWidth > 0) {
                lv_obj_remove_flag(hostBatteryFills[i], LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(hostBatteryFills[i], LV_OBJ_FLAG_HIDDEN);
            }
        }
        lastHostLevel    = displayLevel;
        lastHostCharging = charging;
    }
}

/** Reapply INA226/AW32257 configuration after the HAT was unplugged. */
bool reinitializeHatAfterI2cRecovery()
{
    // INA226 loses its calibration register when the HAT is unplugged. Re-run
    // the library initialization after a confirmed error streak so current and
    // power measurements are restored when the HAT is connected again.
    const bool ready = hat.begin(&Wire, -1, -1);
    if (!ready) {
        return false;
    }
    hat.setBatteryVoltageRange(3.0f, 4.2f);
    hat.setChargeCurrent(kChargeCurrents[currentLevel]);
    return true;
}

/** Read HAT measurements, apply display compensation, and refresh the UI. */
void updateReadings()
{
    updateHostPower();
    if (toastUntil != 0 && static_cast<int32_t>(millis() - toastUntil) >= 0) {
        lv_obj_add_flag(hintValue, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(currentSetting, LV_OBJ_FLAG_HIDDEN);
        toastUntil = 0;
    }
    if (!hatReady) {
        lv_label_set_text(statusValue, "NO HAT");
        lv_label_set_text(modeValue, "--");
        setTextColor(statusValue, kRed);
        lv_obj_set_style_bg_color(statusDot, color(kRed), LV_PART_MAIN);
        lv_obj_set_style_shadow_color(statusDot, color(kRed), LV_PART_MAIN);
        return;
    }

    if (consecutiveReadFailures >= kI2cErrorSamples) {
        reinitializeHatAfterI2cRecovery();
    }

    const float voltage  = hat.getBatteryVoltage();
    const float current  = hat.getBatteryCurrent();
    const float power    = hat.getBatteryPower();
    const uint8_t failed = (isnan(voltage) ? 1 : 0) | (isnan(current) ? 2 : 0) | (isnan(power) ? 4 : 0);
    if (failed != 0) {
        const bool logFailure = consecutiveReadFailures == 0 || consecutiveReadFailures == kI2cErrorSamples - 1;
        if (consecutiveReadFailures < kI2cErrorSamples) ++consecutiveReadFailures;
        if (logFailure) {
            Serial.printf("I2C read failure at %lu ms: VBAT=%d IBAT=%d POWER=%d streak=%u\n",
                          static_cast<unsigned long>(millis()), !!(failed & 1), !!(failed & 2), !!(failed & 4),
                          consecutiveReadFailures);
        }
        if (consecutiveReadFailures < kI2cErrorSamples) return;
        lv_label_set_text(batteryValue, "--%");
        lv_label_set_text(batteryCaption, "--.-- V");
        lv_label_set_text(voltageValue, "--.-- V");
        lv_label_set_text(currentValue, "--.--- A");
        lv_label_set_text(powerValue, "--.--- W");
        setBatteryValueAnimated(0);
        lv_label_set_text(statusValue, "I2C ERROR");
        lv_label_set_text(modeValue, "--");
        setTextColor(statusValue, kRed);
        lv_obj_set_style_bg_color(statusDot, color(kRed), LV_PART_MAIN);
        lv_obj_set_style_shadow_color(statusDot, color(kRed), LV_PART_MAIN);
        return;
    }

    if (consecutiveReadFailures != 0) {
        Serial.printf("I2C readings recovered at %lu ms after %u failed sample(s)\n",
                      static_cast<unsigned long>(millis()), consecutiveReadFailures);
        consecutiveReadFailures = 0;
    }

    // The HAT library estimates percentage from voltage by reading VBAT again.
    const aw32257_status_t status = hat.getChargerStatus();
    // Charging raises the sensed VBAT by about 0.1 V. Compensate the display and
    // SOC only; protection decisions below continue to use the raw voltage.
    const float displayVoltage = status.stat == AW_CHG_PROGRESS && voltage < kVoltageCompensationReleaseLevel
                                     ? voltage - kChargingVoltageDisplayCompensation
                                     : voltage;
    const float percentage     = (displayVoltage - 3.0f) / (4.2f - 3.0f) * 100.0f;

    int soc = static_cast<int>(percentage + 0.5f);
    if (soc < 0) soc = 0;
    if (soc > 100) soc = 100;
    setBatteryValueAnimated(soc);
    lv_label_set_text_fmt(batteryValue, "%d%%", soc);
    setVoltageLabel(batteryCaption, displayVoltage);
    setVoltageLabel(voltageValue, displayVoltage);
    setSignedUnitLabel(currentValue, current, 'A');
    setSignedUnitLabel(powerValue, power, 'W');
    updateStatus(status);

    if (status.stat == AW_CHG_PROGRESS && hat.isBoostMode()) {
        hat.setBoostMode(false);
        showToast("BOOST LOCKED", kYellow);
    } else if (hat.isBoostMode() && voltage < kLowBatteryVoltage) {
        hat.setBoostMode(false);
        showToast("LOW BATTERY", kRed);
    }
}

/** Process short-press actions and four-step rotation holds. */
void handleButtons()
{
    if (M5.BtnA.wasHold() || M5.BtnB.wasHold()) {
        displayRotation = static_cast<uint8_t>((displayRotation + 1) & 3U);
        lv_anim_delete_all();
        lv_obj_clean(lv_screen_active());
        lvgl_port_set_orientation(displayRotation);
        lastHostLevel    = -1;
        lastHostCharging = false;
        createUi();
        startMotion();
        updateHostPower();
        char rotationToast[12];
        snprintf(rotationToast, sizeof(rotationToast), "ROTATION %u", displayRotation);
        showToast(rotationToast, kAccent);
        return;
    }

    if (M5.BtnA.wasPressed()) {
        currentLevel = static_cast<uint8_t>((currentLevel + 1) % 3);
        if (hatReady) {
            hat.setChargeCurrent(kChargeCurrents[currentLevel]);
        }
        const unsigned tenths = (kChargeCurrents[currentLevel] + 50) / 100;
        lv_label_set_text_fmt(currentSetting, "CURRENT %u.%uA", tenths / 10, tenths % 10);
        showToast("CURRENT SET", kAccent);
    }

    if (M5.BtnB.wasPressed()) {
        if (!hatReady) {
            showToast("HAT NOT READY", kRed);
            return;
        }
        const float voltage = hat.getBatteryVoltage();
        if (hat.isCharging()) {
            showToast("CHARGE LOCK", kYellow);
            return;
        }
        if (!hat.isBoostMode() && (isnan(voltage) || voltage < kLowBatteryVoltage)) {
            showToast("LOW BATTERY", kRed);
            return;
        }
        hat.setBoostMode(!hat.isBoostMode());
        showToast(hat.isBoostMode() ? "BOOST ON" : "CHARGE MODE", kAccent);
    }
}

/** Build the complete screen using the active portrait or landscape layout. */
void createUi()
{
    lv_obj_t* screen                = lv_screen_active();
    const bool portrait             = (displayRotation == 0 || displayRotation == 2);
    batteryCenterX                  = portrait ? 62 : 49;
    batteryCenterY                  = portrait ? 42 : 36;
    const int16_t screenWidth       = portrait ? 135 : 240;
    const int16_t panelX            = portrait ? 5 : 8;
    const int16_t batteryY          = portrait ? 33 : 33;
    const int16_t batteryWidth      = portrait ? 125 : 98;
    const int16_t batteryHeight     = portrait ? 84 : 73;
    const int16_t metricsX          = portrait ? 5 : 112;
    const int16_t metricsY          = portrait ? 121 : 33;
    sparkleBaseY                    = portrait ? metricsY : 36;
    const int16_t metricsWidth      = portrait ? 125 : 120;
    const int16_t metricsHeight     = 73;
    const int16_t statusY           = portrait ? 198 : 111;
    const int16_t statusWidth       = portrait ? 125 : 224;
    const int16_t statusHeight      = portrait ? 40 : 22;
    const int16_t hostBatteryGroupX = portrait ? 65 : 170;
    lv_obj_set_style_bg_color(screen, color(kBackground), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    const lv_font_t* titleFont       = portrait ? &lv_font_montserrat_12 : &lv_font_montserrat_16;
    const lv_font_t* versionFont     = portrait ? &lv_font_montserrat_10 : &lv_font_montserrat_12;
    const lv_font_t* hostBatteryFont = portrait ? &lv_font_montserrat_10 : &lv_font_montserrat_12;
    lv_obj_t* title                  = makeLabel(screen, "HAT 18650C", kInk, titleFont);
    lv_obj_set_pos(title, portrait ? 5 : 8, portrait ? 0 : 4);
    lv_obj_t* version = makeLabel(screen, "V1.1", kAccent, versionFont);
    // In portrait mode the version sits under the title, leaving the right side
    // clear for the percentage and five-cell battery indicator.
    lv_obj_set_pos(version, portrait ? 5 : 113, portrait ? 14 : 7);
    hostBatteryValue = makeLabel(screen, "--%", kYellow, hostBatteryFont);
    lv_obj_set_size(hostBatteryValue, 34, 17);
    lv_obj_set_pos(hostBatteryValue, hostBatteryGroupX, 5);
    lv_obj_set_style_text_align(hostBatteryValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_obj_t* hostBatteryFrame = lv_obj_create(screen);
    lv_obj_remove_style_all(hostBatteryFrame);
    lv_obj_set_pos(hostBatteryFrame, hostBatteryGroupX + 38, 6);
    lv_obj_set_size(hostBatteryFrame, 22, 13);
    lv_obj_set_style_radius(hostBatteryFrame, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(hostBatteryFrame, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(hostBatteryFrame, color(kInk), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(hostBatteryFrame, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_t* batteryTip = lv_obj_create(screen);
    lv_obj_remove_style_all(batteryTip);
    lv_obj_set_pos(batteryTip, hostBatteryGroupX + 60, 10);
    lv_obj_set_size(batteryTip, 2, 5);
    lv_obj_set_style_bg_color(batteryTip, color(kInk), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(batteryTip, LV_OPA_COVER, LV_PART_MAIN);
    for (int i = 0; i < 5; ++i) {
        hostBatteryCells[i] = lv_obj_create(hostBatteryFrame);
        lv_obj_remove_style_all(hostBatteryCells[i]);
        lv_obj_set_pos(hostBatteryCells[i], 1 + i * 4, 3);
        lv_obj_set_size(hostBatteryCells[i], 3, 7);
        lv_obj_set_style_bg_color(hostBatteryCells[i], color(kBatteryEmpty), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(hostBatteryCells[i], LV_OPA_COVER, LV_PART_MAIN);
        hostBatteryFills[i] = lv_obj_create(hostBatteryCells[i]);
        lv_obj_remove_style_all(hostBatteryFills[i]);
        lv_obj_set_size(hostBatteryFills[i], 3, 7);
        lv_obj_set_style_bg_color(hostBatteryFills[i], color(kYellow), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(hostBatteryFills[i], LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_add_flag(hostBatteryFills[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_t* rule = lv_obj_create(screen);
    lv_obj_remove_style_all(rule);
    lv_obj_set_pos(rule, portrait ? 5 : 8, 26);
    lv_obj_set_size(rule, screenWidth - (portrait ? 10 : 16), 1);
    lv_obj_set_style_bg_color(rule, color(kCyan), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(rule, LV_OPA_70, LV_PART_MAIN);

    lv_obj_t* batteryPanel = makePanel(screen, panelX, batteryY, batteryWidth, batteryHeight);
    lv_obj_set_style_border_color(batteryPanel, color(kCyan), LV_PART_MAIN);
    lv_obj_set_style_shadow_color(batteryPanel, color(kCyan), LV_PART_MAIN);
    lv_obj_set_style_shadow_width(batteryPanel, 8, LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(batteryPanel, LV_OPA_80, LV_PART_MAIN);
    for (int x = 8; x < 94; x += 10) {
        makePixel(batteryPanel, x, 5, kCyan, LV_OPA_40);
        makePixel(batteryPanel, x, 66, kCyan, LV_OPA_40);
    }
    for (int y = 15; y < 61; y += 11) {
        makePixel(batteryPanel, 5, y, kCyan, LV_OPA_40);
        makePixel(batteryPanel, 91, y, kMagenta, LV_OPA_40);
    }
    batteryHaloArc = lv_arc_create(batteryPanel);
    lv_obj_set_size(batteryHaloArc, 70, 70);
    lv_obj_center(batteryHaloArc);
    lv_arc_set_range(batteryHaloArc, 0, 100);
    lv_arc_set_value(batteryHaloArc, 0);
    lv_arc_set_bg_angles(batteryHaloArc, kArcStart, kArcEnd);
    lv_arc_set_angles(batteryHaloArc, kArcStart, kArcEnd);
    lv_obj_remove_style(batteryHaloArc, nullptr, LV_PART_KNOB);
    lv_obj_set_style_arc_opa(batteryHaloArc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_width(batteryHaloArc, 11, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(batteryHaloArc, color(kCyan), LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(batteryHaloArc, LV_OPA_30, LV_PART_INDICATOR);
    batteryArc = lv_arc_create(batteryPanel);
    lv_obj_set_size(batteryArc, 64, 64);
    lv_obj_center(batteryArc);
    lv_arc_set_range(batteryArc, 0, 100);
    lv_arc_set_value(batteryArc, 0);
    lv_arc_set_bg_angles(batteryArc, kArcStart, kArcEnd);
    lv_arc_set_angles(batteryArc, kArcStart, kArcEnd);
    lv_obj_remove_style(batteryArc, nullptr, LV_PART_KNOB);
    lv_obj_set_style_arc_width(batteryArc, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_color(batteryArc, color(kTrack), LV_PART_MAIN);
    lv_obj_set_style_arc_width(batteryArc, 6, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(batteryArc, color(kCyan), LV_PART_INDICATOR);

    batterySweepGlow = lv_arc_create(batteryPanel);
    lv_obj_set_size(batterySweepGlow, 72, 72);
    lv_obj_center(batterySweepGlow);
    lv_arc_set_bg_angles(batterySweepGlow, 0, 42);
    lv_obj_remove_style(batterySweepGlow, nullptr, LV_PART_KNOB);
    lv_obj_set_style_arc_width(batterySweepGlow, 8, LV_PART_MAIN);
    lv_obj_set_style_arc_color(batterySweepGlow, color(kCyan), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(batterySweepGlow, LV_OPA_30, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(batterySweepGlow, LV_OPA_TRANSP, LV_PART_INDICATOR);
    batterySweep = lv_arc_create(batteryPanel);
    lv_obj_set_size(batterySweep, 72, 72);
    lv_obj_center(batterySweep);
    lv_arc_set_bg_angles(batterySweep, 0, 42);
    lv_obj_remove_style(batterySweep, nullptr, LV_PART_KNOB);
    lv_obj_set_style_arc_width(batterySweep, 2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(batterySweep, color(kInk), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(batterySweep, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(batterySweep, LV_OPA_TRANSP, LV_PART_INDICATOR);

    batteryValue = makeLabel(batteryPanel, "--%", kInk, &lv_font_montserrat_20);
    lv_obj_set_size(batteryValue, 70, 24);
    lv_obj_set_pos(batteryValue, batteryCenterX - 35, batteryCenterY - 16);
    lv_obj_set_style_text_align(batteryValue, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    batteryCaption = makeLabel(batteryPanel, "--.-- V", kMuted, &lv_font_montserrat_10);
    lv_obj_set_size(batteryCaption, 70, 14);
    lv_obj_set_pos(batteryCaption, batteryCenterX - 35, batteryCenterY + 9);
    lv_obj_set_style_text_align(batteryCaption, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    for (int i = 0; i < 18; ++i) {
        const float radians = i * 2.0f * 3.1415926f / 18.0f;
        const int16_t x     = static_cast<int16_t>(batteryCenterX + cosf(radians) * 36.0f);
        const int16_t y     = static_cast<int16_t>(batteryCenterY + sinf(radians) * 36.0f);
        makePixel(batteryPanel, x, y, i % 4 == 0 ? kMagenta : kCyan, LV_OPA_70);
    }
    for (int i = 0; i < 14; ++i) {
        const float radians = (i * 360.0f / 14.0f + (i % 3) * 7.0f) * 3.1415926f / 180.0f;
        const int16_t x     = static_cast<int16_t>(batteryCenterX + cosf(radians) * (39 + (i * 5) % 7));
        const int16_t y     = static_cast<int16_t>(batteryCenterY + sinf(radians) * (29 + (i * 3) % 5));
        const uint32_t tint = i % 4 == 0 ? kMagenta : kCyan;
        lv_obj_t* particle  = lv_obj_create(batteryPanel);
        lv_obj_remove_style_all(particle);
        lv_obj_set_pos(particle, x, y);
        lv_obj_set_size(particle, i % 4 == 0 ? 3 : 2, i % 4 == 0 ? 3 : 2);
        lv_obj_set_style_radius(particle, LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_bg_color(particle, color(tint), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(particle, i % 3 == 0 ? LV_OPA_COVER : LV_OPA_70, LV_PART_MAIN);
        if (i % 2 == 0) {
            lv_obj_set_style_shadow_color(particle, color(tint), LV_PART_MAIN);
            lv_obj_set_style_shadow_width(particle, 5, LV_PART_MAIN);
            lv_obj_set_style_shadow_opa(particle, LV_OPA_70, LV_PART_MAIN);
        }
    }
    for (int i = 0; i < 5; ++i) {
        orbitParticles[i] = lv_obj_create(batteryPanel);
        lv_obj_remove_style_all(orbitParticles[i]);
        lv_obj_set_size(orbitParticles[i], i == 0 ? 4 : 3, i == 0 ? 4 : 3);
        lv_obj_set_style_radius(orbitParticles[i], LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_bg_color(orbitParticles[i], color(i == 1 || i == 4 ? kMagenta : kCyan), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(orbitParticles[i], LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_shadow_color(orbitParticles[i], color(i == 1 || i == 4 ? kMagenta : kCyan), LV_PART_MAIN);
        lv_obj_set_style_shadow_width(orbitParticles[i], i < 3 ? 5 : 6, LV_PART_MAIN);
        lv_obj_set_style_shadow_opa(orbitParticles[i], LV_OPA_70, LV_PART_MAIN);
    }
    animateOrbit(nullptr, 0);

    lv_obj_t* metrics = makePanel(screen, metricsX, metricsY, metricsWidth, metricsHeight);
    lv_obj_set_style_border_color(metrics, color(kPanelBorder), LV_PART_MAIN);
    lv_obj_set_style_shadow_color(metrics, color(kMagenta), LV_PART_MAIN);
    lv_obj_set_style_shadow_width(metrics, 8, LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(metrics, LV_OPA_80, LV_PART_MAIN);
    for (int x = 7; x < 116; x += 11) {
        makePixel(metrics, x, 24, kCyan, LV_OPA_20);
        makePixel(metrics, x, 46, kMagenta, LV_OPA_20);
    }
    lv_obj_t* vCaption = makeLabel(metrics, "VBAT", kMuted, &lv_font_montserrat_12);
    lv_obj_set_size(vCaption, 43, 17);
    lv_obj_set_pos(vCaption, 7, 7);
    voltageValue = makeLabel(metrics, "--.-- V", kInk, &lv_font_montserrat_12);
    lv_obj_set_size(voltageValue, 69, 17);
    lv_obj_set_pos(voltageValue, 47, 7);
    lv_label_set_long_mode(voltageValue, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(voltageValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_obj_t* iCaption = makeLabel(metrics, "IBAT", kMuted, &lv_font_montserrat_12);
    lv_obj_set_size(iCaption, 33, 17);
    lv_obj_set_pos(iCaption, 7, 28);
    currentValue = makeLabel(metrics, "--.--- A", kInk, &lv_font_montserrat_12);
    lv_obj_set_size(currentValue, 60, 17);
    lv_obj_set_pos(currentValue, 56, 28);
    lv_label_set_long_mode(currentValue, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(currentValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_obj_t* blackHole = lv_image_create(metrics);
    lv_image_set_src(blackHole, &black_hole_image);
    lv_obj_set_pos(blackHole, 45, 10);
    lv_obj_t* pCaption = makeLabel(metrics, "POWER", kMuted, &lv_font_montserrat_10);
    lv_obj_set_size(pCaption, 43, 15);
    lv_obj_set_pos(pCaption, 7, 51);
    powerValue = makeLabel(metrics, "--.--- W", kInk, &lv_font_montserrat_12);
    lv_obj_set_size(powerValue, 69, 17);
    lv_obj_set_pos(powerValue, 47, 49);
    lv_label_set_long_mode(powerValue, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(powerValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);

    if (!portrait) {
        makeGradientEdge(screen, 116, 33, 112, 2, kCyan, kMagenta);
        makeGradientEdge(screen, 116, 104, 112, 2, kCyan, kMagenta);
        makeGradientEdge(screen, 112, 37, 2, 65, kCyan, kCyan);
        makeGradientEdge(screen, 230, 37, 2, 65, kMagenta, kMagenta);
        makeGradientEdge(screen, 166, 32, 11, 1, kCyan, kCyan);
        makeGradientEdge(screen, 181, 32, 5, 1, kCyan, kCyan);
        makeGradientEdge(screen, 189, 32, 3, 1, kCyan, kCyan);
        makeGradientEdge(screen, 160, 105, 11, 1, kCyan, kCyan);
        makeGradientEdge(screen, 177, 105, 5, 1, kMagenta, kMagenta);
        makeGradientEdge(screen, 153, 80, 10, 1, kCyan, kMagenta);
        makeGradientEdge(screen, 216, 80, 9, 1, kYellow, kMagenta);
    } else {
        makeGradientEdge(screen, metricsX + 4, metricsY, metricsWidth - 8, 2, kCyan, kMagenta);
        makeGradientEdge(screen, metricsX + 4, metricsY + metricsHeight - 2, metricsWidth - 8, 2, kCyan, kMagenta);
        makeGradientEdge(screen, metricsX, metricsY + 4, 2, metricsHeight - 8, kCyan, kCyan);
        makeGradientEdge(screen, metricsX + metricsWidth - 2, metricsY + 4, 2, metricsHeight - 8, kMagenta, kMagenta);
    }

    lv_obj_t* statusPanel = makePanel(screen, panelX, statusY, statusWidth, statusHeight);
    lv_obj_set_style_border_color(statusPanel, color(kAccent), LV_PART_MAIN);
    lv_obj_set_style_shadow_color(statusPanel, color(kCyan), LV_PART_MAIN);
    lv_obj_set_style_shadow_width(statusPanel, 5, LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(statusPanel, LV_OPA_60, LV_PART_MAIN);
    statusDot = lv_obj_create(statusPanel);
    lv_obj_remove_style_all(statusDot);
    lv_obj_set_size(statusDot, 7, 7);
    lv_obj_set_pos(statusDot, 6, portrait ? 6 : 7);
    lv_obj_set_style_radius(statusDot, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(statusDot, color(kMuted), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(statusDot, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_shadow_color(statusDot, color(kCyan), LV_PART_MAIN);
    lv_obj_set_style_shadow_width(statusDot, 7, LV_PART_MAIN);
    statusValue = makeLabel(statusPanel, "STARTING", kMuted, &lv_font_montserrat_12);
    lv_obj_set_size(statusValue, portrait ? 60 : 68, 18);
    lv_obj_set_pos(statusValue, 18, portrait ? 2 : 2);
    lv_label_set_long_mode(statusValue, LV_LABEL_LONG_CLIP);
    lv_obj_t* modeCaption = makeLabel(statusPanel, "MODE", kMuted, &lv_font_montserrat_10);
    lv_obj_set_size(modeCaption, 40, 11);
    lv_obj_set_pos(modeCaption, portrait ? 76 : 179, portrait ? 2 : 0);
    lv_obj_set_style_text_align(modeCaption, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    modeValue = makeLabel(statusPanel, "AUTO", kMuted, &lv_font_montserrat_10);
    lv_obj_set_size(modeValue, 40, 11);
    lv_obj_set_pos(modeValue, portrait ? 76 : 179, portrait ? 13 : 10);
    lv_obj_set_style_text_align(modeValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    lv_obj_t* currentIcon = lv_arc_create(statusPanel);
    lv_obj_set_pos(currentIcon, portrait ? 7 : 88, portrait ? 26 : 6);
    lv_obj_set_size(currentIcon, 9, 9);
    lv_arc_set_bg_angles(currentIcon, 25, 300);
    lv_obj_remove_style(currentIcon, nullptr, LV_PART_KNOB);
    lv_obj_set_style_arc_width(currentIcon, 1, LV_PART_MAIN);
    lv_obj_set_style_arc_color(currentIcon, color(kMagenta), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(currentIcon, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(currentIcon, LV_OPA_TRANSP, LV_PART_INDICATOR);
    makePixel(statusPanel, portrait ? 11 : 92, portrait ? 30 : 10, kInk, LV_OPA_COVER);
    currentSetting = makeLabel(statusPanel, "CURRENT 0.9A", kMuted, &lv_font_montserrat_10);
    lv_obj_set_size(currentSetting, portrait ? 78 : 80, 14);
    lv_obj_set_pos(currentSetting, portrait ? 20 : 98, portrait ? 23 : 5);
    lv_obj_set_style_text_align(currentSetting, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    hintValue = makeLabel(statusPanel, "", kMuted, &lv_font_montserrat_10);
    lv_obj_set_size(hintValue, portrait ? 78 : 80, 14);
    lv_obj_set_pos(hintValue, portrait ? 20 : 98, portrait ? 23 : 5);
    lv_label_set_long_mode(hintValue, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(hintValue, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_add_flag(hintValue, LV_OBJ_FLAG_HIDDEN);

    makeBorderLight(screen, borderLights[0], panelX, batteryY, batteryWidth, batteryHeight, kCyan, kCyan);
    makeBorderLight(screen, borderLights[1], metricsX, metricsY, metricsWidth, metricsHeight, kCyan, kMagenta);
    makeBorderLight(screen, borderLights[2], panelX, statusY, statusWidth, statusHeight, kCyan, kMagenta);
    centerSparkle = lv_obj_create(screen);
    lv_obj_remove_style_all(centerSparkle);
    lv_obj_set_pos(centerSparkle, portrait ? 66 : 108, sparkleBaseY);
    lv_obj_set_size(centerSparkle, 3, 3);
    lv_obj_set_style_radius(centerSparkle, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(centerSparkle, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(centerSparkle, 7, LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(centerSparkle, LV_OPA_80, LV_PART_MAIN);
    animateCenterSparkle(centerSparkle, 0);
}
}  // namespace

/** Initialize hardware, the display port, the UI, and the HAT driver. */
void setup()
{
    auto config = M5.config();
#if defined(STICKS3)
    config.output_power = false;
#endif
    M5.begin(config);
    Serial.begin(115200);
    M5.BtnA.setHoldThresh(700);
    M5.BtnB.setHoldThresh(700);
    M5.Display.setRotation(0);
    M5.Display.setBrightness(165);

    lvgl_port_init(M5.Display);
    createUi();
    startMotion();
    updateHostPower();

    hatReady = hat.begin(&Wire, 8, 0);
    if (!Wire.setClock(100000)) {
        Serial.println("I2C clock change to 100 kHz failed");
    }
    if (hatReady) {
        hat.setBatteryVoltageRange(3.0f, 4.2f);
        hat.setChargeCurrent(kChargeCurrents[currentLevel]);
        showToast("HAT READY", kGreen);
    } else {
        showToast("HAT NOT FOUND", kRed);
    }
}

/** Run input, periodic sampling, LVGL timers, and the display refresh loop. */
void loop()
{
    M5.update();
    handleButtons();

    const uint32_t now = millis();
    if (now - lastSample >= kSamplePeriodMs) {
        lastSample = now;
        updateReadings();
    }

    lvgl_port_handle();
    delay(2);
}
