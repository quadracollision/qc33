/* Project serialization, legacy formats, sample banks and companion transfers. */

static const plat_file_t bl_legacy_project = {0x97000u, 0x9A000u, 0x3000u};
static const plat_file_t bl_files[] = {
    {0xE5000u, 0xF0000u, 0xB000u},
    {0x9D000u, 0xBC000u, 0x1F000u}
};
enum { FILE_PROJECT, FILE_BANK, FILE_COUNT };

static const uint8_t *upload_data;

static const bl_bank_t *sample_bank;
#include "factory_samples.inc"

static int upload_file = -1;
static uint32_t upload_size, upload_last;

static void bl_set_song_end(void);
static void bl_forget_capture(void);

enum {
    BL_LEGACY_RAW_BYTES = 12168, BL_LEGACY_COMPACT_BYTES = 11016, BL_LEGACY_MIX_BYTES = 12092,
    BL_FILE_SECTOR = 0x1000, BL_FILE_GUARD = 0xF00, BL_FILE_GAP = 8,
    BL_FILE_FIRST = BL_FILE_GUARD - PLAT_FILE_HEAD,
    BL_FILE_STRIDE = BL_FILE_SECTOR - BL_FILE_GAP,
    BL_PROJECT_BYTES = sizeof(bl_project_header_t) + BL_TRACKS * BL_PATTERNS * sizeof(bl_disk_pattern_t) +
                       BL_CLIPS * sizeof(bl_clip_t) + sizeof(bl_labels_t) + sizeof(bl_disk_mix_t) + sizeof mix_detail + 4 + sizeof chords,
    BL_PROJECT_FILE_BYTES = BL_PROJECT_BYTES + BL_FILE_GAP *
                            (1 + (BL_PROJECT_BYTES - BL_FILE_FIRST - 1) / BL_FILE_STRIDE)
};
_Static_assert(BL_PROJECT_FILE_BYTES <= 0xB000u - PLAT_FILE_HEAD, "project file capacity");

static bl_pattern_t bl_default_pattern(unsigned track)
{
    static const uint8_t sources[] = {BL_STUDIO_KIT, BL_ANALOG, BL_FM, BL_FM, BL_PWM, BL_SAMPLE, BL_SAMPLE, BL_WAVETABLE};
    return (bl_pattern_t){.source = sources[track], .sample = track == 6, .length = 16, .shape = !track ? 64 : 0,
                          .volume = 104, .pan = 64, .tone = 56, .decay = 42};
}

/* Keep the loader's update-record signature bytes erased in the extended flash window. */
static unsigned bl_file_offset(unsigned offset)
{
    return offset < BL_FILE_FIRST ? offset :
           offset + BL_FILE_GAP * (1 + (offset - BL_FILE_FIRST) / BL_FILE_STRIDE);
}

static unsigned bl_file_run(unsigned offset)
{
    return offset < BL_FILE_FIRST ? BL_FILE_FIRST - offset :
           BL_FILE_STRIDE - (offset - BL_FILE_FIRST) % BL_FILE_STRIDE;
}

static unsigned bl_storage_size(unsigned size)
{
    return bl_file_offset(size - 1u) + 1u;
}

static unsigned bl_legacy_size(unsigned stored)
{
    if (stored == bl_storage_size(BL_LEGACY_RAW_BYTES))
        return BL_LEGACY_RAW_BYTES;
    if (stored == bl_storage_size(BL_LEGACY_COMPACT_BYTES))
        return BL_LEGACY_COMPACT_BYTES;
    if (stored == bl_storage_size(BL_LEGACY_MIX_BYTES))
        return BL_LEGACY_MIX_BYTES;
    return 0;
}

static void bl_project_read(const uint8_t *data, int padded, unsigned offset, void *dst, unsigned size)
{
    uint8_t *out = dst;
    while (size) {
        unsigned n = padded ? bl_file_run(offset) : size;
        if (n > size)
            n = size;
        memcpy(out, data + (padded ? bl_file_offset(offset) : offset), n);
        offset += n;
        out += n;
        size -= n;
    }
}

