#include "storage/history.h"
#include "model/model.h"
#include "nvs_flash.h"
#include "esp_log.h"

static const char *TAG = "stick_ui";
static nvs_handle_t history;

void load_archive(Model *m)
{
    archive_init(m);
    if (nvs_flash_init_partition("history") != ESP_OK ||
        nvs_open_from_partition("history", "cells", NVS_READWRITE, &history) != ESP_OK) {
        m->storage_error = true;
        ESP_LOGW(TAG, "History partition unavailable");
        return;
    }
    Archive saved;
    size_t size   = sizeof(saved);
    esp_err_t err = nvs_get_blob(history, "archive_v1", &saved, &size);
    if (err == ESP_ERR_NVS_NOT_FOUND)
        m->save_archive = true;
    else if (err != ESP_OK || size != sizeof(saved) || !archive_load(m, &saved)) {
        m->storage_error = true;
        nvs_close(history);
        history = 0;
        ESP_LOGW(TAG, "Invalid archive, using session data");
    }
    ESP_LOGI(TAG, "Cell %u, %u reports, archive %u bytes", m->archive.selected + 1, m->archive.count,
             (unsigned)sizeof(saved));
}

void save_battery(Model *m)
{
    static uint32_t retry_at;
    static uint32_t last_write;
    if (!history || (!m->save_record && !m->save_archive) || (retry_at && (int32_t)(m->now - retry_at) < 0)) return;
    // Coalesce bursts of fault reports. SOC checkpoints and explicit edits have priority.
    if (!m->save_record && last_write && m->now - last_write < 5000) return;
    archive_sync(m);
    if (nvs_set_blob(history, "archive_v1", &m->archive, sizeof(m->archive)) != ESP_OK ||
        nvs_commit(history) != ESP_OK) {
        m->storage_error = true;
        retry_at         = m->now + 30000;
        ESP_LOGW(TAG, "Battery state save failed, retry in 30 s");
        return;
    }
    retry_at       = 0;
    m->save_record = m->save_archive = m->storage_error = false;
    last_write                                          = m->now;
}

bool history_reset(Model *m)
{
    if (!history) return false;
    Archive next;
    archive_sync(m);
    archive_prepare_reset(m, m->request, &next);
    bool ok = nvs_set_blob(history, "archive_v1", &next, sizeof(next)) == ESP_OK && nvs_commit(history) == ESP_OK;
    if (ok) {
        archive_apply_reset(m, m->request, &next);
        m->save_archive = false;
    }
    m->storage_error = !ok;
    return ok;
}
