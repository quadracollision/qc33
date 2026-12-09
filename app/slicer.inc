/* Sample marker editing and controls. */

static const bl_pattern_t *bl_sampler_sound(bl_pattern_t *sound)
{
    unsigned track = bl_ui.track;
    return bl_step_sound(bl_selected_pattern(), track, bl_ui.slot[track], bl_ui.step, sound, 0);
}

static void bl_sampler_bounds(const bl_pattern_t *sound, unsigned *start, unsigned *end)
{
    unsigned track = bl_ui.track;
    bl_step_fx_t fx = bl_step_effects(track, bl_ui.slot[track], bl_ui.step);
    *start = fx.sample_start;
    *end = fx.sample_end ? fx.sample_end : 255;
    if (!fx.sample_end) {
        const bl_step_t *slice = &fx.effect[BL_SLICE];
        if (!slice->effect)
            slice = &fx.effect[BL_REVERSE];
        if ((slice->effect == BL_SLICE || (slice->effect == BL_REVERSE && slice->b)) &&
            slice->a < sound->slice_count) {
            *start = sound->slices[slice->a] / 257u;
            if (slice->b && slice->a + 1u < sound->slice_count)
                *end = (unsigned)clamp((sound->slices[slice->a + 1u] + 256) / 257, 1, 255);
            if (*start >= *end)
                *start = *end - 1u;
        }
    }
}

static int bl_sampler_can_edit(const bl_pattern_t *sound)
{
    uint32_t frames;
    return sound->source == BL_SAMPLE && bl_pcm(sound->sample, &frames);
}

static void bl_sampler_trim(unsigned encoder, int delta)
{
    bl_pattern_t instrument;
    const bl_pattern_t *sound = bl_sampler_sound(&instrument);
    if (!bl_sampler_can_edit(sound))
        return;
    unsigned start, end;
    bl_sampler_bounds(sound, &start, &end);
    if (encoder == EN_K1)
        start = (unsigned)clamp((int)start + delta, 0, (int)end - 1);
    else
        end = (unsigned)clamp((int)end + delta, (int)start + 1, 255);
    unsigned track = bl_ui.track;
    if (bl_apply_fx(track, bl_ui.slot[track], bl_ui.step, BL_STEP_SAMPLE_RANGE, (uint8_t)start, (uint8_t)end))
        bl_ui.dirty = 1;
    else
        app_say("STEP SLICE MEMORY FULL", "");
}

static void bl_sampler_preview_step(void)
{
    uint32_t lock = plat_lock();
    unsigned track = bl_ui.track, slot = bl_ui.slot[track], step = bl_ui.step;
    const bl_pattern_t *pattern = bl_selected_pattern();
    bl_step_fx_t fx = bl_step_effects(track, slot, step);
    if (pattern->steps[step].velocity) {
        bl_play_chord(pattern, track, slot, step, ORIGIN_PANEL, BL_RATE / 4u, &fx, 0, 0, 0);
    } else {
        bl_pattern_t instrument;
        bl_patch_t patch;
        const bl_pattern_t *sound = bl_step_sound(pattern, track, slot, step, &instrument, &patch);
        const bl_step_t note = {.velocity = 110};
        bl_voice_t *voice = bl_trigger_fx(sound, &note, (uint8_t)track, ORIGIN_PANEL, BL_RATE / 4u, &fx, &patch);
        if (voice)
            bl_wave_begin(voice, track, slot, step, sound->source);
    }
    plat_unlock(lock);
}

static void bl_sampler_range_select(int clear)
{
    uint32_t lock = plat_lock();
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    if (clear) {
        int index = bl_extra_index(track, slot, bl_ui.step, BL_STEP_SAMPLE_RANGE);
        if (index >= 0) {
            bl_remove_extra((unsigned)index);
            bl_ui.dirty = 1;
        }
    } else {
        bl_pattern_t instrument;
        if (bl_sampler_can_edit(bl_sampler_sound(&instrument))) {
            bl_step_t *step = &bl_selected_pattern()->steps[bl_ui.step];
            if (!step->velocity) {
                step->velocity = 110;
                step->pitch = 0;
                bl_chord_t *chord = bl_step_chord(track, slot, bl_ui.step);
                if (chord)
                    *chord = chords[--chord_count];
                bl_ui.dirty = 1;
            }
        }
    }
    plat_unlock(lock);
}

static void bl_shift_slice_refs(unsigned marker, int change)
{
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    for (unsigned i = extra_count; i > 0; i--) {
        bl_extra_fx_t *e = &extra_fx[i - 1];
        if (e->track != track || e->slot != slot ||
            (e->effect != BL_SLICE && !(e->effect == BL_REVERSE && e->b)))
            continue;
        if (change < 0 && e->a == marker)
            bl_remove_extra(i - 1u);
        else if (e->a >= marker && (change < 0 || e->a + 1u < BL_SLICES))
            e->a = (uint8_t)(e->a + change);
    }
    for (unsigned step = 0; step < BL_STEPS; step++) {
        bl_step_t *e = &project.patterns[track][slot].steps[step];
        if (e->effect != BL_SLICE && !(e->effect == BL_REVERSE && e->b))
            continue;
        if (change < 0 && e->a == marker)
            bl_remove_fx(track, slot, step, e->effect);
        else if (e->a >= marker && (change < 0 || e->a + 1u < BL_SLICES))
            e->a = (uint8_t)(e->a + change);
    }
    if (change < 0) {
        const bl_pattern_t *p = bl_selected_pattern();
        for (unsigned i = extra_count; i > 0; i--) {
            const bl_extra_fx_t *span = &extra_fx[i - 1];
            unsigned id = span->effect & ~BL_FX_SPAN;
            if (span->track == track && span->slot == slot && (span->effect & BL_FX_SPAN) &&
                (id == BL_SLICE || id == BL_REVERSE) && p->steps[span->step].effect != id &&
                bl_extra_index(track, slot, span->step, id) < 0)
                bl_remove_extra(i - 1);
        }
    }
}

