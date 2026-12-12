static void bl_editor_tabs(void)
{
    static const char *const captions[] = {"FX", "PARAMS", "NOTES", "SAMPLER"};
    static const uint8_t modes[] = {VIEW_FX, VIEW_PARAMS, VIEW_KEYS, VIEW_SLICES};
    for (unsigned i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        int selected = bl_ui.view == modes[i];
        int x = 7 + (int)i * 57;
        cv_rect(x, 50, 55, 16, selected ? (modes[i] == VIEW_SLICES ? BL_GREEN : BL_ORANGE) : BL_SLOT_BG);
        bl_center(x, 50, 55, captions[i], 9, selected ? C_BLACK : C_WHITE);
    }
}

/* Note spans are measured in 127ths of a step, matching the Gate parameter. */
static unsigned bl_gate_units(const bl_step_t *gate)
{
    if (gate->effect != BL_GATE)
        return 127;
    unsigned extra = gate->b < BL_STEPS ? gate->b : BL_STEPS - 1u;
    return extra * 127u + gate->a;
}

static void bl_note_spans(const bl_pattern_t *p, unsigned first, uint8_t tails[16], uint8_t focused[16])
{
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    uint16_t spans[BL_STEPS];
    for (unsigned step = 0; step < p->length; step++)
        spans[step] = (uint16_t)bl_gate_units(&p->steps[step]);
    for (unsigned i = 0; i < extra_count; i++) {
        const bl_extra_fx_t *effect = &extra_fx[i];
        if (effect->track == track && effect->slot == slot && effect->effect == BL_GATE && effect->step < p->length) {
            bl_step_t gate = {.effect = BL_GATE, .a = effect->a, .b = effect->b};
            spans[effect->step] = (uint16_t)bl_gate_units(&gate);
        }
    }
    if (bl_ui.record_hold_preview)
        spans[bl_ui.step] = bl_ui.record_hold_preview;
    for (unsigned step = 0; step < p->length; step++) {
        if (!p->steps[step].velocity)
            continue;
        unsigned cell = step;
        uint8_t *coverage = step == bl_ui.step ? focused : tails;
        int remaining = spans[step];
        for (unsigned n = 0; n < p->length && remaining > 0; n++, remaining -= 127) {
            if (cell >= first && cell < first + 16u) {
                unsigned index = cell - first;
                unsigned fraction = remaining < 127 ? (unsigned)remaining : 127u;
                if (fraction > coverage[index])
                    coverage[index] = (uint8_t)fraction;
            }
            if (++cell == p->length)
                cell = 0;
        }
    }
}

static void bl_prepare_step_grid(bl_panel_frame_t *frame, const bl_pattern_t *p, int markers, int show_holds)
{
    bl_step_grid_t *grid = &frame->grid;
    unsigned first = markers ? 0 : bl_ui.view == VIEW_KEYS ? bl_ui.note_first : bl_ui.page * 16u;
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    grid->first = first;
    grid->active = markers ? -1 : bl_active_step(frame, track, slot);
    if (!markers)
        bl_pattern_nudges(track, slot, first, 16, grid->nudges);
    if (show_holds) {
        bl_note_spans(p, first, grid->tails, grid->focused_tails);
        for (unsigned i = 0; i < extra_count; i++) {
            const bl_extra_fx_t *entry = &extra_fx[i];
            if ((entry->effect == BL_STEP_INSTRUMENT || entry->effect == BL_STEP_PRESET) && entry->track == track &&
                entry->slot == slot && entry->step >= first && entry->step - first < 16u)
                grid->instrument_cells |= 1u << (entry->step - first);
        }
    }
    grid->prepared = 1;
}

static uint32_t bl_step_pads(bl_panel_frame_t *frame, const bl_pattern_t *p, int y, int cell, int markers)
{
    bl_step_grid_t *grid = &frame->grid;
    int left = (240 - 4 * cell) / 2;
    int show_holds = bl_ui.view == VIEW_KEYS || bl_ui.view == VIEW_FX;
    if (!grid->prepared)
        bl_prepare_step_grid(frame, p, markers, show_holds);
    uint32_t lights = 0;
    for (unsigned i = 0; i < 16; i++) {
        unsigned index = grid->first + i;
        int x = left + (int)(i % 4u) * cell, top = y + (int)(i / 4u) * cell;
        int valid = markers ? i < p->slice_count : index < p->length;
        const bl_step_t *s = &p->steps[index];
        int current = grid->active == (int)index;
        int on = valid && (markers || s->velocity);
        if (on || current)
            lights |= 1u << step_keys[i];
        if (!bl_band_intersects(top, cell - 2))
            continue;
        int focused = markers ? i == bl_ui.slice : index == bl_ui.step;
        uint16_t fill = !valid ? BL_BG : markers ? BL_CLIP : bl_step_color(s, current);
        if (markers && !valid)
            fill = BL_BAR_BG;
        bl_step_face(x, top, cell - 2, cell - 2, fill, !markers && on ? grid->nudges[i] : 0);
        if (show_holds && valid) {
            int span = (int)(grid->tails[i] * (cell - 4) + 126) / 127;
            int selected_span = (int)(grid->focused_tails[i] * (cell - 4) + 126) / 127;
            if (span)
                cv_rect(x + 1, top + cell - 7, span, 3, BL_SELECTED);
            if (selected_span)
                cv_rect(x + 1, top + cell - 7, selected_span, 3, BL_CLIP);
        }
        if (focused || current)
            bl_border(x, top, cell - 2, cell - 2, C_WHITE);
        if (valid && (grid->instrument_cells & (1u << i)))
            cv_rect(x + cell - 7, top + 2, 3, 3, BL_CLIP);
        if (valid) {
            char number[12];
            bl_number(number, (int)index + 1);
            bl_center(x, top + (cell - 14) / 2 - (show_holds ? 2 : 0), cell - 2, number, 10,
                      current || markers ? C_BLACK : C_WHITE);
        }
    }
    return lights;
}

static void bl_action(int x, int y, int w, const char *text, uint16_t color)
{
    cv_rect(x, y, w, 16, color);
    bl_center(x, y, w, text, 10, color == BL_RED ? C_WHITE : C_BLACK);
}

static void bl_list_thumb(int x, int y, int height, unsigned first, unsigned visible, unsigned count)
{
    if (count <= visible)
        return;
    int thumb = (int)(height * visible / count);
    if (thumb < 5)
        thumb = 5;
    cv_rect(x, y, 2, height, BL_SLOT_BG);
    cv_rect(x, y + (int)((height - thumb) * first / (count - visible)), 2, thumb, BL_CLIP);
}

