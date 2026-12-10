#include "voice.h"
#include "fastmath.h"

#define BL_TAU 6.28318530718f
#define BL_WAVE_BITS 10u
#define BL_WAVE_SIZE (1u << BL_WAVE_BITS)
static float bl_sine_table[BL_WAVE_SIZE + 1u];
static float bl_note_speed[128];
static int16_t bl_mulaw[256];

void bl_voice_init(void)
{
    for (uint32_t i = 0; i <= BL_WAVE_SIZE; i++)
        bl_sine_table[i] = fm_sinf((float)i * BL_TAU / BL_WAVE_SIZE);
    for (uint32_t i = 0; i < 128; i++)
        bl_note_speed[i] = fm_exp2f(((float)i - 69.0f) / 12.0f) * (440.0f / BL_RATE);
    for (unsigned i = 0; i < 256; i++) {
        unsigned bits = i ^ 0xffu;
        int value = (int)(((bits & 15u) * 8u + 132u) << ((bits >> 4u) & 7u)) - 132;
        bl_mulaw[i] = (int16_t)(bits & 128u ? -value : value);
    }
}

static float bl_wrap(float x) { return x - (float)(int)x + (x < (float)(int)x ? 1.0f : 0.0f); }

static inline float bl_advance_phase(float phase, float increment)
{
    phase += increment;
    return phase >= 1.0f ? phase - 1.0f : phase;
}

static float bl_sine(float phase)
{
    float position = phase * BL_WAVE_SIZE;
    int base = (int)position;
    float fraction = position - (float)base;
    if (fraction < 0.0f) {
        base--;
        fraction += 1.0f;
    }
    unsigned i = (unsigned)base & (BL_WAVE_SIZE - 1u);
    return bl_sine_table[i] + fraction * (bl_sine_table[i + 1u] - bl_sine_table[i]);
}

static float bl_noise(bl_voice_t *v)
{
    uint32_t x = v->noise;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    v->noise = x;
    return (float)(x >> 16) * (1.0f / 32768.0f) - 1.0f;
}

