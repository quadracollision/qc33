#include "mixer.h"
#include "fastmath.h"

enum { MIX_RING = 2048, MIX_RING_MASK = MIX_RING - 1 };
static int16_t echo[BL_TRACKS][BL_MIX_SLOTS][MIX_RING] __attribute__((section(".pool")));

typedef struct {
    float low_l, low_r, level, wet, side;
    float filter_band_l, filter_band_r, filter_a1, filter_a2, filter_a3, filter_k;
    uint32_t phase;
    uint16_t write, filled;
    uint8_t previous, clock, filter_cutoff, filter_resonance;
} mix_state_t;

static mix_state_t state[BL_TRACKS][BL_MIX_SLOTS];

void bl_mix_reset_track(unsigned track)
{
    for (unsigned i = 0; i < BL_MIX_SLOTS; i++)
        state[track][i] = (mix_state_t){0};
}

void bl_mix_reset(void)
{
    for (unsigned t = 0; t < BL_TRACKS; t++)
        bl_mix_reset_track(t);
}

bl_mix_fx_t bl_mix_insert(unsigned effect)
{
    static const uint8_t settings[BL_MIX_EFFECTS - BL_MIX_CRUSH][2] = {
        {8, 4}, {72, 64}, {64, 14}, {64, 14}, {96, 0}
    };
    if (effect < BL_MIX_CRUSH)
        return (bl_mix_fx_t){effect, 64, 64};
    return (bl_mix_fx_t){effect, settings[effect - BL_MIX_CRUSH][0], settings[effect - BL_MIX_CRUSH][1]};
}

bl_mix_detail_t bl_mix_default(unsigned effect)
{
    static const bl_mix_detail_t defaults[BL_MIX_EFFECTS] = {
        {{0, 0, 0}, 0}, {{47, 127, 127}, 0}, {{0, 127, 0}, 0}, {{50, 50, 64}, 0},
        {{65, 64, 0}, 0}, {{127, 127, 0}, 0}, {{127, 64, 0}, 0}, {{63, 108, 127}, 0}, {{31, 60, 127}, 0},
        [BL_MIX_CRUSH] = {{127, 0, 0}, 0},
        [BL_TREMOLO] = {{1, 0, 0}, 0},
        [BL_AUTO_PAN] = {{1, 0, 0}, 0},
    };
    return defaults[effect];
}

static float limit(float v)
{
    return v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
}

static float crush_sample(float in, float scale)
{
    float scaled = limit(in) * scale;
    return (float)(int32_t)(scaled + (scaled >= 0.0f ? 0.5f : -0.5f)) / scale;
}

static void bitcrush(mix_state_t *s, const bl_mix_stage_t *stage, float *l, float *r)
{
    if (!s->clock || s->clock >= stage->settings.crush.period) {
        float scale = stage->settings.crush.scale;
        s->low_l = crush_sample(*l, scale);
        s->low_r = crush_sample(*r, scale);
        s->clock = 0;
    }
    s->clock++;
    float wet = stage->settings.crush.wet;
    *l += (s->low_l - *l) * wet;
    *r += (s->low_r - *r) * wet;
}

float bl_mix_filter_hz(unsigned cutoff)
{
    return 20.0f * fm_exp2f(cutoff * (9.965784f / 127.0f));
}

float bl_mix_filter_q(unsigned resonance)
{
    return 0.1f * fm_exp2f(resonance * (6.643856f / 127.0f));
}

/* Topology-preserving state variable filter. Coefficients change only when a knob moves. */
static float filter_sample(const mix_state_t *s, float in, float *band, float *low, unsigned mode)
{
    float v3 = in - *low;
    float v1 = s->filter_a1 * *band + s->filter_a2 * v3;
    float v2 = *low + s->filter_a2 * *band + s->filter_a3 * v3;
    *band = 2.0f * v1 - *band;
    *low = 2.0f * v2 - *low;
    if (mode == 1)
        return in - s->filter_k * v1 - v2;
    if (mode == 2)
        return s->filter_k * v1;
    return v2;
}