static int bl_read_pattern(const uint8_t *data, int padded, int raw, int has_patch, unsigned n,
                           bl_pattern_t *out, bl_patch_t *patch)
{
    unsigned offset = sizeof(bl_project_header_t);
    if (raw) {
        bl_project_read(data, padded, offset + n * sizeof *out, out, sizeof *out);
        return 1;
    }
    bl_disk_pattern_t disk;
    bl_project_read(data, padded, offset + n * sizeof disk, &disk, sizeof disk);
    memcpy(out, disk.settings, sizeof disk.settings);
    if (has_patch && (out->slice_count & BL_PATCH_DISK_FLAG)) {
        unsigned count = bl_patch_value_count(out->source);
        if (out->slice_count != BL_PATCH_DISK_FLAG || !count)
            return 0;
        const uint8_t *values = disk.settings + 12;
        for (unsigned i = 0; i < count; i++)
            if (values[i] > 127 && values[i] != BL_PATCH_AUTO)
                return 0;
        if (patch)
            memcpy(patch->value, values, count);
        out->slice_count = 0;
        memset(out->slices, 0, sizeof out->slices);
    }
    for (unsigned i = 0; i < BL_STEPS; i++) {
        uint32_t v = disk.steps[i];
        out->steps[i] = (bl_step_t){
            (uint8_t)(v & 127u), (int8_t)((int)((v >> 7) & 127u) - 60),
            (uint8_t)((v >> 14) & 15u), (uint8_t)((v >> 18) & 127u), (uint8_t)(v >> 25)
        };
        if (!has_patch && out->steps[i].effect == BL_GATE)
            out->steps[i].b = 0;
    }
    return 1;
}

static int bl_pattern_valid(const bl_pattern_t *p)
{
    if (p->source >= BL_SOURCES || p->sample >= BL_TRACKS || !p->length || p->length > BL_STEPS ||
        p->sync > BL_STEPS || p->volume > 127 || p->pan > 127 || p->tone > 127 || p->decay > 127 ||
        p->slice_count > BL_SLICES || p->fade_in > 127 || p->fade_out > 127 || p->shape > 127)
        return 0;
    for (unsigned j = 1; j < p->slice_count; j++)
        if (p->slices[j - 1] >= p->slices[j])
            return 0;
    for (unsigned j = 0; j < BL_STEPS; j++) {
        const bl_step_t *step = &p->steps[j];
        if (step->velocity > 127 || step->pitch < -60 || step->pitch > 67 ||
            step->effect >= BL_SYNTH_MOD || step->a > 127 || step->b > 127)
            return 0;
    }
    return 1;
}

static void bl_init_project(void);

/* A zero flag keeps hold capture enabled in projects saved by earlier firmware. */
enum { BL_PROJECT_FIXED_RECORD_LENGTH = 1u };

/* V7 stores snapshots at the end of the fixed-size sparse record area. */
static uint8_t *bl_project_preset_tail(bl_disk_mix_t *mix, unsigned count)
{
    return (uint8_t *)mix->extra + sizeof mix->extra - count * sizeof(bl_preset_t);
}

