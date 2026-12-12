/* Synth engine choices, parameter order and synth editor controls. */

static const char *const source_names[BL_SOURCES] = {
    "Sample", "FM 2-Op", "Analog", "Kick", "Snare", "Hat",
    "FM Stack", "FM Twin", "FM Feedback", "FM Bell", "FM Brass", "FM 6-Op", "FM Fold",
    "PWM", "Dual Saw", "Osc Sync", "Morph", "Phase Dist", "Ring Mod", "Wavefold",
    "Wavetable", "Additive", "Organ", "Pluck", "Modal", "Formant", "Noise",
    "Clap", "Rim", "Tom", "Cowbell", "Shaker", "Cymbal",
    "Supersaw", "Pulse Stack", "Bowed String", "Reed Pipe", "Grain Cloud",
    "VOSIM", "Chip", "Chaos PM", "Wave Terrain", "Electric Tines",
    "Studio Kit", "CR-78 Kit", "Club Kit", "Linn Kit", "Rhythm King", "505 Kit"
};

/* What each engine does with its compact shape and tone fields. */
static const char *const source_controls[BL_SOURCES][2] = {
    [BL_FM] = {"Auto ratio", "FM depth"},
    [BL_ANALOG] = {"Wave blend", "Cutoff"},
    [BL_KICK] = {"Pitch drop", "Click"},
    [BL_SNARE] = {"Body mode", "Noise mix"},
    [BL_HAT] = {"Filter trim", "Noise color"},
    [BL_FM_STACK] = {"Auto ratio", "FM depth"},
    [BL_FM_DUAL] = {"Auto detune", "FM depth"},
    [BL_FM_FEEDBACK] = {"Auto ratio", "FM depth"},
    [BL_FM_BELL] = {"Auto ratio", "Strike"},
    [BL_FM_BRASS] = {"Auto ratio", "FM depth"},
    [BL_FM6] = {"Auto ratios", "FM depth"},
    [BL_FM_FOLD] = {"Auto ratio", "Auto fold"},
    [BL_PWM] = {"PWM rate", "PWM depth"},
    [BL_DUAL_SAW] = {"Detune", "Cutoff"},
    [BL_SYNC] = {"Sync ratio", "Sweep"},
    [BL_MORPH] = {"Pulse width", "Wave morph"},
    [BL_PHASE_DIST] = {"Overtone", "Phase warp"},
    [BL_RING] = {"Mod ratio", "Ring mix"},
    [BL_WAVEFOLD] = {"Overtone", "Fold drive"},
    [BL_WAVETABLE] = {"Table mix", "Table position"},
    [BL_ADDITIVE] = {"2nd harmonic", "Upper harmonics"},
    [BL_ORGAN] = {"3rd harmonic", "Upper bars"},
    [BL_PLUCK] = {"Pick color", "String sustain"},
    [BL_MODAL] = {"Mode spacing", "Ring time"},
    [BL_FORMANT] = {"High formant", "Low formant"},
    [BL_NOISE] = {"Pitched mix", "Cutoff"},
    [BL_CLAP] = {"Burst spacing", "Noise color"},
    [BL_RIM] = {"Strike ratio", "Snap"},
    [BL_TOM] = {"Pitch drop", "Overtone"},
    [BL_COWBELL] = {"Interval", "Filter color"},
    [BL_SHAKER] = {"Shake spacing", "Noise color"},
    [BL_CYMBAL] = {"Metal ratio", "Noise mix"},
    [BL_SUPERSAW] = {"Detune", "Cutoff"},
    [BL_PULSE_STACK] = {"Detune", "Pulse width"},
    [BL_BOWED] = {"Bow friction", "Bow speed"},
    [BL_REED] = {"Reed opening", "Air pressure"},
    [BL_GRAIN_CLOUD] = {"Position scatter", "Texture"},
    [BL_VOSIM] = {"Pulse count", "Formant"},
    [BL_CHIP] = {"Wave steps", "Pulse mix"},
    [BL_CHAOS_PM] = {"Mod ratio", "Feedback"},
    [BL_WAVE_TERRAIN] = {"Axis ratio", "Fold mix"},
    [BL_TINES] = {"Tine decay", "Strike level"},
    [BL_STUDIO_KIT] = {"Punch", "Color"},
    [BL_ANALOG_KIT] = {"Punch", "Color"},
    [BL_CLUB_KIT] = {"Punch", "Color"},
    [BL_DUST_KIT] = {"Punch", "Color"},
    [BL_METAL_KIT] = {"Punch", "Color"},
    [BL_CHIP_KIT] = {"Punch", "Color"},
};
static const uint8_t source_menu[] = {
    BL_SAMPLE,
    BL_FM, BL_FM_STACK, BL_FM_DUAL, BL_FM_FEEDBACK, BL_FM_BELL, BL_FM_BRASS, BL_FM6, BL_FM_FOLD,
    BL_ANALOG, BL_PWM, BL_DUAL_SAW, BL_SYNC, BL_MORPH, BL_PHASE_DIST, BL_RING, BL_WAVEFOLD,
    BL_WAVETABLE, BL_ADDITIVE, BL_ORGAN, BL_PLUCK, BL_MODAL, BL_FORMANT, BL_NOISE,
    BL_SUPERSAW, BL_PULSE_STACK, BL_BOWED, BL_REED, BL_GRAIN_CLOUD,
    BL_VOSIM, BL_CHIP, BL_CHAOS_PM, BL_WAVE_TERRAIN, BL_TINES,
    BL_KICK, BL_SNARE, BL_HAT, BL_CLAP, BL_RIM, BL_TOM, BL_COWBELL, BL_SHAKER, BL_CYMBAL,
    BL_STUDIO_KIT, BL_ANALOG_KIT, BL_CLUB_KIT, BL_DUST_KIT, BL_METAL_KIT, BL_CHIP_KIT
};
static const uint8_t source_groups[] = {0, 1, 9, BL_SOURCES - 15, BL_SOURCES - 6};
_Static_assert(sizeof source_menu == BL_SOURCES, "source menu includes all instruments");

