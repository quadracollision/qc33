/* Transport, arrangement playback, voice triggering and audio rendering. */

static float master_smooth, limiter_gain;

enum { BL_VOICE_WORK = 44, BL_RECOVERY_BLOCKS = BL_RATE / APP_BLOCK };
static unsigned voice_budget = BL_VOICE_WORK;
static unsigned voice_recovery;

static uint32_t track_start[BL_TRACKS];
static uint32_t early_at[BL_TRACKS];

static void bl_set_song_end(void)
{
    song_end = 0;
    for (uint32_t i = 0; i < project.clip_count; i++) {
        uint32_t end = project.clips[i].start + project.clips[i].duration;
        if (end > song_end)
            song_end = end;
    }
}

static uint32_t bl_song_page_start(void)
{
    return (uint32_t)bl_ui.page * BL_SONG_BARS * BL_BAR;
}

/* A clip starting later takes over a lane until it ends. */
static int bl_clip_at(unsigned track, uint32_t beat_tick)
{
    int match = -1;
    for (unsigned i = 0; i < project.clip_count; i++) {
        const bl_clip_t *clip = &project.clips[i];
        if (clip->track == track && beat_tick >= clip->start && beat_tick - clip->start < clip->duration &&
            (match < 0 || clip->start >= project.clips[match].start))
            match = (int)i;
    }
    return match;
}

static void bl_release(uint8_t origin, int note, int track)
{
    for (uint32_t i = 0; i < BL_VOICES; i++) {
        bl_voice_t *v = &voices[i];
        if (v->active && v->origin == origin && (track < 0 || v->track == track) &&
            (note < 0 || v->note == note) &&
            (origin == ORIGIN_SEQ || (v->source != BL_SAMPLE && !bl_source_is_drum(v->source))))
            bl_voice_release(v);
    }
}

static void bl_start_modulated(bl_voice_t *voice, const bl_pattern_t *p, const bl_step_t *step,
                               unsigned note, uint32_t frames, const bl_step_fx_t *fx, const bl_patch_t *patch,
                               const void *pcm, uint32_t sample_frames, int mulaw)
{
    bl_pattern_t sound;
    memcpy(&sound, p, sizeof(((bl_disk_pattern_t *)0)->settings));
    bl_patch_t voice_patch;
    if (patch)
        voice_patch = *patch;
    else
        memset(&voice_patch, BL_PATCH_AUTO, sizeof voice_patch);
    for (unsigned i = BL_SYNTH_MOD; fx && i <= BL_SYNTH_MOD_4; i++) {
        const bl_step_t *mod = &fx->effect[i];
        unsigned id = mod->a;
        if (!mod->effect || bl_synth_param_position(p->source, id) < 0)
            continue;
        if (id < FM_PARAMS || id >= PARAM_ENGINE_FIRST) {
            unsigned index = bl_patch_index(p->source, id);
            voice_patch.value[index] = mod->b;
        } else {
            *bl_param_value(&sound, id) = mod->b;
        }
    }
    if (bl_source_is_kit(sound.source)) {
        uint32_t count;
        const uint8_t *pcm = bl_drum_sample(sound.source, note, &count);
        int tuned = bl_drum_tuning(sound.source, note);
        sound.source = BL_SAMPLE;
        sound.slice_count = 0;
        sound.fade_in = 0;
        sound.fade_out = (uint8_t)((127u - sound.decay) * 24u / 127u);
        if (sound.decay < 42)
            count = count * (42u + sound.decay) / 84u;
        bl_voice_start(voice, &sound, step, pcm, count, 1, tuned, frames, fx, 0);
        voice->speed *= (float)BL_DRUM_RATE / BL_SAMPLE_RATE;
        voice->target_speed = voice->speed;
    } else {
        bl_voice_start(voice, &sound, step, pcm, sample_frames, mulaw, note, frames, fx, &voice_patch);
    }
    voice->note = (uint8_t)note;
}

