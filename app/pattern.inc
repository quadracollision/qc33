/* Pattern selection, chord and step data, and operations shared by playback and the editor. */

static bl_pattern_t *bl_selected_pattern(void)
{
    return &project.patterns[bl_ui.track][bl_ui.slot[bl_ui.track]];
}

static int bl_has_pattern(unsigned track, unsigned slot)
{
    if (labels.patterns[track][slot][0])
        return 1;
    const bl_pattern_t *p = &project.patterns[track][slot];
    for (unsigned i = 0; i < p->length; i++)
        if (p->steps[i].velocity)
            return 1;
    return 0;
}

static int bl_extra_index(unsigned track, unsigned slot, unsigned step, unsigned effect)
{
    for (unsigned i = 0; i < extra_count; i++) {
        const bl_extra_fx_t *e = &extra_fx[i];
        if (e->track == track && e->slot == slot && e->step == step && e->effect == effect)
            return (int)i;
    }
    return -1;
}

static int bl_held_from(unsigned track, unsigned slot, unsigned step)
{
    const bl_pattern_t *p = &project.patterns[track][slot];
    for (unsigned distance = 1, from = step; distance < p->length; distance++) {
        from = from ? from - 1u : p->length - 1u;
        const bl_step_t *note = &p->steps[from];
        if (!note->velocity)
            continue;
        if (note->effect == BL_GATE) {
            if (note->b * 127u + note->a > distance * 127u)
                return (int)from;
        } else {
            int i = bl_extra_index(track, slot, from, BL_GATE);
            if (i >= 0 && extra_fx[i].b * 127u + extra_fx[i].a > distance * 127u)
                return (int)from;
        }
    }
    return -1;
}

static int bl_instrument_index(unsigned track, unsigned slot, unsigned step)
{
    for (unsigned i = 0; i < extra_count; i++) {
        const bl_extra_fx_t *e = &extra_fx[i];
        if (e->track == track && e->slot == slot && e->step == step &&
            (e->effect == BL_STEP_INSTRUMENT || e->effect == BL_STEP_PRESET))
            return (int)i;
    }
    return -1;
}

static const bl_extra_fx_t *bl_instrument_lock(unsigned track, unsigned slot, unsigned step)
{
    int i = bl_instrument_index(track, slot, step);
    return i < 0 ? 0 : &extra_fx[i];
}

static const char *bl_step_preset_name(const bl_extra_fx_t *lock)
{
    if (!lock || lock->effect != BL_STEP_PRESET)
        return 0;
    return lock->a < BL_PROJECT_PRESET_BASE ? bl_factory_presets[lock->a].name :
           project_presets[lock->a - BL_PROJECT_PRESET_BASE].name;
}

static unsigned bl_step_source(unsigned track, unsigned slot, unsigned step)
{
    const bl_extra_fx_t *lock = bl_instrument_lock(track, slot, step);
    if (!lock)
        return project.patterns[track][slot].source;
    if (lock->effect == BL_STEP_INSTRUMENT)
        return lock->a;
    return lock->a < BL_PROJECT_PRESET_BASE ? bl_factory_presets[lock->a].source :
           project_presets[lock->a - BL_PROJECT_PRESET_BASE].sound[0];
}