static unsigned bl_source_index(unsigned source)
{
    unsigned index = 0;
    while (source_menu[index] != source)
        index++;
    return index;
}

static uint8_t bl_source_move(unsigned source, int delta, int group)
{
    unsigned index = bl_source_index(source);
    if (group) {
        unsigned current = 0;
        unsigned last = sizeof source_groups / sizeof source_groups[0] - 1u;
        while (current < last && index >= source_groups[current + 1u])
            current++;
        return source_menu[source_groups[clamp((int)current + delta, 0, (int)last)]];
    }
    return source_menu[clamp((int)index + delta, 0, BL_SOURCES - 1)];
}

static const struct {
    uint8_t count, param[12];
} fm_layout[] = {
    {4, {FM_RATIO_1, FM_RATIO_2, FM_INDEX_1, FM_FEEDBACK}},
    {7, {FM_RATIO_1, FM_RATIO_2, FM_RATIO_3, FM_RATIO_4, FM_INDEX_1, FM_INDEX_2, FM_INDEX_3}},
    {7, {FM_RATIO_1, FM_RATIO_2, FM_RATIO_3, FM_RATIO_4, FM_INDEX_1, FM_INDEX_2, FM_BLEND}},
    {4, {FM_RATIO_1, FM_RATIO_2, FM_INDEX_1, FM_FEEDBACK}},
    {9, {FM_RATIO_1, FM_RATIO_2, FM_RATIO_3, FM_RATIO_4, FM_INDEX_1, FM_INDEX_2, FM_INDEX_3, FM_BLEND, FM_COLOR_TIME}},
    {6, {FM_RATIO_1, FM_RATIO_2, FM_RATIO_3, FM_INDEX_1, FM_INDEX_2, FM_COLOR_TIME}},
    {12, {FM_RATIO_1, FM_RATIO_2, FM_RATIO_3, FM_RATIO_4, FM_RATIO_5, FM_RATIO_6,
          FM_INDEX_1, FM_INDEX_2, FM_INDEX_3, FM_INDEX_4, FM_BLEND, FM_FEEDBACK}},
    {4, {FM_RATIO_1, FM_RATIO_2, FM_INDEX_1, FM_FOLD}}
};