static void bl_fx_parameter_text(char out[24], unsigned effect, unsigned knob, int raw)
{
    int value = raw;
    const char *unit = "";
    switch (effect) {
    case BL_PITCH: value -= 64; break;
    case BL_PITCH_ENVELOPE:
        if (!knob) {
            value -= 64;
            break;
        }
        value = (raw * 100 + 63) / 127; unit = "%"; break;
    case BL_CHANCE: case BL_RATCHET:
        if (effect == BL_CHANCE || knob) {
            value = (raw * 100 + 63) / 127;
            unit = "%";
        }
        break;
    case BL_EARLY_NUDGE: unit = "%"; break;
    case BL_NUDGE: value = raw * 4000 * 1000 / (127 * BL_RATE); unit = " ms"; break;
    case BL_ADSR: value = knob ? 100 + raw * 170 : 30 + raw * 86; value = value * 1000 / BL_RATE; unit = " ms"; break;
    case BL_STEP_EQ: value = (raw - 64) * 6 / 64; unit = " dB"; break;
    case BL_VOL_SLIDE: value = (raw - 64) * 100 / 64; unit = "%"; break;
    case BL_FILTER: value = (raw * 100 + 63) / 127; unit = "%"; break;
    case BL_GATE:
        if (!knob) {
            value = (raw * 100 + 63) / 127;
            unit = "%";
        }
        break;
    case BL_CRUSH:
        if (knob) {
            value = 1 + (raw >> 2);
            unit = " frames";
        }
        break;
    case BL_SLICE: case BL_REVERSE:
        if (knob) {
            memcpy(out, raw ? "On" : "Off", raw ? 3 : 4);
            return;
        }
        value++;
        break;
    }
    bl_number(out, value);
    while (*out)
        out++;
    while (*unit)
        *out++ = *unit++;
    *out = 0;
}

static void bl_draw_knob_card(unsigned knob, const char *name, const char *display,
                              unsigned dial, int focused, int edited, int automatic);
static const char *bl_param_name(unsigned source, unsigned param);
static void bl_param_number(char display[16], unsigned param, float value);
static void bl_extra_param_number(char display[16], unsigned source, unsigned index, float value);

static void bl_operator_env_number(char display[16], unsigned param, unsigned value)
{
    unsigned decay = (param - PARAM_FM_OP_ENV) & 1u;
    unsigned frames = bl_fm_env_frames(value, decay);
    if (!frames) {
        memcpy(display, decay ? "Hold" : "Instant", decay ? 5 : 8);
        return;
    }
    bl_number(display, (int)((frames * 1000u + BL_RATE / 2u) / BL_RATE));
    while (*display)
        display++;
    memcpy(display, " ms", 4);
}

static void bl_fx_step_text(char out[12], unsigned length)
{
    bl_number(out, length);
    while (*out)
        out++;
    memcpy(out, length == 1 ? " step" : " steps", length == 1 ? 6 : 7);
}

static void bl_draw_fx_card(unsigned mask, unsigned control, const char *name, const char *display, unsigned dial)
{
    for (unsigned knob = 0; knob < FX_CONTROL_COUNT; knob++) {
        if (bl_fx_control_at(mask, bl_ui.fx_param + knob) == control) {
            bl_draw_knob_card(knob, name, display, dial, !knob, bl_ui.fx_edited == knob + 1u, 0);
            return;
        }
    }
}

static void bl_draw_synth_mod_targets(unsigned source, const uint8_t *targets, unsigned count, int focus)
{
    const unsigned visible = 3;
    unsigned first = count > visible ? (unsigned)clamp(focus - 1, 0, (int)(count - visible)) : 0;
    cv_rect(122, 159, 109, 46, C_BLACK);
    bl_border(122, 159, 109, 46, BL_GRAY);
    for (unsigned row = 0; row < visible && first + row < count; row++) {
        unsigned index = first + row;
        int y = 161 + (int)row * 14;
        if ((int)index == focus)
            cv_rect(124, y, 103, 14, BL_TRACK_BLUE);
        bl_text(127, y, bl_param_name(source, targets[index]), 9, C_WHITE, 226);
    }
    bl_list_thumb(227, 161, 42, first, visible, count);
    if (!count)
        bl_text(127, 161, "No synth targets", 9, BL_LIGHT, 226);
}

static void bl_draw_fx_parameters(const bl_pattern_t *p, const bl_step_fx_t *fx, unsigned selected)
{
    bl_value(9, 70, "Step", bl_ui.step + 1u, C_WHITE);
    if (!selected) {
        bl_text(9, 86, "No applied effects", 13, C_WHITE, 230);
        bl_text(9, 217, "FX Back    SEL Params", 9, BL_LIGHT, 231);
        return;
    }
    uint8_t applied[BL_EFFECTS];
    unsigned focus;
    bl_applied_fx(fx, selected, applied, &focus);
    const bl_step_t *effect = &fx->effect[selected];
    unsigned mask = bl_fx_controls(selected);
    bl_value(153, 70, "Applied", focus + 1u, BL_CLIP);
    bl_text(9, 86, effect_names[selected], 13, C_WHITE, 230);
    if (bl_fx_synth_target(selected)) {
        bl_text(134, 88, source_names[p->source], 9, BL_CLIP, 231);
        uint8_t targets[PARAM_NONE];
        int target;
        unsigned count = bl_mod_targets(p->source, fx, selected, targets, &target);
        unsigned id = effect->a, value = effect->b;
        const char *label = target < 0 ? "Choose target" : bl_param_name(p->source, id);
        unsigned dial = target < 0 || count < 2 ? 0 : (unsigned)target * 127u / (count - 1u);
        bl_draw_fx_card(mask, FX_VALUE_A, "Target", label, dial);
        char number[16] = "--";
        if (target >= 0) {
            if (id >= PARAM_FM_OP_ENV) {
                bl_operator_env_number(number, id, value);
            } else if (id >= PARAM_ENGINE_FIRST) {
                unsigned index = id - bl_extra_param_first(p->source);
                bl_extra_param_number(number, p->source, index, bl_synth_value(p->source, index, value));
            } else {
                float amount = id < FM_PARAMS ? bl_fm_value(id, value) : value * (1.0f / 127.0f);
                bl_param_number(number, id, amount);
            }
        }
        bl_draw_fx_card(mask, FX_VALUE_B, selected == BL_SYNTH_RAMP ? "End value" : "Step value", number, value);
        if (selected != BL_SYNTH_RAMP)
            bl_draw_synth_mod_targets(p->source, targets, count, target);
    } else {
        for (unsigned i = 0; i < 2 && bl_fx_parameters[selected][i]; i++) {
            unsigned raw = bl_effect_value(effect, i != 0);
            char number[24];
            bl_fx_parameter_text(number, selected, i, (int)raw);
            bl_draw_fx_card(mask, i, bl_fx_parameters[selected][i], number, raw);
        }
    }
    unsigned track = bl_ui.track;
    unsigned length = bl_fx_length(track, bl_ui.slot[track], bl_ui.step, selected);
    char count[12];
    bl_fx_step_text(count, length);
    bl_draw_fx_card(mask, FX_LENGTH, "Length", count, (length - 1u) * 127u / (BL_STEPS - 1u));
    unsigned aux = fx->aux[selected];
    if (selected == BL_RATCHET) {
        static const char *const spacing[] = {"Even", "Tighten", "Widen"};
        aux = aux <= 2u ? aux : 0;
        bl_draw_fx_card(mask, FX_AUX, "Spacing", spacing[aux], aux * 63u);
    } else if (selected == BL_SYNTH_RAMP) {
        bl_fx_step_text(count, aux + 1u);
        bl_draw_fx_card(mask, FX_AUX, "Ramp time", count, aux * 127u / (BL_STEPS - 1u));
    }
    bl_text(9, 205, "SELECT Parameter     PRESET Effect", 9, C_WHITE, 231);
    bl_text(9, 219, "FX Back   SEL Params   EDIT Remove", 9, BL_LIGHT, 231);
}

