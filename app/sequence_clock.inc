/* Sequencer clock, trigger conditions and early note scheduling. */

static int bl_step_triggers(unsigned track, unsigned slot, unsigned history, unsigned length,
                            const bl_step_fx_t *fx)
{
    const bl_step_t *loop = &fx->effect[BL_LOOP_CONDITION];
    if (loop->effect) {
        unsigned period = loop->a ? loop->a : 1u;
        unsigned pass = loop->b ? loop->b : 1u;
        if ((history / length) % period + 1u != pass)
            return 0;
    }
    const bl_step_t *chance = &fx->effect[BL_CHANCE];
    if (chance->effect && chance->a < 127u) {
        uint32_t hash = history ^ (track << 24) ^ (slot << 16) ^ 0x93ca81f5u;
        hash ^= hash >> 16;
        hash *= 0x7feb352du;
        hash ^= hash >> 15;
        hash *= 0x846ca68bu;
        hash ^= hash >> 16;
        return (hash & 65535u) * 127u < chance->a * 65536u;
    }
    return 1;
}

static void bl_sequence_hold(unsigned track, unsigned slot, unsigned index, unsigned history, unsigned base)
{
    bl_step_fx_t fx;
    int read = 0;
    unsigned frames = (240u * BL_RATE) / ((uint32_t)project.bpm * base);
    for (unsigned i = 0; i < BL_VOICES; i++) {
        bl_voice_t *v = &voices[i];
        if (!v->active || !v->extended || v->release_age || v->age >= v->gate ||
            v->origin != ORIGIN_SEQ || v->track != track || v->sequence_start == history)
            continue;
        if (!read) {
            fx = bl_step_effects(track, slot, index);
            read = 1;
        }
        if (fx.effect[BL_CUT].effect) {
            bl_voice_set_release(v, 64);
            bl_voice_release(v);
            continue;
        }
        bl_voice_modulate(v, &fx, frames);
        unsigned source = v->instrument;
        for (unsigned id = BL_SYNTH_MOD; id <= BL_SYNTH_MOD_4; id++) {
            const bl_step_t *mod = &fx.effect[id];
            float value;
            float *field = mod->effect ? bl_live_synth_field(v, source, mod->a, mod->b, &value) : 0;
            if (field)
                bl_voice_lock(v, field, value);
        }
        bl_start_ramp(v, source, &fx, frames);
    }
}

static void bl_sequence_step(unsigned track, unsigned slot, unsigned index, unsigned history,
                             unsigned base, const bl_step_fx_t *fx)
{
    const bl_pattern_t *p = &project.patterns[track][slot];
    const bl_step_t *step = &p->steps[index];
    if (!bl_step_triggers(track, slot, history, p->length, fx))
        return;
    uint32_t frames = (240u * BL_RATE) / ((uint32_t)project.bpm * base);
    if (bl_step_source(track, slot, index) == BL_SAMPLE && !fx->effect[BL_CUT].effect) {
        for (uint32_t i = 0; i < BL_VOICES; i++) {
            bl_voice_t *v = &voices[i];
            if (v->active && v->track == track && v->origin == ORIGIN_SEQ &&
                v->instrument == BL_SAMPLE && !v->release_age) {
                bl_voice_release(v);
                bl_voice_set_release(v, 64);
            }
        }
    }
    int slide_offset = 0;
    uint32_t slide_frames = 0;
    const bl_step_t *slide = &fx->effect[BL_SLIDE];
    if (slide->effect) {
        for (unsigned j = index + 1u; j < p->length; j++) {
            if (p->steps[j].velocity) {
                slide_offset = p->steps[j].pitch - step->pitch;
                slide_frames = (j - index) * frames * (slide->a ? slide->a : 64u) / 64u;
                if (!slide_frames)
                    slide_frames = 1;
                break;
            }
        }
    }
    bl_play_chord(p, track, slot, index, ORIGIN_SEQ, frames, fx, slide_offset, slide_frames, history);
}

