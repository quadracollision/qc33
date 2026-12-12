/* Step effect catalog, applied-effect selection and parameter editing. */

static const char *const effect_names[] = {"None", "Cutoff", "Slide", "Stutter", "Nudge", "Slice", "Reverse", "ADSR", "Filter", "EQ",
                                          "Pitch", "Gate", "Pan", "Crush", "Arpeggio", "Volume Slide",
                                          "Synth Mod", "Synth Mod 2", "Synth Mod 3", "Synth Mod 4",
                                          "Chance", "Loop Condition", "Ratchet", "Pitch Envelope", "Synth Ramp", "Early Nudge"};
static const char *const bl_fx_parameters[BL_EFFECTS][2] = {
    {0}, {0}, {"Glide time"}, {"Repeats", "Pitch speed"}, {"Delay"}, {"Marker", "Stop at next"},
    {"Marker", "Use marker"}, {"Attack", "Release"}, {"Cutoff"}, {"Low gain", "High gain"},
    {"Semitones"}, {"Final step gate", "Extra steps"}, {"Pan"}, {"Crush", "Sample hold"},
    {"First offset", "Second offset"}, {"Level change"},
    [BL_CHANCE] = {"Chance"},
    [BL_LOOP_CONDITION] = {"Every", "On pass"},
    [BL_RATCHET] = {"Hits", "Taper"},
    [BL_PITCH_ENVELOPE] = {"From pitch", "Glide time"},
    [BL_EARLY_NUDGE] = {"Lead"},
};

static int bl_fx_synth_target(unsigned effect)
{
    return (effect >= BL_SYNTH_MOD && effect <= BL_SYNTH_MOD_4) || effect == BL_SYNTH_RAMP;
}

enum { FX_VALUE_A, FX_VALUE_B, FX_LENGTH, FX_AUX, FX_CONTROL_COUNT };

static unsigned bl_fx_controls(unsigned effect)
{
    unsigned mask = 1u << FX_LENGTH;
    if (bl_fx_synth_target(effect) || bl_fx_parameters[effect][0])
        mask |= 1u << FX_VALUE_A;
    if (bl_fx_synth_target(effect) || bl_fx_parameters[effect][1])
        mask |= 1u << FX_VALUE_B;
    if (bl_fx_has_aux(effect))
        mask |= 1u << FX_AUX;
    return mask;
}

static unsigned bl_fx_control_at(unsigned mask, unsigned position)
{
    for (unsigned control = 0; control < FX_CONTROL_COUNT; control++) {
        if (!(mask & (1u << control)))
            continue;
        if (!position)
            return control;
        position--;
    }
    return FX_CONTROL_COUNT;
}

static void bl_fx_move_parameter(unsigned mask, int delta)
{
    int last = 0;
    while (bl_fx_control_at(mask, (unsigned)last + 1u) != FX_CONTROL_COUNT)
        last++;
    bl_ui.fx_param = (uint8_t)clamp(bl_ui.fx_param + delta, 0, last);
    bl_ui.fx_edited = 0;
}

enum { BL_FX_MENU_COUNT = BL_EFFECTS - 4 };

static unsigned bl_available_fx(const bl_step_fx_t *fx, uint8_t ids[BL_FX_MENU_COUNT], unsigned *focus)
{
    unsigned count = 0;
    *focus = 0;
    for (unsigned id = 1; id < BL_EFFECTS; id++) {
        if (id > BL_SYNTH_MOD && id <= BL_SYNTH_MOD_4)
            continue;
        if (id == BL_SYNTH_MOD) {
            if (fx->effect[BL_SYNTH_MOD].effect && fx->effect[BL_SYNTH_MOD_2].effect &&
                fx->effect[BL_SYNTH_MOD_3].effect && fx->effect[BL_SYNTH_MOD_4].effect)
                continue;
        } else if (fx->effect[id].effect) {
            continue;
        }
        *focus += id < bl_ui.fx_available;
        ids[count++] = (uint8_t)id;
    }
    if (count && *focus == count)
        (*focus)--;
    return count;
}