static void bl_clear_slices(void)
{
    uint32_t lock = plat_lock();
    bl_pattern_t *p = bl_selected_pattern();
    if (p->source == BL_SAMPLE && p->slice_count) {
        while (p->slice_count)
            bl_shift_slice_refs(--p->slice_count, -1);
        bl_ui.slice = 0;
        bl_ui.slice_position = 0;
        bl_ui.dirty = 1;
    }
    plat_unlock(lock);
}

static void bl_slice_select(int remove)
{
    uint32_t lock = plat_lock();
    bl_pattern_t *p = bl_selected_pattern();
    uint32_t frames;
    if (p->source != BL_SAMPLE || !bl_pcm(p->sample, &frames)) {
        plat_unlock(lock);
        app_say("Choose a loaded sample first", "");
        return;
    }
    if (remove) {
        unsigned marker = bl_ui.slice;
        if (marker < p->slice_count) {
            p->slice_count--;
            for (unsigned i = marker; i < p->slice_count; i++)
                p->slices[i] = p->slices[i + 1u];
            bl_shift_slice_refs(marker, -1);
            bl_ui.slice = marker < p->slice_count ? (uint8_t)marker : p->slice_count ? (uint8_t)(p->slice_count - 1u) : 0;
            bl_ui.slice_position = p->slice_count ? p->slices[bl_ui.slice] : 0;
            bl_ui.dirty = 1;
        }
        plat_unlock(lock);
        return;
    }
    unsigned marker = 0;
    while (marker < p->slice_count && p->slices[marker] < bl_ui.slice_position)
        marker++;
    int insert = marker == p->slice_count || p->slices[marker] != bl_ui.slice_position;
    bl_step_t *step = &p->steps[bl_ui.step];
    if ((insert && p->slice_count == BL_SLICES) ||
        (!bl_sparse_room(extra_count + 1u, project_preset_count) && step->effect && step->effect != BL_SLICE &&
         bl_extra_index(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step, BL_SLICE) < 0)) {
        plat_unlock(lock);
        app_say("No room for another slice", "");
        return;
    }
    if (insert) {
        for (unsigned i = p->slice_count; i > marker; i--)
            p->slices[i] = p->slices[i - 1u];
        p->slices[marker] = bl_ui.slice_position;
        p->slice_count++;
        bl_shift_slice_refs(marker, 1);
    }
    bl_apply_fx(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step, BL_SLICE, (uint8_t)marker, bl_ui.slice_end);
    if (!step->velocity)
        step->velocity = 110;
    bl_ui.slice = (uint8_t)marker;
    bl_ui.dirty = 1;
    plat_unlock(lock);
}

static void bl_turn_slicer(bl_pattern_t *p, unsigned encoder, int delta)
{
    if (bl_ui.slice_range) {
        if (encoder == EN_K1 || encoder == EN_K2)
            bl_sampler_trim(encoder, delta);
        else if (encoder == EN_ALGO) {
            bl_pattern_t instrument;
            const bl_pattern_t *sound = bl_sampler_sound(&instrument);
            uint8_t available[BL_TRACKS];
            int count = 0, selected = -1;
            for (unsigned i = 0; i < BL_TRACKS; i++) {
                uint32_t frames;
                if (bl_pcm((uint8_t)i, &frames)) {
                    if (sound->source == BL_SAMPLE && sound->sample == i)
                        selected = count;
                    available[count++] = (uint8_t)i;
                }
            }
            if (count) {
                int from = selected < 0 && delta < 0 ? count : selected;
                int target = clamp(from + delta, 0, count - 1);
                if (target != selected) {
                    unsigned track = bl_ui.track;
                    if (bl_write_step_instrument(track, bl_ui.slot[track], bl_ui.step, BL_STEP_INSTRUMENT,
                                                 BL_SAMPLE, available[target]))
                        bl_ui.dirty = 1;
                    else
                        app_say("STEP INSTRUMENT LIST FULL", "");
                }
            }
        }
        return;
    }
    if (encoder == EN_ALGO || (encoder >= EN_K1 && encoder <= EN_K4)) {
        bl_wave.voices = 0;
        bl_wave.count = 0;
    }
    if (encoder == EN_ALGO)
        p->sample = (uint8_t)clamp(p->sample + delta, 0, BL_TRACKS - 1);
    else if (encoder == EN_K1)
        bl_ui.slice_position = (uint16_t)clamp(bl_ui.slice_position + 656 * delta, 0, 65535);
    else if (encoder == EN_K2)
        bl_ui.slice_position = (uint16_t)clamp(bl_ui.slice_position + 66 * delta, 0, 65535);
    else if (encoder == EN_K3 && p->slice_count) {
        bl_ui.slice = (uint8_t)clamp(bl_ui.slice + delta, 0, p->slice_count - 1);
        bl_ui.slice_position = p->slices[bl_ui.slice];
    } else if (encoder == EN_K4)
        bl_ui.slice_zoom = (uint8_t)clamp(bl_ui.slice_zoom + delta, 0, 3);
    if (encoder == EN_ALGO)
        bl_ui.dirty = 1;
}