static const bl_pattern_t *bl_sound_for_instrument(const bl_pattern_t *p, unsigned track, unsigned slot,
                                                  const bl_extra_fx_t *lock, bl_pattern_t *sound, bl_patch_t *patch)
{
    if (patch)
        *patch = patches[track][slot];
    if (!lock)
        return p;
    if (lock->effect == BL_STEP_PRESET) {
        bl_preset_t factory;
        const bl_preset_t *preset;
        if (lock->a < BL_PROJECT_PRESET_BASE) {
            bl_factory_preset(lock->a, &factory);
            preset = &factory;
        } else {
            preset = &project_presets[lock->a - BL_PROJECT_PRESET_BASE];
        }
        bl_read_preset_sound(preset, sound, patch, p->length, p->sync);
        return sound;
    }
    memcpy(sound, p, sizeof(((bl_disk_pattern_t *)0)->settings));
    sound->source = lock->a;
    if (lock->a != p->source) {
        if (patch)
            memset(patch, BL_PATCH_AUTO, sizeof *patch);
        sound->shape = bl_source_is_kit(lock->a) ? 64 : 0;
        sound->tone = 56;
        sound->decay = 42;
        sound->fade_in = sound->fade_out = 0;
    }
    if (lock->a == BL_SAMPLE) {
        sound->sample = lock->b;
        if (p->source != BL_SAMPLE || p->sample != lock->b)
            sound->slice_count = 0;
    }
    return sound;
}

static const bl_pattern_t *bl_step_sound(const bl_pattern_t *p, unsigned track, unsigned slot,
                                         unsigned step, bl_pattern_t *sound, bl_patch_t *patch)
{
    return bl_sound_for_instrument(p, track, slot, bl_instrument_lock(track, slot, step), sound, patch);
}

static const bl_extra_fx_t *bl_note_entry_lock(const bl_pattern_t *p, unsigned track, unsigned slot, unsigned step)
{
    const bl_extra_fx_t *lock = bl_instrument_lock(track, slot, step);
    if (!lock && !p->steps[step].velocity && bl_ui.note_entry.effect)
        return &bl_ui.note_entry;
    return lock;
}

static const bl_pattern_t *bl_fx_sound(const bl_pattern_t *p, unsigned track, unsigned slot,
                                       unsigned step, bl_pattern_t *sound, bl_patch_t *patch)
{
    if (!p->steps[step].velocity && !bl_instrument_lock(track, slot, step)) {
        int held = bl_held_from(track, slot, step);
        if (held >= 0)
            step = (unsigned)held;
    }
    return bl_step_sound(p, track, slot, step, sound, patch);
}

static bl_step_fx_t bl_step_effects(unsigned track, unsigned slot, unsigned step)
{
    bl_step_fx_t fx = {0};
    const bl_step_t *primary = &project.patterns[track][slot].steps[step];
    fx.effect[primary->effect] = *primary;
    for (unsigned i = 0; i < extra_count; i++) {
        const bl_extra_fx_t *e = &extra_fx[i];
        if (e->track != track || e->slot != slot || e->step != step)
            continue;
        if (e->effect == BL_STEP_SAMPLE_RANGE) {
            fx.sample_start = e->a;
            fx.sample_end = e->b;
        } else if ((e->effect & ~BL_FX_SPAN) < BL_EFFECTS) {
            if (e->effect & BL_FX_SPAN)
                fx.aux[e->effect & ~BL_FX_SPAN] = e->b;
            else
                fx.effect[e->effect] = (bl_step_t){.effect = e->effect, .a = e->a, .b = e->b};
        }
    }
    return fx;
}

static unsigned bl_step_preset_refs(unsigned id)
{
    unsigned count = 0;
    for (unsigned i = 0; i < extra_count; i++)
        count += extra_fx[i].effect == BL_STEP_PRESET && extra_fx[i].a == id;
    return count;
}

static void bl_reclaim_step_preset(unsigned id)
{
    if (id < BL_PROJECT_PRESET_BASE || bl_step_preset_refs(id))
        return;
    unsigned index = id - BL_PROJECT_PRESET_BASE;
    unsigned last = --project_preset_count;
    if (index == last)
        return;
    project_presets[index] = project_presets[last];
    for (unsigned i = 0; i < extra_count; i++)
        if (extra_fx[i].effect == BL_STEP_PRESET && extra_fx[i].a == last + BL_PROJECT_PRESET_BASE)
            extra_fx[i].a = (uint8_t)id;
}