static void bl_default_effect(unsigned effect, uint8_t *a, uint8_t *b)
{
    *a = *b = 0;
    switch (effect) {
    case BL_SLIDE: *a = 64; break;
    case BL_STUTTER: *a = 4; *b = 32; break;
    case BL_NUDGE: *a = 32; break;
    case BL_SLICE: *b = bl_ui.slice_end; break;
    case BL_ADSR: *a = 10; *b = 35; break;
    case BL_FILTER: *a = 64; break;
    case BL_STEP_EQ: *a = *b = 64; break;
    case BL_PITCH: *a = 76; break;
    case BL_GATE: *a = 48; break;
    case BL_STEP_PAN: *a = 100; break;
    case BL_CRUSH: *a = 48; *b = 32; break;
    case BL_ARPEGGIO: *a = 4; *b = 7; break;
    case BL_VOL_SLIDE: *a = 32; break;
    case BL_CHANCE: *a = 64; break;
    case BL_LOOP_CONDITION: *a = 2; *b = 2; break;
    case BL_RATCHET: *a = 3; *b = 32; break;
    case BL_PITCH_ENVELOPE: *a = 76; *b = 32; break;
    case BL_EARLY_NUDGE: *a = 25; break;
    }
}

static unsigned bl_fx_focus(const bl_step_fx_t *fx)
{
    if (bl_ui.fx_focus && fx->effect[bl_ui.fx_focus].effect)
        return bl_ui.fx_focus;
    for (unsigned id = 1; id < BL_EFFECTS; id++)
        if (fx->effect[id].effect)
            return id;
    return BL_NONE;
}

static unsigned bl_applied_fx(const bl_step_fx_t *fx, unsigned selected, uint8_t *ids, unsigned *focus)
{
    unsigned count = 0;
    *focus = 0;
    for (unsigned id = 1; id < BL_EFFECTS; id++) {
        if (!fx->effect[id].effect)
            continue;
        if (id == selected)
            *focus = count;
        ids[count++] = (uint8_t)id;
    }
    return count;
}

static unsigned bl_mod_targets(unsigned source, const bl_step_fx_t *fx, unsigned lane,
                               uint8_t targets[PARAM_NONE], int *focus)
{
    unsigned count = 0;
    *focus = -1;
    if (source == BL_SAMPLE)
        return 0;
    for (unsigned i = 0; i < bl_param_count(source); i++) {
        unsigned id = bl_param_id(source, i);
        if (lane == BL_SYNTH_RAMP && !bl_ramp_target_allowed(source, id))
            continue;
        int used = 0;
        if (lane != BL_SYNTH_RAMP)
            for (unsigned j = BL_SYNTH_MOD; j <= BL_SYNTH_MOD_4; j++)
                used |= j != lane && fx->effect[j].effect && fx->effect[j].a == id;
        if (used)
            continue;
        if (id == fx->effect[lane].a && fx->effect[lane].effect)
            *focus = (int)count;
        targets[count++] = (uint8_t)id;
    }
    return count;
}

static void bl_fx_select(int remove)
{
    uint32_t lock = plat_lock();
    unsigned track = bl_ui.track, slot = bl_ui.slot[track], step = bl_ui.step;
    bl_step_fx_t fx = bl_step_effects(track, slot, step);
    unsigned id = bl_fx_focus(&fx);
    if (!remove) {
        uint8_t available[BL_FX_MENU_COUNT];
        unsigned focus;
        if (!bl_available_fx(&fx, available, &focus)) {
            plat_unlock(lock);
            return;
        }
        id = available[focus];
    }
    int ok = 1;
    const char *message = 0;
    if (remove && id) {
        bl_remove_fx(track, slot, step, id);
        bl_ui.fx_focus = 0;
        bl_ui.dirty = 1;
    } else if (!remove && (id == BL_SYNTH_MOD || id == BL_SYNTH_RAMP)) {
        bl_pattern_t *p = bl_selected_pattern();
        bl_pattern_t instrument;
        bl_patch_t patch;
        if (bl_fx_sound(p, track, slot, step, &instrument, &patch) == &instrument)
            p = &instrument;
        if (id == BL_SYNTH_MOD)
            while (id <= BL_SYNTH_MOD_4 && fx.effect[id].effect)
                id++;
        if (p->source == BL_SAMPLE) {
            message = "Choose a synth first";
        } else {
            uint8_t targets[PARAM_NONE];
            int focus;
            if (bl_mod_targets(p->source, &fx, id, targets, &focus)) {
                unsigned target = targets[0];
                unsigned value = bl_synth_param_raw(p, &patch, target);
                ok = bl_apply_fx(track, slot, step, id, target, value);
                if (ok) {
                    bl_ui.fx_focus = (uint8_t)id;
                    bl_ui.dirty = 1;
                }
            }
        }
    } else if (!remove) {
        uint8_t a, b;
        bl_default_effect(id, &a, &b);
        ok = bl_apply_fx(track, slot, step, id, a, b);
        if (ok) {
            bl_ui.dirty = 1;
            bl_ui.fx_focus = (uint8_t)id;
        }
    }
    bl_ui.fx_param = bl_ui.fx_edited = 0;
    plat_unlock(lock);
    if (message)
        app_say(message, "");
    else if (!ok)
        app_say("Project step FX list is full", "");
}

