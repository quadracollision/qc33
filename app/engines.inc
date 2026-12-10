/* Oscillator algorithms beyond the original sample, FM, analog and drum voices. */
enum { BL_TABLE_LEN = 256, BL_PLUCK_LEN = 2048 };
#include "blacklang_wavetable.h"
static int16_t bl_pluck_lines[BL_VOICES][BL_PLUCK_LEN] __attribute__((section(".pool")));

static inline float bl_op(float *phase, float step, float modulation)
{
    if (step > 0.47f)
        step = 0.47f;
    *phase = bl_advance_phase(*phase, step);
    return bl_sine(*phase + modulation);
}

static inline float bl_partial(float phase, float step, unsigned multiple)
{
    return step * multiple < 0.47f ? bl_sine(phase * multiple) : 0.0f;
}

static float bl_ring_mode(float *phase, float rate)
{
    return rate < 0.45f ? bl_op(phase, rate, 0.0f) * (rate > 0.38f ? (0.45f - rate) / 0.07f : 1.0f) : 0.0f;
}

static float bl_fold(float v)
{
    float p = bl_wrap((v + 1.0f) * 0.25f);
    return 1.0f - 4.0f * fm_fabsf(p - 0.5f);
}

static float bl_pulse(float phase, float step, float duty)
{
    return (phase < duty ? 1.0f : -1.0f) + bl_edge(phase, step) - bl_edge(bl_wrap(phase - duty), step);
}

static float bl_lookup(unsigned table, unsigned band, float phase)
{
    float pos = phase * BL_TABLE_LEN;
    unsigned i = (unsigned)pos & (BL_TABLE_LEN - 1u);
    float fraction = pos - (float)(unsigned)pos;
    float a = bl_tables[table][band][i];
    float b = bl_tables[table][band][(i + 1u) & (BL_TABLE_LEN - 1u)];
    return (a + (b - a) * fraction) * (1.0f / 32768.0f);
}

static unsigned bl_table_band(float inc)
{
    unsigned band = 0;
    while (band + 1u < sizeof bl_table_harmonics && inc * bl_table_harmonics[band] >= 0.46f)
        band++;
    return band;
}

static float bl_table_scan(float position, unsigned band, float phase)
{
    unsigned first = (unsigned)position;
    unsigned last = sizeof bl_tables / sizeof bl_tables[0] - 1u;
    float a = bl_lookup(first, band, phase);
    if (first == last)
        return a;
    float b = bl_lookup(first + 1u, band, phase);
    return a + (b - a) * (position - first);
}

static float bl_analog(bl_voice_t *v, float inc)
{
    float p = v->phase;
    float saw = 2.0f * p - 1.0f - bl_edge(p, inc);
    float pulse = bl_pulse(p, inc, 0.42f);
    v->op[0] = bl_wrap(v->op[0] + inc * 0.5f);
    float input = saw + (pulse - saw) * v->shape + bl_sine(v->op[0]) * v->engine[BL_ANALOG_SUB] * 0.60f;
    v->color_env *= 0.99983f;
    float g = 0.023f + 1.02f * v->tone * v->tone +
              v->color_env * v->engine[BL_ANALOG_FILTER_ENV] * 0.65f;
    float k = 1.86f - 1.62f * v->engine[BL_ANALOG_RESONANCE];
    /* Topology-preserving two-pole low-pass with independently controlled damping. */
    float difference = input - v->filter;
    float band = (v->body + g * difference) / (1.0f + g * (g + k));
    float low = v->filter + g * band;
    v->body = 2.0f * band - v->body;
    v->filter = 2.0f * low - v->filter;
    return low / (1.0f + 0.19f * fm_fabsf(low));
}

void bl_voice_assign_pluck(bl_voice_t *v, unsigned slot)
{
    v->pluck = bl_pluck_lines[slot];
    v->pluck_stride = v->speed < 0.5f / BL_PLUCK_LEN ? 4 : v->speed > 0.085f ? 1 : 2;
    v->pluck_period = 1.0f / (v->speed * v->pitch_lock * v->pluck_stride) - 0.5f;
}