static void bl_remove_extra(unsigned index)
{
    bl_extra_fx_t previous = extra_fx[index];
    extra_count--;
    for (unsigned i = index; i < extra_count; i++)
        extra_fx[i] = extra_fx[i + 1u];
    if (previous.effect == BL_STEP_PRESET)
        bl_reclaim_step_preset(previous.a);
}

static int bl_write_step_instrument(unsigned track, unsigned slot, unsigned step, unsigned effect,
                                     unsigned a, unsigned b)
{
    int index = bl_instrument_index(track, slot, step);
    if (index < 0) {
        if (!bl_sparse_room(extra_count + 1u, project_preset_count))
            return 0;
        index = extra_count++;
        extra_fx[index] = (bl_extra_fx_t){track, slot, step, effect, a, b};
    } else {
        bl_extra_fx_t previous = extra_fx[index];
        extra_fx[index] = (bl_extra_fx_t){track, slot, step, effect, a, b};
        if (previous.effect == BL_STEP_PRESET)
            bl_reclaim_step_preset(previous.a);
    }
    return 1;
}

static int bl_commit_note_entry(const bl_pattern_t *p, unsigned track, unsigned slot, unsigned step)
{
    if (bl_note_entry_lock(p, track, slot, step) != &bl_ui.note_entry)
        return 1;
    if (p->source == bl_ui.note_entry.a && (p->source != BL_SAMPLE || p->sample == bl_ui.note_entry.b))
        return 1;
    if (bl_write_step_instrument(track, slot, step, BL_STEP_INSTRUMENT, bl_ui.note_entry.a, bl_ui.note_entry.b))
        return 1;
    app_say("Project step FX list is full", "");
    return 0;
}

static int bl_same_preset(const bl_preset_t *a, const bl_preset_t *b)
{
    const uint8_t *left = (const uint8_t *)a, *right = (const uint8_t *)b;
    for (unsigned i = 0; i < sizeof *a; i++)
        if (left[i] != right[i])
            return 0;
    return 1;
}

/* A user preset is copied here so another project or a replacement bank entry cannot change it. */
static int bl_assign_step_preset(unsigned track, unsigned slot, unsigned step, unsigned id, const bl_preset_t *user)
{
    if (!user)
        return bl_write_step_instrument(track, slot, step, BL_STEP_PRESET, id, 0);
    for (unsigned i = 0; i < project_preset_count; i++)
        if (bl_same_preset(&project_presets[i], user))
            return bl_write_step_instrument(track, slot, step, BL_STEP_PRESET, BL_PROJECT_PRESET_BASE + i, 0);
    const bl_extra_fx_t *old = bl_instrument_lock(track, slot, step);
    if (old && old->effect == BL_STEP_PRESET && old->a >= BL_PROJECT_PRESET_BASE && bl_step_preset_refs(old->a) == 1) {
        project_presets[old->a - BL_PROJECT_PRESET_BASE] = *user;
        return 1;
    }
    if (!bl_sparse_room(extra_count + !old, project_preset_count + 1u))
        return 0;
    unsigned index = project_preset_count++;
    project_presets[index] = *user;
    return bl_write_step_instrument(track, slot, step, BL_STEP_PRESET, BL_PROJECT_PRESET_BASE + index, 0);
}