static uint32_t bl_draw_step_fx(bl_panel_frame_t *frame, const bl_pattern_t *p)
{
    unsigned t = bl_ui.track;
    unsigned slot = bl_ui.slot[t];
    bl_step_fx_t fx = bl_step_effects(t, slot, bl_ui.step);
    unsigned selected = bl_fx_focus(&fx);
    if (bl_ui.fx_detail) {
        bl_pattern_t instrument;
        const bl_pattern_t *sound = bl_fx_sound(p, t, slot, bl_ui.step, &instrument, 0);
        bl_draw_fx_parameters(sound, &fx, selected);
        return 1u << step_keys[bl_ui.step % 16u];
    }
    if (bl_ui.fx_page) {
        bl_text(9, 86, "Sample fades", 13, C_WHITE, 231);
        char in[12], out[12];
        bl_number(in, p->fade_in);
        bl_number(out, p->fade_out);
        unsigned mask = (1u << FX_VALUE_A) | (1u << FX_VALUE_B);
        bl_draw_fx_card(mask, FX_VALUE_A, "Fade in", in, p->fade_in);
        bl_draw_fx_card(mask, FX_VALUE_B, "Fade out", out, p->fade_out);
        bl_text(9, 219, "GLO+ENV  Return to Step FX", 9, BL_LIGHT, 231);
        return 0;
    }
    uint32_t lights = bl_step_pads(frame, p, 69, 19, 0);
    bl_value(9, 70, "Step", bl_ui.step + 1, C_WHITE);
    const bl_step_t *step = &p->steps[bl_ui.step];
    if (!step->velocity && bl_held_from(t, slot, bl_ui.step) >= 0)
        bl_text(9, 87, "Held note", 9, BL_CLIP, 83);
    else
        bl_value(9, 87, "K2 Vel", step->velocity, C_WHITE);
    bl_value(9, 104, "Pitch", step->pitch + 60, C_WHITE);
    bl_text(9, 119, "GLO+K2 Pitch", 10, BL_LIGHT, 83);
    if (p->source == BL_SAMPLE)
        bl_text(9, 131, "GLO+ENV Fades", 10, BL_LIGHT, 82);
    const bl_extra_fx_t *lock = bl_instrument_lock(t, slot, bl_ui.step);
    bl_text(165, 111, "ALGO Sound", 9, BL_LIGHT, 236);
    if (lock && lock->effect == BL_STEP_PRESET)
        bl_text(165, 125, bl_step_preset_name(lock), 9, BL_CLIP, 236);
    else if (lock && lock->a == BL_SAMPLE)
        bl_value(165, 125, "Sample", lock->b + 1u, BL_CLIP);
    else
        bl_text(165, 125, source_names[lock ? lock->a : p->source], 9, lock ? BL_CLIP : C_WHITE, 236);
    if (selected) {
        unsigned length = bl_fx_length(t, bl_ui.slot[t], bl_ui.step, selected);
        bl_text(165, 77, effect_names[selected], 10, C_WHITE, 234);
        bl_value(165, 94, "Length", length, BL_LIGHT);
        for (unsigned i = 0; i < 16; i++) {
            unsigned index = bl_ui.page * 16u + i;
            unsigned distance = index >= bl_ui.step ? index - bl_ui.step : p->length + index - bl_ui.step;
            if (length > 1u && index < p->length && distance < length)
                cv_rect(84 + (int)(i % 4u) * 19, 84 + (int)(i / 4u) * 19, 14, 2, BL_CLIP);
        }
    } else {
        bl_text(165, 78, "GLO+SEL Presets", 9, BL_LIGHT, 236);
    }
    bl_text(9, 143, "Available (SELECT)", 9, C_WHITE, 118);
    bl_text(123, 143, "Applied (PRESET)", 9, selected ? BL_CLIP : C_WHITE, 233);
    cv_rect(8, 158, 109, 54, C_BLACK);
    cv_rect(122, 158, 110, 54, C_BLACK);
    bl_border(8, 158, 109, 54, BL_GRAY);
    bl_border(122, 158, 110, 54, BL_GRAY);
    uint8_t ids[BL_EFFECTS];
    unsigned focus;
    unsigned count = bl_available_fx(&fx, ids, &focus);
    unsigned first = count > 3u ? (unsigned)clamp((int)focus - 1, 0, (int)count - 3) : 0u;
    for (unsigned row = 0; row < 3 && first + row < count; row++) {
        unsigned id = ids[first + row];
        int y = 159 + (int)row * 16;
        if (first + row == focus)
            cv_rect(10, y, 105, 15, BL_TRACK_BLUE);
        bl_text(13, y, effect_names[id], 9, C_WHITE, 113);
    }
    if (!count)
        bl_text(13, 159, "No available effects", 9, BL_GRAY, 113);
    bl_list_thumb(113, 160, 49, first, 3, count);
    bl_action(8, 216, 65, "ARP Add", count ? BL_CLIP : BL_GRAY);

    count = bl_applied_fx(&fx, selected, ids, &focus);
    first = count > 3u && focus > 1u ? (unsigned)clamp((int)focus - 1, 0, (int)count - 3) : 0u;
    for (unsigned row = 0; row < 3 && first + row < count; row++) {
        unsigned id = ids[first + row];
        int y = 159 + (int)row * 16;
        if (id == selected)
            cv_rect(124, y, 106, 15, BL_TRACK_BLUE);
        bl_text(127, y, effect_names[id], 9, C_WHITE, 228);
    }
    if (!count)
        bl_text(127, 159, "No effects", 9, BL_GRAY, 228);
    bl_list_thumb(228, 160, 49, first, 3, count);
    bl_action(77, 216, 70, "EDIT Remove", BL_RED);
    bl_action(151, 216, 81, "GLO+EDIT Reset", BL_LIGHT);
    return lights;
}

