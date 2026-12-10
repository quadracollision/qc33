#pragma once
#include "project.h"

enum { BL_VOICES = 32 };
_Static_assert(BL_VOICES <= 32, "sample waveform tracking uses a 32-bit voice mask");
enum { BL_GRAINS = 3 };

typedef struct {
    uint16_t attack, decay;
    float attack_scale, decay_scale;
} bl_operator_env_t;

typedef struct {
    const void *pcm;
    uint32_t sample_start, sample_end, age, delay, gate, repeat, repeat_age, slide_frames;
    uint32_t fade_in, fade_out, attack, release_frames, release_age;
    uint32_t noise;
    uint32_t ramp_left, pitch_left, ratchet_frames;
    uint32_t sequence_start;
    float *ramp_field;
    float ramp_delta, ramp_end, pitch_ratio, pitch_delta, pitch_lock, ratchet_gain, ratchet_delta;
    float position, speed, target_speed, bend, phase, mod_phase, envelope;
    float gain_l, gain_r, tone, cutoff, filter, release_level, slide_delta, post_filter, post_cutoff;
    float attack_scale, release_scale, decay_scale;
    float eq_state, eq_low, eq_high;
    float side, side_filter, side_eq, side_crush;
    float arp_ratio[3], level, level_delta, crush_sample;
    uint32_t arp_frames, arp_clock, level_frames;
    float fm[FM_PARAMS];
    bl_operator_env_t operator_env[BL_FM_OPERATORS];
    float grain_cursor[BL_GRAINS], grain_window[BL_GRAINS], grain_clock;
    uint32_t amp_decay;
    float engine[3];
    float op[5], shape, color_env, feedback, body, damping, pluck_period;
    int16_t *pluck;
    uint16_t pluck_write, pluck_fill;
    uint8_t pluck_stride;
    uint8_t arp_index, crush_period, crush_clock, crush_shift;
    uint16_t effects;
    uint8_t active, source, track, note, origin, mulaw, instrument, velocity;
    uint8_t operator_env_mask, grain_index;
    uint8_t ratchet_hits, ratchet_hit, ratchet_spacing, extended;
} bl_voice_t;

void bl_voice_init(void);
void bl_fm_defaults(const bl_pattern_t *p, float values[FM_PARAMS]);
float bl_fm_value(unsigned param, unsigned raw);
unsigned bl_fm_env_frames(unsigned raw, unsigned decay);
unsigned bl_fm_knob(unsigned param, float value);
unsigned bl_synth_default(unsigned source, unsigned index);
float bl_synth_value(unsigned source, unsigned index, unsigned raw);
float bl_voice_engine_value(unsigned source, unsigned index, unsigned raw);
void bl_voice_start(bl_voice_t *v, const bl_pattern_t *p, const bl_step_t *step,
                    const void *pcm, uint32_t frames, int mulaw, int note, uint32_t step_frames,
                    const bl_step_fx_t *fx, const bl_patch_t *patch);
void bl_voice_slide(bl_voice_t *v, int note, uint32_t frames);
void bl_voice_trim_sample(bl_voice_t *v, uint32_t frames, unsigned start, unsigned end);
void bl_voice_modulate(bl_voice_t *v, const bl_step_fx_t *fx, uint32_t frames);
void bl_voice_ramp(bl_voice_t *v, float *field, float end, uint32_t frames);
void bl_voice_lock(bl_voice_t *v, float *field, float value);
void bl_voice_release(bl_voice_t *v);
void bl_voice_set_release(bl_voice_t *v, uint32_t frames);
void bl_voice_assign_pluck(bl_voice_t *v, unsigned slot);
float bl_voice_next(bl_voice_t *v);
float bl_voice_next_plain_sample(bl_voice_t *v);