static float bl_pluck_next(bl_voice_t *v)
{
    if (!v->pluck || (v->repeat_age & (v->pluck_stride - 1u)))
        return v->op[3];
    float period = v->pluck_period;
    if (period > BL_PLUCK_LEN - 2)
        period = BL_PLUCK_LEN - 2;
    if (period < 2.0f)
        period = 2.0f;
    unsigned delay = (unsigned)period;
    float sample;
    if (v->pluck_fill <= delay + 1u) {
        if (!v->pluck_fill)
            v->filter = 0.0f;
        float noise = bl_noise(v);
        v->filter += (noise - v->filter) * (0.12f + v->shape * 0.79f);
        float at = v->pluck_fill / period;
        float pick = 0.065f + v->engine[BL_PLUCK_PICK] * 0.43f;
        float displacement = at < pick ? at / pick : (1.0f - at) / (1.0f - pick);
        sample = (displacement - 0.5f) * (0.76f - v->shape * 0.26f) + v->filter * (0.34f + v->shape * 0.42f);
    } else {
        unsigned read = (v->pluck_write - delay) & (BL_PLUCK_LEN - 1u);
        float a = v->pluck[read], b = v->pluck[(read - 1u) & (BL_PLUCK_LEN - 1u)];
        float delayed = (a + (b - a) * (period - delay)) * (1.0f / 32768.0f);
        float damping = v->engine[BL_PLUCK_DAMP];
        float loss = 0.14f + damping * 0.34f;
        sample = (delayed + (v->body - delayed) * loss) * (0.975f + v->tone * 0.0247f - damping * 0.017f);
    }
    sample = sample < -1.0f ? -1.0f : sample > 1.0f ? 1.0f : sample;
    v->pluck[v->pluck_write] = (int16_t)(sample * 32767.0f);
    v->pluck_write = (v->pluck_write + 1u) & (BL_PLUCK_LEN - 1u);
    if (v->pluck_fill < BL_PLUCK_LEN)
        v->pluck_fill++;
    v->body = sample;
    float resonance = v->engine[BL_PLUCK_BODY];
    float coefficient = 0.047f + resonance * 0.032f;
    v->op[1] += coefficient * v->op[2];
    v->op[2] += coefficient * (sample - v->op[1] - 0.42f * v->op[2]);
    v->op[3] = sample + v->op[2] * resonance * 0.84f;
    return v->op[3];
}

static float bl_formant_band(float input, float *low, float *band, float coefficient, float damping)
{
    *low += coefficient * *band;
    *band += coefficient * (input - *low - damping * *band);
    return *band;
}

static inline float bl_operator_amplitude(const bl_voice_t *v, unsigned op, float signal)
{
    if (!(v->operator_env_mask & (1u << op)))
        return signal;
    const bl_operator_env_t *env = &v->operator_env[op];
    if (v->repeat_age < env->attack)
        return signal * v->repeat_age * env->attack_scale;
    unsigned age = v->repeat_age - env->attack;
    if (!env->decay)
        return signal;
    return age < env->decay ? signal * (1.0f - age * env->decay_scale) : 0.0f;
}

static inline float bl_fm_op(bl_voice_t *v, unsigned op, float inc, float modulation)
{
    return bl_operator_amplitude(v, op, bl_op(&v->op[op - 1u], inc, modulation));
}

static inline float bl_fm6_op(bl_voice_t *v, unsigned op, float inc, float modulation, int envelopes)
{
    float signal = bl_op(&v->op[op - 1u], inc, modulation);
    return envelopes ? bl_operator_amplitude(v, op, signal) : signal;
}

/* Specialize the default patch so its six operators skip envelope checks. */
static inline __attribute__((always_inline)) float bl_fm6(bl_voice_t *v, float inc, float depth, int envelopes)
{
    const float *m = v->fm;
    float mod1 = bl_fm6_op(v, 1, inc * m[FM_RATIO_2], 0.0f, envelopes);
    float mod2 = bl_fm6_op(v, 2, inc * m[FM_RATIO_3], mod1 * depth * m[FM_INDEX_1], envelopes);
    float carrier1 = bl_sine(v->phase + mod2 * depth * m[FM_INDEX_2]);
    if (envelopes)
        carrier1 = bl_operator_amplitude(v, 0, carrier1);
    float feedback = bl_fm6_op(v, 3, inc * m[FM_RATIO_4], v->feedback * depth * m[FM_FEEDBACK], envelopes);
    v->feedback = (v->feedback + feedback) * 0.5f;
    float mod3 = bl_fm6_op(v, 4, inc * m[FM_RATIO_5], feedback * depth * m[FM_INDEX_3], envelopes);
    float carrier2 = bl_fm6_op(v, 5, inc * m[FM_RATIO_6], mod3 * depth * m[FM_INDEX_4], envelopes);
    return carrier1 * (1.0f - m[FM_BLEND]) + m[FM_BLEND] * carrier2;
}