static unsigned bl_effect_value(const bl_step_t *step, int second)
{
    if (second)
        return step->effect == BL_STUTTER && !step->b ? 32u : step->b;
    if (step->a)
        return step->a;
    return step->effect == BL_STUTTER ? 4u : step->effect == BL_SLIDE ? 64u : 0u;
}

static void bl_turn_step_instrument(const bl_pattern_t *p, unsigned track, unsigned slot, unsigned step, int delta)
{
    int entry = bl_instrument_index(track, slot, step);
    int notes = bl_ui.view == VIEW_KEYS && !bl_ui.piano;
    bl_pattern_t instrument;
    const bl_extra_fx_t *lock = notes ? bl_note_entry_lock(p, track, slot, step) : bl_instrument_lock(track, slot, step);
    const bl_pattern_t *sound = bl_sound_for_instrument(p, track, slot, lock, &instrument, 0);
    unsigned source = sound->source;
    unsigned sample = sound->sample;
    unsigned prior_source = source, prior_sample = sample;
    if (bl_ui.buttons & (1u << B_GLO)) {
        if (source == BL_SAMPLE)
            sample = (unsigned)clamp((int)sample + delta, 0, BL_TRACKS - 1);
        else
            source = bl_source_move(source, delta, 1);
    } else {
        int index = clamp((int)bl_source_index(source) + 1 + delta, 0, BL_SOURCES);
        if (!index) {
            if (notes)
                bl_ui.note_entry.effect = BL_NONE;
            if (entry >= 0) {
                bl_remove_extra((unsigned)entry);
                bl_ui.dirty = 1;
            }
            return;
        }
        source = source_menu[index - 1];
    }
    if (source == prior_source && sample == prior_sample)
        return;
    if (!bl_write_step_instrument(track, slot, step, BL_STEP_INSTRUMENT, source, sample)) {
        app_say("Project step FX list is full", "");
        return;
    }
    if (notes)
        bl_ui.note_entry = (bl_extra_fx_t){.effect = BL_STEP_INSTRUMENT, .a = (uint8_t)source, .b = (uint8_t)sample};
    bl_ui.fx_param = bl_ui.fx_edited = 0;
    bl_ui.dirty = 1;
}