static int bl_decode_project(const uint8_t *data, unsigned size, int padded, int load)
{
    bl_project_header_t h;
    if (!data || size < sizeof h)
        return 0;
    memcpy(&h, data, sizeof h);
    int has_ranges = h.magic == BL_PROJECT_V8;
    int has_presets = has_ranges || h.magic == BL_PROJECT_V7;
    int has_instruments = has_presets || h.magic == BL_PROJECT_V6;
    unsigned preset_count = has_presets ? h.reserved : 0;
    int has_patch = has_instruments || h.magic == BL_PROJECT_V5;
    int expanded = has_patch || h.magic == BL_PROJECT_V4, raw = h.magic == BL_PROJECT_MAGIC;
    int has_mix = expanded || h.magic == BL_PROJECT_V3;
    if (!((expanded && padded && size == BL_PROJECT_FILE_BYTES) || (raw && size == BL_LEGACY_RAW_BYTES) ||
          (h.magic == BL_PROJECT_V2 && size == BL_LEGACY_COMPACT_BYTES) ||
          (h.magic == BL_PROJECT_V3 && size == BL_LEGACY_MIX_BYTES)) ||
        h.bpm < 30 || h.bpm > 300 || h.clip_count > BL_CLIPS)
        return 0;
    unsigned slots = expanded ? BL_PATTERNS : BL_LEGACY_PATTERNS;
    unsigned clip_offset = sizeof h + BL_TRACKS * slots * (raw ? sizeof(bl_pattern_t) : sizeof(bl_disk_pattern_t));
    unsigned label_offset = clip_offset + sizeof project.clips;
    unsigned mix_offset = label_offset + sizeof labels.tracks + BL_TRACKS * slots * sizeof labels.patterns[0][0];
    unsigned chord_offset = mix_offset + sizeof(bl_disk_mix_t) + sizeof mix_detail;
    if (!load) {
        bl_pattern_t pattern;
        for (unsigned n = 0; n < BL_TRACKS * slots; n++) {
            if (!bl_read_pattern(data, padded, raw, has_patch, n, &pattern, 0) || !bl_pattern_valid(&pattern))
                return 0;
        }
        for (unsigned i = 0; i < h.clip_count; i++) {
            bl_clip_t c;
            bl_project_read(data, padded, clip_offset + i * sizeof c, &c, sizeof c);
            if (c.track >= BL_TRACKS || c.pattern >= slots || !c.duration || c.start > 0x00ffffffu)
                return 0;
        }
        if (has_mix) {
            bl_disk_mix_t ext;
            bl_project_read(data, padded, mix_offset, &ext, sizeof ext);
            if (!bl_sparse_room(ext.extra_count, preset_count))
                return 0;
            const uint8_t *presets = bl_project_preset_tail(&ext, preset_count);
            for (unsigned i = 0; i < preset_count; i++) {
                bl_preset_t preset;
                memcpy(&preset, presets + i * sizeof preset, sizeof preset);
                if (!bl_preset_valid(&preset))
                    return 0;
            }
            unsigned used_presets = 0;
            for (unsigned i = 0; i < ext.extra_count; i++) {
                const bl_extra_fx_t *e = &ext.extra[i];
                unsigned effect = e->effect & ~BL_FX_SPAN;
                if (e->track >= BL_TRACKS || e->slot >= slots || e->step >= BL_STEPS)
                    return 0;
                if (e->effect == BL_STEP_INSTRUMENT) {
                    if (!has_instruments || e->a >= BL_SOURCES || e->b >= BL_TRACKS)
                        return 0;
                } else if (e->effect == BL_STEP_PRESET) {
                    if (!has_presets || e->b)
                        return 0;
                    if (e->a >= BL_PROJECT_PRESET_BASE) {
                        unsigned index = e->a - BL_PROJECT_PRESET_BASE;
                        if (index >= preset_count)
                            return 0;
                        used_presets |= 1u << index;
                    } else if (e->a >= BL_FACTORY_PRESETS) {
                        return 0;
                    }
                } else if (e->effect == BL_STEP_SAMPLE_RANGE) {
                    if (!has_ranges || e->a >= e->b)
                        return 0;
                } else if (effect == BL_NONE || effect >= BL_EFFECTS || e->a > 127 || e->b > 127 ||
                    ((e->effect & BL_FX_SPAN) && (!e->a || e->a > BL_STEPS ||
                                                (e->b && !bl_fx_has_aux(effect)) ||
                                                (effect == BL_RATCHET && e->b > 2) ||
                                                (effect == BL_SYNTH_RAMP && e->b >= BL_STEPS))))
                    return 0;
                bl_read_pattern(data, padded, 0, has_patch, e->track * slots + e->slot, &pattern, 0);
                if (pattern.steps[e->step].effect == e->effect)
                    return 0;
                for (unsigned j = 0; j < i; j++) {
                    const bl_extra_fx_t *prior = &ext.extra[j];
                    if (prior->track == e->track && prior->slot == e->slot && prior->step == e->step &&
                        (prior->effect == e->effect ||
                         (prior->effect == BL_STEP_INSTRUMENT && e->effect == BL_STEP_PRESET) ||
                         (prior->effect == BL_STEP_PRESET && e->effect == BL_STEP_INSTRUMENT)))
                        return 0;
                }
            }
            if (used_presets != (1u << preset_count) - 1u)
                return 0;
            for (unsigned t = 0; t < BL_TRACKS; t++) {
                const bl_mix_t *m = &ext.mixer[t];
                if (m->volume > 127 || m->pan > 127)
                    return 0;
                for (unsigned i = 0; i < BL_MIX_SLOTS; i++)
                    if (m->fx[i].effect >= BL_MIX_EFFECTS || m->fx[i].amount > 127 || m->fx[i].color > 127)
                        return 0;
            }
            if (expanded) {
                bl_mix_detail_t details[BL_TRACKS][BL_MIX_SLOTS];
                bl_project_read(data, 1, mix_offset + sizeof ext, details, sizeof details);
                for (unsigned t = 0; t < BL_TRACKS; t++)
                    for (unsigned i = 0; i < BL_MIX_SLOTS; i++) {
                        const bl_mix_detail_t *detail = &details[t][i];
                        if (detail->value[0] > 127 || detail->value[1] > 127 || detail->value[2] > 127 || detail->bypass > 1)
                            return 0;
                    }
            }
        }
        if (expanded) {
            uint16_t count;
            bl_project_read(data, 1, chord_offset, &count, sizeof count);
            if (count > BL_CHORD_STEPS)
                return 0;
            for (unsigned i = 0; i < count; i++) {
                bl_chord_t chord;
                bl_project_read(data, 1, chord_offset + 4 + i * sizeof chord, &chord, sizeof chord);
                if (chord.track >= BL_TRACKS || chord.slot >= BL_PATTERNS || chord.step >= BL_STEPS ||
                    !chord.count || chord.count > BL_CHORD_EXTRA)
                    return 0;
                for (unsigned n = 0; n < chord.count; n++)
                    if (chord.pitch[n] < -60 || chord.pitch[n] > 67)
                        return 0;
            }
        }
        return 1;
    }

    bl_init_project();
    project.bpm = h.bpm;
    project.clip_count = h.clip_count;
    bl_project_read(data, padded, clip_offset, project.clips, sizeof project.clips);
    if (!raw)
        bl_project_read(data, padded, label_offset, labels.tracks, sizeof labels.tracks);
    label_offset += sizeof labels.tracks;
    for (unsigned t = 0; t < BL_TRACKS; t++) {
        labels.tracks[t][sizeof labels.tracks[t] - 1u] = 0;
        for (unsigned i = 0; i < slots; i++) {
            bl_read_pattern(data, padded, raw, has_patch, t * slots + i, &project.patterns[t][i], &patches[t][i]);
            if (!raw) {
                bl_project_read(data, padded, label_offset, labels.patterns[t][i], sizeof labels.patterns[t][i]);
                labels.patterns[t][i][sizeof labels.patterns[t][i] - 1u] = 0;
                label_offset += sizeof labels.patterns[t][i];
            }
        }
    }
    if (has_mix) {
        bl_disk_mix_t ext;
        bl_project_read(data, padded, mix_offset, &ext, sizeof ext);
        extra_count = ext.extra_count;
        if (expanded)
            project.fixed_record_length = (ext.reserved & BL_PROJECT_FIXED_RECORD_LENGTH) != 0;
        memcpy(extra_fx, ext.extra, extra_count * sizeof extra_fx[0]);
        project_preset_count = preset_count;
        memcpy(project_presets, bl_project_preset_tail(&ext, preset_count), preset_count * sizeof project_presets[0]);
        if (!has_patch)
            for (unsigned i = 0; i < extra_count; i++)
                if (extra_fx[i].effect == BL_GATE)
                    extra_fx[i].b = 0;
        memcpy(mixer, ext.mixer, sizeof mixer);
        if (expanded) {
            bl_project_read(data, 1, mix_offset + sizeof ext, mix_detail, sizeof mix_detail);
        } else {
            for (unsigned t = 0; t < BL_TRACKS; t++)
                for (unsigned i = 0; i < BL_MIX_SLOTS; i++) {
                    mix_detail[t][i] = bl_mix_default(mixer[t].fx[i].effect);
                    mix_detail[t][i].bypass = mixer[t].fx[i].effect && !mixer[t].fx[i].amount;
                }
        }
    }
    if (expanded) {
        bl_project_read(data, 1, chord_offset, &chord_count, sizeof chord_count);
        bl_project_read(data, 1, chord_offset + 4, chords, chord_count * sizeof chords[0]);
    }
    return 1;
}