static float *bl_live_synth_field(bl_voice_t *voice, unsigned source, unsigned id, unsigned raw, float *value)
{
    if (!bl_ramp_target_allowed(source, id))
        return 0;
    if (id < FM_PARAMS) {
        *value = bl_fm_value(id, raw);
        if (id == FM_COLOR_TIME && *value > 0.0f)
            *value = 1.0f / *value;
        return &voice->fm[id];
    }
    if (id >= PARAM_ENGINE_FIRST) {
        unsigned index = id - bl_extra_param_first(source);
        *value = bl_voice_engine_value(source, index, raw);
        return &voice->engine[index];
    }
    *value = raw * (1.0f / 127.0f);
    return id == PARAM_SHAPE ? &voice->shape : &voice->tone;
}

static void bl_start_ramp(bl_voice_t *voice, unsigned source, const bl_step_fx_t *fx, uint32_t frames)
{
    const bl_step_t *ramp = &fx->effect[BL_SYNTH_RAMP];
    if (ramp->effect && frames) {
        float end;
        float *field = bl_live_synth_field(voice, source, ramp->a, ramp->b, &end);
        if (field)
            bl_voice_ramp(voice, field, end, frames * (1u + fx->aux[BL_SYNTH_RAMP]));
    }
}

/* Sample playback uses less of the audio budget than the oscillator engines. */
static unsigned bl_voice_work(unsigned source)
{
    switch (source) {
    case BL_SAMPLE:
        return 1;
    case BL_FM6:
        return 5;
    case BL_SUPERSAW: case BL_GRAIN_CLOUD:
        return 4;
    case BL_FM_STACK: case BL_FM_DUAL: case BL_FM_BELL: case BL_FM_BRASS:
    case BL_MODAL: case BL_BOWED: case BL_REED: case BL_WAVE_TERRAIN: case BL_TINES:
        return 3;
    default:
        return 2;
    }
}

static bl_voice_t *bl_pick_voice(unsigned reserve)
{
    for (;;) {
        bl_voice_t *free_slot = 0, *oldest = 0;
        unsigned work = reserve;
        for (unsigned i = 0; i < BL_VOICES; i++) {
            bl_voice_t *v = &voices[i];
            if (!v->active) {
                if (!free_slot)
                    free_slot = v;
                continue;
            }
            work += bl_voice_work(v->source);
            if (!oldest || (v->release_age && !oldest->release_age) ||
                (!!v->release_age == !!oldest->release_age && v->age > oldest->age))
                oldest = v;
        }
        if (!oldest || (work <= voice_budget && (free_slot || !reserve)))
            return free_slot;
        oldest->active = 0;
        bl_wave.voices &= ~(1u << (unsigned)(oldest - voices));
    }
}

void app_overload(void)
{
    if (voice_budget > 8u)
        voice_budget -= 4u;
    voice_recovery = BL_RECOVERY_BLOCKS;
    bl_pick_voice(0);
}

static bl_voice_t *bl_trigger_fx(const bl_pattern_t *p, const bl_step_t *step, uint8_t track, uint8_t origin,
                                uint32_t frames, const bl_step_fx_t *fx, const bl_patch_t *patch)
{
    if ((fx ? fx->effect[BL_CUT].effect : step->effect) == BL_CUT) {
        for (uint32_t i = 0; i < BL_VOICES; i++) {
            if (voices[i].active && voices[i].track == track && voices[i].origin == origin) {
                bl_voice_release(&voices[i]);
                bl_voice_set_release(&voices[i], 64);
            }
        }
        return 0;
    }
    int note = clamp(60 + step->pitch, 0, 127);
    if (bl_source_is_kit(p->source) && note % BL_DRUM_PADS == 6) {
        for (unsigned i = 0; i < BL_VOICES; i++) {
            bl_voice_t *v = &voices[i];
            if (v->active && v->track == track && bl_source_is_kit(v->instrument) && v->note % BL_DRUM_PADS == 10) {
                bl_voice_set_release(v, 160);
                bl_voice_release(v);
            }
        }
    }
    uint32_t sample_frames = 0;
    int use_bank = p->source == BL_SAMPLE || (p->source == BL_GRAIN_CLOUD && patch &&
                                             patch->value[BL_GRAIN_SAMPLE_MODE] == 1);
    const void *pcm = use_bank ? bl_pcm(p->sample, &sample_frames) : 0;
    if (p->source == BL_SAMPLE && !pcm)
        return 0;
    if (origin != ORIGIN_SEQ)
        bl_release(origin, note, track);
    bl_voice_t *choice = bl_pick_voice(bl_voice_work(p->source));
    bl_wave.voices &= ~(1u << (unsigned)(choice - voices));
    int mulaw = bl_samples_are_mulaw();
    int modulated = 0;
    if (fx && p->source != BL_SAMPLE)
        for (unsigned i = BL_SYNTH_MOD; i <= BL_SYNTH_MOD_4; i++)
            modulated |= fx->effect[i].effect;
    if (modulated || bl_source_is_kit(p->source))
        bl_start_modulated(choice, p, step, note, frames, fx, patch, pcm, sample_frames, mulaw);
    else
        bl_voice_start(choice, p, step, pcm, sample_frames, mulaw, note, frames, fx, patch);
    if (p->source == BL_SAMPLE && fx && fx->sample_end)
        bl_voice_trim_sample(choice, sample_frames, fx->sample_start, fx->sample_end);
    if (fx)
        bl_start_ramp(choice, p->source, fx, frames);
    if (bl_source_uses_line(choice->source))
        bl_voice_assign_pluck(choice, (unsigned)(choice - voices));
    choice->track = track;
    choice->origin = origin;
    choice->instrument = p->source;
    return choice;
}