enum { PARAM_SHAPE = FM_PARAMS, PARAM_TONE, PARAM_DECAY, PARAM_VOLUME, PARAM_PAN,
       PARAM_FADE_IN, PARAM_FADE_OUT, PARAM_ENGINE_FIRST,
       PARAM_KICK_SWEEP = PARAM_ENGINE_FIRST, PARAM_KICK_DRIVE, PARAM_MORPH_SUB,
       PARAM_TABLE_SCAN, PARAM_TABLE_TIME, PARAM_TABLE_PHASE,
       PARAM_ANALOG_RESONANCE, PARAM_ANALOG_FILTER_ENV, PARAM_ANALOG_SUB,
       PARAM_ORGAN_SUB, PARAM_ORGAN_PERCUSSION, PARAM_ORGAN_CLICK,
       PARAM_MODAL_MATERIAL, PARAM_MODAL_STRIKE, PARAM_MODAL_EXCITER,
       PARAM_TINES_PICKUP, PARAM_TINES_BELL, PARAM_TINES_SUSTAIN,
       PARAM_SAW_WIDTH, PARAM_SAW_STACK, PARAM_SAW_DRIFT,
       PARAM_PULSE_RATE, PARAM_PULSE_DEPTH, PARAM_PULSE_SUB,
       PARAM_PLUCK_PICK, PARAM_PLUCK_DAMP, PARAM_PLUCK_BODY,
       PARAM_GRAIN_SIZE, PARAM_GRAIN_DENSITY, PARAM_GRAIN_POSITION,
       PARAM_FM_OP_ENV, PARAM_NONE = PARAM_FM_OP_ENV + BL_FM_ENV_VALUES };
enum { PARAM_MENU_CLOSED, PARAM_MENU_ENGINE, PARAM_MENU_SAMPLE };
static unsigned bl_fm_model(unsigned source)
{
    return source == BL_FM ? 0 : source - BL_FM_STACK + 1u;
}

static unsigned bl_fm_operator_count(unsigned source)
{
    return fm_layout[bl_fm_model(source)].count;
}

static unsigned bl_fm_env_count(unsigned source)
{
    static const uint8_t operators[] = {2, 4, 4, 2, 4, 3, 6, 2};
    return 2u * operators[bl_fm_model(source)];
}

static unsigned bl_param_count(unsigned source)
{
    if (bl_source_is_fm(source))
        return bl_fm_operator_count(source) + 8u + bl_fm_env_count(source);
    return source == BL_SAMPLE ? 4u : 5u + bl_synth_extra_count(source);
}

static unsigned bl_extra_param_first(unsigned source)
{
    switch (source) {
    case BL_ANALOG: return PARAM_ANALOG_RESONANCE;
    case BL_KICK: return PARAM_KICK_SWEEP;
    case BL_MORPH: return PARAM_MORPH_SUB;
    case BL_ORGAN: return PARAM_ORGAN_SUB;
    case BL_MODAL: return PARAM_MODAL_MATERIAL;
    case BL_TINES: return PARAM_TINES_PICKUP;
    case BL_SUPERSAW: return PARAM_SAW_WIDTH;
    case BL_PULSE_STACK: return PARAM_PULSE_RATE;
    case BL_PLUCK: return PARAM_PLUCK_PICK;
    case BL_GRAIN_CLOUD: return PARAM_GRAIN_SIZE;
    default: return PARAM_TABLE_SCAN;
    }
}

static unsigned bl_patch_index(unsigned source, unsigned id)
{
    if (id < FM_PARAMS)
        return id;
    if (id >= PARAM_FM_OP_ENV)
        return FM_PARAMS + id - PARAM_FM_OP_ENV;
    return id - bl_extra_param_first(source);
}

/* PRESET shortcuts jump to sections within the same scrolling list. */
static unsigned bl_param_section(unsigned source, unsigned index)
{
    if (bl_source_is_fm(source)) {
        unsigned operators = bl_fm_operator_count(source);
        return index < operators ? 0 : index < operators + 4u ? 1 : index < operators + 8u ? 2 : 3;
    }
    return index >= 4u + bl_synth_extra_count(source);
}

static unsigned bl_param_id(unsigned source, unsigned index)
{
    static const uint8_t sample[] = {PARAM_VOLUME, PARAM_PAN, PARAM_FADE_IN, PARAM_FADE_OUT};
    static const uint8_t tone[] = {PARAM_SHAPE, PARAM_TONE, PARAM_DECAY, PARAM_VOLUME, PARAM_PAN};
    static const uint8_t fm[] = {PARAM_SHAPE, PARAM_TONE, PARAM_VOLUME, PARAM_PAN};
    if (index >= bl_param_count(source))
        return PARAM_NONE;
    if (source == BL_SAMPLE)
        return sample[index];
    if (bl_source_is_fm(source)) {
        unsigned model = bl_fm_model(source);
        unsigned operators = fm_layout[model].count;
        if (index < operators)
            return fm_layout[model].param[index];
        index -= operators;
        if (index < 4u)
            return FM_ATTACK + index;
        return index < 8u ? fm[index - 4u] : PARAM_FM_OP_ENV + index - 8u;
    }
    unsigned extra = bl_synth_extra_count(source);
    if (index < 3u)
        return tone[index];
    if (index < 3u + extra)
        return bl_extra_param_first(source) + index - 3u;
    return tone[index - extra];
}