static int bl_bank_valid(const bl_bank_t *bank, uint32_t size)
{
    if (size < sizeof *bank || (bank->magic != BL_BANK_MAGIC && bank->magic != BL_BANK_MULAW))
        return 0;
    uint32_t stride = bank->magic == BL_BANK_MULAW ? 1u : 2u;
    uint32_t end = sizeof *bank;
    for (uint32_t i = 0; i < BL_TRACKS; i++) {
        const bl_sample_t *s = &bank->samples[i];
        if (!s->frames) {
            if (s->offset)
                return 0;
            continue;
        }
        if (s->offset != end || s->frames > (size - end) / stride)
            return 0;
        end += stride * s->frames;
    }
    return end == size;
}

static void bl_init_project(void)
{
    memset(&project, 0, sizeof project);
    memset(&labels, 0, sizeof labels);
    memset(patches, BL_PATCH_AUTO, sizeof patches);
    memcpy(labels.tracks[0], "Drums", 6);
    memcpy(labels.tracks[1], "Bass", 5);
    memcpy(labels.tracks[2], "Leads", 6);
    project.bpm = 120;
    project.fixed_record_length = 1;
    extra_count = chord_count = 0;
    project_preset_count = 0;
    bl_ui.record_keys = 0;
    memset(chords, 0, sizeof chords);
    memset(mix_detail, 0, sizeof mix_detail);
    for (unsigned t = 0; t < BL_TRACKS; t++) {
        mixer[t] = (bl_mix_t){.volume = 127, .pan = 64};
        for (unsigned i = 0; i < BL_PATTERNS; i++)
            project.patterns[t][i] = bl_default_pattern(t);
    }
}

