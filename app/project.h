#pragma once
#include <stdint.h>

enum { BL_TRACKS = 8, BL_PATTERNS = 16, BL_LEGACY_PATTERNS = 4, BL_VISIBLE_PATTERNS = 4,
       BL_STEPS = 64, BL_SLICES = 16, BL_CLIPS = 64 };
/* Source IDs are stored in projects. Append new instruments here. */
enum {
    BL_SAMPLE, BL_FM, BL_ANALOG, BL_KICK, BL_SNARE, BL_HAT,
    BL_FM_STACK, BL_FM_DUAL, BL_FM_FEEDBACK, BL_FM_BELL, BL_FM_BRASS, BL_FM6, BL_FM_FOLD,
    BL_PWM, BL_DUAL_SAW, BL_SYNC, BL_MORPH, BL_PHASE_DIST, BL_RING, BL_WAVEFOLD,
    BL_WAVETABLE, BL_ADDITIVE, BL_ORGAN, BL_PLUCK, BL_MODAL, BL_FORMANT, BL_NOISE,
    BL_CLAP, BL_RIM, BL_TOM, BL_COWBELL, BL_SHAKER, BL_CYMBAL,
    BL_SUPERSAW, BL_PULSE_STACK, BL_BOWED, BL_REED, BL_GRAIN_CLOUD,
    BL_VOSIM, BL_CHIP, BL_CHAOS_PM, BL_WAVE_TERRAIN, BL_TINES,
    BL_STUDIO_KIT, BL_ANALOG_KIT, BL_CLUB_KIT, BL_DUST_KIT, BL_METAL_KIT, BL_CHIP_KIT, BL_SOURCES
};

static inline int bl_source_is_kit(unsigned source)
{
    return source >= BL_STUDIO_KIT && source < BL_SOURCES;
}

static inline int bl_source_is_fm(unsigned source)
{
    return source == BL_FM || (source >= BL_FM_STACK && source <= BL_FM_FOLD);
}

static inline int bl_source_is_drum(unsigned source)
{
    return (source >= BL_KICK && source <= BL_HAT) || (source >= BL_CLAP && source <= BL_CYMBAL);
}

static inline int bl_source_uses_line(unsigned source)
{
    return source == BL_PLUCK || source == BL_BOWED || source == BL_REED;
}
enum { BL_NONE, BL_CUT, BL_SLIDE, BL_STUTTER, BL_NUDGE, BL_SLICE, BL_REVERSE, BL_ADSR, BL_FILTER, BL_STEP_EQ,
       BL_PITCH, BL_GATE, BL_STEP_PAN, BL_CRUSH, BL_ARPEGGIO, BL_VOL_SLIDE,
       BL_SYNTH_MOD, BL_SYNTH_MOD_2, BL_SYNTH_MOD_3, BL_SYNTH_MOD_4,
       BL_CHANCE, BL_LOOP_CONDITION, BL_RATCHET, BL_PITCH_ENVELOPE, BL_SYNTH_RAMP, BL_EARLY_NUDGE, BL_EFFECTS };
enum { BL_MIX_NONE, BL_DELAY, BL_REVERB, BL_COMPRESSOR, BL_EQ, BL_SATURATION, BL_OVERDRIVE,
       BL_CHORUS, BL_FLANGER, BL_MIX_CRUSH, BL_MIX_FILTER, BL_TREMOLO, BL_AUTO_PAN, BL_STEREO_WIDTH,
       BL_MIX_EFFECTS };