static uint32_t bl_draw_slicer(bl_panel_frame_t *frame, const bl_pattern_t *p)
{
    if (bl_capture.menu) {
        bl_text(9, 75, "Sample Recorder", 13, C_WHITE, 231);
        bl_text(9, 103, bl_capture.usb ? "USB audio" : "FM-1 audio", 13, BL_CLIP, 231);
        if (bl_capture_running) {
            bl_text(9, 151, "Recording", 13, BL_RED, 231);
            bl_text(9, 204, "REC Stop     HOME Cancel", 9, BL_LIGHT, 231);
            return 0;
        }
#ifndef __EMSCRIPTEN__
        bl_text(9, 126, "SELECT Source", 9, BL_LIGHT, 231);
#endif
        if (bl_capture.last_sample)
            bl_text(117, 126, "PRESET Step", 9, BL_LIGHT, 231);
        bl_value(9, 143, "Free sample slots", (int)bl_capture_free_slots(), BL_LIGHT);
        if (bl_capture.last_sample) {
            bl_value(9, 160, "Take", bl_capture.last_sample, C_WHITE);
            bl_value(84, 160, "SEL Place on step", bl_ui.step + 1, BL_CLIP);
            bl_text(9, 178, "White keys Pick step     PLAY Audition", 9, BL_LIGHT, 231);
            bl_text(9, 195, "ARP Use as pattern sound", 9, BL_LIGHT, 231);
        }
        bl_text(9, 215, "REC Record     EDIT Back", 9, BL_LIGHT, 231);
        return 0;
    }
    uint32_t lights = bl_step_pads(frame, p, 67, 18, bl_ui.slice_play);
    bl_pattern_t instrument;
    const bl_pattern_t *sound = bl_sampler_sound(&instrument);
    unsigned wave_step, wave_source;
    if (bl_ui.slice_range) {
        if (sound->source != BL_SAMPLE) {
            bl_value(9, 141, "Step", bl_ui.step + 1, C_WHITE);
            bl_text(96, 141, source_names[sound->source], 9, BL_CLIP, 231);
            if (!bl_draw_step_wave(159, 35, 0, &wave_step, &wave_source)) {
                bl_border(10, 159, 220, 35, BL_EDGE);
                bl_center(10, 169, 220, "PLAY Audition step", 9, BL_LIGHT);
            }
            bl_text(9, 214, "ALGO Sample    EDIT Back    REC Record", 9, BL_LIGHT, 231);
            return lights;
        }
        unsigned start, end;
        bl_sampler_bounds(sound, &start, &end);
        bl_value(9, 141, "Step", bl_ui.step + 1, C_WHITE);
        bl_value(96, 141, "ALGO Sample", sound->sample + 1, BL_CLIP);
        bl_audio_graph(sound, 159, 35, (int)(start * 257u), (int)(end * 257u));
        bl_value(9, 196, "K1 Start %", (int)((start * 100u + 127u) / 255u), BL_GREEN);
        bl_value(115, 196, "K2 End %", (int)((end * 100u + 127u) / 255u), BL_YELLOW);
        int heard = bl_draw_step_wave(210, 11, 0, &wave_step, &wave_source);
        bl_text(9, heard ? 222 : 214, "ARP Enable   EDIT Back   REC Record", 9, BL_LIGHT, 231);
        return lights;
    }
    int live = !bl_ui.slice_play && bl_draw_step_wave(159, 35, frame->playing, &wave_step, &wave_source);
    if (live) {
        bl_value(9, 141, "Step", (int)wave_step + 1, C_WHITE);
        bl_text(96, 141, source_names[wave_source], 9, BL_CLIP, 231);
    } else if (sound->source == BL_SAMPLE) {
        bl_text(9, 141, "Slice markers", 13, C_WHITE, 106);
        bl_value(119, 142, "ALGO Sample", sound->sample + 1, C_WHITE);
        bl_audio_graph(sound, 159, 35, bl_ui.slice_position, -1);
    } else {
        bl_value(9, 141, "Step", bl_ui.step + 1, C_WHITE);
        bl_text(96, 141, source_names[sound->source], 9, BL_CLIP, 231);
        bl_border(10, 159, 220, 35, BL_EDGE);
        bl_center(10, 169, 220, "GLO+PLAY Audition step", 9, BL_LIGHT);
    }
    if (sound->source != BL_SAMPLE || live) {
        bl_text(9, 202, "SELECT Step   GLO+PLAY Audition", 9, BL_LIGHT, 231);
        bl_text(9, 218, "EDIT Range    REC Record", 9, BL_LIGHT, 231);
        return lights;
    }
    bl_text(9, 193, "K1/K2 Cursor    K3 Marker    K4 Zoom", 9, BL_LIGHT, 234);
    bl_action(8, 206, 77, "GLO+REC Clear", BL_RED);
    bl_action(89, 206, 84, bl_ui.slice_end ? "GLO+ENV Cut" : "GLO+ENV Tail", BL_LIGHT);
    bl_action(177, 206, 55, "ARP Set", bl_ui.slice_play ? BL_GREEN : BL_LIGHT);
    bl_text(9, 222, "REC Record   GLO+LFO Slice keys   EDIT Range", 9, BL_LIGHT, 235);
    return lights;
}

static void bl_draw_note_at(int x, int y, int right, unsigned size, int pitch, unsigned source)
{
    static const char *const pitch_names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    unsigned midi = (unsigned)clamp(pitch + 60, 0, 127);
    if (bl_source_is_kit(source)) {
        bl_text(x, y, bl_drum_pads[source - BL_STUDIO_KIT][midi % BL_DRUM_PADS], size, C_WHITE, right);
        return;
    }
    const char *name = pitch_names[midi % 12u];
    char note[8] = {name[0], name[1]};
    bl_number(note + (name[1] ? 2 : 1), (int)(midi / 12u) - 1);
    bl_text(x, y, note, size, C_WHITE, right);
}

static void bl_draw_note(int y, int pitch, unsigned source)
{
    bl_draw_note_at(9, y, 69, 9, pitch, source);
}

static unsigned bl_held_panel_notes(void)
{
    unsigned count = 0;
    for (unsigned key = 0; key < NKEYS; key++)
        count += bl_ui.held_note[key] != 0;
    return count;
}

static void bl_draw_held_panel_notes(unsigned count)
{
    if (count > 5) {
        cv_rect(6, 111, 228, 92, BL_BAR_BG);
        bl_border(6, 111, 228, 92, BL_EDGE);
    }
    unsigned index = 0;
    for (unsigned key = 0; key < NKEYS; key++) {
        if (!bl_ui.held_note[key])
            continue;
        int pitch = bl_ui.held_note[key] - 61;
        unsigned source = bl_ui.held_source[key];
        if (count <= 5) {
            bl_draw_note(132 + 14 * (int)index, pitch, source);
        } else {
            int x = 10 + 55 * (int)(index % 4u);
            bl_draw_note_at(x, 113 + 12 * (int)(index / 4u), x + 54, 10, pitch, source);
        }
        index++;
    }
}

static void bl_draw_octave(int x, int y, unsigned source)
{
    if (!bl_source_is_kit(source)) {
        bl_value(x, y, "Oct", bl_ui.octave, BL_LIGHT);
        return;
    }
    unsigned kit = source - BL_STUDIO_KIT;
    unsigned key = bl_ui.kit_last_key[kit];
    if (key)
        bl_value(x, y, "Pad Oct", bl_ui.kit_octave[kit][key - 1u], BL_LIGHT);
    else
        bl_text(x, y, "Tap a pad", 9, BL_LIGHT, 232);
}

static void bl_draw_piano(const bl_pattern_t *p)
{
    static const uint8_t black_keys[11] = PLAT_BLACK_KEYS;
    bl_text(9, 78, source_names[p->source], 13, C_WHITE, 176);
    bl_draw_octave(184, 80, p->source);
    for (unsigned i = 0; i < 16; i++) {
        unsigned held = bl_ui.keys & (1u << step_keys[i]);
        cv_rect(8 + 14 * (int)i, 110, 13, 89, held ? BL_CLIP : BL_LIGHT);
    }
    unsigned white = 0;
    for (unsigned i = 0; i < sizeof black_keys; i++) {
        while (step_keys[white] < black_keys[i])
            white++;
        unsigned held = bl_ui.keys & (1u << black_keys[i]);
        cv_rect(4 + 14 * (int)white, 110, 8, 53, held ? BL_CLIP : BL_BG);
    }
    if (bl_capture_running) {
        bl_text(9, 92, "Recording", 9, BL_RED, 150);
        bl_text(9, 217, "REC Stop     HOME Cancel     OCT-/+ Octave", 9, BL_LIGHT, 231);
        return;
    }
    bl_text(9, 217, "ENV Notes", 9, BL_LIGHT, 77);
    bl_text(88, 217, "SEL Params", 9, BL_CLIP, 158);
    bl_text(164, 217, bl_source_is_kit(p->source) ? "OCT-/+ Last pad" : "OCT-/+ Octave", 9, BL_LIGHT, 231);
}