static void prepare_filter(mix_state_t *s, const bl_mix_fx_t *p)
{
    if (s->filter_cutoff != p->amount || s->filter_resonance != p->color) {
        float angle = bl_mix_filter_hz(p->amount) * (3.14159265f / BL_RATE);
        float g = fm_sinf(angle) / fm_cosf(angle);
        s->filter_k = 1.0f / bl_mix_filter_q(p->color);
        s->filter_a1 = 1.0f / (1.0f + g * (g + s->filter_k));
        s->filter_a2 = g * s->filter_a1;
        s->filter_a3 = g * s->filter_a2;
        s->filter_cutoff = p->amount;
        s->filter_resonance = p->color;
    }
}

static float modulation(mix_state_t *s, const bl_mix_stage_t *stage)
{
    float triangle = (s->phase >> 16) * (1.0f / 16384.0f) - 1.0f;
    s->phase += stage->settings.modulation.phase_step;
    unsigned wave = stage->settings.modulation.wave;
    if (triangle > 1.0f)
        triangle = 2.0f - triangle;
    if (wave == 1)
        return triangle * (1.5f - 0.5f * triangle * triangle);
    if (wave == 2)
        return triangle >= 0.0f ? 1.0f : -1.0f;
    return triangle;
}

static void delay_line(mix_state_t *s, int16_t *ring, const bl_mix_stage_t *stage, float *l, float *r)
{
    unsigned effect = stage->effect;
    if (++s->clock == 8u) {
        s->clock = 0;
        uint32_t d = stage->settings.echo.delay;
        if (effect == BL_CHORUS || effect == BL_FLANGER) {
            s->phase += stage->settings.echo.phase_step;
            unsigned ramp = s->phase >> 22;
            if (ramp > 511u)
                ramp = 1023u - ramp;
            d += (ramp * stage->settings.echo.depth) >> (effect == BL_CHORUS ? 9 : 10);
        }
        float sample = s->filled >= d ? ring[(s->write - d) & MIX_RING_MASK] * (1.0f / 32768.0f) : 0.0f;
        if (effect == BL_REVERB) {
            uint32_t q = d * 2u + 17u;
            if (s->filled >= q) {
                float second = ring[(s->write - q) & MIX_RING_MASK] * (1.0f / 32768.0f);
                s->side = sample - second;
                sample = 0.64f * sample + 0.36f * second;
            }
        }
        s->low_l += (sample - s->low_l) * stage->settings.echo.tone;
        sample = s->low_l;
        ring[s->write] = (int16_t)(32767.0f * limit(0.5f * (*l + *r) + sample * stage->settings.echo.feedback));
        s->write = (s->write + 1u) & MIX_RING_MASK;
        if (s->filled < MIX_RING)
            s->filled++;
        s->wet = sample;
    }
    float side = effect == BL_REVERB ? s->side * stage->settings.echo.width * (0.65f / 127.0f) : 0.0f;
    float right = effect == BL_CHORUS ? s->wet * stage->settings.echo.width : s->wet - side;
    *l = *l * stage->settings.echo.dry + (s->wet + side) * stage->amount;
    *r = *r * stage->settings.echo.dry + right * stage->amount;
}