static void bl_reset_project_selection(void)
{
    bl_set_song_end();
    bl_ui.note_entry.effect = BL_NONE;
    bl_ui.dirty = 0;
    bl_ui.step = bl_ui.page = bl_ui.piano = bl_ui.note_first = 0;
    bl_ui.param_focus = bl_ui.param_menu = bl_ui.param_edited = bl_ui.mix_edited = 0;
    bl_ui.fx_param = bl_ui.fx_edited = 0;
    bl_ui.preset_mode = PRESET_CLOSED;
    memset(bl_ui.kit_octave, 0, sizeof bl_ui.kit_octave);
    memset(bl_ui.kit_last_key, 0, sizeof bl_ui.kit_last_key);
    memset(bl_ui.slot, 0, sizeof bl_ui.slot);
    memset(bl_ui.first_slot, 0, sizeof bl_ui.first_slot);
    memset((void *)current_slot, BL_NO_SLOT, sizeof current_slot);
    memset((void *)queued_slot, BL_NO_QUEUE, sizeof queued_slot);
}

static int bl_load_project(void)
{
    const plat_file_t *file = &bl_files[FILE_PROJECT];
    int size = plat_file_size(file);
    if (size < 0) {
        file = &bl_legacy_project;
        size = plat_file_size(file);
    }
    const uint8_t *data = plat_file_data(file);
    int padded = file != &bl_legacy_project;
    unsigned legacy = padded && size > 0 ? bl_legacy_size((unsigned)size) : 0;
    if (legacy)
        size = (int)legacy;
    if (size <= 0 || !bl_decode_project(data, (unsigned)size, padded, 0))
        return 0;
    uint32_t lock = plat_lock();
    bl_decode_project(data, (unsigned)size, padded, 1);
    bl_reset_project_selection();
    plat_unlock(lock);
    return 1;
}