static bl_voice_t *bl_trigger(const bl_pattern_t *p, const bl_step_t *step, uint8_t track, uint8_t origin, uint32_t frames)
{
    return bl_trigger_fx(p, step, track, origin, frames, 0, &patches[track][p - project.patterns[track]]);
}

static void bl_all_sound_off(void)
{
    memset(voices, 0, sizeof voices);
}

static void bl_release_sequence(int track)
{
    for (uint32_t i = 0; i < BL_VOICES; i++) {
        bl_voice_t *v = &voices[i];
        if (v->active && v->origin == ORIGIN_SEQ && (track < 0 || v->track == track)) {
            bl_voice_release(v);
            bl_voice_set_release(v, 88);
        }
    }
}

static void bl_stop(void)
{
    playing = transport_start = 0;
    bl_release_sequence(-1);
    for (uint32_t t = 0; t < BL_TRACKS; t++) {
        play_step[t] = -1;
        if (queued_slot[t] != BL_NO_QUEUE) {
            current_slot[t] = queued_slot[t];
            queued_slot[t] = BL_NO_QUEUE;
        }
    }
}

void app_panic(void)
{
    uint32_t lock = plat_lock();
    bl_stop();
    bl_all_sound_off();
    plat_unlock(lock);
}

static int bl_wave_begin(bl_voice_t *voice, unsigned track, unsigned slot, unsigned step, unsigned source)
{
    if (bl_ui.view != VIEW_SLICES || bl_capture.menu || bl_ui.track != track || bl_ui.slot[track] != slot)
        return 0;
    bl_wave.voices = 1u << (unsigned)(voice - voices);
    bl_wave.track = (uint8_t)track;
    bl_wave.slot = (uint8_t)slot;
    bl_wave.step = (uint8_t)step;
    bl_wave.source = (uint8_t)source;
    bl_wave.count = bl_wave.phase = 0;
    bl_wave.min = bl_wave.max = 0.0f;
    bl_wave.revision++;
    return 1;
}

static void bl_play_chord(const bl_pattern_t *p, unsigned track, unsigned slot, unsigned index,
                          unsigned origin, uint32_t frames, const bl_step_fx_t *fx,
                          int slide, uint32_t slide_frames, uint32_t sequence_start)
{
    const bl_step_t *root = &p->steps[index];
    bl_pattern_t instrument;
    bl_patch_t patch;
    const bl_pattern_t *sound = bl_step_sound(p, track, slot, index, &instrument, &patch);
    bl_voice_t *voice = bl_trigger_fx(sound, root, (uint8_t)track, origin, frames, fx, &patch);
    if (!voice)
        return;
    int show_wave = bl_wave_begin(voice, track, slot, index, sound->source);
    voice->sequence_start = sequence_start;
    if (slide_frames)
        bl_voice_slide(voice, clamp(voice->note + slide, 0, 127), slide_frames);
    const bl_chord_t *chord = bl_step_chord(track, slot, index);
    if (chord) {
        bl_step_t note = *root;
        for (unsigned i = 0; i < chord->count; i++) {
            note.pitch = chord->pitch[i];
            voice = bl_trigger_fx(sound, &note, (uint8_t)track, origin, frames, fx, &patch);
            if (voice) {
                if (show_wave)
                    bl_wave.voices |= 1u << (unsigned)(voice - voices);
                voice->sequence_start = sequence_start;
                if (slide_frames)
                    bl_voice_slide(voice, clamp(voice->note + slide, 0, 127), slide_frames);
            }
        }
    }
}