/* Called with audio locked. Slots with edits or playback references are reserved. */
static const char *bl_copy_pattern(unsigned track, unsigned *slot)
{
    unsigned source = *slot;
    uint32_t used = 0;
    unsigned effects_to_copy = 0, chords_to_copy = 0;
    for (unsigned i = 0; i < extra_count; i++) {
        const bl_extra_fx_t *effect = &extra_fx[i];
        if (effect->track == track) {
            used |= 1u << effect->slot;
            effects_to_copy += effect->slot == source;
        }
    }
    for (unsigned i = 0; i < chord_count; i++) {
        const bl_chord_t *chord = &chords[i];
        if (chord->track == track) {
            used |= 1u << chord->slot;
            chords_to_copy += chord->slot == source;
        }
    }
    bl_pattern_t blank = bl_default_pattern(track);
    /* The desktop importer uses the same FM placeholder for every empty slot. */
    static const bl_pattern_t imported_blank = {
        .source = BL_FM, .length = 16, .volume = 104, .pan = 64, .tone = 56, .decay = 42,
    };
    bl_patch_t blank_patch;
    memset(&blank_patch, BL_PATCH_AUTO, sizeof blank_patch);
    for (unsigned i = 0; i < BL_PATTERNS; i++)
        if (labels.patterns[track][i][0] ||
            (memcmp(&project.patterns[track][i], &blank, sizeof blank) &&
             memcmp(&project.patterns[track][i], &imported_blank, sizeof imported_blank)) ||
            memcmp(&patches[track][i], &blank_patch, sizeof blank_patch))
            used |= 1u << i;
    if (!(used & (1u << source)))
        return "NO PATTERN TO COPY";

    for (unsigned i = 0; i < project.clip_count; i++)
        if (project.clips[i].track == track)
            used |= 1u << project.clips[i].pattern;
    if (current_slot[track] < BL_PATTERNS)
        used |= 1u << current_slot[track];
    if (queued_slot[track] < BL_PATTERNS)
        used |= 1u << queued_slot[track];

    unsigned target = (source + 1u) % BL_PATTERNS;
    while (target != source && (used & (1u << target)))
        target = (target + 1u) % BL_PATTERNS;
    if (target == source)
        return "NO EMPTY SLOT";
    if (!bl_sparse_room(extra_count + effects_to_copy, project_preset_count))
        return "STEP FX MEMORY FULL";
    if (chord_count + chords_to_copy > BL_CHORD_STEPS)
        return "CHORD MEMORY FULL";

    project.patterns[track][target] = project.patterns[track][source];
    patches[track][target] = patches[track][source];
    memcpy(labels.patterns[track][target], labels.patterns[track][source], sizeof labels.patterns[track][target]);

    unsigned old_extra_count = extra_count, old_chord_count = chord_count;
    for (unsigned i = 0; i < old_extra_count; i++)
        if (extra_fx[i].track == track && extra_fx[i].slot == source) {
            extra_fx[extra_count] = extra_fx[i];
            extra_fx[extra_count++].slot = (uint8_t)target;
        }
    for (unsigned i = 0; i < old_chord_count; i++)
        if (chords[i].track == track && chords[i].slot == source) {
            chords[chord_count] = chords[i];
            chords[chord_count++].slot = (uint8_t)target;
        }
    *slot = target;
    return 0;
}

/* Called with audio locked and the target pattern stopped. */
static void bl_delete_pattern(unsigned track, unsigned slot)
{
    project.patterns[track][slot] = bl_default_pattern(track);
    memset(&patches[track][slot], BL_PATCH_AUTO, sizeof patches[track][slot]);
    memset(labels.patterns[track][slot], 0, sizeof labels.patterns[track][slot]);
    for (unsigned i = extra_count; i > 0; i--)
        if (extra_fx[i - 1].track == track && extra_fx[i - 1].slot == slot)
            bl_remove_extra(i - 1);
    for (unsigned i = chord_count; i > 0; i--) {
        bl_chord_t *chord = &chords[i - 1];
        if (chord->track == track && chord->slot == slot) {
            *chord = chords[--chord_count];
            chords[chord_count] = (bl_chord_t){0};
        }
    }
    unsigned kept = 0;
    for (unsigned i = 0; i < project.clip_count; i++) {
        bl_clip_t clip = project.clips[i];
        int keep = clip.track != track || clip.pattern != slot;
        if (playing && transport_song && playing_clip[clip.track] == (int)i)
            playing_clip[clip.track] = keep ? (int8_t)kept : -1;
        if (keep)
            project.clips[kept++] = clip;
    }
    memset(project.clips + kept, 0, (project.clip_count - kept) * sizeof project.clips[0]);
    project.clip_count = (uint8_t)kept;
    bl_set_song_end();
    if (current_slot[track] == slot)
        current_slot[track] = BL_NO_SLOT;
    if (queued_slot[track] == slot)
        queued_slot[track] = BL_NO_QUEUE;
    bl_ui.step = bl_ui.page = bl_ui.note_first = 0;
    bl_ui.dirty = 1;
}