static float bl_extended_fm(bl_voice_t *v, float inc)
{
    float p = v->phase;
    float depth = v->tone * (inc < 0.12f ? 1.0f : (1.0f - inc));
    const float *m = v->fm;
    float a, b, c;
    switch (v->source) {
    case BL_FM_STACK:
        a = bl_fm_op(v, 1, inc * m[FM_RATIO_2], 0.0f);
        b = bl_fm_op(v, 2, inc * m[FM_RATIO_3], a * depth * m[FM_INDEX_1]);
        c = bl_fm_op(v, 3, inc * m[FM_RATIO_4], b * depth * m[FM_INDEX_2]);
        return bl_operator_amplitude(v, 0, bl_sine(p + c * depth * m[FM_INDEX_3]));
    case BL_FM_DUAL:
        a = bl_fm_op(v, 1, inc * m[FM_RATIO_2], 0.0f);
        b = bl_fm_op(v, 2, inc * m[FM_RATIO_3], 0.0f);
        c = bl_fm_op(v, 3, inc * m[FM_RATIO_4], b * depth * m[FM_INDEX_2]);
        return (1.0f - m[FM_BLEND]) * bl_operator_amplitude(v, 0, bl_sine(p + a * depth * m[FM_INDEX_1])) +
               m[FM_BLEND] * c;
    case BL_FM_FEEDBACK:
        a = bl_fm_op(v, 1, inc * m[FM_RATIO_2], v->feedback * depth * m[FM_FEEDBACK]);
        v->feedback = (v->feedback + a) * 0.5f;
        return bl_operator_amplitude(v, 0, bl_sine(p + a * depth * m[FM_INDEX_1]));
    case BL_FM_BELL:
        v->color_env *= 1.0f - m[FM_COLOR_TIME];
        a = bl_fm_op(v, 1, inc * m[FM_RATIO_2], 0.0f);
        b = bl_fm_op(v, 2, inc * m[FM_RATIO_3], a * depth * v->color_env * m[FM_INDEX_1]);
        c = bl_fm_op(v, 3, inc * m[FM_RATIO_4], b * depth * (0.108108f + v->color_env) * m[FM_INDEX_2]);
        return (1.0f - m[FM_BLEND]) * bl_operator_amplitude(v, 0, bl_sine(p + a * depth * (0.15f + v->color_env) * m[FM_INDEX_3])) +
               m[FM_BLEND] * c;
    case BL_FM_BRASS:
        v->color_env += (1.0f - v->color_env) * m[FM_COLOR_TIME];
        a = bl_fm_op(v, 1, inc * m[FM_RATIO_2], 0.0f);
        b = bl_fm_op(v, 2, inc * m[FM_RATIO_3], 0.0f);
        return bl_operator_amplitude(v, 0, bl_sine(p + (0.3125f + v->color_env) * m[FM_INDEX_1] * depth * (a + b * m[FM_INDEX_2])));
    case BL_FM6:
        if (v->operator_env_mask)
            return bl_fm6(v, inc, depth, 1);
        return bl_fm6(v, inc, depth, 0);
    case BL_FM_FOLD:
        a = bl_fm_op(v, 1, inc * m[FM_RATIO_2], 0.0f);
        b = bl_sine(p + a * depth * m[FM_INDEX_1]);
        return bl_operator_amplitude(v, 0, bl_fold(b * m[FM_FOLD]));
    }
    return 0.0f;
}