#include "sequence_clock.inc"

static void bl_wave_render(float value)
{
    if (!bl_wave.phase && !bl_wave.count && value == 0.0f)
        return;
    if (value < bl_wave.min)
        bl_wave.min = value;
    if (value > bl_wave.max)
        bl_wave.max = value;
    if (++bl_wave.phase < BL_WAVE_FRAMES_PER_COLUMN)
        return;
    unsigned i = bl_wave.count++;
    bl_wave.low[i] = (int16_t)(fm_clampf(bl_wave.min, -1.0f, 0.0f) * 32767.0f);
    bl_wave.high[i] = (int16_t)(fm_clampf(bl_wave.max, 0.0f, 1.0f) * 32767.0f);
    bl_wave.phase = 0;
    bl_wave.min = bl_wave.max = 0.0f;
    if (!(bl_wave.count % 16u) || bl_wave.count == BL_WAVE_COLUMNS)
        bl_wave.revision++;
    if (bl_wave.count == BL_WAVE_COLUMNS)
        bl_wave.voices = 0;
}

static void bl_audition_preset(const bl_step_t *note, unsigned origin)
{
    bl_preset_t factory;
    const bl_preset_t *preset = bl_browsed_preset(&factory);
    if (preset) {
        bl_pattern_t sound;
        bl_patch_t patch;
        bl_read_preset_sound(preset, &sound, &patch, BL_STEPS, 0);
        bl_trigger_fx(&sound, note, bl_ui.track, origin, 0, 0, &patch);
    }
}

static void bl_midi_input(void)
{
    uint32_t pkt;
    while (plat_midi_in(&pkt, 0)) {
        unsigned command = (pkt >> 12) & 15u;
        unsigned note = (pkt >> 16) & 127u;
        unsigned velocity = (pkt >> 24) & 127u;
        if (command == 9u && velocity) {
            bl_step_t step = {.velocity = (uint8_t)velocity, .pitch = (int8_t)((int)note - 60)};
            if (bl_ui.preset_mode == PRESET_BROWSE)
                bl_audition_preset(&step, ORIGIN_MIDI);
            else if (bl_ui.preset_mode == PRESET_CLOSED) {
                const bl_pattern_t *p = bl_selected_pattern();
                unsigned track = bl_ui.track;
                if (bl_ui.view == VIEW_KEYS && !bl_ui.piano) {
                    bl_pattern_t instrument;
                    bl_patch_t patch;
                    unsigned slot = bl_ui.slot[track];
                    const bl_extra_fx_t *entry = bl_note_entry_lock(p, track, slot, bl_ui.step);
                    const bl_pattern_t *sound = bl_sound_for_instrument(p, track, slot, entry, &instrument, &patch);
                    bl_trigger_fx(sound, &step, (uint8_t)track, ORIGIN_MIDI, 0, 0, &patch);
                } else {
                    bl_trigger(p, &step, (uint8_t)track, ORIGIN_MIDI, 0);
                }
            }
        } else if (command == 8u || command == 9u) {
            bl_release(ORIGIN_MIDI, (int)note, -1);
        } else if (command == 11u && (note == 120 || note == 123)) {
            bl_release(ORIGIN_MIDI, -1, -1);
        }
    }
}

static int32_t bl_audio24(float s)
{
    if (s > 1.0f)
        return 8388607;
    if (s < -1.0f)
        return -8388608;
    return (int32_t)(s * 8388607.0f);
}

typedef struct {
    bl_voice_t *voice;
    float (*next)(bl_voice_t *);
    uint32_t wave_bit;
} bl_render_voice_t;