static void bl_param_number(char display[16], unsigned param, float value)
{
    const char *unit = "";
    int number;
    if (param <= FM_RATIO_6 || param == FM_FOLD) {
        unsigned hundredths = (unsigned)(value * 100.0f + 0.5f);
        bl_number(display, (int)(hundredths / 100u));
        char *digits = display;
        while (*digits)
            digits++;
        digits[0] = '.';
        digits[1] = '0' + (hundredths / 10u) % 10u;
        digits[2] = '0' + hundredths % 10u;
        digits[3] = 0;
        return;
    }
    if (param == FM_COLOR_TIME || param == FM_ATTACK || param == FM_DECAY || param == FM_RELEASE) {
        number = (int)(value * (1000.0f / BL_RATE) + 0.5f);
        unit = " ms";
    } else if (param < FM_PARAMS || param == PARAM_VOLUME) {
        number = (int)(value * 100.0f + 0.5f);
        unit = "%";
    } else if (param == PARAM_PAN) {
        number = (int)(value * 127.0f + 0.5f) - 64;
    } else {
        number = (int)(value * 127.0f + 0.5f);
    }
    bl_number(display, number);
    while (*display)
        display++;
    while (*unit)
        *display++ = *unit++;
    *display = 0;
}

static void bl_extra_param_number(char display[16], unsigned source, unsigned index, float value)
{
    if (source == BL_PULSE_STACK && index == BL_PULSE_RATE) {
        unsigned tenths = (unsigned)(value * 10.0f + 0.5f);
        display[0] = (char)('0' + tenths / 10u);
        display[1] = '.';
        display[2] = (char)('0' + tenths % 10u);
        memcpy(display + 3, " Hz", 4);
        return;
    }
    const char *unit = "%";
    if ((source == BL_KICK && index == BL_KICK_SWEEP) || (source == BL_WAVETABLE && index == BL_TABLE_TIME) ||
        (source == BL_GRAIN_CLOUD && index == BL_GRAIN_SIZE)) {
        unit = " ms";
    } else if (source == BL_GRAIN_CLOUD && index == BL_GRAIN_DENSITY) {
        unit = " /s";
    } else if (source == BL_WAVETABLE && index == BL_TABLE_PHASE) {
        value *= 360.0f;
        unit = " deg";
    } else {
        value *= 100.0f;
    }
    bl_number(display, (int)(value + (value < 0.0f ? -0.5f : 0.5f)));
    while (*display)
        display++;
    while (*unit)
        *display++ = *unit++;
    *display = 0;
}

static void bl_draw_dial(int x, int y, unsigned value, uint16_t accent)
{
    /* A 270-degree sweep from lower left to lower right. */
    static const int8_t dx[] = {-7, -9, -10, -10, -10, -9, -7, -5, -3, 0, 3, 5, 7, 9, 10, 10, 10, 9, 7};
    static const int8_t dy[] = {7, 5, 3, 0, -3, -5, -7, -9, -10, -10, -10, -9, -7, -5, -3, 0, 3, 5, 7};
    for (int py = -12; py <= 12; py++)
        for (int px = -12; px <= 12; px++) {
            int d = px * px + py * py;
            if (d <= 144)
                cv_pset(x + px, y + py, d > 108 ? accent : BL_BG);
        }
    unsigned index = (value * 18u + 63u) / 127u;
    cv_line(x, y, x + dx[index], y + dy[index], accent);
}

static void bl_draw_param_menu(void)
{
    int sample = bl_ui.param_menu == PARAM_MENU_SAMPLE;
    int grain = sample && bl_selected_pattern()->source == BL_GRAIN_CLOUD;
    unsigned count = sample ? BL_TRACKS + grain : BL_SOURCES;
    unsigned choice = bl_ui.param_choice;
    unsigned first = (unsigned)clamp((int)choice - 2, 0, (int)count - 6);
    bl_text(9, 71, sample ? "Choose sample slot" : "Choose engine", 13, C_WHITE, 232);
    for (unsigned row = 0; row < 6; row++) {
        unsigned index = first + row;
        int y = 92 + (int)row * 19;
        cv_rect(9, y, 222, 17, index == choice ? BL_TRACK_BLUE : BL_SLOT_BG);
        if (grain && !index) {
            bl_text(15, y + 1, "Wavetables", 9, C_WHITE, 225);
        } else if (sample) {
            uint32_t frames;
            bl_pcm(index - grain, &frames);
            bl_value(15, y + 1, "Sample", index + 1u - grain, C_WHITE);
            bl_text(158, y + 1, frames ? "Loaded" : "Empty", 9, BL_LIGHT, 226);
        } else {
            bl_text(15, y + 1, source_names[source_menu[index]], 9, C_WHITE, 225);
        }
    }
    bl_list_thumb(228, 93, 111, first, 6, count);
    bl_text(9, 217, "SELECT Move    SEL Choose    GLO+SEL Back", 9, BL_LIGHT, 231);
}

static const char *const bl_knob_labels[] = {"K1", "K2", "K3", "K4"};

static void bl_draw_knob_card(unsigned knob, const char *name, const char *display,
                              unsigned dial, int focused, int edited, int automatic)
{
    int x = 9 + (int)(knob % 2u) * 113, y = 109 + (int)(knob / 2u) * 50;
    uint16_t accent = edited ? BL_ORANGE : focused ? BL_CLIP : BL_EDGE;
    cv_rect(x, y, 109, 46, focused ? BL_TRACK_BLUE : BL_SLOT_BG);
    if (edited)
        bl_border(x, y, 109, 46, BL_ORANGE);
    bl_text(x + 5, y + 1, bl_knob_labels[knob], 10, edited || focused ? accent : BL_LIGHT, x + 24);
    bl_draw_dial(x + 20, y + 28, dial, accent);
    bl_text(x + 38, y + 5, name, 9, C_WHITE, x + 106);
    bl_text(x + 38, y + 24, display, 9, BL_LIGHT, x + 105);
    if (automatic)
        bl_text(x + 79, y + 24, "Auto", 10, BL_LIGHT, x + 106);
}