static void bl_remove_fx(unsigned track, unsigned slot, unsigned step, unsigned effect)
{
    int span = bl_extra_index(track, slot, step, effect | BL_FX_SPAN);
    if (span >= 0)
        bl_remove_extra((unsigned)span);
    bl_step_t *primary = &project.patterns[track][slot].steps[step];
    if (primary->effect != effect) {
        int index = bl_extra_index(track, slot, step, effect);
        if (index >= 0)
            bl_remove_extra((unsigned)index);
        return;
    }
    primary->effect = primary->a = primary->b = 0;
    for (unsigned i = 0; i < extra_count; i++) {
        const bl_extra_fx_t *e = &extra_fx[i];
        if (e->track == track && e->slot == slot && e->step == step && e->effect < BL_SYNTH_MOD) {
            primary->effect = e->effect;
            primary->a = e->a;
            primary->b = e->b;
            bl_remove_extra(i);
            return;
        }
    }
}

static unsigned bl_fx_length(unsigned track, unsigned slot, unsigned step, unsigned effect)
{
    int index = bl_extra_index(track, slot, step, effect | BL_FX_SPAN);
    return index >= 0 ? extra_fx[index].a : 1u;
}

static bl_step_fx_t bl_playback_fx(unsigned track, unsigned slot, unsigned step, unsigned history)
{
    bl_step_fx_t fx = bl_step_effects(track, slot, step);
    if (!history)
        return fx;
    const bl_pattern_t *p = &project.patterns[track][slot];
    uint8_t distance[BL_EFFECTS] = {0};
    unsigned furthest = 0;
    for (unsigned i = 0; i < extra_count; i++) {
        const bl_extra_fx_t *span = &extra_fx[i];
        if (!(span->effect & BL_FX_SPAN) || span->track != track || span->slot != slot || span->step >= p->length)
            continue;
        unsigned id = span->effect & ~BL_FX_SPAN;
        unsigned back = step >= span->step ? step - span->step : step + p->length - span->step;
        if (!back || back >= span->a || back > history ||
            (fx.effect[id].effect && (!distance[id] || back >= distance[id])))
            continue;
        const bl_step_t *root = &p->steps[span->step];
        if (root->effect == id) {
            fx.effect[id] = *root;
        } else {
            int index = bl_extra_index(track, slot, span->step, id);
            if (index < 0)
                continue;
            const bl_extra_fx_t *e = &extra_fx[index];
            fx.effect[id] = (bl_step_t){.effect = e->effect, .a = e->a, .b = e->b};
        }
        distance[id] = (uint8_t)back;
        fx.aux[id] = span->b;
        if (back > furthest)
            furthest = back;
    }
    if (!furthest)
        return fx;
    /* A later start supersedes the old span even after the later effect ends. */
    for (unsigned back = 1, pos = step; back < furthest; back++) {
        pos = pos ? pos - 1u : p->length - 1u;
        unsigned id = p->steps[pos].effect;
        if (back < distance[id])
            fx.effect[id] = (bl_step_t){0};
    }
    for (unsigned i = 0; i < extra_count; i++) {
        const bl_extra_fx_t *e = &extra_fx[i];
        if (e->effect >= BL_EFFECTS || e->track != track || e->slot != slot || e->step >= p->length)
            continue;
        unsigned back = step >= e->step ? step - e->step : step + p->length - e->step;
        if (back && back < distance[e->effect])
            fx.effect[e->effect] = (bl_step_t){0};
    }
    for (unsigned i = BL_SYNTH_MOD; i <= BL_SYNTH_MOD_4; i++)
        for (unsigned j = BL_SYNTH_MOD; fx.effect[i].effect && j <= BL_SYNTH_MOD_4; j++)
            if (fx.effect[j].effect && fx.effect[j].a == fx.effect[i].a && distance[j] < distance[i])
                fx.effect[i] = (bl_step_t){0};
    return fx;
}