static int bl_plain_sample(const bl_voice_t *v)
{
    return v->instrument == BL_SAMPLE && v->source == BL_SAMPLE && v->speed > 0.0f &&
           v->pitch_lock == 1.0f && !v->effects && !v->gate && !v->release_age && !v->repeat &&
           !v->delay && !v->ramp_left && !v->pitch_left && !v->slide_frames && !v->ratchet_hits &&
           !v->fade_in && !v->fade_out;
}

/* Blocks and sequencer ticks refresh the renderer after voice state changes. */
static unsigned bl_render_voice_list(bl_render_voice_t active[BL_VOICES])
{
    unsigned count = 0;
    for (unsigned i = 0; i < BL_VOICES; i++) {
        bl_voice_t *v = &voices[i];
        if (v->active) {
            active[count++] = (bl_render_voice_t){
                v, bl_plain_sample(v) ? bl_voice_next_plain_sample : bl_voice_next, 1u << i
            };
        }
    }
    return count;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    if (voice_recovery && !--voice_recovery && voice_budget < BL_VOICE_WORK) {
        voice_budget++;
        voice_recovery = BL_RECOVERY_BLOCKS;
    }
    const uint32_t minute = 60u * BL_RATE;
    const uint32_t tempo = project.bpm * BL_BEAT;
    const float master = (float)master_q12 / 4096.0f;
    const int32_t *monitor = bl_capture_running && bl_capture.usb ? plat_usb_audio_in() : 0;
    unsigned mixed = 0;
    unsigned mix_tracks[BL_TRACKS], mix_count = 0;
    bl_mix_plan_t mix_plans[BL_TRACKS];
    for (unsigned t = 0; t < BL_TRACKS; t++)
        if (bl_mix_prepare(t, &mixer[t], mix_detail[t], &mix_plans[mix_count])) {
            mixed |= 1u << t;
            mix_tracks[mix_count++] = t;
        }
    bl_midi_input();
    if (transport_start) {
        tick = tick_phase = 0;
        for (uint32_t t = 0; t < BL_TRACKS; t++) {
            track_start[t] = early_at[t] = 0;
            play_step[t] = playing_clip[t] = -1;
        }
        transport_start = 0;
        bl_tick();
    }
    bl_render_voice_t active[BL_VOICES];
    unsigned voice_count = bl_render_voice_list(active);
    for (uint32_t i = 0; i < n; i++) {
        float l = 0.0f, r = 0.0f;
        float wave = 0.0f;
        float tracks_l[BL_TRACKS], tracks_r[BL_TRACKS];
        for (unsigned j = 0; j < mix_count; j++)
            tracks_l[mix_tracks[j]] = tracks_r[mix_tracks[j]] = 0.0f;
        if (playing) {
            tick_phase += tempo;
            if (tick_phase >= minute) {
                tick_phase -= minute;
                tick++;
                bl_tick();
                voice_count = bl_render_voice_list(active);
            }
        }
        if (!mixed && !bl_wave.voices) {
            for (unsigned j = 0; j < voice_count; j++) {
                bl_voice_t *v = active[j].voice;
                float sample = active[j].next(v);
                l += (sample + v->side) * v->gain_l;
                r += (sample - v->side) * v->gain_r;
            }
        } else {
            for (unsigned j = 0; j < voice_count; j++) {
                bl_voice_t *v = active[j].voice;
                float sample = active[j].next(v);
                float left = (sample + v->side) * v->gain_l;
                float right = (sample - v->side) * v->gain_r;
                if (bl_wave.voices & active[j].wave_bit)
                    wave += left + right;
                if (mixed & (1u << v->track)) {
                    tracks_l[v->track] += left;
                    tracks_r[v->track] += right;
                } else {
                    l += left;
                    r += right;
                }
            }
        }
        if (bl_wave.voices)
            bl_wave_render(wave);
        for (unsigned j = 0; j < mix_count; j++) {
            unsigned t = mix_tracks[j];
            bl_mix_run(t, &mix_plans[j], &tracks_l[t], &tracks_r[t]);
            l += tracks_l[t];
            r += tracks_r[t];
        }
        /* Give the summed instrument mix 2 dB before it reaches the limiter. */
        l *= 0.7943282f;
        r *= 0.7943282f;
        if (monitor) {
            l += (float)monitor[i * 2u] * (1.0f / 8388608.0f);
            r += (float)monitor[i * 2u + 1u] * (1.0f / 8388608.0f);
        }
        master_smooth += (master - master_smooth) * 0.004f;
        l *= master_smooth;
        r *= master_smooth;
        float mag_l = l < 0.0f ? -l : l, mag_r = r < 0.0f ? -r : r;
        float peak = mag_l > mag_r ? mag_l : mag_r;
        float recovered = limiter_gain + (1.0f - limiter_gain) * 0.00045f;
        limiter_gain = peak * recovered > 0.96f ? 0.96f / peak : recovered;
        lr[i * 2u] = bl_audio24(l * limiter_gain);
        lr[i * 2u + 1u] = bl_audio24(r * limiter_gain);
    }
    bl_capture_render(lr, n);
}

