/* Preset IDs in the factory list are project data. Append new factory sounds. */
enum { PRESET_CLOSED, PRESET_BROWSE, PRESET_SAVE };
enum { PRESET_FACTORY, PRESET_USER };
enum { PRESET_BANK_MAGIC = 0x31504c42u }; /* BLP1 */

static const struct {
    char name[BL_PRESET_NAME];
    uint8_t source, shape, tone, decay;
    struct { uint8_t parameter, value; } edits[8];
} bl_factory_presets[] = {
#define P(param, value) { (param) + 1, (value) }
    {"Rubber Bass", BL_FM, 0, 72, 25, {P(FM_RATIO_2, 28), P(FM_INDEX_1, 75), P(FM_PARAMS + 3, 29)}},
    {"Glass Bell", BL_FM_BELL, 10, 78, 53, {P(FM_COLOR_TIME, 7), P(FM_INDEX_2, 82), P(FM_PARAMS + 3, 69)}},
    {"Velvet Keys", BL_FM6, 13, 54, 58, {P(FM_ATTACK, 3), P(FM_BLEND, 50), P(FM_PARAMS + 7, 54)}},
    {"Acid Line", BL_ANALOG, 20, 41, 22, {P(BL_ANALOG_RESONANCE, 98), P(BL_ANALOG_FILTER_ENV, 85), P(BL_ANALOG_SUB, 36)}},
    {"Stereo Horizon", BL_SUPERSAW, 70, 55, 80, {P(BL_SAW_WIDTH, 115), P(BL_SAW_STACK, 107), P(BL_SAW_DRIFT, 45)}},
    {"PWM Strings", BL_PULSE_STACK, 49, 65, 74, {P(BL_PULSE_RATE, 50), P(BL_PULSE_DEPTH, 94), P(BL_PULSE_SUB, 22)}},
    {"Nylon Pluck", BL_PLUCK, 12, 88, 36, {P(BL_PLUCK_PICK, 71), P(BL_PLUCK_DAMP, 43), P(BL_PLUCK_BODY, 88)}},
    {"Muted String", BL_PLUCK, 48, 35, 19, {P(BL_PLUCK_PICK, 23), P(BL_PLUCK_DAMP, 97), P(BL_PLUCK_BODY, 49)}},
    {"Slow Granules", BL_GRAIN_CLOUD, 95, 61, 84, {P(BL_GRAIN_SIZE, 104), P(BL_GRAIN_DENSITY, 34), P(BL_GRAIN_POSITION, 42)}},
    {"Grain Shimmer", BL_GRAIN_CLOUD, 73, 98, 50, {P(BL_GRAIN_SIZE, 21), P(BL_GRAIN_DENSITY, 110), P(BL_GRAIN_POSITION, 85)}},
    {"Midnight Tines", BL_TINES, 63, 48, 65, {P(BL_TINES_PICKUP, 51), P(BL_TINES_BELL, 33), P(BL_TINES_SUSTAIN, 98)}},
    {"Bright Tines", BL_TINES, 32, 103, 47, {P(BL_TINES_PICKUP, 75), P(BL_TINES_BELL, 100), P(BL_TINES_SUSTAIN, 72)}},
    {"Drawbar Soul", BL_ORGAN, 61, 43, 27, {P(BL_ORGAN_SUB, 79), P(BL_ORGAN_PERCUSSION, 80), P(BL_ORGAN_CLICK, 40)}},
    {"Ceramic Bar", BL_MODAL, 38, 72, 36, {P(BL_MODAL_MATERIAL, 44), P(BL_MODAL_STRIKE, 95), P(BL_MODAL_EXCITER, 54)}},
    {"Moving Glass", BL_WAVETABLE, 93, 83, 72, {P(BL_TABLE_SCAN, 31), P(BL_TABLE_TIME, 97), P(BL_TABLE_PHASE, 25)}},
    {"Breath Pipe", BL_REED, 57, 63, 57, {{0}}},
    {"Soft Bow", BL_BOWED, 54, 33, 77, {{0}}},
    {"Studio Drums", BL_STUDIO_KIT, 64, 56, 42, {{0}}},
#undef P
};
enum { BL_FACTORY_PRESETS = sizeof bl_factory_presets / sizeof bl_factory_presets[0] };
_Static_assert(BL_FACTORY_PRESETS <= BL_PROJECT_PRESET_BASE, "factory preset IDs");
_Static_assert(sizeof(bl_preset_t) == 60, "preset file entry");
_Static_assert(sizeof(((bl_preset_t *)0)->sound) == sizeof(((bl_disk_pattern_t *)0)->settings), "preset pattern header");

static struct {
    uint32_t magic;
    bl_preset_t slots[BL_USER_PRESETS];
} user_presets;
_Static_assert(sizeof user_presets <= PLAT_STORE_MAX, "user preset bank capacity");

static bl_preset_t project_presets[BL_PROJECT_PRESETS];
static unsigned project_preset_count;