static float bl_extended_synth(bl_voice_t *v, float inc, float previous_phase)
{
    float p = v->phase;
    float tone = v->tone, shape = v->shape;
    float a, b;
    switch (v->source) {
    case BL_PWM:
        v->op[0] = bl_wrap(v->op[0] + 0.00008f * (1.0f + shape * 6.0f));
        return bl_pulse(p, inc, 0.48f + bl_sine(v->op[0]) * (0.04f + tone * 0.39f));
    case BL_DUAL_SAW: {
        float detuned = inc * (1.001f + shape * 0.018f + tone * 0.003f);
        if (detuned > 0.47f)
            detuned = 0.47f;
        v->op[0] = bl_wrap(v->op[0] + detuned);
        a = 2.0f * p - 1.0f - bl_edge(p, inc);
        b = 2.0f * v->op[0] - 1.0f - bl_edge(v->op[0], detuned);
        v->filter += ((a + b) * 0.5f - v->filter) * v->cutoff;
        return v->filter;
    }
    case BL_SYNC: {
        v->color_env *= 0.99988f;
        float slave = inc * (1.0f + (0.25f + tone * 4.0f) * (0.25f + 0.75f * v->color_env) + shape * 2.0f);
        if (slave > 0.46f)
            slave = 0.46f;
        /* Oscillator sync is evaluated twice per output frame. Preserve the
           fraction of each sub-frame that follows the master reset. */
        float half = bl_wrap(previous_phase + inc * 0.5f);
        float ratio = slave / inc;
        slave *= 0.5f;
        float middle = half < previous_phase ? half * ratio : bl_wrap(v->op[0] + slave);
        v->op[0] = p < half ? p * ratio : bl_wrap(middle + slave);
        a = middle + v->op[0] - 1.0f -
            0.5f * (bl_edge(middle, slave) + bl_edge(v->op[0], slave));
        v->filter += (a - v->filter) * (0.24f + 0.58f * tone);
        return v->filter;
    }
    case BL_MORPH: {
        float triangle = 1.0f - 4.0f * fm_fabsf(p - 0.5f);
        a = tone < 0.5f ? bl_sine(p) : triangle;
        b = tone < 0.5f ? triangle : bl_pulse(p, inc, 0.25f + shape * 0.5f);
        float wave = a + (b - a) * (tone < 0.5f ? tone * 2.0f : (tone - 0.5f) * 2.0f);
        float sub = v->engine[BL_MORPH_SUB];
        if (sub) {
            v->op[0] = bl_wrap(v->op[0] + inc * 0.5f);
            wave += (bl_sine(v->op[0]) - wave) * (0.45f * sub);
        }
        return wave;
    }
    case BL_PHASE_DIST: {
        float knee = 0.5f - 0.39f * tone;
        float warped = p < knee ? p * 0.5f / knee : 0.5f + (p - knee) * 0.5f / (1.0f - knee);
        return bl_sine(warped) * (1.0f - shape * 0.43f) +
               bl_partial(warped, inc, 2) * shape * 0.43f;
    }
    case BL_RING:
        a = bl_op(&v->op[0], inc * (1.17f + shape * 3.52f), 0.0f);
        return bl_sine(p) * (1.0f - tone + tone * a);
    case BL_WAVEFOLD:
        a = bl_sine(p) + shape * 0.37f * bl_partial(p, inc, 2);
        return bl_fold(a * (1.0f + 4.5f * tone)) * 0.89f;
    case BL_WAVETABLE: {
        float last = (float)(sizeof bl_tables / sizeof bl_tables[0] - 1u);
        float position = tone * last;
        if (v->engine[BL_TABLE_SCAN]) {
            position += v->engine[BL_TABLE_SCAN] * v->color_env * last;
            v->color_env *= v->engine[BL_TABLE_TIME];
            position = position < 0.0f ? 0.0f : position > last ? last : position;
        }
        float phase = bl_wrap(p + v->engine[BL_TABLE_PHASE]);
        unsigned band = bl_table_band(inc);
        float table = bl_table_scan(position, band, phase);
        float edge = inc * bl_table_harmonics[band];
        if (band + 1u < sizeof bl_table_harmonics && edge > 0.32f)
            table += (bl_table_scan(position, band + 1u, phase) - table) * ((edge - 0.32f) / 0.14f);
        float bright = 0.43f + 0.57f * shape;
        a = bl_sine(p);
        return a + (table - a) * bright;
    }
    case BL_ADDITIVE:
        a = bl_partial(p, inc, 2) * (0.16f + 0.34f * shape);
        b = (bl_partial(p, inc, 3) * 0.42f + bl_partial(p, inc, 5) * 0.22f) * tone;
        return 0.52f * bl_sine(p) + 0.65f * a + 0.59f * b;
    case BL_ORGAN: {
        float lower = v->engine[BL_ORGAN_SUB] * bl_op(&v->op[0], inc * 0.5f, 0.0f);
        float high = bl_partial(p, inc, 4) + bl_partial(p, inc, 6) * 0.46f + bl_partial(p, inc, 8) * 0.25f;
        float percussion = v->color_env * v->engine[BL_ORGAN_PERCUSSION] * bl_partial(p, inc, 3);
        v->color_env *= 0.99982f;
        float click = v->repeat_age < 100u ?
                      bl_noise(v) * (100u - v->repeat_age) * v->engine[BL_ORGAN_CLICK] * 0.004f : 0.0f;
        return 0.37f * bl_sine(p) + 0.23f * lower + 0.19f * bl_partial(p, inc, 2) +
               (0.08f + 0.20f * shape) * bl_partial(p, inc, 3) + tone * high * 0.17f + percussion * 0.39f + click;
    }
    case BL_PLUCK:
        return bl_pluck_next(v);
    case BL_MODAL: {
        float material = v->engine[BL_MODAL_MATERIAL], strike = v->engine[BL_MODAL_STRIKE];
        float rate_a = inc * (2.38f + shape * 0.62f + material * 0.36f);
        float rate_b = inc * (3.97f + shape * 0.93f + material * 0.52f);
        float ring_a = bl_ring_mode(&v->op[0], rate_a);
        float ring_b = bl_ring_mode(&v->op[1], rate_b);
        v->color_env *= v->damping;
        v->body *= v->damping - 0.00065f + material * 0.00056f;
        v->feedback *= v->damping - 0.00165f + material * 0.00152f;
        float hit = v->repeat_age < 180u ?
                    bl_noise(v) * (180u - v->repeat_age) * v->engine[BL_MODAL_EXCITER] * 0.0022f : 0.0f;
        return (0.68f - strike * 0.29f) * v->color_env * bl_sine(p) +
               ring_a * v->body * (0.16f + strike * 0.30f) +
               ring_b * v->feedback * (0.08f + strike * 0.24f) + hit;
    }
    case BL_FORMANT: {
        float saw = 2.0f * p - 1.0f - bl_edge(p, inc);
        a = bl_formant_band(saw, &v->op[0], &v->op[1], 0.05f + tone * 0.12f, 0.26f);
        b = bl_formant_band(saw, &v->op[2], &v->op[3], 0.18f + shape * 0.22f, 0.19f);
        return 0.38f * a + 0.30f * b;
    }
    case BL_NOISE:
        a = bl_noise(v);
        v->filter += (a - v->filter) * (0.006f + tone * tone * 0.86f);
        return 0.88f * v->filter * (1.0f - shape * 0.5f) + bl_sine(p) * shape * 0.44f;
    }
    return 0.0f;
}