static void bl_transport(void)
{
    uint32_t lock = plat_lock();
    int empty = 0;
    if (playing) {
        bl_stop();
    } else {
        transport_song = bl_ui.view == VIEW_SONG;
        int ready = song_end != 0;
        if (!transport_song) {
            if (bl_ui.view != VIEW_TRACKS && bl_ui.view != VIEW_MIX)
                current_slot[bl_ui.track] = bl_ui.slot[bl_ui.track];
            ready = 0;
            for (unsigned t = 0; t < BL_TRACKS; t++)
                ready |= current_slot[t] != BL_NO_SLOT;
        }
        if (ready)
            playing = transport_start = 1;
        else
            empty = 1;
    }
    plat_unlock(lock);
    if (empty)
        app_say(bl_ui.view == VIEW_SONG ? "Place a clip first" : "Launch a pattern from HOME", "");
}

static void bl_launch_focused(void)
{
    uint32_t lock = plat_lock();
    if (playing && transport_song) {
        plat_unlock(lock);
        app_say("HOME+PLAY to stop song", "");
        return;
    }

    unsigned track = bl_ui.track;
    unsigned slot = bl_ui.slot[track];
    unsigned current = current_slot[track], pending = queued_slot[track];
    unsigned effective = pending == BL_NO_QUEUE ? current : pending;
    if (effective != slot && current != slot && !bl_has_pattern(track, slot)) {
        plat_unlock(lock);
        app_say("Empty pattern. ENV for Notes.", "");
        return;
    }
    if (playing) {
        unsigned next = effective == slot ? (pending == BL_NO_QUEUE ? BL_NO_SLOT : current) : slot;
        queued_slot[track] = next == current ? BL_NO_QUEUE : (uint8_t)next;
    } else {
        current_slot[track] = (uint8_t)slot;
        transport_song = 0;
        playing = transport_start = 1;
    }
    plat_unlock(lock);
}

static void bl_place_clip(unsigned bar, int remove)
{
    uint32_t start = bl_song_page_start() + (uint32_t)bar * BL_BAR;
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    int match = -1;
    bl_ui.song_bar = (uint8_t)bar;
    uint32_t end = start + BL_BAR;
    for (unsigned i = 0; i < project.clip_count; i++) {
        const bl_clip_t *clip = &project.clips[i];
        if (clip->track != track)
            continue;
        int covers = remove ? clip->start < end && clip->start + clip->duration > start : clip->start == start;
        if (covers && (match < 0 || clip->start >= project.clips[match].start))
            match = (int)i;
    }
    if (remove && match < 0)
        return;
    if (match >= 0 && (remove || project.clips[match].pattern == slot)) {
        project.clip_count--;
        for (unsigned i = (unsigned)match; i < project.clip_count; i++)
            project.clips[i] = project.clips[i + 1u];
        project.clips[project.clip_count] = (bl_clip_t){0};
    } else {
        if (match < 0) {
            if (project.clip_count == BL_CLIPS) {
                app_say("Song is full", "");
                return;
            }
            match = project.clip_count++;
        }
        project.clips[match] = (bl_clip_t){
            start, (uint16_t)(bl_ui.song_length * BL_BEAT), (uint8_t)track, (uint8_t)slot
        };
    }
    bl_set_song_end();
    bl_ui.dirty = 1;
}