static void bl_turn_step_fx(bl_pattern_t *p, unsigned track, unsigned encoder, int delta)
{
    unsigned slot = bl_ui.slot[track];
    unsigned step = bl_ui.step;
    bl_step_fx_t fx = bl_step_effects(track, slot, step);
    unsigned id = bl_fx_focus(&fx);
    if (encoder == EN_ALGO && !bl_ui.fx_page) {
        bl_turn_step_instrument(p, track, slot, step, delta);
    } else if (bl_ui.fx_page) {
        if (encoder == EN_SELECT) {
            bl_fx_move_parameter((1u << FX_VALUE_A) | (1u << FX_VALUE_B), delta);
        } else if (encoder >= EN_K1 && encoder <= EN_K2 && bl_ui.fx_param + encoder - EN_K1 < 2u) {
            unsigned index = bl_ui.fx_param + encoder - EN_K1;
            uint8_t *fade = index ? &p->fade_out : &p->fade_in;
            *fade = (uint8_t)clamp(*fade + delta, 0, 127);
            bl_ui.fx_edited = (uint8_t)(encoder - EN_K1 + 1u);
            bl_ui.dirty = 1;
        }
    } else if (encoder == EN_SELECT && !bl_ui.fx_detail) {
        uint8_t available[BL_FX_MENU_COUNT];
        unsigned focus;
        unsigned count = bl_available_fx(&fx, available, &focus);
        if (count)
            bl_ui.fx_available = available[clamp((int)focus + delta, 0, (int)count - 1)];
    } else if (id && encoder == EN_PRESET) {
        uint8_t applied[BL_EFFECTS];
        unsigned focus;
        unsigned count = bl_applied_fx(&fx, id, applied, &focus);
        bl_ui.fx_focus = applied[clamp((int)focus + delta, 0, (int)count - 1)];
        bl_ui.fx_param = bl_ui.fx_edited = 0;
    } else if (encoder == EN_K2 && (!bl_ui.fx_detail || (bl_ui.buttons & (1u << B_GLO)))) {
        if (bl_ui.buttons & (1u << B_GLO)) {
            if (!p->steps[step].velocity && bl_held_from(track, slot, step) >= 0) {
                const bl_step_t *pitch = &fx.effect[BL_PITCH];
                unsigned value = (unsigned)clamp((pitch->effect ? pitch->a : 64) + delta, 40, 88);
                if (!bl_apply_fx(track, slot, step, BL_PITCH, value, 0)) {
                    app_say("Project step FX list is full", "");
                    return;
                }
                bl_ui.fx_focus = BL_PITCH;
            } else {
                bl_shift_pitch(track, slot, step, delta);
            }
        } else {
            p->steps[step].velocity = (uint8_t)clamp(p->steps[step].velocity + delta, 0, 127);
        }
        bl_ui.dirty = 1;
    } else if (bl_ui.fx_detail && id) {
        unsigned mask = bl_fx_controls(id);
        if (encoder == EN_SELECT) {
            bl_fx_move_parameter(mask, delta);
            return;
        }
        if (encoder < EN_K1 || encoder > EN_K4)
            return;
        unsigned control = bl_fx_control_at(mask, bl_ui.fx_param + encoder - EN_K1);
        if (control == FX_CONTROL_COUNT)
            return;
        int changed = 0;
        if (control == FX_LENGTH || control == FX_AUX) {
            unsigned length = bl_fx_length(track, slot, step, id), aux = fx.aux[id];
            if (control == FX_LENGTH)
                length = (unsigned)clamp((int)length + delta, 1, BL_STEPS);
            else
                aux = (unsigned)clamp((int)aux + delta, 0, id == BL_RATCHET ? 2 : BL_STEPS - 1);
            changed = bl_fx_save_meta(track, slot, step, id, length, aux);
            if (!changed)
                app_say("Project step FX list is full", "");
        } else if (bl_fx_synth_target(id)) {
            bl_step_t *s = &fx.effect[id];
            bl_pattern_t instrument;
            bl_patch_t patch;
            if (bl_fx_sound(p, track, slot, step, &instrument, &patch) == &instrument)
                p = &instrument;
            if (control == FX_VALUE_A) {
                uint8_t targets[PARAM_NONE];
                int focus;
                unsigned count = bl_mod_targets(p->source, &fx, id, targets, &focus);
                if (count) {
                    unsigned target = targets[focus < 0 ? 0 : clamp(focus + delta, 0, (int)count - 1)];
                    if (target != s->a)
                        changed = bl_apply_fx(track, slot, step, id, target,
                                              bl_synth_param_raw(p, &patch, target));
                }
            } else if (id == BL_SYNTH_RAMP ? bl_ramp_target_allowed(p->source, s->a) :
                                            bl_synth_param_position(p->source, s->a) >= 0) {
                changed = bl_apply_fx(track, slot, step, id, s->a, (uint8_t)clamp(s->b + delta, 0, 127));
            }
        } else {
            bl_step_t *s = &fx.effect[id];
            int slice = id == BL_SLICE || id == BL_REVERSE;
            if (control == FX_VALUE_A) {
                int low = id == BL_PITCH || id == BL_PITCH_ENVELOPE ? 40 :
                          id == BL_RATCHET ? 2 : id == BL_SLIDE || id == BL_STUTTER || id == BL_LOOP_CONDITION;
                int high = slice ? (p->slice_count ? p->slice_count - 1 : 0) :
                           id == BL_ARPEGGIO ? 15 : id == BL_PITCH || id == BL_PITCH_ENVELOPE ? 88 :
                           id == BL_LOOP_CONDITION ? 16 : id == BL_RATCHET ? 8 : id == BL_EARLY_NUDGE ? 50 : 127;
                s->a = (uint8_t)clamp((int)bl_effect_value(s, 0) + delta, low, high);
                if (id == BL_LOOP_CONDITION && s->b > s->a)
                    s->b = s->a;
            } else {
                int low = id == BL_STUTTER || id == BL_LOOP_CONDITION || id == BL_PITCH_ENVELOPE;
                int high = slice ? 1 : id == BL_ARPEGGIO ? 15 : id == BL_GATE ? BL_STEPS - 1 :
                           id == BL_LOOP_CONDITION ? (s->a ? s->a : 1) : 127;
                s->b = (uint8_t)clamp((int)bl_effect_value(s, 1) + delta, low, high);
            }
            changed = bl_apply_fx(track, slot, step, id, s->a, s->b);
        }
        if (changed) {
            bl_ui.fx_edited = (uint8_t)(encoder - EN_K1 + 1u);
            bl_ui.dirty = 1;
        }
    }
}