static float bl_edge(float phase, float width)
{
    if (phase < width) {
        float x = phase / width;
        return x + x - x * x - 1.0f;
    }
    if (phase > 1.0f - width) {
        float x = (phase - 1.0f) / width;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

void bl_fm_defaults(const bl_pattern_t *p, float values[FM_PARAMS])
{
    for (unsigned i = 0; i < FM_PARAMS; i++)
        values[i] = 0.0f;
    for (unsigned i = FM_RATIO_1; i <= FM_RATIO_6; i++)
        values[i] = 1.0f;
    values[FM_ATTACK] = 64.0f;
    values[FM_SUSTAIN] = 1.0f;
    values[FM_RELEASE] = 340u + (uint32_t)p->decay * 74u;
    float shape = p->shape * (1.0f / 127.0f);
    switch (p->source) {
    case BL_FM:
        values[FM_RATIO_2] = !p->shape ? 1.0f + (unsigned)((float)p->tone / 127.0f * 4.0f) :
                                       0.5f + (unsigned)(shape * 15.0f) * 0.5f;
        values[FM_INDEX_1] = 0.52f;
        break;
    case BL_FM_STACK:
        values[FM_RATIO_2] = 2.0f + shape * 4.0f;
        values[FM_RATIO_3] = 3.0f;
        values[FM_INDEX_1] = 0.25f; values[FM_INDEX_2] = 0.34f; values[FM_INDEX_3] = 0.48f;
        break;
    case BL_FM_DUAL:
        values[FM_RATIO_2] = 2.0f; values[FM_RATIO_3] = 3.0f;
        values[FM_RATIO_4] = 1.003f + shape * 0.011f;
        values[FM_INDEX_1] = 0.35f; values[FM_INDEX_2] = 0.25f; values[FM_BLEND] = 0.42f;
        break;
    case BL_FM_FEEDBACK:
        values[FM_RATIO_2] = 1.0f + (unsigned)(shape * 4.0f);
        values[FM_INDEX_1] = 0.58f; values[FM_FEEDBACK] = 0.48f;
        break;
    case BL_FM_BELL:
        values[FM_RATIO_2] = 2.71f + shape * 2.0f;
        values[FM_RATIO_3] = 1.418f; values[FM_RATIO_4] = 2.003f;
        values[FM_INDEX_1] = 0.27f; values[FM_INDEX_2] = 0.37f; values[FM_INDEX_3] = 0.40f;
        values[FM_BLEND] = 0.34f; values[FM_COLOR_TIME] = 5882.0f;
        break;
    case BL_FM_BRASS:
        values[FM_RATIO_3] = 2.0f + (unsigned)(shape * 3.0f);
        values[FM_INDEX_1] = 0.48f; values[FM_INDEX_2] = 0.27f; values[FM_COLOR_TIME] = 1538.0f;
        break;
    case BL_FM6:
        values[FM_RATIO_2] = 3.0f + (unsigned)(shape * 4.0f);
        values[FM_RATIO_3] = 2.0f; values[FM_RATIO_4] = 5.0f; values[FM_RATIO_5] = 1.002f;
        values[FM_RATIO_6] = 2.004f + shape * 0.009f;
        values[FM_INDEX_1] = 0.26f; values[FM_INDEX_2] = 0.45f;
        values[FM_INDEX_3] = 0.23f; values[FM_INDEX_4] = 0.38f;
        values[FM_BLEND] = 0.52f; values[FM_FEEDBACK] = 0.15f;
        break;
    case BL_FM_FOLD:
        values[FM_RATIO_2] = 1.0f + (unsigned)(shape * 4.0f);
        values[FM_INDEX_1] = 0.35f;
        values[FM_FOLD] = 1.0f + (float)p->tone * (3.0f / 127.0f);
        break;
    }
}

float bl_fm_value(unsigned param, unsigned raw)
{
    if (param <= FM_RATIO_6)
        return raw <= 64 ? 0.25f + raw * 0.0625f : 4.25f + (raw - 64u) * 0.1875f;
    if (param == FM_FOLD)
        return 1.0f + raw * (4.0f / 127.0f);
    if (param == FM_COLOR_TIME)
        return 128.0f + raw * 512.0f;
    if (param == FM_ATTACK)
        return 1.0f + raw * 174.0f;
    if (param == FM_DECAY)
        return raw * 347.0f;
    if (param == FM_RELEASE)
        return 64.0f + raw * 694.0f;
    return raw * (1.0f / 127.0f);
}

unsigned bl_fm_knob(unsigned param, float value)
{
    for (unsigned raw = 0; raw < 127; raw++) {
        float center = (bl_fm_value(param, raw) + bl_fm_value(param, raw + 1u)) * 0.5f;
        if (value < center)
            return raw;
    }
    return 127;
}

unsigned bl_fm_env_frames(unsigned raw, unsigned decay)
{
    if (!raw || raw == BL_PATCH_AUTO)
        return 0;
    return 44u + raw * raw * (decay ? 4u : 2u);
}

unsigned bl_synth_default(unsigned source, unsigned index)
{
    if (source == BL_ANALOG) {
        static const uint8_t defaults[] = {18, 27, 22};
        return defaults[index];
    }
    if (source == BL_KICK && index == BL_KICK_SWEEP)
        return 25;
    if (source == BL_WAVETABLE) {
        static const uint8_t defaults[] = {64, 36, 0};
        return defaults[index];
    }
    if (source == BL_ORGAN) {
        static const uint8_t defaults[] = {20, 26, 16};
        return defaults[index];
    }
    if (source == BL_MODAL) {
        static const uint8_t defaults[] = {62, 48, 34};
        return defaults[index];
    }
    if (source == BL_TINES) {
        static const uint8_t defaults[] = {28, 61, 74};
        return defaults[index];
    }
    if (source == BL_SUPERSAW) {
        static const uint8_t defaults[] = {84, 81, 12};
        return defaults[index];
    }
    if (source == BL_PULSE_STACK) {
        static const uint8_t defaults[] = {41, 59, 35};
        return defaults[index];
    }
    if (source == BL_PLUCK) {
        static const uint8_t defaults[] = {38, 36, 46};
        return defaults[index];
    }
    if (source == BL_GRAIN_CLOUD) {
        static const uint8_t defaults[] = {49, 51, 28};
        return defaults[index];
    }
    return 0;
}

float bl_synth_value(unsigned source, unsigned index, unsigned raw)
{
    if (source == BL_PULSE_STACK && index == BL_PULSE_RATE)
        return 0.2f + (float)(raw * raw) * (7.8f / (127.0f * 127.0f));
    if (source == BL_GRAIN_CLOUD) {
        if (index == BL_GRAIN_SIZE)
            return 20.0f + raw * 1.25f;
        if (index == BL_GRAIN_DENSITY)
            return 6.0f + raw * 0.40f;
    }
    if (source == BL_KICK && index == BL_KICK_SWEEP)
        return 4.0f + raw * 0.45f;
    if (source == BL_WAVETABLE) {
        if (index == BL_TABLE_SCAN)
            return ((int)raw - 64) * (1.0f / 64.0f);
        if (index == BL_TABLE_TIME)
            return 30.0f + raw * 4.0f;
        return raw * (1.0f / 128.0f);
    }
    return raw * (1.0f / 127.0f);
}

float bl_voice_engine_value(unsigned source, unsigned index, unsigned raw)
{
    float value = bl_synth_value(source, index, raw);
    if (source == BL_KICK) {
        if (index == BL_KICK_SWEEP) {
            float base = bl_synth_value(source, index, bl_synth_default(source, index));
            return 1.0f - 0.0015f * (base / value);
        }
        return value * 3.0f;
    }
    if (source == BL_WAVETABLE && index == BL_TABLE_TIME)
        return 1.0f - 1000.0f / (BL_RATE * value);
    if (source == BL_PULSE_STACK && index == BL_PULSE_RATE)
        return value * (1.0f / BL_RATE);
    if (source == BL_GRAIN_CLOUD) {
        if (index == BL_GRAIN_SIZE)
            return 1000.0f / (value * BL_RATE);
        if (index == BL_GRAIN_DENSITY)
            return value * (1.0f / BL_RATE);
    }
    return value;
}

static void bl_voice_engine_controls(bl_voice_t *v, const bl_patch_t *patch)
{
    unsigned source = v->source;
    for (unsigned i = 0; i < bl_synth_extra_count(source); i++) {
        unsigned raw = patch ? patch->value[i] : BL_PATCH_AUTO;
        if (raw == BL_PATCH_AUTO)
            raw = bl_synth_default(source, i);
        v->engine[i] = bl_voice_engine_value(source, i, raw);
    }
}

static float bl_sample_linear(const bl_voice_t *v, uint32_t i, float fraction);

#include "engines.inc"

static void bl_rewind(bl_voice_t *v)
{
    v->position = (float)(v->speed < 0.0f ? v->sample_end - 1u : v->sample_start);
    v->phase = v->mod_phase = 0.0f;
    for (unsigned i = 0; i < 5u; i++)
        v->op[i] = 0.0f;
    v->feedback = v->body = 0.0f;
    v->color_env = v->source == BL_FM_BRASS ? 0.0f : 1.0f;
    if (v->source == BL_MODAL)
        v->body = v->feedback = 1.0f;
    if (v->source == BL_TINES)
        v->body = 1.0f;
    v->pluck_write = v->pluck_fill = 0;
    if (v->source == BL_GRAIN_CLOUD) {
        for (unsigned i = 0; i < BL_GRAINS; i++)
            v->grain_window[i] = 1.0f;
        v->grain_index = 0;
        v->grain_clock = 1.0f;
    }
    v->repeat_age = 0;
}

static uint32_t bl_ratchet_time(const bl_voice_t *v, unsigned hit)
{
    unsigned count = v->ratchet_hits;
    if (!v->ratchet_spacing)
        return v->ratchet_frames * hit / count;
    unsigned total = count * (count + 1u) / 2u;
    unsigned weight = hit * (hit + 1u) / 2u;
    if (v->ratchet_spacing == 1)
        weight = hit * (count + 1u) - weight;
    return v->ratchet_frames * weight / total;
}

static void bl_voice_pan(bl_voice_t *v, float vol, unsigned raw)
{
    float pan = (float)raw / 127.0f;
    v->gain_l = vol * (pan > 0.5f ? 2.0f * (1.0f - pan) : 1.0f);
    v->gain_r = vol * (pan < 0.5f ? 2.0f * pan : 1.0f);
}

static void bl_voice_effect(bl_voice_t *v, const bl_step_t *e, uint32_t frames)
{
    switch (e->effect) {
    case BL_FILTER:
        v->post_cutoff = 0.008f + (float)(e->a * e->a) * (0.93f / (127.0f * 127.0f));
        break;
    case BL_STEP_EQ:
        v->eq_low = fm_exp2f((float)((int)e->a - 64) / 64.0f);
        v->eq_high = fm_exp2f((float)((int)e->b - 64) / 64.0f);
        break;
    case BL_PITCH:
        v->pitch_lock = fm_exp2f((float)((int)e->a - 64) * (1.0f / 12.0f));
        if (v->pluck)
            v->pluck_period = 1.0f / (v->speed * v->pitch_lock * v->pluck_stride) - 0.5f;
        break;
    case BL_STEP_PAN:
        bl_voice_pan(v, v->gain_l > v->gain_r ? v->gain_l : v->gain_r, e->a);
        break;
    case BL_CRUSH:
        v->crush_shift = 1u + (uint32_t)e->a * 12u / 127u;
        v->crush_period = 1u + (e->b >> 2);
        break;
    case BL_ARPEGGIO:
        v->arp_frames = frames >= 6 ? frames / 6u : BL_RATE / 36u;
        v->arp_clock = v->arp_frames;
        v->arp_index = 0;
        v->arp_ratio[0] = 1.0f;
        v->arp_ratio[1] = fm_exp2f((float)(e->a > 15 ? 15 : e->a) * (1.0f / 12.0f));
        v->arp_ratio[2] = fm_exp2f((float)(e->b > 15 ? 15 : e->b) * (1.0f / 12.0f));
        break;
    case BL_VOL_SLIDE:
        if (!(v->effects & (1u << BL_VOL_SLIDE)))
            v->level = 1.0f;
        v->level_frames = frames ? frames : BL_RATE / 4u;
        v->level_delta = (float)((int)e->a - 64) / (64.0f * v->level_frames);
        break;
    case BL_PITCH_ENVELOPE: {
        int semitones = (int)e->a - 64;
        v->pitch_ratio = fm_exp2f((semitones < -24 ? -24 : semitones > 24 ? 24 : semitones) * (1.0f / 12.0f));
        v->pitch_left = 1u + (frames - 1u) * e->b / 127u;
        v->pitch_delta = (1.0f - v->pitch_ratio) / v->pitch_left;
        return;
    }
    default:
        return;
    }
    v->effects |= 1u << e->effect;
}

void bl_voice_modulate(bl_voice_t *v, const bl_step_fx_t *fx, uint32_t frames)
{
    static const uint8_t ids[] = {BL_FILTER, BL_STEP_EQ, BL_PITCH, BL_STEP_PAN, BL_CRUSH,
                                 BL_ARPEGGIO, BL_VOL_SLIDE, BL_PITCH_ENVELOPE};
    for (unsigned i = 0; i < sizeof ids; i++)
        if (fx->effect[ids[i]].effect)
            bl_voice_effect(v, &fx->effect[ids[i]], frames);
}

void bl_voice_start(bl_voice_t *v, const bl_pattern_t *p, const bl_step_t *step,
                    const void *pcm, uint32_t frames, int mulaw, int note, uint32_t step_frames,
                    const bl_step_fx_t *fx, const bl_patch_t *patch)
{
    float vol = (float)(p->volume * step->velocity) * (0.23f / (127.0f * 127.0f));
    *v = (bl_voice_t){0};
    v->source = p->source;
    v->note = (uint8_t)note;
    v->velocity = step->velocity;
    v->pcm = pcm;
    v->mulaw = (uint8_t)mulaw;
    v->sample_end = frames;
    bl_voice_pan(v, vol, p->pan);
    v->tone = (float)p->tone / 127.0f;
    v->shape = (float)p->shape / 127.0f;
    v->damping = 0.9988f + 0.00117f * v->tone;
    v->noise = 0x4b1d9a63u ^ ((uint32_t)note << 16);
    v->speed = bl_note_speed[note];
    v->pitch_lock = 1.0f;
    v->attack = 64;
    v->release_frames = 340u + (uint32_t)p->decay * 74u;
    v->gate = step_frames;
    v->bend = 0.0f;
    v->cutoff = 0.03f + v->tone * v->tone * 0.78f;
    if (bl_source_is_fm(p->source)) {
        bl_fm_defaults(p, v->fm);
        if (patch) {
            for (unsigned i = 0; i < FM_PARAMS; i++)
                if (patch->value[i] != BL_PATCH_AUTO)
                    v->fm[i] = bl_fm_value(i, patch->value[i]);
            for (unsigned i = 0; i < BL_FM_OPERATORS; i++) {
                bl_operator_env_t *env = &v->operator_env[i];
                env->attack = (uint16_t)bl_fm_env_frames(patch->value[FM_PARAMS + 2u * i], 0);
                env->decay = (uint16_t)bl_fm_env_frames(patch->value[FM_PARAMS + 2u * i + 1u], 1);
                if (env->attack)
                    env->attack_scale = 1.0f / env->attack;
                if (env->decay)
                    env->decay_scale = 1.0f / env->decay;
                if (env->attack || env->decay)
                    v->operator_env_mask |= 1u << i;
            }
        }
        if (v->fm[FM_COLOR_TIME] > 0.0f)
            v->fm[FM_COLOR_TIME] = 1.0f / v->fm[FM_COLOR_TIME];
        v->attack = (uint32_t)v->fm[FM_ATTACK];
        v->amp_decay = (uint32_t)v->fm[FM_DECAY];
        v->release_frames = (uint32_t)v->fm[FM_RELEASE];
    } else if (bl_synth_extra_count(p->source)) {
        bl_voice_engine_controls(v, patch);
    }
    if (p->source == BL_SAMPLE) {
        if (!pcm || !frames)
            return;
        v->speed *= (0.5f / bl_note_speed[60]);
        v->gate = 0;
        v->fade_in = (uint32_t)p->fade_in * frames / 254u;
        v->fade_out = (uint32_t)p->fade_out * frames / 254u;
    } else if (bl_source_is_drum(p->source)) {
        unsigned duration = 145;
        if (p->source == BL_HAT || p->source == BL_RIM || p->source == BL_SHAKER)
            duration = 54;
        else if (p->source == BL_CYMBAL)
            duration = 290;
        v->gate = 540u + (uint32_t)p->decay * duration;
        v->attack = p->source == BL_KICK ? 12 : 20;
        v->release_frames = 320;
        v->bend = p->source == BL_KICK ? 2.2f + v->shape * 3.2f :
                  p->source == BL_TOM ? 2.5f + v->shape : 0.75f + v->shape * 0.36f;
        if (p->source == BL_SNARE)
            v->bend *= 0.28f;
        if (p->source == BL_KICK)
            v->speed *= 0.20f;
        else if (p->source == BL_TOM)
            v->speed *= 0.40f;
        else if (p->source == BL_COWBELL || p->source == BL_CYMBAL)
            v->speed *= 1.75f;
        else if (p->source != BL_HAT)
            v->speed *= 0.64f;
    }
    for (unsigned id = 1; id < BL_SYNTH_MOD; id++) {
        const bl_step_t *e = fx ? &fx->effect[id] : step;
        if (e->effect != id)
            continue;
        switch (id) {
    case BL_NUDGE:
        v->delay = (uint32_t)e->a * 4000u / 127u;
        break;
    case BL_STUTTER:
        if (step_frames) {
            v->repeat = step_frames / (e->a ? e->a : 4u);
            if (v->repeat < 100u)
                v->repeat = 100u;
            if (p->source != BL_SAMPLE)
                v->gate = step_frames;
        }
        v->speed *= e->b ? (float)e->b / 32.0f : 1.0f;
        break;
    case BL_ADSR:
        v->attack = 30u + (uint32_t)e->a * 86u;
        v->release_frames = 100u + (uint32_t)e->b * 170u;
        if (step_frames)
            v->gate = step_frames;
        break;
    case BL_GATE:
        if (step_frames) {
            unsigned extra = e->b < BL_STEPS ? e->b : BL_STEPS - 1u;
            v->gate = 1u + (step_frames - 1u) * e->a / 127u + step_frames * extra;
            v->extended = v->gate > step_frames;
            if (!extra && e->a != 127)
                v->release_frames = 64;
        }
        break;
    case BL_SLICE:
    case BL_REVERSE:
        if (p->source == BL_SAMPLE) {
            if ((id == BL_SLICE || e->b) && e->a < p->slice_count) {
                float scale = (float)(frames - 1u) / 65535.0f;
                v->sample_start = (uint32_t)(p->slices[e->a] * scale);
                v->sample_end = e->b && e->a + 1u < p->slice_count ?
                                (uint32_t)(p->slices[e->a + 1u] * scale) : frames;
                if (v->sample_end <= v->sample_start)
                    v->sample_end = v->sample_start + 1u;
            }
            if (id == BL_REVERSE)
                v->speed = -v->speed;
        }
        break;
    default:
        bl_voice_effect(v, e, step_frames);
        break;
        }
        v->effects |= 1u << id;
    }
    if (fx && step_frames) {
        const bl_step_t *ratchet = &fx->effect[BL_RATCHET];
        if (ratchet->effect) {
            v->ratchet_hits = ratchet->a < 2 ? 2 : ratchet->a > 8 ? 8 : ratchet->a;
            v->ratchet_spacing = fx->aux[BL_RATCHET] <= 2 ? fx->aux[BL_RATCHET] : 0;
            v->ratchet_frames = step_frames;
            v->ratchet_gain = 1.0f;
            v->ratchet_delta = ratchet->b * (-1.0f / 127.0f) / (v->ratchet_hits - 1u);
            v->repeat = bl_ratchet_time(v, 1);
            if (p->source != BL_SAMPLE && !fx->effect[BL_GATE].effect)
                v->gate = step_frames;
        }
        const bl_step_t *pitch = &fx->effect[BL_PITCH_ENVELOPE];
        if (pitch->effect)
            bl_voice_effect(v, pitch, step_frames);
    }
    if (v->speed > 0.46f && p->source != BL_SAMPLE)
        v->speed = 0.46f;
    v->target_speed = v->speed;
    bl_rewind(v);
    v->attack_scale = 1.0f / v->attack;
    if (v->amp_decay)
        v->decay_scale = 1.0f / v->amp_decay;
    bl_voice_set_release(v, v->release_frames);
    v->active = 1;
}

void bl_voice_trim_sample(bl_voice_t *v, uint32_t frames, unsigned start, unsigned end)
{
    v->sample_start = frames * start / 255u;
    v->sample_end = frames * end / 255u;
    if (v->sample_end <= v->sample_start)
        v->sample_end = v->sample_start + 1u;
    bl_rewind(v);
}

void bl_voice_slide(bl_voice_t *v, int note, uint32_t frames)
{
    float target = v->speed * (bl_note_speed[note] / bl_note_speed[v->note]);
    if (target > 0.46f && v->source != BL_SAMPLE)
        target = 0.46f;
    v->slide_frames = frames;
    v->target_speed = target;
    v->slide_delta = (target - v->speed) / (float)frames;
}

void bl_voice_ramp(bl_voice_t *v, float *field, float end, uint32_t frames)
{
    v->ramp_field = field;
    v->ramp_end = end;
    v->ramp_left = frames;
    v->ramp_delta = (end - *field) / frames;
}

static void bl_voice_update_field(bl_voice_t *v, float *field, float value)
{
    *field = value;
    if (field == &v->tone) {
        v->cutoff = 0.03f + value * value * 0.78f;
        v->damping = 0.9988f + 0.00117f * value;
    }
}

void bl_voice_lock(bl_voice_t *v, float *field, float value)
{
    if (v->ramp_field == field)
        v->ramp_left = 0;
    bl_voice_update_field(v, field, value);
}

void bl_voice_set_release(bl_voice_t *v, uint32_t frames)
{
    v->release_frames = frames;
    v->release_scale = 1.0f / frames;
}

void bl_voice_release(bl_voice_t *v)
{
    if (!v->active || v->release_age)
        return;
    if (v->delay) {
        v->active = 0;
        return;
    }
    v->release_level = v->envelope;
    v->release_age = 1;
}

static float bl_sample_linear(const bl_voice_t *v, uint32_t i, float fraction)
{
    int current, next = 0;
    if (v->mulaw) {
        const uint8_t *pcm = v->pcm;
        current = bl_mulaw[pcm[i]];
        if (i + 1u < v->sample_end)
            next = bl_mulaw[pcm[i + 1u]];
    } else {
        const int16_t *pcm = v->pcm;
        current = pcm[i];
        if (i + 1u < v->sample_end)
            next = pcm[i + 1u];
    }
    return (current + (next - current) * fraction) * (1.0f / 32768.0f);
}

float bl_voice_next_plain_sample(bl_voice_t *v)
{
    if (!v->active)
        return 0.0f;
    float position = v->position;
    uint32_t index = (uint32_t)position;
    uint32_t remaining = v->sample_end - index;
    float fraction = position - index;
    float sample = 0.0f;
    if (index < v->sample_end) {
        sample = bl_sample_linear(v, index, fraction);
        if (remaining <= 24u)
            sample *= ((float)v->sample_end - position) * (1.0f / 24.0f);
        v->position = position + v->speed;
    } else {
        v->active = 0;
    }
    v->envelope = v->repeat_age < v->attack ? (float)v->repeat_age * v->attack_scale : 1.0f;
    v->repeat_age++;
    v->age++;
    return sample * v->envelope;
}

float bl_voice_next(bl_voice_t *v)
{
    float s = 0.0f;
    v->side = 0.0f;
    if (!v->active)
        return 0.0f;
    if (v->delay) {
        v->delay--;
        return 0.0f;
    }
    if (v->ramp_left) {
        float *field = v->ramp_field;
        bl_voice_update_field(v, field, --v->ramp_left ? *field + v->ramp_delta : v->ramp_end);
    }
    if (v->gate && v->age >= v->gate)
        bl_voice_release(v);
    if (v->release_age) {
        if (v->release_age > v->release_frames) {
            v->active = 0;
            return 0.0f;
        }
        v->envelope = v->release_level * (1.0f - (float)v->release_age++ * v->release_scale);
    } else {
        v->envelope = v->repeat_age < v->attack ? (float)v->repeat_age * v->attack_scale : 1.0f;
        if (v->repeat_age >= v->attack && bl_source_is_fm(v->source)) {
            unsigned elapsed = v->repeat_age - v->attack;
            float sustain = v->fm[FM_SUSTAIN];
            v->envelope = elapsed < v->amp_decay ?
                          1.0f - (1.0f - sustain) * elapsed * v->decay_scale : sustain;
        }
        if (bl_source_is_drum(v->source) && !(v->effects & (1u << BL_ADSR)) && v->gate) {
            float decay = 1.0f - (float)v->age / (float)v->gate;
            v->envelope *= decay * decay;
        }
    }
    if (v->slide_frames) {
        v->speed = --v->slide_frames ? v->speed + v->slide_delta : v->target_speed;
        if (bl_source_uses_line(v->source))
            v->pluck_period = 1.0f / (v->speed * v->pitch_lock * v->pluck_stride) - 0.5f;
    }
    float speed = v->speed * v->pitch_lock;
    if (v->pitch_left) {
        speed *= v->pitch_ratio;
        v->pitch_ratio += v->pitch_delta;
        if (bl_source_uses_line(v->source))
            v->pluck_period = 1.0f / (speed * v->pluck_stride) - 0.5f;
        if (!--v->pitch_left && bl_source_uses_line(v->source))
            v->pluck_period = 1.0f / (v->speed * v->pitch_lock * v->pluck_stride) - 0.5f;
    }
    if (v->effects & (1u << BL_ARPEGGIO)) {
        if (!v->arp_clock) {
            v->arp_clock = v->arp_frames;
            v->arp_index = v->arp_index == 2 ? 0 : v->arp_index + 1u;
        }
        v->arp_clock--;
        speed *= v->arp_ratio[v->arp_index];
        if (bl_source_uses_line(v->source))
            v->pluck_period = 1.0f / (speed * v->pluck_stride) - 0.5f;
    }
    if (v->source == BL_SAMPLE) {
        if (v->position >= (float)v->sample_start && v->position < (float)v->sample_end) {
            uint32_t i = (uint32_t)v->position;
            s = bl_sample_linear(v, i, v->position - i);
            int forward = v->speed > 0.0f;
            if (v->fade_in) {
                float from_begin = forward ? v->position - v->sample_start : v->sample_end - 1u - v->position;
                if (from_begin < (float)v->fade_in)
                    s *= from_begin / (float)v->fade_in;
            }
            unsigned tail_frames = forward ? v->sample_end - i : i - v->sample_start + 1u;
            if (tail_frames <= 24u || tail_frames <= v->fade_out) {
                float to_end = forward ? v->sample_end - v->position : v->position - v->sample_start + 1.0f;
                if (v->fade_out && to_end < (float)v->fade_out)
                    s *= to_end / (float)v->fade_out;
                else if (to_end < 24.0f)
                    s *= to_end * (1.0f / 24.0f);
            }
            v->position += speed;
        } else if (!v->repeat) {
            v->active = 0;
        }
        if (bl_source_is_kit(v->instrument)) {
            v->filter += (s - v->filter) * (0.12f + v->tone * 0.7f);
            s += (v->tone - 0.44f) * (s - v->filter);
            s *= 1.0f + (v->shape - 0.5f) * v->color_env;
            v->color_env *= 0.997f;
        }
    } else {
        float inc = speed;
        if (bl_source_is_drum(v->source)) {
            inc *= 1.0f + v->bend;
            v->bend *= v->source == BL_KICK ? v->engine[BL_KICK_SWEEP] : 0.9985f;
        }
        if (inc > 0.46f)
            inc = 0.46f;
        float previous_phase = v->phase;
        float carrier = bl_source_is_fm(v->source) ? inc * v->fm[FM_RATIO_1] : inc;
        v->phase = bl_advance_phase(previous_phase, carrier > 0.47f ? 0.47f : carrier);
        switch (v->source) {
        case BL_FM: {
            v->mod_phase = bl_wrap(v->mod_phase + inc * v->fm[FM_RATIO_2]);
            float mod = bl_sine(v->mod_phase + v->feedback * v->fm[FM_FEEDBACK]);
            mod = bl_operator_amplitude(v, 1, mod);
            v->feedback = (v->feedback + mod) * 0.5f;
            s = bl_operator_amplitude(v, 0, bl_sine(v->phase + v->tone * v->fm[FM_INDEX_1] * mod));
            break;
        }
        case BL_ANALOG:
            s = bl_analog(v, inc);
            break;
        case BL_KICK: {
            float body = bl_sine(v->phase), drive = v->engine[BL_KICK_DRIVE];
            if (drive)
                body = body * (1.0f + drive) / (1.0f + drive * fm_fabsf(body));
            float click = bl_noise(v);
            v->filter += (click - v->filter) * 0.26f;
            s = body * 0.96f + (click - v->filter) * v->color_env * (0.05f + v->tone * 0.30f);
            v->color_env *= 0.994f;
            break;
        }
        case BL_SNARE: {
            float noise = bl_noise(v);
            v->filter += (noise - v->filter) * (0.19f + v->tone * 0.52f);
            v->body += (v->filter - v->body) * 0.035f;
            float body = bl_sine(v->phase) * 0.76f +
                         bl_op(&v->op[0], inc * (1.49f + 0.16f * v->shape), 0.0f) * 0.24f;
            s = body * v->color_env * (0.83f - 0.43f * v->tone) +
                (v->filter - v->body) * (0.84f + 0.7f * v->tone);
            v->color_env *= 0.9990f;
            break;
        }
        case BL_HAT: {
            s = bl_noise(v);
            float metal = bl_op(&v->op[0], inc * 1.342f, 0.0f) *
                          bl_op(&v->op[1], inc * 2.137f, 0.0f) *
                          bl_op(&v->op[2], inc * 2.713f, 0.0f);
            s = 0.65f * s + (0.22f + v->shape * 0.28f) * metal;
            v->filter += (s - v->filter) * (0.18f + 0.38f * v->tone);
            s = (s - v->filter) * 1.25f;
            break;
        }
        case BL_FM_STACK: case BL_FM_DUAL: case BL_FM_FEEDBACK: case BL_FM_BELL: case BL_FM_BRASS: case BL_FM6: case BL_FM_FOLD:
            s = bl_extended_fm(v, inc);
            break;
        case BL_PWM: case BL_DUAL_SAW: case BL_SYNC: case BL_MORPH: case BL_PHASE_DIST: case BL_RING: case BL_WAVEFOLD:
        case BL_WAVETABLE: case BL_ADDITIVE: case BL_ORGAN: case BL_PLUCK: case BL_MODAL: case BL_FORMANT: case BL_NOISE:
            s = bl_extended_synth(v, inc, previous_phase);
            break;
        case BL_SUPERSAW: case BL_PULSE_STACK: case BL_BOWED: case BL_REED: case BL_GRAIN_CLOUD:
        case BL_VOSIM: case BL_CHIP: case BL_CHAOS_PM: case BL_WAVE_TERRAIN: case BL_TINES:
            s = bl_colour_synth(v, inc);
            break;
        case BL_CLAP: case BL_RIM: case BL_TOM: case BL_COWBELL: case BL_SHAKER: case BL_CYMBAL:
            s = bl_extended_drum(v, inc);
            break;
        }
    }
    if (v->effects & (1u << BL_FILTER)) {
        v->post_filter += (s - v->post_filter) * v->post_cutoff;
        s = v->post_filter;
        if (v->source == BL_SUPERSAW) {
            v->side_filter += (v->side - v->side_filter) * v->post_cutoff;
            v->side = v->side_filter;
        }
    }
    if (v->effects & (1u << BL_STEP_EQ)) {
        v->eq_state += (s - v->eq_state) * 0.07f;
        s = v->eq_state * v->eq_low + (s - v->eq_state) * v->eq_high;
        if (v->source == BL_SUPERSAW) {
            v->side_eq += (v->side - v->side_eq) * 0.07f;
            v->side = v->side_eq * v->eq_low + (v->side - v->side_eq) * v->eq_high;
        }
    }
    if (v->effects & (1u << BL_CRUSH)) {
        if (!v->crush_clock) {
            int scale = 1 << (15u - v->crush_shift);
            v->crush_sample = (float)(int)(s * scale) * (1.0f / (float)scale);
            if (v->source == BL_SUPERSAW)
                v->side_crush = (float)(int)(v->side * scale) * (1.0f / (float)scale);
            v->crush_clock = v->crush_period;
        }
        v->crush_clock--;
        s = v->crush_sample;
        v->side = v->side_crush;
    }
    if (v->effects & (1u << BL_VOL_SLIDE)) {
        s *= v->level;
        v->side *= v->level;
        if (v->level_frames) {
            v->level += v->level_delta;
            v->level_frames--;
        }
    }
    v->age++;
    if (v->ratchet_hits) {
        s *= v->ratchet_gain;
        v->side *= v->ratchet_gain;
    }
    if (++v->repeat_age == v->repeat) {
        if (v->ratchet_hits) {
            v->ratchet_hit++;
            v->ratchet_gain += v->ratchet_delta;
            v->repeat = v->ratchet_hit + 1u < v->ratchet_hits ?
                        bl_ratchet_time(v, v->ratchet_hit + 1u) - v->age : 0u;
            if (bl_source_is_drum(v->source))
                v->bend = v->source == BL_KICK ? 4.0f + v->shape * 3.0f :
                          v->source == BL_TOM ? 2.5f + v->shape : 0.75f + v->shape * 0.36f;
        }
        bl_rewind(v);
    }
    v->side *= v->envelope;
    return s * v->envelope;
}
