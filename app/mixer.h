#pragma once
#include "project.h"

typedef struct {
    float amount;
    uint8_t effect, slot;
    union {
        struct { float feedback, tone, dry, width; uint32_t phase_step; uint16_t delay; uint8_t depth; } echo;
        struct { float attack, release, threshold, makeup; } compressor;
        struct { float split, tilt, gain; } eq;
        struct { float drive, gain, tone, wet; } distortion;
        struct { float scale, wet; uint8_t period; } crush;
        struct { uint32_t phase_step; uint8_t wave; } modulation;
        unsigned filter_mode;
    } settings;
} bl_mix_stage_t;

typedef struct {
    float gain, pan_l, pan_r;
    unsigned count;
    bl_mix_stage_t stages[BL_MIX_SLOTS];
} bl_mix_plan_t;

bl_mix_fx_t bl_mix_insert(unsigned effect);
bl_mix_detail_t bl_mix_default(unsigned effect);
float bl_mix_filter_hz(unsigned cutoff);
float bl_mix_filter_q(unsigned resonance);
void bl_mix_reset(void);
void bl_mix_reset_track(unsigned track);
int bl_mix_prepare(unsigned track, const bl_mix_t *m, const bl_mix_detail_t *details, bl_mix_plan_t *plan);
void bl_mix_run(unsigned track, const bl_mix_plan_t *plan, float *left, float *right);