static void prepare_stage(bl_mix_stage_t *stage, mix_state_t *s, const bl_mix_fx_t *p, const uint8_t value[3])
{
    const float amount = stage->amount;
    switch (p->effect) {
    case BL_DELAY: case BL_REVERB: case BL_CHORUS: case BL_FLANGER: {
        unsigned effect = p->effect;
        unsigned tone = effect == BL_REVERB ? 127u - value[0] : effect == BL_DELAY ? value[1] : 127u;
        stage->settings.echo.tone = 0.04f + tone * (0.96f / 127.0f);
        stage->settings.echo.dry = (effect == BL_REVERB ? value[1] : value[2]) * (1.0f / 127.0f);
        if (effect == BL_DELAY) {
            stage->settings.echo.delay = 96u + (uint32_t)p->color * 15u;
            stage->settings.echo.feedback = value[0] * (0.98f / 127.0f);
        } else if (effect == BL_REVERB) {
            stage->settings.echo.delay = 75u + (uint32_t)p->color * 3u;
            stage->settings.echo.feedback = 0.53f;
            stage->settings.echo.width = value[2];
        } else {
            stage->settings.echo.phase_step = 210000u + (uint32_t)p->color * 53000u;
            stage->settings.echo.depth = 1u + value[0];
            if (effect == BL_CHORUS) {
                stage->settings.echo.delay = 51;
                stage->settings.echo.width = 1.0f - value[1] * (2.0f / 127.0f);
            } else {
                stage->settings.echo.delay = 3;
                stage->settings.echo.feedback = value[1] * (1.0f / 127.0f);
            }
        }
        break;
    }
    case BL_MIX_CRUSH: {
        unsigned bits = p->amount < 1u ? 1u : p->amount > 24u ? 24u : p->amount;
        stage->settings.crush.scale = (float)(1u << bits);
        stage->settings.crush.period = p->color < 1u ? 1u : p->color;
        stage->settings.crush.wet = value[0] * (1.0f / 127.0f);
        break;
    }
    case BL_MIX_FILTER:
        prepare_filter(s, p);
        stage->settings.filter_mode = value[0];
        break;
    case BL_TREMOLO: case BL_AUTO_PAN:
        stage->settings.modulation.phase_step = 24348u + p->color * 12174u; /* 0.25 Hz + rate / 8 Hz */
        stage->settings.modulation.wave = value[0];
        break;
    case BL_STEREO_WIDTH:
        stage->amount = p->amount * (1.0f / 64.0f);
        break;
    case BL_COMPRESSOR:
        stage->settings.compressor.attack = 0.002f + value[0] * 0.0002f;
        stage->settings.compressor.release = 0.0002f + value[1] * 0.000016f;
        stage->settings.compressor.threshold = 0.065f + (float)p->color * 0.003f;
        stage->settings.compressor.makeup = 1.0f + ((int)value[2] - 64) * (1.0f / 96.0f);
        break;
    case BL_EQ:
        stage->settings.eq.split = 0.005f + value[0] * 0.001f;
        stage->settings.eq.tilt = amount * ((float)p->color - 64.0f) / 64.0f;
        stage->settings.eq.gain = 1.0f + ((int)value[1] - 64) * (1.0f / 96.0f);
        break;
    case BL_SATURATION:
        stage->settings.distortion.drive = 1.0f + amount * 8.0f;
        stage->settings.distortion.gain = 0.35f + (float)p->color * (1.15f / 127.0f);
        stage->settings.distortion.tone = 0.04f + value[1] * (0.96f / 127.0f);
        stage->settings.distortion.wet = value[0] * (1.0f / 127.0f);
        break;
    case BL_OVERDRIVE:
        stage->settings.distortion.drive = 1.0f + amount * 12.0f;
        stage->settings.distortion.gain = 1.0f + ((int)value[1] - 64) * (1.0f / 96.0f);
        stage->settings.distortion.tone = 0.03f + (float)p->color * (0.92f / 127.0f);
        stage->settings.distortion.wet = value[0] * (1.0f / 127.0f);
        break;
    }
}

int bl_mix_prepare(unsigned track, const bl_mix_t *m, const bl_mix_detail_t *details, bl_mix_plan_t *plan)
{
    unsigned active = 0;
    for (unsigned i = 0; i < BL_MIX_SLOTS; i++)
        if (m->fx[i].effect && !details[i].bypass)
            active |= 1u << i;
    if (!active && m->volume == 127 && m->pan == 64)
        return 0;
    plan->count = 0;
    plan->gain = (float)m->volume / 127.0f;
    plan->pan_l = m->pan <= 64 ? 1.0f : (127u - m->pan) * (1.0f / 63.0f);
    plan->pan_r = m->pan >= 64 ? 1.0f : m->pan * (1.0f / 64.0f);
    for (unsigned i = 0; i < BL_MIX_SLOTS; i++) {
        const bl_mix_fx_t *p = &m->fx[i];
        mix_state_t *s = &state[track][i];
        if (s->previous != p->effect)
            *s = (mix_state_t){.previous = p->effect, .filter_cutoff = 255};
        if (active & (1u << i)) {
            bl_mix_stage_t *stage = &plan->stages[plan->count++];
            *stage = (bl_mix_stage_t){.amount = (float)p->amount / 127.0f, .effect = p->effect, .slot = (uint8_t)i};
            prepare_stage(stage, s, p, details[i].value);
        }
    }
    return 1;
}