static void bl_load_bank(void)
{
    int size = plat_file_size(&bl_files[FILE_BANK]);
    const bl_bank_t *bank = (const bl_bank_t *)plat_file_data(&bl_files[FILE_BANK]);
    sample_bank = size > 0 && bank && bl_bank_valid(bank, (uint32_t)size) ? bank : 0;
}

static const void *bl_pcm(uint8_t sample, uint32_t *frames)
{
    *frames = 0;
    if (sample_bank) {
        const bl_sample_t *s = &sample_bank->samples[sample];
        *frames = s->frames;
        if (*frames)
            return (const uint8_t *)sample_bank + s->offset;
    } else if (sample < 2) {
        *frames = BL_FACTORY_FRAMES;
        return factory_samples[sample];
    }
    return 0;
}

static int bl_samples_are_mulaw(void)
{
    return !sample_bank || sample_bank->magic == BL_BANK_MULAW;
}

static const plat_file_t *bl_read_file(unsigned i)
{
    if (i == FILE_PROJECT && plat_file_size(&bl_files[i]) < 0)
        return &bl_legacy_project;
    return &bl_files[i];
}

int app_file(uint32_t i, plat_file_info_t *info)
{
    if (i >= FILE_COUNT)
        return -1;
    int size = plat_file_size(bl_read_file(i));
    if (i == FILE_PROJECT && size > 0) {
        unsigned legacy = bl_legacy_size((unsigned)size);
        if (legacy)
            size = (int)legacy;
    }
    *info = (plat_file_info_t){
        i == FILE_PROJECT ? "project.bl1" : "samples.blk",
        i == FILE_PROJECT ? PLAT_FK_PROJECT : PLAT_FK_BANK,
        PLAT_FF_READ | PLAT_FF_WRITE,
        size < 0 ? 0u : (uint32_t)size,
        i == FILE_PROJECT ? BL_PROJECT_FILE_BYTES : bl_files[i].n - PLAT_FILE_HEAD
    };
    return 0;
}

int app_file_read(uint32_t i, uint32_t off, void *dst, uint32_t n)
{
    if (i >= FILE_COUNT)
        return -1;
    const plat_file_t *file = bl_read_file(i);
    int size = file == &bl_files[FILE_PROJECT] ? plat_file_size(file) : -1;
    unsigned legacy = size > 0 ? bl_legacy_size((unsigned)size) : 0;
    if (!legacy)
        return plat_file_read(file, off, dst, n);
    const uint8_t *data = plat_file_data(file);
    if (!data || off > legacy || n > legacy - off)
        return -1;
    bl_project_read(data, 1, off, dst, n);
    return 0;
}

int app_file_busy(void) { return playing || bl_capture_running; }

int app_file_begin(uint32_t i, uint32_t size)
{
    if (bl_capture_running)
        return -1;
    upload_file = -1;
    if (i >= FILE_COUNT || (i == FILE_PROJECT && size != BL_PROJECT_FILE_BYTES &&
                           size != BL_LEGACY_RAW_BYTES && size != BL_LEGACY_COMPACT_BYTES && size != BL_LEGACY_MIX_BYTES) ||
        (i == FILE_BANK && size < sizeof(bl_bank_t)))
        return -1;
    const plat_file_t *file = &bl_files[i];
    const uint8_t *a = plat_data(file->a + PLAT_FILE_HEAD);
    /* plat_file_begin writes to the slot opposite the current copy, or A on the first write. */
    upload_data = plat_file_data(file) == a ? plat_data(file->b + PLAT_FILE_HEAD) : a;
    unsigned stored = i == FILE_PROJECT && size != BL_PROJECT_FILE_BYTES ? bl_storage_size(size) : size;
    if (!upload_data || plat_file_begin(file, stored))
        return -1;
    upload_size = size;
    upload_file = (int)i;
    upload_last = plat_ms();
    return 0;
}