static float bl_saw(float phase, float inc)
{
    return 2.0f * phase - 1.0f - bl_edge(phase, inc);
}

static float bl_waveguide(bl_voice_t *v, int reed)
{
    if (!v->pluck || (v->repeat_age & (v->pluck_stride - 1u)))
        return v->op[4];
    float period = v->pluck_period;
    if (reed)
        period *= 0.5f;
    if (period > BL_PLUCK_LEN - 2)
        period = BL_PLUCK_LEN - 2;
    if (period < 2.0f)
        period = 2.0f;
    unsigned delay = (unsigned)period;
    float returning = 0.0f;
    if (v->pluck_fill > delay) {
        unsigned i = (v->pluck_write - delay) & (BL_PLUCK_LEN - 1u);
        float a = v->pluck[i], b = v->pluck[(i - 1u) & (BL_PLUCK_LEN - 1u)];
        returning = (a + (b - a) * (period - delay)) * (1.0f / 32768.0f);
    }

    float velocity = v->velocity * (1.0f / 127.0f);
    float excitation;
    if (reed) {
        /* A closed-end pipe inverts the returning pressure. The reed pinches off as pressure rises. */
        returning = -returning;
        float pressure = 0.14f + v->tone * 0.20f + velocity * 0.32f - returning;
        float opening = 1.0f - pressure * (0.82f + v->shape * 0.85f);
        excitation = pressure * (opening > 0.0f ? opening : 0.0f) * 0.25f;
    } else {
        /* Bow friction falls as the string slips faster relative to the bow. */
        float slip = 0.06f + v->tone * 0.24f - returning;
        float speed = 1.0f + fm_fabsf(slip) * (3.0f + v->shape * 7.0f);
        excitation = slip * (0.18f + velocity * 0.35f) / (speed * speed);
    }

    v->body += (returning - v->body) * (0.44f + v->tone * 0.38f);
    float sample = (reed ? 0.89f : 0.96f) * v->body + excitation;
    sample += bl_noise(v) * (reed ? 0.005f + velocity * 0.020f : 0.004f + velocity * 0.008f);
    if (sample > 0.94f)
        sample = 0.94f;
    if (sample < -0.94f)
        sample = -0.94f;
    v->pluck[v->pluck_write] = (int16_t)(sample * 32767.0f);
    v->pluck_write = (v->pluck_write + 1u) & (BL_PLUCK_LEN - 1u);
    if (v->pluck_fill < BL_PLUCK_LEN)
        v->pluck_fill++;
    v->filter += (sample - v->filter) * 0.015f;
    float body = (sample - v->filter) * 2.6f;
    if (reed) {
        body += 0.20f * bl_sine(v->phase);
        body += (0.12f + v->tone * velocity * 0.22f) * bl_partial(v->phase, v->speed, 3);
        body += (0.04f + v->shape * velocity * 0.14f) * bl_partial(v->phase, v->speed, 5);
    } else {
        body += 0.28f * bl_sine(v->phase);
        body += 0.12f * bl_partial(v->phase, v->speed, 2);
        body += v->tone * velocity * 0.15f * bl_partial(v->phase, v->speed, 4);
    }
    v->op[4] = body;
    return v->op[4];
}