void bl_mix_run(unsigned track, const bl_mix_plan_t *plan, float *left, float *right)
{
    float l = *left, r = *right;
    for (unsigned i = 0; i < plan->count; i++) {
        const bl_mix_stage_t *stage = &plan->stages[i];
        mix_state_t *s = &state[track][stage->slot];
        float amount = stage->amount;
        switch (stage->effect) {
        case BL_DELAY: case BL_REVERB: case BL_CHORUS: case BL_FLANGER:
            delay_line(s, echo[track][stage->slot], stage, &l, &r);
            break;
        case BL_MIX_CRUSH:
            bitcrush(s, stage, &l, &r);
            break;
        case BL_MIX_FILTER:
            l = filter_sample(s, l, &s->filter_band_l, &s->low_l, stage->settings.filter_mode);
            r = filter_sample(s, r, &s->filter_band_r, &s->low_r, stage->settings.filter_mode);
            break;
        case BL_TREMOLO: {
            float gain = 1.0f - amount * (0.5f + 0.5f * modulation(s, stage));
            l *= gain;
            r *= gain;
            break;
        }
        case BL_AUTO_PAN: {
            float pan = amount * modulation(s, stage);
            l *= 1.0f - (pan > 0.0f ? pan : 0.0f);
            r *= 1.0f + (pan < 0.0f ? pan : 0.0f);
            break;
        }
        case BL_STEREO_WIDTH: {
            float mid = (l + r) * 0.5f;
            float side = (l - r) * amount * 0.5f;
            l = mid + side;
            r = mid - side;
            break;
        }
        case BL_COMPRESSOR: {
            float level = fm_fabsf(l) > fm_fabsf(r) ? fm_fabsf(l) : fm_fabsf(r);
            float attack = stage->settings.compressor.attack;
            float release = stage->settings.compressor.release;
            s->level += (level - s->level) * (level > s->level ? attack : release);
            float threshold = stage->settings.compressor.threshold;
            if (s->level > threshold) {
                float gain = 1.0f - amount * ((s->level - threshold) / s->level);
                l *= gain;
                r *= gain;
            }
            l *= stage->settings.compressor.makeup;
            r *= stage->settings.compressor.makeup;
            break;
        }
        case BL_EQ: {
            float split = stage->settings.eq.split;
            s->low_l += (l - s->low_l) * split;
            s->low_r += (r - s->low_r) * split;
            float tilt = stage->settings.eq.tilt, gain = stage->settings.eq.gain;
            l = (l + tilt * (l - 2.0f * s->low_l)) * gain;
            r = (r + tilt * (r - 2.0f * s->low_r)) * gain;
            break;
        }
        case BL_SATURATION: {
            float drive = stage->settings.distortion.drive, gain = stage->settings.distortion.gain;
            float dl = l * drive, dr = r * drive;
            float tone = stage->settings.distortion.tone;
            s->low_l += (dl * gain / (1.0f + fm_fabsf(dl)) - s->low_l) * tone;
            s->low_r += (dr * gain / (1.0f + fm_fabsf(dr)) - s->low_r) * tone;
            float wet = stage->settings.distortion.wet;
            l += (s->low_l - l) * wet;
            r += (s->low_r - r) * wet;
            break;
        }
        case BL_OVERDRIVE: {
            float cutoff = stage->settings.distortion.tone, drive = stage->settings.distortion.drive;
            s->low_l += (limit(l * drive) - s->low_l) * cutoff;
            s->low_r += (limit(r * drive) - s->low_r) * cutoff;
            float wet = stage->settings.distortion.wet, gain = stage->settings.distortion.gain;
            l += (s->low_l * gain - l) * wet;
            r += (s->low_r * gain - r) * wet;
            break;
        }
        }
    }
    *left = l * plan->gain * plan->pan_l;
    *right = r * plan->gain * plan->pan_r;
}