enum { BL_EXTRA_FX = 160, BL_MIX_SLOTS = 4, BL_CHORD_STEPS = 192, BL_CHORD_EXTRA = 4 };
enum { BL_FX_SPAN = 0x80u }; /* Sparse record with length in a and an optional control in b. */
enum { BL_STEP_INSTRUMENT = 0x40u }; /* Sparse record with source in a and sample slot in b. */
enum { BL_STEP_PRESET = 0x41u }; /* Sparse record with a factory or project preset ID in a. */
enum { BL_STEP_SAMPLE_RANGE = 0x42u }; /* Sparse record with normalized start and exclusive end. */
static inline int bl_fx_has_aux(unsigned effect)
{
    return effect == BL_RATCHET || effect == BL_SYNTH_RAMP;
}
#define BL_RATE 44100u
#define BL_SAMPLE_RATE 22050u
#define BL_BEAT 96u
#define BL_BAR (4u * BL_BEAT)
#define BL_PROJECT_MAGIC 0x314c4242u /* BBL1 */
#define BL_PROJECT_V2 0x324c4242u /* BBL2 */
#define BL_PROJECT_V3 0x334c4242u /* BBL3 */
#define BL_PROJECT_V4 0x344c4242u /* BBL4 */
#define BL_PROJECT_V5 0x354c4242u /* BBL5 */
#define BL_PROJECT_V6 0x364c4242u /* BBL6 */
#define BL_PROJECT_V7 0x374c4242u /* BBL7 */
#define BL_PROJECT_V8 0x384c4242u /* BBL8 */
#define BL_BANK_MAGIC 0x314b4c42u /* BLK1 */
#define BL_BANK_MULAW 0x324b4c42u /* BLK2 */

typedef struct {
    uint8_t velocity;
    int8_t pitch;
    uint8_t effect, a, b;
} bl_step_t;

typedef struct {
    uint8_t source, sample, length, sync;
    uint8_t volume, pan, tone, decay;
    uint8_t slice_count, fade_in, fade_out, shape;
    uint16_t slices[BL_SLICES];
    bl_step_t steps[BL_STEPS];
} bl_pattern_t;

enum {
    FM_RATIO_1, FM_RATIO_2, FM_RATIO_3, FM_RATIO_4, FM_RATIO_5, FM_RATIO_6,
    FM_INDEX_1, FM_INDEX_2, FM_INDEX_3, FM_INDEX_4, FM_INDEX_5,
    FM_BLEND, FM_FEEDBACK, FM_COLOR_TIME, FM_FOLD,
    FM_ATTACK, FM_DECAY, FM_SUSTAIN, FM_RELEASE, FM_PARAMS
};
enum { BL_FM_OPERATORS = 6, BL_FM_ENV_VALUES = BL_FM_OPERATORS * 2,
       BL_PATCH_VALUES = FM_PARAMS + BL_FM_ENV_VALUES,
       BL_PATCH_AUTO = 255u, BL_PATCH_DISK_FLAG = 0x80u };
typedef struct { uint8_t value[BL_PATCH_VALUES]; } bl_patch_t;
_Static_assert(sizeof(bl_patch_t) <= sizeof(((bl_pattern_t *)0)->slices), "instrument patch fits the disk settings");

enum { BL_KICK_SWEEP, BL_KICK_DRIVE };
enum { BL_MORPH_SUB };
enum { BL_TABLE_SCAN, BL_TABLE_TIME, BL_TABLE_PHASE };
enum { BL_ANALOG_RESONANCE, BL_ANALOG_FILTER_ENV, BL_ANALOG_SUB };
enum { BL_ORGAN_SUB, BL_ORGAN_PERCUSSION, BL_ORGAN_CLICK };
enum { BL_MODAL_MATERIAL, BL_MODAL_STRIKE, BL_MODAL_EXCITER };
enum { BL_TINES_PICKUP, BL_TINES_BELL, BL_TINES_SUSTAIN };
enum { BL_SAW_WIDTH, BL_SAW_STACK, BL_SAW_DRIFT };
enum { BL_PULSE_RATE, BL_PULSE_DEPTH, BL_PULSE_SUB };
enum { BL_PLUCK_PICK, BL_PLUCK_DAMP, BL_PLUCK_BODY };
enum { BL_GRAIN_SIZE, BL_GRAIN_DENSITY, BL_GRAIN_POSITION, BL_GRAIN_SAMPLE_MODE };