static const char *bl_extra_param_name(unsigned source, unsigned index)
{
    static const char *const kick[] = {"Sweep time", "Body drive"};
    static const char *const table[] = {"Scan depth", "Scan time", "Phase offset"};
    static const char *const analog[] = {"Resonance", "Filter envelope", "Sub level"};
    static const char *const organ[] = {"Sub drawbar", "Percussion", "Key click"};
    static const char *const modal[] = {"Material", "Strike position", "Exciter"};
    static const char *const tines[] = {"Pickup drive", "Bell mix", "Tine sustain"};
    static const char *const saw[] = {"Stereo width", "Stack mix", "Pitch drift"};
    static const char *const pulse[] = {"PWM rate", "PWM depth", "Sub level"};
    static const char *const pluck[] = {"Pick position", "String damping", "Body resonance"};
    static const char *const grain[] = {"Grain size", "Grains per sec", "Position"};
    switch (source) {
    case BL_ANALOG: return analog[index];
    case BL_KICK: return kick[index];
    case BL_WAVETABLE: return table[index];
    case BL_ORGAN: return organ[index];
    case BL_MODAL: return modal[index];
    case BL_TINES: return tines[index];
    case BL_SUPERSAW: return saw[index];
    case BL_PULSE_STACK: return pulse[index];
    case BL_PLUCK: return pluck[index];
    case BL_GRAIN_CLOUD: return grain[index];
    default: return "Sub level";
    }
}

static uint8_t *bl_param_value(bl_pattern_t *p, unsigned id)
{
    switch (id) {
    case PARAM_SHAPE: return &p->shape;
    case PARAM_TONE: return &p->tone;
    case PARAM_DECAY: return &p->decay;
    case PARAM_VOLUME: return &p->volume;
    case PARAM_PAN: return &p->pan;
    case PARAM_FADE_IN: return &p->fade_in;
    case PARAM_FADE_OUT: return &p->fade_out;
    default: return 0;
    }
}

static int bl_synth_param_position(unsigned source, unsigned id)
{
    if (source != BL_SAMPLE)
        for (unsigned i = 0; i < bl_param_count(source); i++)
            if (bl_param_id(source, i) == id)
                return (int)i;
    return -1;
}

static int bl_ramp_target_allowed(unsigned source, unsigned id)
{
    if (bl_synth_param_position(source, id) < 0)
        return 0;
    if (id < FM_PARAMS)
        return id < FM_ATTACK || id == FM_SUSTAIN;
    if (id == PARAM_SHAPE)
        return !bl_source_is_fm(source) && source != BL_KICK;
    return id == PARAM_TONE || (id >= PARAM_ENGINE_FIRST && id < PARAM_FM_OP_ENV);
}

static unsigned bl_synth_param_raw(bl_pattern_t *p, const bl_patch_t *patch, unsigned id)
{
    if (id < FM_PARAMS) {
        if (patch && patch->value[id] != BL_PATCH_AUTO)
            return patch->value[id];
        float defaults[FM_PARAMS];
        bl_fm_defaults(p, defaults);
        return bl_fm_knob(id, defaults[id]);
    }
    if (id >= PARAM_ENGINE_FIRST) {
        unsigned index = bl_patch_index(p->source, id);
        if (id >= PARAM_FM_OP_ENV)
            return patch && patch->value[index] != BL_PATCH_AUTO ? patch->value[index] : 0;
        return !patch || patch->value[index] == BL_PATCH_AUTO ? bl_synth_default(p->source, index) : patch->value[index];
    }
    return *bl_param_value(p, id);
}

static unsigned bl_param_prefix(unsigned source)
{
    return source == BL_SAMPLE || source == BL_GRAIN_CLOUD ? 2 : 1;
}

static unsigned bl_param_first(unsigned source)
{
    unsigned prefix = bl_param_prefix(source);
    return bl_ui.param_focus > prefix ? bl_ui.param_focus - prefix : 0;
}

static int bl_set_source(bl_pattern_t *p, unsigned source)
{
    if (source == p->source)
        return 0;
    bl_ui.note_entry.effect = BL_NONE;
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    if (bl_source_is_kit(source) && !bl_source_is_kit(p->source)) {
        p->shape = 64;
        p->tone = 56;
        p->decay = 42;
    } else if (!bl_source_is_kit(source) && bl_source_is_kit(p->source))
        p->shape = 0;
    p->source = (uint8_t)source;
    memset(&patches[track][slot], BL_PATCH_AUTO, sizeof(bl_patch_t));
    bl_ui.param_focus = bl_ui.param_edited = 0;
    return 1;
}

