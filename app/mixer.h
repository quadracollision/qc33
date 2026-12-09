#pragma once
#include "project.h"

bl_mix_fx_t bl_mix_insert(unsigned effect);
bl_mix_detail_t bl_mix_default(unsigned effect);
float bl_mix_filter_hz(unsigned cutoff);
float bl_mix_filter_q(unsigned resonance);
int bl_mix_enabled(const bl_mix_t *m, const bl_mix_detail_t *details);
void bl_mix_reset(void);
void bl_mix_reset_track(unsigned track);
void bl_mix_run(unsigned track, const bl_mix_t *m, const bl_mix_detail_t *details, float *left, float *right);