static inline unsigned bl_synth_extra_count(unsigned source)
{
    switch (source) {
    case BL_ANALOG: return 3;
    case BL_KICK: return 2;
    case BL_MORPH: return 1;
    case BL_WAVETABLE: return 3;
    case BL_ORGAN: return 3;
    case BL_MODAL: return 3;
    case BL_TINES: return 3;
    case BL_SUPERSAW: return 3;
    case BL_PULSE_STACK: return 3;
    case BL_PLUCK: return 3;
    case BL_GRAIN_CLOUD: return 3;
    default: return 0;
    }
}

static inline unsigned bl_patch_value_count(unsigned source)
{
    if (bl_source_is_fm(source))
        return BL_PATCH_VALUES;
    if (source == BL_GRAIN_CLOUD)
        return BL_GRAIN_SAMPLE_MODE + 1u;
    return bl_synth_extra_count(source);
}

typedef struct {
    uint32_t start;
    uint16_t duration;
    uint8_t track, pattern;
} bl_clip_t;

typedef struct {
    uint32_t magic;
    uint16_t bpm;
    uint8_t clip_count, reserved;
} bl_project_header_t;

typedef struct {
    uint16_t bpm;
    uint8_t clip_count, fixed_record_length;
    bl_pattern_t patterns[BL_TRACKS][BL_PATTERNS];
    bl_clip_t clips[BL_CLIPS];
} bl_project_t;

typedef struct {
    char tracks[BL_TRACKS][16];
    char patterns[BL_TRACKS][BL_PATTERNS][24];
} bl_labels_t;

typedef struct {
    uint8_t settings[44];
    uint32_t steps[BL_STEPS];
} bl_disk_pattern_t;

enum { BL_PRESET_NAME = 16, BL_USER_PRESETS = 16, BL_PROJECT_PRESETS = 14, BL_PROJECT_PRESET_BASE = 64 };
typedef struct {
    char name[BL_PRESET_NAME];
    uint8_t sound[44];
} bl_preset_t;

typedef struct {
    uint8_t track, slot, step, effect, a, b;
} bl_extra_fx_t;

typedef struct { uint8_t effect, amount, color; } bl_mix_fx_t;
typedef struct {
    uint8_t volume, pan;
    bl_mix_fx_t fx[BL_MIX_SLOTS];
} bl_mix_t;

typedef struct {
    uint16_t extra_count, reserved;
    bl_extra_fx_t extra[BL_EXTRA_FX];
    bl_mix_t mixer[BL_TRACKS];
} bl_disk_mix_t;

typedef struct { uint8_t value[3], bypass; } bl_mix_detail_t;
typedef struct {
    uint8_t track, slot, step, count;
    int8_t pitch[BL_CHORD_EXTRA];
} bl_chord_t;

typedef struct {
    /* Indexed by BL_* effect so pitch, envelope, timing and sample transforms can coexist. */
    bl_step_t effect[BL_EFFECTS];
    uint8_t aux[BL_EFFECTS];
    uint8_t sample_start, sample_end;
} bl_step_fx_t;

typedef struct { uint32_t offset, frames; } bl_sample_t;
typedef struct { uint32_t magic; bl_sample_t samples[BL_TRACKS]; } bl_bank_t;

_Static_assert(sizeof(bl_step_t) == 5, "step format");
_Static_assert(sizeof(bl_pattern_t) == 364, "pattern format");
_Static_assert(sizeof(bl_clip_t) == 8, "clip format");
_Static_assert(sizeof(bl_project_header_t) == 8, "project header format");
_Static_assert(sizeof(bl_disk_pattern_t) == 300, "compact pattern format");
_Static_assert(sizeof(bl_disk_mix_t) == 1076, "project FX format");
_Static_assert(sizeof(bl_chord_t) == 8, "chord format");
_Static_assert(BL_SYNTH_MOD == 16, "only the legacy effects fit in the compact step and voice bitset");
_Static_assert(sizeof(bl_bank_t) == 68, "bank format");
