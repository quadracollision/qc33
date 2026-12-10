/* Mixer-strip selection, inserts, bypass and parameter editing. */

static const char *const mix_names[] = {
    "", "Delay", "Reverb", "Compressor", "Equalizer", "Saturation", "Overdrive", "Chorus", "Flanger",
    "Bitcrush", "Filter", "Tremolo", "Auto Pan", "Stereo Width"
};
static const char *const mix_param_names[BL_MIX_EFFECTS][5] = {
    {0},
    {"Wet", "Time", "Feedback", "Tone", "Dry"},
    {"Wet", "Room", "Damp", "Dry", "Width"},
    {"Amount", "Threshold", "Attack", "Release", "Makeup"},
    {"Amount", "Tilt", "Frequency", "Gain"},
    {"Drive", "Gain", "Mix", "Tone"},
    {"Drive", "Tone", "Mix", "Gain"},
    {"Wet", "Rate", "Depth", "Width", "Dry"},
    {"Wet", "Rate", "Depth", "Feedback", "Dry"},
    {"Bits", "Rate", "Mix"},
    {"Cutoff", "Resonance", "Type"},
    {"Depth", "Rate", "Wave"},
    {"Depth", "Rate", "Wave"},
    {"Width"},
};

static unsigned bl_mix_param_min(unsigned effect, unsigned index)
{
    return effect == BL_MIX_CRUSH && index < 2;
}

static unsigned bl_mix_param_max(unsigned effect, unsigned index)
{
    if (effect == BL_MIX_CRUSH && index < 2)
        return index ? 50u : 24u;
    if (index == 2 && (effect == BL_MIX_FILTER || effect == BL_TREMOLO || effect == BL_AUTO_PAN))
        return 2u;
    return 127u;
}

static unsigned bl_mix_param_count(unsigned effect)
{
    unsigned count = 0;
    while (count < sizeof mix_param_names[0] / sizeof mix_param_names[0][0] && mix_param_names[effect][count])
        count++;
    return count;
}

enum { MIX_SELECT, MIX_ADD, MIX_REMOVE, MIX_REPLACE };

static void bl_mix_focus_slot(unsigned track, unsigned slot)
{
    bl_ui.mix_focus = (uint8_t)slot;
    bl_ui.mix_param = bl_ui.mix_edited = bl_ui.mix_browse = 0;
    if (!mixer[track].fx[slot].effect)
        bl_ui.mix_edit = 0;
}

static void bl_mix_select(unsigned action)
{
    uint32_t lock = plat_lock();
    bl_mix_t *m = &mixer[bl_ui.track];
    bl_mix_detail_t *details = mix_detail[bl_ui.track];
    unsigned i = bl_ui.mix_focus;
    if (action == MIX_REMOVE && m->fx[i].effect) {
        for (; i + 1u < BL_MIX_SLOTS; i++) {
            m->fx[i] = m->fx[i + 1u];
            details[i] = details[i + 1u];
        }
        m->fx[i] = (bl_mix_fx_t){0};
        details[i] = bl_mix_default(BL_MIX_NONE);
        bl_mix_focus_slot(bl_ui.track, bl_ui.mix_focus);
        bl_mix_reset_track(bl_ui.track);
        bl_ui.dirty = 1;
        plat_unlock(lock);
        return;
    }
    if (action == MIX_SELECT) {
        if (bl_ui.mix_edit && m->fx[i].effect) {
            details[i].bypass ^= 1u;
            bl_mix_reset_track(bl_ui.track);
            bl_ui.dirty = 1;
        }
    } else if (action == MIX_REPLACE || action == MIX_ADD) {
        if (action == MIX_REPLACE) {
            if (!m->fx[i].effect || m->fx[i].effect == bl_ui.mix_available) {
                plat_unlock(lock);
                return;
            }
        } else if (m->fx[i].effect) {
            for (i = 0; i < BL_MIX_SLOTS && m->fx[i].effect; i++) {}
        }
        if (i < BL_MIX_SLOTS) {
            m->fx[i] = bl_mix_insert(bl_ui.mix_available);
            details[i] = bl_mix_default(bl_ui.mix_available);
            bl_mix_reset_track(bl_ui.track);
            bl_mix_focus_slot(bl_ui.track, i);
            bl_ui.mix_edit = 1;
            bl_ui.dirty = 1;
        }
    }
    plat_unlock(lock);
    if (i == BL_MIX_SLOTS)
        app_say("Track FX list is full", "");
}

static void bl_turn_mixer(unsigned track, unsigned encoder, int delta)
{
    if (encoder == EN_SELECT) {
        if (bl_ui.mix_edit) {
            unsigned effect = mixer[track].fx[bl_ui.mix_focus].effect;
            unsigned count = bl_mix_param_count(effect);
            if (count)
                bl_ui.mix_param = (uint8_t)clamp(bl_ui.mix_param + delta, 0, (int)count - 1);
            bl_ui.mix_edited = 0;
        } else {
            bl_ui.mix_browse = 1;
            bl_ui.mix_available = (uint8_t)clamp(bl_ui.mix_available + delta, 1, BL_MIX_EFFECTS - 1);
        }
        return;
    }
    bl_mix_t *m = &mixer[track];
    bl_mix_fx_t *fx = &m->fx[bl_ui.mix_focus];
    if (encoder == EN_PRESET) {
        bl_mix_focus_slot(track, (unsigned)clamp(bl_ui.mix_focus + delta, 0, BL_MIX_SLOTS - 1));
    } else if (bl_ui.mix_edit) {
        if (encoder >= EN_K1 && encoder <= EN_K4) {
            unsigned index = bl_ui.mix_param + encoder - EN_K1;
            if (index >= bl_mix_param_count(fx->effect))
                return;
            bl_mix_detail_t *detail = &mix_detail[track][bl_ui.mix_focus];
            uint8_t *values[] = {&fx->amount, &fx->color, &detail->value[0], &detail->value[1], &detail->value[2]};
            *values[index] = (uint8_t)clamp(*values[index] + delta,
                                           bl_mix_param_min(fx->effect, index), bl_mix_param_max(fx->effect, index));
            bl_ui.mix_edited = (uint8_t)(encoder - EN_K1 + 1u);
            bl_ui.dirty = 1;
        }
    } else if (encoder == EN_K1) {
        m->pan = (uint8_t)clamp(m->pan + delta, 0, 127);
        bl_ui.dirty = 1;
    } else if (encoder == EN_K2) {
        m->volume = (uint8_t)clamp(m->volume + delta, 0, 127);
        bl_ui.dirty = 1;
    }
}