int app_file_write(uint32_t i, uint32_t off, const void *src, uint32_t n)
{
    if ((int)i != upload_file || off > upload_size || n > upload_size - off)
        return -1;
    upload_last = plat_ms();
    const uint8_t *bytes = src;
    if (i == FILE_PROJECT && upload_size != BL_PROJECT_FILE_BYTES) {
        while (n) {
            unsigned take = bl_file_run(off);
            if (take > n)
                take = n;
            if (plat_file_write(&bl_files[i], bl_file_offset(off), bytes, take))
                return -1;
            off += take;
            bytes += take;
            n -= take;
        }
        return 0;
    }
    if (i == FILE_PROJECT) {
        for (unsigned j = 0; j < n; j++) {
            unsigned sector_pos = (PLAT_FILE_HEAD + off + j) % BL_FILE_SECTOR;
            if (sector_pos >= BL_FILE_GUARD && sector_pos < BL_FILE_GUARD + BL_FILE_GAP && bytes[j] != 0xffu)
                return -1;
        }
    }
    return plat_file_write(&bl_files[i], off, src, n);
}

static uint32_t bl_crc_add(uint32_t crc, const uint8_t *p, unsigned size);

int app_file_commit(uint32_t i, uint32_t size, uint32_t crc)
{
    if ((int)i != upload_file || size != upload_size)
        return -1;
    upload_file = -1;
    unsigned stored = size;
    if (i == FILE_PROJECT && size != BL_PROJECT_FILE_BYTES) {
        uint32_t legacy_crc = 0xffffffffu;
        for (unsigned off = 0; off < size;) {
            unsigned n = bl_file_run(off);
            if (n > size - off)
                n = size - off;
            legacy_crc = bl_crc_add(legacy_crc, upload_data + bl_file_offset(off), n);
            off += n;
        }
        if (~legacy_crc != crc)
            return -1;
        stored = bl_storage_size(size);
        crc = ~bl_crc_add(0xffffffffu, upload_data, stored);
    }
    if ((i == FILE_PROJECT && !bl_decode_project(upload_data, size, 1, 0)) ||
        (i == FILE_BANK && !bl_bank_valid((const bl_bank_t *)upload_data, size)) ||
        plat_file_commit(&bl_files[i], stored, crc))
        return -1;
    app_panic();
    uint32_t lock = plat_lock();
    if (i == FILE_PROJECT) {
        bl_decode_project(upload_data, size, 1, 1);
        bl_reset_project_selection();
        bl_mix_reset();
    } else {
        sample_bank = (const bl_bank_t *)plat_file_data(&bl_files[FILE_BANK]);
        bl_forget_capture();
    }
    plat_unlock(lock);
    app_say(i == FILE_PROJECT ? "PROJECT" : "SAMPLES", "IMPORTED");
    return 0;
}

int app_file_delete(uint32_t i) { (void)i; return -1; }

