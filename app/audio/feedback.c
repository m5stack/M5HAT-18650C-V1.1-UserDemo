#include "model/model.h"

void power_events(Model *m)
{
    // The AW reports input activity, not a physical cable detect signal.
    if (m->charger_online && !m->pending && !m->charger.otg) {
        if (!m->input_known || m->input_candidate != m->usb) {
            m->input_candidate = m->usb;
            m->input_since     = m->now;
        }
        if (!m->input_known) m->input_present = m->usb;
        m->input_known = true;
        if (m->input_present != m->usb && m->now - m->input_since >= 400) {
            m->input_present   = m->usb;
            m->event_tone      = m->usb ? TONE_CONNECT : TONE_DISCONNECT;
            m->motion.activity = m->now;
        }
    }
    bool complete = m->analysis.phase == PHASE_DONE && (m->gauge.full || m->status == LIMIT_REACHED);
    if (complete && !m->completed_charge) {
        m->completed_charge = true;
        m->event_tone       = TONE_DONE;
        m->completed_at = m->motion.activity = m->now;
    } else if (m->charger_online && (m->charge_state == 1 || !m->charger.enabled)) {
        m->completed_charge = false;
    }
}

Tone take_feedback(Model *m)
{
    uint8_t sounds = m->prefs.options.sounds;
    Tone tone      = sounds & SOUND_KEYS ? m->key_tone : TONE_NONE;
    if (m->event_tone && (sounds & SOUND_EVENTS)) tone = m->event_tone;
    if (m->alarm && (sounds & SOUND_ALARMS) && (!m->last_alarm || m->now - m->last_alarm >= 3000)) {
        m->last_alarm = m->now;
        tone          = m->status == LOW_CELL ? TONE_LOW : TONE_ALERT;
    }
    m->alarm    = false;
    m->key_tone = m->event_tone = TONE_NONE;
    return tone;
}