static float bl_grain_cloud(bl_voice_t *v, float inc)
{
    float duration_step = v->engine[BL_GRAIN_SIZE];
    /* Sample pitch uses the same C4 reference as the sampler. */
    float advance = v->pcm ? inc * (0.5f / bl_note_speed[60]) : inc;
    v->grain_clock += v->engine[BL_GRAIN_DENSITY];
    if (v->grain_clock >= 1.0f) {
        v->grain_clock -= 1.0f;
        for (unsigned i = 0; i < BL_GRAINS; i++) {
            unsigned grain = (v->grain_index + i) % BL_GRAINS;
            if (v->grain_window[grain] < 1.0f)
                continue;
            float position = v->engine[BL_GRAIN_POSITION] + bl_noise(v) * v->shape * 0.44f;
            if (position < 0.0f)
                position = 0.0f;
            if (position > 1.0f)
                position = 1.0f;
            float room = v->pcm ? (float)v->sample_end - advance / duration_step : 1.0f;
            v->grain_cursor[grain] = position * (room > 0.0f ? room : 0.0f);
            v->grain_window[grain] = 0.0f;
            v->grain_index = (uint8_t)((grain + 1u) % BL_GRAINS);
            break;
        }
    }
    unsigned band = v->pcm ? 0 : bl_table_band(inc);
    float mix = 0.0f;
    for (unsigned i = 0; i < BL_GRAINS; i++) {
        float window = v->grain_window[i];
        if (window >= 1.0f)
            continue;
        float cursor = v->grain_cursor[i];
        float sample = 0.0f;
        if (v->pcm) {
            unsigned frame = (unsigned)cursor;
            if (frame < v->sample_end)
                sample = bl_sample_linear(v, frame, cursor - frame);
            v->grain_cursor[i] = cursor + advance;
        } else {
            float a = bl_lookup(0, band, cursor), b = bl_lookup(4, band, cursor);
            sample = a + (b - a) * v->tone;
            v->grain_cursor[i] = bl_wrap(cursor + advance);
        }
        mix += sample * (0.5f - 0.5f * bl_sine(window + 0.25f));
        v->grain_window[i] = window + duration_step;
    }
    if (!v->pcm)
        return mix * 0.66f;
    v->filter += (mix - v->filter) * (0.10f + 0.76f * v->tone);
    return v->filter * 0.71f;
}