static uint32_t bl_crc_add(uint32_t crc, const uint8_t *p, unsigned size)
{
    while (size--) {
        crc ^= *p++;
        for (unsigned bit = 0; bit < 8; bit++)
            crc = crc >> 1 ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return crc;
}

typedef struct {
    unsigned logical, physical;
    uint32_t crc;
    int failed;
} bl_writer_t;

static void bl_write_project(bl_writer_t *w, const void *src, unsigned size)
{
    static const uint8_t guard[BL_FILE_GAP] = {255, 255, 255, 255, 255, 255, 255, 255};
    const uint8_t *p = src;
    while (size && !w->failed) {
        unsigned at = bl_file_offset(w->logical);
        if (at != w->physical)
            w->crc = bl_crc_add(w->crc, guard, sizeof guard);
        unsigned n = bl_file_run(w->logical);
        if (n > size)
            n = size;
        w->failed = plat_file_write(&bl_files[FILE_PROJECT], at, p, n);
        w->crc = bl_crc_add(w->crc, p, n);
        w->logical += n;
        w->physical = at + n;
        p += n;
        size -= n;
    }
}

static int bl_save(void)
{
    if (playing || (upload_file >= 0 && plat_ms() - upload_last < 10000u))
        return -1;
    upload_file = -1;
    const plat_file_t *file = &bl_files[FILE_PROJECT];
    if (plat_file_begin(file, BL_PROJECT_FILE_BYTES))
        return -1;
    bl_writer_t writer = {.crc = 0xffffffffu};
    uint32_t version = BL_PROJECT_V5;
    for (unsigned i = 0; i < extra_count; i++) {
        if (extra_fx[i].effect == BL_STEP_SAMPLE_RANGE) {
            version = BL_PROJECT_V8;
            break;
        }
        if (extra_fx[i].effect == BL_STEP_PRESET)
            version = BL_PROJECT_V7;
        if (extra_fx[i].effect == BL_STEP_INSTRUMENT && version < BL_PROJECT_V6)
            version = BL_PROJECT_V6;
    }
    bl_project_header_t h = {version, project.bpm, project.clip_count, (uint8_t)project_preset_count};
    bl_write_project(&writer, &h, sizeof h);
    for (unsigned t = 0; t < BL_TRACKS; t++) {
        for (unsigned i = 0; i < BL_PATTERNS; i++) {
            const bl_pattern_t *pattern = &project.patterns[t][i];
            bl_disk_pattern_t disk;
            memcpy(disk.settings, pattern, sizeof disk.settings);
            const bl_patch_t *patch = &patches[t][i];
            int customized = 0;
            unsigned controls = bl_patch_value_count(pattern->source);
            for (unsigned j = 0; j < controls; j++)
                customized |= patch->value[j] != BL_PATCH_AUTO;
            if (customized) {
                disk.settings[8] = BL_PATCH_DISK_FLAG;
                memset(disk.settings + 12, 0, sizeof pattern->slices);
                memcpy(disk.settings + 12, patch->value, controls);
            }
            for (unsigned j = 0; j < BL_STEPS; j++) {
                const bl_step_t *s = &pattern->steps[j];
                disk.steps[j] = s->velocity | ((uint32_t)(s->pitch + 60) << 7) |
                                ((uint32_t)s->effect << 14) | ((uint32_t)s->a << 18) | ((uint32_t)s->b << 25);
            }
            bl_write_project(&writer, &disk, sizeof disk);
        }
    }
    bl_write_project(&writer, project.clips, sizeof project.clips);
    bl_write_project(&writer, &labels, sizeof labels);
    bl_disk_mix_t ext = {
        .extra_count = extra_count,
        .reserved = project.fixed_record_length ? BL_PROJECT_FIXED_RECORD_LENGTH : 0,
    };
    memcpy(ext.extra, extra_fx, extra_count * sizeof extra_fx[0]);
    memcpy(bl_project_preset_tail(&ext, project_preset_count), project_presets,
           project_preset_count * sizeof project_presets[0]);
    memcpy(ext.mixer, mixer, sizeof mixer);
    bl_write_project(&writer, &ext, sizeof ext);
    bl_write_project(&writer, mix_detail, sizeof mix_detail);
    uint16_t chord_header[2] = {chord_count, 0};
    bl_write_project(&writer, chord_header, sizeof chord_header);
    bl_write_project(&writer, chords, sizeof chords);
    if (writer.failed || writer.physical != BL_PROJECT_FILE_BYTES ||
        plat_file_commit(file, writer.physical, ~writer.crc))
        return -1;
    bl_ui.dirty = 0;
    return 0;
}