static int bl_preset_name_valid(const char name[BL_PRESET_NAME])
{
    for (unsigned i = 0; i < BL_PRESET_NAME; i++) {
        unsigned ch = (uint8_t)name[i];
        if (!ch)
            return i != 0;
        if (ch < 32 || ch > 126)
            return 0;
    }
    return 0;
}

static int bl_preset_valid(const bl_preset_t *preset)
{
    const uint8_t *sound = preset->sound;
    if (!bl_preset_name_valid(preset->name) || sound[0] >= BL_SOURCES || sound[1] >= BL_TRACKS ||
        sound[2] || sound[3] || sound[4] > 127 || sound[5] > 127 || sound[6] > 127 ||
        sound[7] > 127 || sound[9] > 127 || sound[10] > 127 || sound[11] > 127)
        return 0;
    if (sound[8] == BL_PATCH_DISK_FLAG) {
        unsigned controls = bl_patch_value_count(sound[0]);
        if (!controls)
            return 0;
        for (unsigned i = 0; i < controls; i++)
            if (sound[12 + i] > 127 && sound[12 + i] != BL_PATCH_AUTO)
                return 0;
        return 1;
    }
    return sound[8] <= BL_SLICES;
}

static void bl_load_user_presets(void)
{
    if (plat_store_size(OBJ_PRESET_BANK) != sizeof user_presets ||
        plat_store_load(OBJ_PRESET_BANK, &user_presets, sizeof user_presets) != sizeof user_presets ||
        user_presets.magic != PRESET_BANK_MAGIC) {
        memset(&user_presets, 0, sizeof user_presets);
        user_presets.magic = PRESET_BANK_MAGIC;
    }
    for (unsigned i = 0; i < BL_USER_PRESETS; i++)
        if (!bl_preset_valid(&user_presets.slots[i]))
            memset(&user_presets.slots[i], 0, sizeof user_presets.slots[i]);
}

static void bl_save_preset_sound(bl_preset_t *preset, const bl_pattern_t *p, const bl_patch_t *patch)
{
    memcpy(preset->sound, p, sizeof preset->sound);
    preset->sound[2] = preset->sound[3] = 0;
    unsigned controls = bl_patch_value_count(p->source);
    if (controls) {
        preset->sound[8] = BL_PATCH_DISK_FLAG;
        memset(preset->sound + 12, BL_PATCH_AUTO, sizeof p->slices);
        if (patch)
            memcpy(preset->sound + 12, patch->value, controls);
    } else {
        memset(preset->sound + 12 + 2u * p->slice_count, 0, sizeof p->slices - 2u * p->slice_count);
    }
}

static void bl_read_preset_sound(const bl_preset_t *preset, bl_pattern_t *sound, bl_patch_t *patch,
                                 unsigned length, unsigned sync)
{
    memcpy(sound, preset->sound, sizeof preset->sound);
    sound->length = (uint8_t)length;
    sound->sync = (uint8_t)sync;
    if (patch)
        memset(patch, BL_PATCH_AUTO, sizeof *patch);
    if (sound->slice_count == BL_PATCH_DISK_FLAG) {
        if (patch)
            memcpy(patch->value, preset->sound + 12, bl_patch_value_count(sound->source));
        sound->slice_count = 0;
        memset(sound->slices, 0, sizeof sound->slices);
    }
}

static void bl_factory_preset(unsigned index, bl_preset_t *preset)
{
    const bl_pattern_t sound = {
        .source = bl_factory_presets[index].source,
        .shape = bl_factory_presets[index].shape,
        .tone = bl_factory_presets[index].tone,
        .decay = bl_factory_presets[index].decay,
        .volume = 104, .pan = 64
    };
    bl_patch_t patch;
    memset(&patch, BL_PATCH_AUTO, sizeof patch);
    for (unsigned i = 0; i < sizeof bl_factory_presets[index].edits / sizeof bl_factory_presets[index].edits[0]; i++) {
        unsigned id = bl_factory_presets[index].edits[i].parameter;
        if (id)
            patch.value[id - 1u] = bl_factory_presets[index].edits[i].value;
    }
    memcpy(preset->name, bl_factory_presets[index].name, sizeof preset->name);
    bl_save_preset_sound(preset, &sound, &patch);
}

static const bl_preset_t *bl_browsed_preset(bl_preset_t *factory)
{
    unsigned index = bl_ui.preset_index;
    if (bl_ui.preset_bank == PRESET_USER)
        return user_presets.slots[index].name[0] ? &user_presets.slots[index] : 0;
    bl_factory_preset(index, factory);
    return factory;
}

static int bl_sparse_room(unsigned fx, unsigned presets)
{
    return presets <= BL_PROJECT_PRESETS && fx * sizeof(bl_extra_fx_t) + presets * sizeof(bl_preset_t) <=
           sizeof(((bl_disk_mix_t *)0)->extra);
}