static float bl_colour_synth(bl_voice_t *v, float inc)
{
    float p = v->phase, tone = v->tone, shape = v->shape;
    float a, b;
    switch (v->source) {
    case BL_SUPERSAW: {
        static const float detune[] = {-0.029f, -0.013f, -0.0045f, 0.0045f, 0.013f, 0.029f};
        static const float pan[] = {-1.0f, 0.75f, -0.40f, 0.40f, -0.75f, 1.0f};
        static const float phase_offset[] = {0.17f, 0.58f, 0.37f, 0.80f, 0.09f, 0.66f};
        float mid = 0.0f, side = 0.0f;
        float drift = 0.0f;
        if (v->engine[BL_SAW_DRIFT]) {
            v->feedback = bl_wrap(v->feedback + 0.91f / BL_RATE);
            drift = bl_sine(v->feedback) * v->engine[BL_SAW_DRIFT] * 0.008f;
        }
        for (unsigned i = 0; i < 6; i++) {
            float rate = inc * (1.0f + detune[i] * (0.10f + shape * 1.75f) + pan[i] * drift);
            if (rate > 0.46f)
                rate = 0.46f;
            float *phase = i < 5 ? &v->op[i] : &v->mod_phase;
            *phase = bl_wrap(*phase + rate);
            float saw = bl_saw(bl_wrap(*phase + phase_offset[i]), rate);
            mid += saw;
            side += saw * pan[i];
        }
        float stack = v->engine[BL_SAW_STACK] * (1.0f / 6.0f);
        mid = bl_saw(p, inc) * (1.0f - v->engine[BL_SAW_STACK]) + mid * stack;
        v->filter += (mid - v->filter) * v->cutoff;
        v->body += (side * stack - v->body) * v->cutoff;
        v->side = v->body * v->engine[BL_SAW_WIDTH];
        return v->filter;
    }
    case BL_PULSE_STACK: {
        float detune = inc * (0.985f - shape * 0.035f);
        v->op[0] = bl_wrap(v->op[0] + detune);
        v->op[1] = bl_wrap(v->op[1] + inc * 0.5f);
        v->op[2] = bl_wrap(v->op[2] + v->engine[BL_PULSE_RATE]);
        float pwm = bl_sine(v->op[2]) * v->engine[BL_PULSE_DEPTH];
        float duty = 0.26f + tone * 0.24f;
        float fundamental = 0.62f * bl_pulse(p, inc, duty + pwm * 0.18f) +
                            0.38f * bl_pulse(bl_wrap(v->op[0] + 0.29f), detune, 0.49f - pwm * 0.25f);
        float sub = 1.0f - 4.0f * fm_fabsf(v->op[1] - 0.5f);
        float sub_mix = v->engine[BL_PULSE_SUB] * 0.64f;
        float blend = fundamental + (sub - fundamental) * sub_mix;
        v->filter += (blend - v->filter) * v->cutoff;
        return v->filter;
    }
    case BL_BOWED:
    case BL_REED:
        return bl_waveguide(v, v->source == BL_REED);
    case BL_GRAIN_CLOUD:
        return bl_grain_cloud(v, inc);
    case BL_VOSIM: {
        float burst = p * (1.8f + shape * 3.2f);
        unsigned pulse = (unsigned)burst;
        a = bl_sine(burst * (1.0f + tone * 1.75f));
        float formant = a * a * (1.0f - p) * (pulse ? 0.64f : 1.0f);
        v->filter += (formant - v->filter) * 0.014f;
        return (formant - v->filter) * 1.45f;
    }
    case BL_CHIP: {
        unsigned bins = 4u + (unsigned)(12.0f * shape);
        float stair = bl_sine((float)(unsigned)(p * bins) / bins);
        float pulse = p < (0.25f + 0.26f * shape) ? 1.0f : -0.7f;
        return 0.78f * (stair + (pulse - stair) * tone);
    }
    case BL_CHAOS_PM:
        a = bl_op(&v->op[0], inc * (1.30f + 3.2f * shape), (0.13f + 0.64f * tone) * v->feedback);
        v->feedback += (a - v->feedback) * (0.45f + shape * 0.49f);
        b = bl_sine(p + a * (0.07f + 0.27f * tone));
        return 0.67f * b + 0.33f * a * bl_sine(p);
    case BL_WAVE_TERRAIN: {
        a = bl_sine(p);
        b = bl_op(&v->op[0], inc * (1.0f + 3.0f * shape), 0.0f);
        float terrain = (a * a - b * b) * (0.44f + 0.26f * tone) +
                        0.43f * bl_sine(p + a * b * (0.06f + 0.55f * tone));
        return terrain;
    }
    case BL_TINES: {
        float velocity = v->velocity * (1.0f / 127.0f);
        float pickup = v->engine[BL_TINES_PICKUP], bell = v->engine[BL_TINES_BELL];
        float strike = tone * (0.24f + 0.76f * velocity * velocity);
        v->color_env *= 0.9978f + shape * 0.00196f;
        v->body *= 0.99980f + v->engine[BL_TINES_SUSTAIN] * 0.000194f;
        a = bl_ring_mode(&v->op[0], inc * 3.97f);
        b = bl_ring_mode(&v->op[1], inc * 7.03f);
        float tine = v->body * (0.77f * bl_sine(p) + 0.14f * bl_partial(p, inc, 2));
        float tonebar = v->color_env * strike * (0.52f * a + bell * (a * 0.12f + b * 0.44f));
        float hammer = v->repeat_age < 140u ?
                       bl_noise(v) * (140u - v->repeat_age) * strike * 0.0014f : 0.0f;
        float signal = tine + tonebar + hammer;
        float drive = pickup * (0.54f + 1.4f * strike);
        return signal * (1.0f + 0.39f * drive) / (1.0f + drive * fm_fabsf(signal));
    }
    }
    return 0.0f;
}

