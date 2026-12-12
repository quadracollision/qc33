#include "project.h"
#include "voice.h"
#include "mixer.h"

enum { VIEW_TRACKS, VIEW_KEYS, VIEW_SONG, VIEW_FX, VIEW_SLICES, VIEW_MIX, VIEW_PARAMS, VIEW_PROJECT };
enum { PROJECT_SAVE, PROJECT_LOAD, PROJECT_NEW, PROJECT_ACTIONS };
enum { ORIGIN_SEQ, ORIGIN_PANEL, ORIGIN_MIDI };
enum { BL_NO_QUEUE = 254, BL_NO_SLOT = 255 };
enum { BL_SONG_BARS = 16, BL_SONG_PAGES = 16 };

/* Shared project and panel state. The modules below use the firmware's unity build. */

static bl_project_t project;
static bl_labels_t labels;
static bl_patch_t patches[BL_TRACKS][BL_PATTERNS] PLAT_POOL;
static bl_extra_fx_t extra_fx[BL_EXTRA_FX];
static uint16_t extra_count;
static bl_mix_t mixer[BL_TRACKS];
static bl_mix_detail_t mix_detail[BL_TRACKS][BL_MIX_SLOTS];
static bl_chord_t chords[BL_CHORD_STEPS];
static uint16_t chord_count;

static bl_voice_t voices[BL_VOICES];
static uint32_t song_end, tick_phase;
static volatile uint32_t tick;

static volatile uint8_t playing, transport_start, transport_song;
static volatile uint8_t current_slot[BL_TRACKS], queued_slot[BL_TRACKS];
static volatile int8_t play_step[BL_TRACKS];
static int8_t playing_clip[BL_TRACKS];
static volatile uint8_t bl_capture_running;

enum { BL_WAVE_COLUMNS = 112, BL_WAVE_FRAMES_PER_COLUMN = 32 };
static struct {
    int16_t low[BL_WAVE_COLUMNS], high[BL_WAVE_COLUMNS];
    float min, max;
    uint32_t voices;
    volatile uint32_t revision;
    uint8_t track, slot, step, source, count, phase;
} bl_wave;

static struct {
    uint32_t buttons, keys, fx_contacts, msg_until, record_keys, delete_until;
    uint32_t record_hold_keys, record_hold_start;
    uint16_t record_hold_rate, record_hold_preview;
    uint32_t note_preview_until;
    int8_t note_preview_pitch;
    uint8_t note_preview_source;
    bl_extra_fx_t note_entry;
    uint8_t view, track, page, step, record, dirty, song_length, song_bar, fx_page;
    uint8_t slice, redraw, fx_available, fx_focus, mix_available, mix_focus, slice_play, slice_end, slice_zoom, slice_range;
    uint8_t record_advance, mix_edit, mix_browse, mix_close_pending, mix_param, piano, fx_detail, note_first;
    uint8_t param_focus, param_menu, param_choice, param_edited, mix_edited, fx_edited, fx_param;
    uint8_t project_action, project_confirm;
    uint8_t preset_mode, preset_bank, preset_index, preset_cursor;
    uint8_t preset_confirm;
    char preset_name[BL_PRESET_NAME];
    uint16_t slice_position;
    uint8_t slot[BL_TRACKS], first_slot[BL_TRACKS], held_note[NKEYS], held_source[NKEYS];
    int8_t octave;
    int8_t kit_octave[BL_SOURCES - BL_STUDIO_KIT][NKEYS];
    uint8_t kit_last_key[BL_SOURCES - BL_STUDIO_KIT];
    char message[32];
} bl_ui;

#include "preset_store.inc"
#include "project_store.inc"
#include "pattern.inc"
#include "parameters.inc"
#include "drum_kits.inc"
#include "capture.inc"
#include "playback.inc"
#include "step_fx.inc"
#include "track_mixer.inc"
#include "slicer.inc"
#include "panel_input.inc"
#include "panel.inc"

void app_init(void)
{
    bl_mix_reset();
    memset(&bl_ui, 0, sizeof bl_ui);
    memset(&bl_wave, 0, sizeof bl_wave);
    master_smooth = 0.0f;
    limiter_gain = 1.0f;
    voice_budget = BL_VOICE_WORK;
    voice_recovery = 0;
    tick = tick_phase = playing = transport_start = transport_song = 0;
    for (uint32_t t = 0; t < BL_TRACKS; t++)
        play_step[t] = -1;
    bl_voice_init();
    if (!bl_load_project()) {
        bl_init_project();
        bl_reset_project_selection();
    }
    bl_load_bank();
    bl_load_user_presets();
    bl_capture_reset();
    bl_ui.song_length = 4;
    bl_ui.song_bar = BL_SONG_BARS;
    bl_ui.fx_available = BL_CUT;
    bl_ui.mix_available = BL_DELAY;
    bl_ui.slice_end = 1;
    upload_file = -1;
}

void app_frame(void)
{
    static int previous_play, previous_position, previous_message, previous_slot, previous_track_steps, previous_preview;
    static uint32_t previous_wave;
    bl_input();
    if (bl_capture_running && bl_capture.count == bl_capture.limit)
        bl_finish_capture();
    if (ann_on() && ann_where())
        ann_say(source_names[bl_selected_pattern()->source], 0, ANN_NOW);
    ann_tick(plat_ms());
    int position = bl_ui.view == VIEW_SONG ? bl_song_playhead_pixel(tick, bl_song_page_start(), playing && transport_song) :
                   play_step[bl_ui.track];
    int track_steps = 0;
    if ((bl_ui.view == VIEW_TRACKS || bl_ui.view == VIEW_MIX) && playing) {
        unsigned first = bl_track_page();
        for (unsigned i = 0; i < 3u && first + i < BL_TRACKS; i++)
            track_steps |= (play_step[first + i] + 1) << (i * 7u);
    }
    int message = (int32_t)(bl_ui.msg_until - plat_ms()) > 0;
    int slot = current_slot[bl_ui.track];
    int running = playing;
    int preview = (int32_t)(bl_ui.note_preview_until - plat_ms()) > 0;
    uint32_t wave = bl_ui.view == VIEW_SLICES ? bl_wave.revision : previous_wave;
    unsigned hold = bl_ui.record_hold_keys ? bl_recorded_hold(plat_ms()) : 0;
    if (bl_ui.redraw || running != previous_play || position != previous_position ||
        message != previous_message || slot != previous_slot || track_steps != previous_track_steps ||
        preview != previous_preview || wave != previous_wave || hold != bl_ui.record_hold_preview) {
        bl_ui.redraw = 0;
        previous_play = running;
        previous_position = position;
        previous_message = message;
        previous_slot = slot;
        previous_track_steps = track_steps;
        previous_preview = preview;
        previous_wave = wave;
        bl_ui.record_hold_preview = (uint16_t)hold;
        bl_draw();
    }
}

#ifdef PLAT_HOST
#include "host_checks.inc"
#endif