static const char *bl_param_name(unsigned source, unsigned param)
{
    static const char *const envelopes[] = {
        "Op 1 attack", "Op 1 decay", "Op 2 attack", "Op 2 decay", "Op 3 attack", "Op 3 decay",
        "Op 4 attack", "Op 4 decay", "Op 5 attack", "Op 5 decay", "Op 6 attack", "Op 6 decay"
    };
    static const char *const names[PARAM_NONE] = {
        "Op 1 ratio", "Op 2 ratio", "Op 3 ratio", "Op 4 ratio", "Op 5 ratio", "Op 6 ratio",
        "Index 1", "Index 2", "Index 3", "Index 4", "Index 5", "Blend", "Feedback", "Color time",
        "Fold drive", "Attack", "Decay", "Sustain", "Release",
        "Shape", "Tone", "Release", "Volume", "Pan", "Fade in", "Fade out"
    };
    if (param == PARAM_SHAPE || param == PARAM_TONE)
        return source_controls[source][param == PARAM_TONE];
    if (param == PARAM_DECAY && (bl_source_is_drum(source) || bl_source_is_kit(source)))
        return "Decay";
    if (param >= PARAM_FM_OP_ENV)
        return envelopes[param - PARAM_FM_OP_ENV];
    if (param >= PARAM_ENGINE_FIRST)
        return bl_extra_param_name(source, param - bl_extra_param_first(source));
    return names[param];
}

static void bl_draw_params(bl_pattern_t *p)
{
    if (bl_ui.param_menu) {
        bl_draw_param_menu();
        return;
    }
    unsigned first = bl_param_first(p->source), prefix = bl_param_prefix(p->source);
    int width = prefix == 2 ? 133 : 222;
    cv_rect(9, 71, width, 17, bl_ui.param_focus == 0 ? BL_TRACK_BLUE : BL_SLOT_BG);
    bl_text(13, 72, source_names[p->source], 9, C_WHITE, 9 + width - 16);
    bl_text(9 + width - 12, 72, "v", 10, BL_CLIP, 9 + width);
    const bl_patch_t *patch = &patches[bl_ui.track][bl_ui.slot[bl_ui.track]];
    if (prefix == 2) {
        cv_rect(146, 71, 85, 17, bl_ui.param_focus == 1 ? BL_TRACK_BLUE : BL_SLOT_BG);
        if (p->source == BL_GRAIN_CLOUD && patch->value[BL_GRAIN_SAMPLE_MODE] != 1)
            bl_text(150, 72, "Wavetables", 9, C_WHITE, 216);
        else
            bl_value(150, 72, "Sample", p->sample + 1u, C_WHITE);
        bl_text(219, 72, "v", 10, BL_CLIP, 231);
    }

    float defaults[FM_PARAMS];
    if (bl_source_is_fm(p->source))
        bl_fm_defaults(p, defaults);
    unsigned section = bl_param_section(p->source, first);
    const char *title = section ? "Output" : "Sound";
    if (bl_source_is_fm(p->source)) {
        static const char *const sections[] = {"Operators", "Amp envelope", "Sound", "Operator envelopes"};
        title = sections[section];
    }
    bl_text(9, 91, title, 9, C_WHITE, 156);
    char position[12];
    bl_number(position, first + 1u);
    char *total = position;
    while (*total)
        total++;
    *total++ = '/';
    bl_number(total, bl_param_count(p->source));
    bl_text(229 - bl_measure(position, 9), 91, position, 9, BL_LIGHT, 231);

    for (unsigned i = 0; i < 4; i++) {
        unsigned param = bl_param_id(p->source, first + i);
        if (param == PARAM_NONE)
            break;
        unsigned dial;
        float value;
        int automatic = 0;
        char display[16];
        if (param < FM_PARAMS) {
            unsigned raw = patch->value[param];
            automatic = raw == BL_PATCH_AUTO;
            value = automatic ? defaults[param] : bl_fm_value(param, raw);
            dial = automatic ? bl_fm_knob(param, value) : raw;
        } else if (param >= PARAM_FM_OP_ENV) {
            unsigned raw = patch->value[bl_patch_index(p->source, param)];
            automatic = raw == BL_PATCH_AUTO;
            dial = automatic ? 0 : raw;
            value = 0;
        } else if (param >= PARAM_ENGINE_FIRST) {
            unsigned index = param - bl_extra_param_first(p->source), raw = patch->value[index];
            automatic = raw == BL_PATCH_AUTO;
            dial = automatic ? bl_synth_default(p->source, index) : raw;
            value = bl_synth_value(p->source, index, dial);
        } else {
            dial = *bl_param_value(p, param);
            value = dial * (1.0f / 127.0f);
        }
        if (param >= PARAM_FM_OP_ENV)
            bl_operator_env_number(display, param, dial);
        else if (param >= PARAM_ENGINE_FIRST)
            bl_extra_param_number(display, p->source, param - bl_extra_param_first(p->source), value);
        else
            bl_param_number(display, param, value);
        bl_draw_knob_card(i, bl_param_name(p->source, param), display, dial, i == 0 && bl_ui.param_focus >= prefix,
                          bl_ui.param_edited == i + 1u, automatic);
    }
    bl_text(9, 217, bl_ui.param_focus < prefix ? "SEL Open   GLO+SEL Presets" : "SELECT Scroll   GLO+SEL Presets",
            9, BL_LIGHT, 230);
}

static void bl_control_label(char out[28], const char *prefix, const char *name)
{
    while (*prefix)
        *out++ = *prefix++;
    while (*name)
        *out++ = *name++;
    *out = 0;
}

static uint32_t bl_draw_preset_browser(void)
{
    if (bl_ui.preset_mode == PRESET_SAVE) {
        bl_value(9, 77, "User slot", bl_ui.preset_index + 1u, BL_CLIP);
        bl_text(9, 99, "PRESET Choose slot", 9, BL_LIGHT, 231);
        for (unsigned i = 0; i < BL_PRESET_NAME - 1u; i++) {
            int x = 10 + (int)i * 14;
            int selected = i == bl_ui.preset_cursor;
            cv_rect(x, 128, 13, 19, selected ? BL_TRACK_BLUE : BL_SLOT_BG);
            char label[] = {bl_ui.preset_name[i] ? bl_ui.preset_name[i] : ' ', 0};
            bl_center(x, 130, 13, label, 9, selected ? BL_CLIP : C_WHITE);
        }
        bl_text(9, 158, "SELECT Move cursor   ALGO Change letter", 9, BL_LIGHT, 231);
        bl_text(9, 186, bl_ui.preset_confirm ? "SEL again to replace saved preset" : "SEL Save current sound",
                9, bl_ui.preset_confirm ? BL_ORANGE : C_WHITE, 231);
        bl_text(9, 217, "EDIT Cancel", 9, BL_LIGHT, 231);
        return 0;
    }

    int user = bl_ui.preset_bank == PRESET_USER;
    unsigned count = user ? BL_USER_PRESETS : BL_FACTORY_PRESETS;
    unsigned first = (unsigned)clamp((int)bl_ui.preset_index - 2, 0, (int)count - 6);
    bl_text(9, 71, user ? "User presets" : "Factory presets", 13, C_WHITE, 133);
    if (bl_ui.view == VIEW_FX)
        bl_value(152, 74, "Step", bl_ui.step + 1u, BL_CLIP);
    else
        bl_text(152, 75, "Pattern sound", 9, BL_CLIP, 231);
    for (unsigned i = first; i < first + 6u; i++) {
        int y = 96 + 18 * (int)(i - first);
        if (i == bl_ui.preset_index)
            cv_rect(9, y, 220, 17, BL_TRACK_BLUE);
        const char *name = user ? user_presets.slots[i].name : bl_factory_presets[i].name;
        if (*name) {
            unsigned source = user ? user_presets.slots[i].sound[0] : bl_factory_presets[i].source;
            bl_text(13, y + 1, name, 9, C_WHITE, 147);
            bl_text(151, y + 1, source_names[source], 9, BL_LIGHT, 226);
        } else {
            bl_value(13, y + 1, "Empty slot", i + 1u, BL_LIGHT);
        }
    }
    bl_list_thumb(230, 96, 106, first, 6, count);
    bl_text(9, 204, "SELECT Browse   Keys Audition   SEL Load", 9, C_WHITE, 231);
    bl_text(9, 219, "ARP Bank   SAVE Store sound   EDIT Back", 9, BL_LIGHT, 231);
    return bl_ui.keys;
}