static float bl_extended_drum(bl_voice_t *v, float inc)
{
    float tone = v->tone, shape = v->shape, a, b;
    switch (v->source) {
    case BL_CLAP:
        a = bl_noise(v);
        v->filter += (a - v->filter) * (0.07f + tone * 0.48f);
        v->body += (v->filter - v->body) * 0.025f;
        b = v->age >= 1600u ? 0.48f : (v->age % (390u + (unsigned)(shape * 150.0f))) < 150u ? 1.0f : 0.30f;
        return (v->filter - v->body) * b * 1.65f;
    case BL_RIM:
        a = bl_op(&v->op[0], inc * (2.7f + shape), 0.0f);
        return bl_sine(v->phase + a * tone * v->bend * 0.48f) * 0.78f;
    case BL_TOM:
        a = bl_op(&v->op[0], inc * 1.54f, 0.0f);
        return bl_sine(v->phase) * (0.86f - shape * 0.23f) + a * (0.12f + tone * 0.21f);
    case BL_COWBELL: {
        float relative = inc * (1.445f + shape * 0.34f);
        if (relative > 0.46f)
            relative = 0.46f;
        v->op[0] = bl_wrap(v->op[0] + relative);
        a = bl_pulse(v->phase, inc, 0.50f);
        b = bl_pulse(v->op[0], relative, 0.48f);
        float sample = 0.41f * (a + b);
        v->filter += (sample - v->filter) * (0.16f + tone * 0.55f);
        return sample - v->filter * 0.52f;
    }
    case BL_SHAKER:
        a = bl_noise(v);
        v->filter += (a - v->filter) * (0.21f + tone * 0.68f);
        b = (v->age % (121u + (unsigned)(shape * 210.0f))) < 62u ? 1.0f : 0.39f;
        return (a - v->filter) * b;
    case BL_CYMBAL:
        a = bl_op(&v->op[0], inc * (1.41f + shape * 0.65f), 0.0f);
        b = bl_op(&v->op[1], inc * 2.21f, a * 0.30f);
        a = bl_sine(v->phase) * a * b * 0.62f + bl_noise(v) * (0.24f + tone * 0.40f);
        v->filter += (a - v->filter) * 0.20f;
        return a - v->filter;
    }
    return 0.0f;
}