static void bl_params_select(void)
{
    uint32_t lock = plat_lock();
    bl_pattern_t *p = bl_selected_pattern();
    if (bl_ui.param_menu) {
        if (!(bl_ui.buttons & (1u << B_GLO))) {
            if (bl_ui.param_menu == PARAM_MENU_ENGINE)
                bl_ui.dirty |= bl_set_source(p, source_menu[bl_ui.param_choice]);
            else if (p->source == BL_GRAIN_CLOUD) {
                bl_patch_t *patch = &patches[bl_ui.track][bl_ui.slot[bl_ui.track]];
                patch->value[BL_GRAIN_SAMPLE_MODE] = bl_ui.param_choice > 0;
                if (bl_ui.param_choice)
                    p->sample = bl_ui.param_choice - 1u;
                bl_ui.dirty = 1;
            } else if (p->sample != bl_ui.param_choice) {
                p->sample = bl_ui.param_choice;
                bl_ui.dirty = 1;
            }
        }
        bl_ui.param_menu = PARAM_MENU_CLOSED;
    } else if (!bl_ui.param_focus) {
        bl_ui.param_menu = PARAM_MENU_ENGINE;
        unsigned i = 0;
        while (source_menu[i] != p->source)
            i++;
        bl_ui.param_choice = (uint8_t)i;
    } else if (bl_param_prefix(p->source) == 2 && bl_ui.param_focus == 1) {
        bl_ui.param_menu = PARAM_MENU_SAMPLE;
        bl_ui.param_choice = p->sample;
        if (p->source == BL_GRAIN_CLOUD)
            bl_ui.param_choice = patches[bl_ui.track][bl_ui.slot[bl_ui.track]].value[BL_GRAIN_SAMPLE_MODE] == 1 ?
                                 p->sample + 1u : 0;
    }
    plat_unlock(lock);
}

static void bl_turn_params(bl_pattern_t *p, unsigned encoder, int delta)
{
    if (bl_ui.param_menu) {
        if (encoder == EN_SELECT) {
            int last = bl_ui.param_menu == PARAM_MENU_ENGINE ? BL_SOURCES - 1 :
                       p->source == BL_GRAIN_CLOUD ? BL_TRACKS : BL_TRACKS - 1;
            bl_ui.param_choice = (uint8_t)clamp(bl_ui.param_choice + delta, 0, last);
        }
        return;
    }
    if (encoder == EN_SELECT) {
        unsigned count = bl_param_prefix(p->source) + bl_param_count(p->source);
        bl_ui.param_focus = (uint8_t)clamp(bl_ui.param_focus + delta, 0, (int)count - 1);
        bl_ui.param_edited = 0;
    } else if (encoder == EN_PRESET) {
        int current = (int)bl_param_section(p->source, bl_param_first(p->source));
        int last = (int)bl_param_section(p->source, bl_param_count(p->source) - 1u);
        unsigned section = (unsigned)clamp(current + delta, 0, last);
        unsigned first = 0;
        while (bl_param_section(p->source, first) < section)
            first++;
        bl_ui.param_focus = (uint8_t)(bl_param_prefix(p->source) + first);
        bl_ui.param_edited = 0;
    } else if (encoder == EN_ALGO) {
        bl_ui.dirty |= bl_set_source(p, bl_source_move(p->source, delta, bl_ui.buttons & (1u << B_GLO)));
    } else if (encoder >= EN_K1 && encoder <= EN_K4) {
        unsigned knob = encoder - EN_K1;
        unsigned id = bl_param_id(p->source, bl_param_first(p->source) + knob);
        if (id == PARAM_NONE)
            return;
        int reset = bl_ui.buttons & (1u << B_GLO);
        if (id < FM_PARAMS || id >= PARAM_ENGINE_FIRST) {
            unsigned index = bl_patch_index(p->source, id);
            bl_patch_t *patch = &patches[bl_ui.track][bl_ui.slot[bl_ui.track]];
            patch->value[index] = reset ? BL_PATCH_AUTO :
                (uint8_t)clamp((int)bl_synth_param_raw(p, patch, id) + delta, 0, 127);
        } else {
            static const uint8_t defaults[] = {0, 56, 42, 104, 64, 0, 0};
            uint8_t *value = bl_param_value(p, id);
            *value = reset ? defaults[id - FM_PARAMS] : (uint8_t)clamp(*value + delta, 0, 127);
        }
        bl_ui.param_edited = (uint8_t)(knob + 1u);
        bl_ui.dirty = 1;
    }
}
