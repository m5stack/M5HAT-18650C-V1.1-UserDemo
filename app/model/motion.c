#include "model/model.h"
#include <math.h>

const unsigned sleep_seconds[5] = {30, 60, 180, 300, 0};

// Normalized to a portrait device: X across the glass, Y along the long edge.
// Input is acceleration including gravity in g. Flat and diagonal poses keep the last layout.
void motion_sample(Motion *motion, float x, float y, float z, uint32_t now)
{
    float norm = x * x + y * y + z * z;
    bool down  = z < -0.85f && norm < 1.44f;
    if (down != motion->face_down) {
        if (!down) motion->activity = now;
        motion->face_down = down;
        motion->face_at   = now;
    }
    // Qualify two separate impacts, with a quiet sample between them.
    if (norm > 2.1f && !motion->shock) {
        motion->shock = true;
        uint32_t gap  = now - motion->tap_at;
        if (motion->tapped && gap >= 100 && gap <= 460) {
            motion->activity = now;
            motion->tapped   = false;
        } else if (!motion->tapped || gap > 460) {
            motion->tap_at = now;
            motion->tapped = true;
        }
    } else if (norm < 1.30f)
        motion->shock = false;
    float horizontal = fabsf(x), vertical = fabsf(y);
    if (!isfinite(norm) || norm < 0.64f || norm > 1.44f || fmaxf(horizontal, vertical) < 0.68f ||
        fabsf(horizontal - vertical) < 0.20f) {
        motion->tracking = false;
        motion->since    = now;
        return;
    }
    bool upright = vertical > horizontal;
    if (!motion->tracking || motion->candidate != upright || now - motion->last > 120) {
        motion->since     = now;
        motion->candidate = upright;
        motion->tracking  = true;
    }
    motion->last = now;
    if (now - motion->since < 320) return;
    if (!motion->raised || motion->portrait != upright) motion->activity = now;
    motion->raised   = true;
    motion->portrait = upright;
}

void motion_tick(Model *m)
{
    Motion *motion = &m->motion;
    if (m->now - motion->last > 300) motion->raised = false;
    if (m->prefs.rotate) m->portrait = motion->portrait;
    if (m->alarm || m->calibration_run.state == CAL_SAMPLING) motion->activity = m->now;
    uint32_t idle    = m->now - motion->activity;
    unsigned timeout = 1000 * sleep_seconds[m->prefs.options.timeout];
    bool face_sleep  = motion->face_down && m->now - motion->face_at >= 3000 && idle >= 3000;
    motion->sleeping = timeout && (idle >= timeout || face_sleep);
    motion->slow     = idle >= 60000;
    float target     = m->prefs.light == LIGHT_ECO ? 0.40f : 1.0f;
    if (m->prefs.light == LIGHT_AUTO && idle > 15000) target = 0.25f;
    if (motion->sleeping) target = 0;
    float step      = 1 - expf(-(float)(m->now - motion->updated) / 110);
    motion->updated = m->now;
    m->brightness += (target - m->brightness) * step;
    if (fabsf(target - m->brightness) < 0.001f) m->brightness = target;
}

bool frame_due(Model *m)
{
    Motion *motion = &m->motion;
    if (motion->sleeping && m->brightness == 0) return false;
    bool rotating =
        m->prefs.rotate && motion->tracking && motion->candidate != m->portrait && m->now - motion->since < 600;
    if (!m->animate && !rotating && m->now > BOOT_MS && m->now - motion->activity > 2000 &&
        m->now - motion->last_frame < 100)
        return false;
    if (motion->slow && m->now - motion->last_frame < 200) return false;
    if (m->now - motion->activity > 15000 && m->now - motion->last_frame < 65) return false;
    motion->last_frame = m->now;
    return true;
}