static bl_chord_t *bl_step_chord(unsigned track, unsigned slot, unsigned step)
{
    for (unsigned i = 0; i < chord_count; i++)
        if (chords[i].track == track && chords[i].slot == slot && chords[i].step == step)
            return &chords[i];
    return 0;
}

/* Call with audio locked. One inline effect is available on every step; further entries are sparse. */
static int bl_apply_fx(unsigned track, unsigned slot, unsigned index, unsigned id, uint8_t a, uint8_t b)
{
    bl_step_t *step = &project.patterns[track][slot].steps[index];
    int found = bl_extra_index(track, slot, index, id);
    if (id < BL_SYNTH_MOD && (step->effect == id || (!step->effect && found < 0))) {
        step->effect = (uint8_t)id;
        step->a = a;
        step->b = b;
        return 1;
    }
    if (found < 0) {
        if (!bl_sparse_room(extra_count + 1u, project_preset_count))
            return 0;
        found = extra_count++;
    }
    extra_fx[found] = (bl_extra_fx_t){track, slot, index, id, a, b};
    return 1;
}

static int bl_fx_save_meta(unsigned track, unsigned slot, unsigned step, unsigned id, unsigned length, unsigned aux)
{
    id |= BL_FX_SPAN;
    if (length == 1u && !aux) {
        int record = bl_extra_index(track, slot, step, id);
        if (record >= 0)
            bl_remove_extra((unsigned)record);
        return 1;
    }
    return bl_apply_fx(track, slot, step, id, length, aux);
}

static void bl_clear_note_step(void)
{
    uint32_t lock = plat_lock();
    unsigned track = bl_ui.track, slot = bl_ui.slot[track], index = bl_ui.step;
    bl_step_t *step = &bl_selected_pattern()->steps[index];
    bl_chord_t *chord = bl_step_chord(track, slot, index);
    int changed = step->velocity || step->pitch || step->effect || chord;
    for (unsigned i = extra_count; i > 0; i--) {
        const bl_extra_fx_t *fx = &extra_fx[i - 1];
        if (fx->track == track && fx->slot == slot && fx->step == index) {
            bl_remove_extra(i - 1);
            changed = 1;
        }
    }
    if (changed) {
        *step = (bl_step_t){0};
        if (chord) {
            *chord = chords[--chord_count];
            chords[chord_count] = (bl_chord_t){0};
        }
        bl_ui.dirty = 1;
    }
    bl_ui.record_keys = 0;
    bl_ui.record_advance = 0;
    plat_unlock(lock);
}

static void bl_shift_pitch(unsigned track, unsigned slot, unsigned step, int delta)
{
    bl_step_t *s = &project.patterns[track][slot].steps[step];
    bl_chord_t *chord = bl_step_chord(track, slot, step);
    int low = s->pitch, high = s->pitch;
    if (chord) {
        for (unsigned i = 0; i < chord->count; i++) {
            if (chord->pitch[i] < low)
                low = chord->pitch[i];
            if (chord->pitch[i] > high)
                high = chord->pitch[i];
        }
    }
    int shift = clamp(delta, -60 - low, 67 - high);
    s->pitch = (int8_t)(s->pitch + shift);
    if (chord)
        for (unsigned i = 0; i < chord->count; i++)
            chord->pitch[i] = (int8_t)(chord->pitch[i] + shift);
}
