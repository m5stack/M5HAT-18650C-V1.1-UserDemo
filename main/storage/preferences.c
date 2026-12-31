#include "storage/preferences.h"
#include "model/model.h"
#include <stddef.h>
#include "nvs_flash.h"
#include "esp_log.h"

static const char *TAG = "stick_ui";
static nvs_handle_t settings;
static uint8_t last_volume;
static Light last_light;

// The marker lives outside the two namespaces being reset. Replay on interrupted power.
bool factory_reset(bool request)
{
    nvs_handle_t transaction;
    if (!settings || nvs_open("cellscope_tx", NVS_READWRITE, &transaction) != ESP_OK) return false;
    uint8_t pending = 0;
    esp_err_t err   = nvs_get_u8(transaction, "factory", &pending);
    if (err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
    if (request && err == ESP_OK) {
        pending = 1;
        err     = nvs_set_u8(transaction, "factory", 1);
        if (err == ESP_OK) err = nvs_commit(transaction);
    }
    if (pending && err == ESP_OK) {
        nvs_handle_t cells;
        err = nvs_flash_init_partition("history");
        if (err == ESP_OK) err = nvs_open_from_partition("history", "cells", NVS_READWRITE, &cells);
        if (err == ESP_OK) {
            err = nvs_erase_all(cells);
            if (err == ESP_OK) err = nvs_commit(cells);
            nvs_close(cells);
        }
        if (err == ESP_OK) err = nvs_erase_all(settings);
        if (err == ESP_OK) err = nvs_commit(settings);
        if (err == ESP_OK) err = nvs_erase_key(transaction, "factory");
        if (err == ESP_OK) err = nvs_commit(transaction);
    }
    nvs_close(transaction);
    return err == ESP_OK;
}

// Persist one self-contained NVS value so power loss cannot mix generations.
typedef struct {
    Options options;
    uint16_t capacity;
    uint8_t flags, volume;
} SavedPreferences;

static bool restore_options(Model *m, Options options)
{
    unsigned saved_code = options.custom_code;
    options.custom_code = restore_charge_code(saved_code);
    if (!options_valid(options)) return false;
    m->prefs.options = options;
    m->charger       = preset_limits(m, options.preset);
    // Only the newest valid record determines whether a rewrite is necessary.
    m->save_prefs = options.custom_code != saved_code;
    return true;
}

void load_preferences(Model *m)
{
    last_volume = m->prefs.volume;
    last_light  = m->prefs.light;
    m->portrait = m->motion.portrait = true;
    if (nvs_flash_init() != ESP_OK || nvs_open("hat18650_ui", NVS_READWRITE, &settings) != ESP_OK ||
        !factory_reset(false)) {
        m->settings_error = true;
        ESP_LOGW(TAG, "Preferences available for this session only");
        return;
    }
    Calibration cal = {0};
    size_t size     = sizeof(cal);
    if (nvs_get_blob(settings, "ina_v1", &cal, &size) == ESP_OK &&
        (size == sizeof(cal) || size == offsetof(Calibration, noise_ma)) && calibration_valid(cal)) {
        if (size < sizeof(cal)) calibration_migrate(&cal);
        m->calibration = cal;
    }
    uint16_t capacity;
    // Older firmware stored zero for an unconfigured cell.
    if (nvs_get_u16(settings, "cell_mah", &capacity) == ESP_OK && capacity >= 1000 && capacity <= 4000 &&
        capacity % 100 == 0) {
        m->capacity = capacity;
    }
    uint32_t limits;
    if (nvs_get_u32(settings, "limits_v1", &limits) == ESP_OK && (limits >> 16) <= UINT8_MAX) {
        Options legacy     = m->prefs.options;
        legacy.preset      = CUSTOM;
        legacy.custom_code = limits >> 16;
        legacy.custom_mv   = limits & 0xffff;
        restore_options(m, legacy);
    }
    Options options;
    size = sizeof(options);
    if (nvs_get_blob(settings, "options_v1", &options, &size) == ESP_OK && size == sizeof(options))
        restore_options(m, options);
    BatteryRecord record;
    size = sizeof(record);
    if (nvs_get_blob(settings, "battery_v1", &record, &size) == ESP_OK && size == sizeof(record))
        model_restore(m, &record);
    SavedPreferences saved;
    size = sizeof(saved);
    uint8_t flags, volume;
    if (nvs_get_blob(settings, "prefs_v2", &saved, &size) == ESP_OK && size == sizeof(saved) && saved.volume <= 100 &&
        saved.capacity >= 1000 && saved.capacity <= 4000 && saved.capacity % 100 == 0 && !(saved.flags & 0x80) &&
        restore_options(m, saved.options)) {
        m->capacity     = saved.capacity;
        flags           = saved.flags;
        m->prefs.volume = saved.volume;
    } else if (nvs_get_u8(settings, "prefs_v1", &flags) != ESP_OK) {
        m->first_use = true;
        return;
    } else if (nvs_get_u8(settings, "volume", &volume) == ESP_OK && volume <= 100) {
        m->prefs.volume = volume;
    } else if (!(flags & (1u << 2))) {
        m->prefs.volume = 0;
    }
    m->first_use     = (flags & (1u << 6)) != 0;
    m->prefs.chinese = flags & (1u << 0);
    m->prefs.rotate  = flags & (1u << 1);
    if (!m->prefs.rotate) m->portrait = flags & (1u << 3);
    unsigned light = (flags >> 4) & 3;
    if (light <= LIGHT_ECO) m->prefs.light = light;
    last_volume = m->prefs.volume;
    last_light  = m->prefs.light;
}

void save_preferences(Model *m)
{
    static uint32_t retry_at, changed_at;
    static bool queued;
    if (!m->save_prefs || (retry_at && (int32_t)(m->now - retry_at) < 0)) return;
    if (last_volume != m->prefs.volume || last_light != m->prefs.light) {
        last_volume = m->prefs.volume;
        last_light  = m->prefs.light;
        changed_at  = m->now;
        queued      = true;
    }
    if (queued && !retry_at && m->now - changed_at < 1000) return;
    queued        = false;
    m->save_prefs = false;
    if (!settings) return;
    const Preferences *p = &m->prefs;
    uint8_t flags = p->chinese | (p->rotate << 1) | ((p->volume > 0) << 2) | (m->portrait << 3) | (p->light << 4);
    if (m->first_use) flags |= (1u << 6);
    SavedPreferences snapshot = {p->options, (uint16_t)m->capacity, flags, p->volume};
    if (nvs_set_blob(settings, "prefs_v2", &snapshot, sizeof(snapshot)) != ESP_OK || nvs_commit(settings) != ESP_OK) {
        m->settings_error = true;
        ESP_LOGW(TAG, "Failed to save UI settings");
        m->event_tone = TONE_ERROR;
        m->save_prefs = true;
        retry_at      = m->now + 30000;
    } else {
        retry_at          = 0;
        m->settings_error = false;
        if (!m->event_tone) m->event_tone = TONE_SAVED;
    }
}

void save_calibration(Model *m)
{
    const Calibration *cal = &m->calibration_run.candidate;
    bool saved = settings && calibration_valid(*cal) && nvs_set_blob(settings, "ina_v1", cal, sizeof(*cal)) == ESP_OK &&
                 nvs_commit(settings) == ESP_OK;
    calibration_finish(m, saved);
    if (!saved) ESP_LOGW(TAG, "Calibration save failed");
}