static uint32_t bl_editor_draw(bl_panel_frame_t *frame)
{
    const bl_pattern_t *p = bl_selected_pattern();
    const bl_step_t *step = &p->steps[bl_ui.step];
    cv_rect(4, 29, 232, 208, BL_BAR_BG);
    bl_border(4, 29, 232, 208, BL_LIGHT);
    const char *title = bl_ui.preset_mode != PRESET_CLOSED ? "Presets" :
                        bl_ui.view == VIEW_FX ? (bl_ui.fx_detail ? "FX parameters" : "Step effects") :
                        bl_ui.view == VIEW_PARAMS ? "Synth parameters" : bl_ui.view == VIEW_SLICES ? "Sampler" :
                        bl_ui.piano ? "Piano" :
                        bl_ui.record ? "Record Notes" : "Sound & Notes";
    bl_text(9, 30, title, 13, C_WHITE, 125);
    char name[24];
    bl_pattern_name(name, bl_ui.track, bl_ui.slot[bl_ui.track]);
    bl_text(126, 32, name, 9, BL_LIGHT, 178);
    const char *action = bl_ui.view == VIEW_SLICES && (bl_ui.slice_range || bl_capture.menu) ? "PLAY Hear" :
                         bl_ui.view == VIEW_FX && !bl_ui.fx_detail && !bl_ui.fx_page ?
                         "FX Edit" : frame->playing ? "PLAY Stop" : "PLAY Start";
    bl_text(180, 32, action, 9, BL_LIGHT, 231);
    bl_editor_tabs();
    if (bl_ui.preset_mode != PRESET_CLOSED)
        return bl_draw_preset_browser();
    if (bl_ui.view == VIEW_FX)
        return bl_draw_step_fx(frame, p);
    if (bl_ui.view == VIEW_SLICES)
        return bl_draw_slicer(frame, p);
    if (bl_ui.view == VIEW_PARAMS) {
        bl_draw_params(bl_selected_pattern());
        return bl_ui.keys;
    }
    if (bl_ui.piano) {
        bl_draw_piano(p);
        return bl_ui.keys;
    }
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    const bl_extra_fx_t *lock = bl_note_entry_lock(p, track, slot, bl_ui.step);
    bl_text(10, 68, "ALGO", 9, BL_LIGHT, 46);
    bl_text(46, 68, source_names[bl_panel_source()], 9, lock ? BL_CLIP : C_WHITE, 125);
    if (lock)
        bl_text(126, 68, lock == &bl_ui.note_entry ? "Entry sound" : "Step only", 9, BL_CLIP, 231);
    else if (p->source == BL_SAMPLE)
        bl_value(126, 68, "K4 Sample", p->sample + 1, C_WHITE);
    else {
        char label[28];
        bl_control_label(label, "GLO+K4 ", source_controls[p->source][0]);
        bl_value(126, 68, label, p->shape, C_WHITE);
        bl_synth_meter(10, bl_source_is_drum(p->source) || bl_source_is_kit(p->source) ? "K3 Decay" : "K3 Release", p->decay);
        bl_control_label(label, "K4 ", source_controls[p->source][1]);
        bl_synth_meter(126, label, p->tone);
    }
    bl_step_pads(frame, p, 112, 24, 0);
    bl_value(9, 114, "Step", bl_ui.step + 1, C_WHITE);
    bl_step_fx_t fx = bl_step_effects(track, slot, bl_ui.step);
    const bl_step_t *gate = &fx.effect[BL_GATE];
    unsigned hold_units = bl_ui.record_hold_preview ? bl_ui.record_hold_preview : bl_gate_units(gate);
    unsigned milli_steps = (hold_units * 1000u + 63u) / 127u;
    char hold[12];
    bl_number(hold, (int)(milli_steps / 1000u));
    char *end = hold;
    while (*end)
        end++;
    end[0] = '.';
    end[1] = '0' + (milli_steps / 100u) % 10u;
    end[2] = '0' + (milli_steps / 10u) % 10u;
    end[3] = '0' + milli_steps % 10u;
    end[4] = 0;
    bl_text(175, 112, "K2 Hold", 9, C_WHITE, 232);
    bl_text(175, 129, hold, 9, BL_CLIP, 232);
    bl_text(175, 145, "GLO+K2 Whole", 10, BL_LIGHT, 233);
    bl_draw_octave(175, 161, bl_panel_source());
    bl_value(175, 176, "K1 Steps", p->length, C_WHITE);
    bl_value(175, 192, "Sync", p->sync, BL_LIGHT);
    unsigned held = bl_ui.record ? 0 : bl_held_panel_notes();
    if (held) {
        bl_draw_held_panel_notes(held);
    } else if (!bl_ui.record && (int32_t)(bl_ui.note_preview_until - plat_ms()) > 0) {
        bl_draw_note(132, bl_ui.note_preview_pitch, bl_ui.note_preview_source);
    } else if (step->velocity) {
        unsigned source = bl_step_source(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        bl_draw_note(132, step->pitch, source);
        const bl_chord_t *chord = bl_step_chord(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        if (chord)
            for (unsigned i = 0; i < chord->count; i++)
                bl_draw_note(147 + 15 * (int)i, chord->pitch[i], source);
    }
    bl_text(9, 205, "GLO+key Step", 9, BL_LIGHT, 84);
    bl_text(89, 205, "EDIT Clear", 9, BL_LIGHT, 141);
    bl_text(144, 205, project.fixed_record_length ? "GLO+REC Hold OFF" : "GLO+REC Hold ON",
            9, BL_LIGHT, 232);
    bl_text(9, 217, bl_ui.record ? "Release to advance" : "REC Enter notes", 9, BL_LIGHT, 110);
    bl_text(112, 217, "SEL Params", 9, BL_CLIP, 173);
    if (!bl_ui.record)
        bl_text(175, 217, "ENV Piano", 9, BL_LIGHT, 232);
    return bl_ui.keys;
}

static void bl_strip_tabs(int x, const bl_mix_t *m)
{
    bl_action(x + 2, 53, 20, "Mix", bl_ui.mix_edit ? BL_LIGHT : BL_CLIP);
    for (unsigned i = 0; i < BL_MIX_SLOTS; i++) {
        int left = x + 23 + (int)i * 12;
        char label[2] = {(char)(m->fx[i].effect ? '1' + i : '+'), 0};
        uint16_t color = bl_ui.mix_focus == i ? BL_TRACK_BLUE : BL_SLOT_BG;
        if (bl_ui.mix_edit && bl_ui.mix_focus == i)
            color = BL_ORANGE;
        cv_rect(left, 53, 11, 16, color);
        bl_center(left, 53, 11, label, 10, color == BL_ORANGE ? C_BLACK : C_WHITE);
    }
}

static void bl_mix_value_text(char out[12], unsigned effect, unsigned index, unsigned value)
{
    if (effect == BL_MIX_FILTER && index == 2) {
        static const char types[][3] = {"LP", "HP", "BP"};
        memcpy(out, types[value <= 2 ? value : 0], 3);
        return;
    }
    int modulation = effect == BL_TREMOLO || effect == BL_AUTO_PAN;
    if (modulation && index == 2) {
        static const char waves[][5] = {"Tri", "Sine", "Sqr"};
        memcpy(out, waves[value <= 2 ? value : 0], 5);
        return;
    }
    if ((effect == BL_MIX_FILTER || modulation) && index == 1) {
        unsigned tenths = modulation ? (10u + value * 5u + 2u) / 4u :
                                      (unsigned)(bl_mix_filter_q(value) * 10.0f + 0.5f);
        bl_number(out, tenths / 10u);
        while (*out)
            out++;
        *out++ = '.';
        *out++ = (char)('0' + tenths % 10u);
        *out = 0;
        return;
    }
    int percent = effect == BL_STEREO_WIDTH || (modulation && index == 0) || (effect == BL_MIX_CRUSH && index == 2);
    if (effect == BL_MIX_FILTER && index == 0)
        value = (unsigned)(bl_mix_filter_hz(value) + 0.5f);
    else if (percent)
        value = effect == BL_STEREO_WIDTH ? (value * 100u + 32u) / 64u : (value * 100u + 63u) / 127u;
    bl_number(out, value);
    if (percent) {
        while (*out)
            out++;
        memcpy(out, "%", 2);
    }
}

static uint32_t bl_mixer_draw(const bl_panel_frame_t *frame)
{
    unsigned track = bl_ui.track;
    int x = 4 + (int)(track - bl_track_page()) * 79;
    uint32_t lights = bl_tracks_draw(frame);
    const bl_mix_t *m = &mixer[track];
    bl_strip_tabs(x, m);
    const bl_mix_fx_t *fx = &m->fx[bl_ui.mix_focus];

    cv_rect(0, 209, 240, 31, BL_BAR_BG);
    bl_text(5, 210, "GLO Close", 9, BL_LIGHT, 59);
    bl_text(62, 210, "PRESET Slot", 9, BL_LIGHT, 126);
    if (fx->effect) {
        bl_text(128, 210, bl_ui.mix_edit ? "FX Strip" : "FX Edit", 9, C_WHITE, 173);
        bl_text(175, 210, "EDIT Remove", 9, BL_LIGHT, 238);
    }
    if (bl_ui.mix_edit) {
        const bl_mix_detail_t *detail = &mix_detail[track][bl_ui.mix_focus];
        if (fx->effect) {
            unsigned values[] = {fx->amount, fx->color, detail->value[0], detail->value[1], detail->value[2]};
            bl_text(x + 4, 73, mix_names[fx->effect], 9, BL_ORANGE, x + 72);
            unsigned count = bl_mix_param_count(fx->effect);
            for (unsigned i = 0; i < count; i++) {
                int y = 89 + (int)i * 20;
                int selected = i == bl_ui.mix_param;
                int knob = (int)i - bl_ui.mix_param;
                int edited = knob >= 0 && bl_ui.mix_edited == (unsigned)knob + 1u;
                if (selected)
                    cv_rect(x + 2, y, 70, 19, BL_TRACK_BLUE);
                if (edited)
                    bl_border(x + 2, y, 70, 19, BL_ORANGE);
                char number[12];
                bl_mix_value_text(number, fx->effect, i, values[i]);
                int right = x + 69 - bl_measure(number, 10);
                bl_text(x + 4, y, mix_param_names[fx->effect][i], 10, C_WHITE, right - 2);
                bl_text(right, y, number, 10, BL_LIGHT, x + 71);
                if (knob >= 0 && knob < 4)
                    bl_text(x + 4, y + 9, bl_knob_labels[knob], 10, edited ? BL_ORANGE : BL_CLIP, x + 18);
                cv_rect(x + 19, y + 12, 50, 5, BL_SLOT_BG);
                unsigned max = bl_mix_param_max(fx->effect, i);
                int filled = 50 * (values[i] < max ? values[i] : max) / max;
                cv_rect(x + 19, y + 12, filled, 5, selected ? BL_CLIP : BL_ORANGE);
            }
            bl_text(x + 4, 191, detail->bypass ? "Bypassed" : "Active", 10, BL_LIGHT, x + 72);
            bl_text(5, 224, "SELECT Param", 10, BL_LIGHT, 78);
            bl_text(83, 224, "K1-K4 Edit", 10, BL_LIGHT, 151);
            bl_text(158, 224, "SEL Bypass", 10, BL_LIGHT, 236);
        } else {
            bl_text(x + 4, 76, "Empty insert", 10, BL_LIGHT, x + 72);
        }
    } else {
        if (fx->effect && !frame->playing)
            bl_text(80, 8, mix_names[fx->effect], 9, BL_ORANGE, 170);
        bl_value(x + 5, 74, "K1 Pan", m->pan, BL_LIGHT);
        cv_rect(x + 6, 92, 61, 7, C_BLACK);
        cv_rect(x + 6 + m->pan * 58u / 127u, 92, 3, 7, BL_ORANGE);
        bl_text(x + 5, 101, "K2 Volume", 10, BL_LIGHT, x + 70);
        int h = m->volume * 38u / 127u;
        cv_rect(x + 17, 115, 40, 38, BL_SLOT_BG);
        cv_rect(x + 17, 153 - h, 40, h, BL_RED);
        cv_rect(x + 15, 152 - h, 44, 2, C_WHITE);
        char percent[12];
        bl_number(percent, (int)(m->volume * 100u / 127u));
        char *end = percent;
        while (*end)
            end++;
        memcpy(end, "%", 2);
        bl_center(x + 3, 154, 67, percent, 10, BL_LIGHT);
        if (bl_ui.mix_browse) {
            bl_text(x + 5, 160, "Add effect", 9, BL_LIGHT, x + 72);
            unsigned first = (unsigned)clamp((int)bl_ui.mix_available - 1, 1, BL_MIX_EFFECTS - 3);
            for (unsigned i = 0; i < 3; i++) {
                unsigned effect = first + i;
                int y = 172 + (int)i * 12;
                if (effect == bl_ui.mix_available)
                    cv_rect(x + 2, y, 70, 12, BL_TRACK_BLUE);
                bl_text(x + 5, y, mix_names[effect], 10, effect == bl_ui.mix_available ? C_WHITE : BL_LIGHT, x + 72);
            }
        }
        bl_text(5, 224, "SELECT Effect", 10, BL_LIGHT, 83);
        bl_text(89, 224, "ARP Add", 10, BL_LIGHT, 145);
        if (fx->effect)
            bl_text(145, 224, "GLO+ARP Replace", 9, BL_LIGHT, 236);
    }
    return lights;
}