static void bl_early_step(unsigned track, unsigned slot, unsigned start, unsigned elapsed,
                          unsigned phase_step, unsigned base, unsigned history)
{
    const bl_pattern_t *p = &project.patterns[track][slot];
    unsigned bar = elapsed / BL_BAR * BL_BAR;
    unsigned before = (phase_step * BL_BAR + base - 1u) / base;
    unsigned next = ((phase_step + 1u) * BL_BAR + base - 1u) / base;
    unsigned nominal = start + bar + next;
    unsigned remaining = nominal - tick;
    unsigned max_lead = (next - before) / 2u;
    if (!remaining || remaining > max_lead || nominal == early_at[track])
        return;
    if (transport_song) {
        if (nominal >= song_end || bl_clip_at(track, nominal) != playing_clip[track])
            return;
    } else if (!(nominal % BL_BAR) && queued_slot[track] != BL_NO_QUEUE && queued_slot[track] != slot) {
        return;
    }
    unsigned next_step = ((unsigned)play_step[track] + 1u) % p->length;
    if (!p->steps[next_step].velocity)
        return;
    bl_step_fx_t fx = bl_playback_fx(track, slot, next_step, history + 1u);
    const bl_step_t *early = &fx.effect[BL_EARLY_NUDGE];
    if (!early->effect || !early->a)
        return;
    unsigned percent = early->a > 50u ? 50u : early->a;
    unsigned lead = ((next - before) * percent + 50u) / 100u;
    if (lead > max_lead)
        lead = max_lead;
    if (remaining == (lead ? lead : 1u)) {
        early_at[track] = nominal;
        bl_sequence_step(track, slot, next_step, history + 1u, base, &fx);
    }
}

static void bl_tick(void)
{
    if (transport_song && tick >= song_end) {
        bl_stop();
        return;
    }
    unsigned early_tracks = 0;
    for (unsigned i = 0; i < extra_count; i++)
        if (extra_fx[i].effect == BL_EARLY_NUDGE)
            early_tracks |= 1u << extra_fx[i].track;
    for (uint32_t t = 0; t < BL_TRACKS; t++) {
        uint32_t start;
        uint8_t slot;
        if (transport_song) {
            int match = bl_clip_at(t, tick);
            if (playing_clip[t] != match) {
                bl_release_sequence((int)t);
                playing_clip[t] = (int8_t)match;
                play_step[t] = -1;
                early_at[t] = 0;
            }
            if (match < 0)
                continue;
            start = project.clips[match].start;
            slot = project.clips[match].pattern;
        } else {
            if (queued_slot[t] != BL_NO_QUEUE && tick % BL_BAR == 0) {
                current_slot[t] = queued_slot[t];
                queued_slot[t] = BL_NO_QUEUE;
                track_start[t] = tick;
                play_step[t] = -1;
                early_at[t] = 0;
                bl_release_sequence((int)t);
            }
            slot = current_slot[t];
            if (slot == BL_NO_SLOT)
                continue;
            start = track_start[t];
        }
        const bl_pattern_t *p = &project.patterns[t][slot];
        unsigned base = p->sync ? p->sync : p->length;
        unsigned elapsed = tick - start;
        unsigned index = ((elapsed % BL_BAR) * base) / BL_BAR;
        unsigned previous = (((elapsed ? elapsed - 1u : 0u) % BL_BAR) * base) / BL_BAR;
        unsigned history = (elapsed / BL_BAR) * base + index;
        int boundary = play_step[t] < 0 || !elapsed || index != previous || elapsed % BL_BAR == 0;
        if (play_step[t] < 0)
            play_step[t] = (int8_t)(history % p->length);
        else if (boundary)
            play_step[t] = (int8_t)((play_step[t] + 1u) % p->length);
        unsigned step = (unsigned)play_step[t];
        if (boundary && history)
            bl_sequence_hold(t, slot, step, history, base);
        if (boundary && p->steps[step].velocity && (!tick || early_at[t] != tick)) {
            bl_step_fx_t fx = bl_playback_fx(t, slot, step, history);
            bl_sequence_step(t, slot, step, history, base, &fx);
        }
        if (early_tracks & (1u << t))
            bl_early_step(t, slot, start, elapsed, index, base, history);
    }
}
