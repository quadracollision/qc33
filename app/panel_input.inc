/* Panel event dispatch, view navigation and note entry. */

static const uint8_t step_keys[16] = PLAT_WHITE_KEYS;

static void bl_scroll_notes(void)
{
    unsigned row = bl_ui.step / 4u;
    unsigned first = bl_ui.note_first / 4u;
    unsigned last = (bl_selected_pattern()->length - 1u) / 4u;
    unsigned last_start = last >= 3u ? last - 3u : 0u;
    if (first > last_start)
        first = last_start;
    if (row < first)
        first = row;
    else if (row >= first + 4u)
        first = row - 3u;
    bl_ui.note_first = (uint8_t)(first * 4u);
}

static void bl_open_view(uint8_t view)
{
    if (view != bl_ui.view) {
        bl_ui.preset_mode = PRESET_CLOSED;
        bl_capture.menu = 0;
        bl_ui.page = view == VIEW_SONG ? 0 : bl_ui.step / 16u;
        bl_ui.view = view;
        bl_ui.note_preview_until = 0;
        bl_ui.record_keys = 0;
        bl_ui.piano = 0;
        bl_ui.slice_range = 0;
        bl_ui.param_focus = bl_ui.param_menu = bl_ui.param_edited = bl_ui.mix_edited = 0;
        bl_ui.mix_close_pending = 0;
        bl_ui.fx_detail = bl_ui.fx_param = bl_ui.fx_edited = 0;
        if (view == VIEW_MIX)
            bl_ui.mix_edit = bl_ui.mix_browse = bl_ui.mix_param = 0;
        if (view == VIEW_SONG)
            bl_ui.song_bar = BL_SONG_BARS;
        if (view == VIEW_KEYS)
            bl_scroll_notes();
    }
}

static void bl_update_selection(void)
{
    const bl_pattern_t *p = bl_selected_pattern();
    if (p->source != BL_SAMPLE)
        bl_ui.fx_page = 0;
    if (bl_ui.view == VIEW_FX || bl_ui.view == VIEW_SLICES)
        bl_ui.page = (uint8_t)clamp(bl_ui.page, 0, (p->length - 1) / 16);
    if (bl_ui.step >= p->length)
        bl_ui.step = (uint8_t)(p->length - 1u);
    if (bl_ui.view == VIEW_KEYS)
        bl_scroll_notes();
}

static void bl_focus_slot(unsigned track, unsigned slot)
{
    if (track != bl_ui.track || slot != bl_ui.slot[track]) {
        bl_ui.step = 0;
        bl_ui.note_first = 0;
        bl_mix_focus_slot(track, bl_ui.mix_focus);
        bl_ui.record_keys = 0;
        bl_ui.note_entry.effect = BL_NONE;
        if (bl_ui.view == VIEW_FX || bl_ui.view == VIEW_SLICES)
            bl_ui.page = 0;
    }
    bl_ui.track = (uint8_t)track;
    bl_ui.slot[track] = (uint8_t)slot;
    unsigned first = bl_ui.first_slot[track];
    if (slot < first)
        bl_ui.first_slot[track] = (uint8_t)slot;
    else if (slot >= first + BL_VISIBLE_PATTERNS)
        bl_ui.first_slot[track] = (uint8_t)(slot - BL_VISIBLE_PATTERNS + 1u);
    bl_update_selection();
}

static unsigned bl_track_page(void)
{
    return (bl_ui.track / 3u) * 3u;
}

static void bl_save_current_project(void)
{
    app_say(playing ? "STOP TO SAVE" : bl_save() ? "SAVE FAILED" : "PROJECT SAVED", "");
}

static void bl_start_capture(void)
{
    if (playing || (upload_file >= 0 && plat_ms() - upload_last < 10000u)) {
        app_say("STOP PLAYBACK OR TRANSFER", "");
        return;
    }
    upload_file = -1;
    bl_bank_t bank;
    unsigned stride;
    if (!bl_capture_layout(&bank, &stride)) {
        app_say("SAMPLE BANK FULL", "");
        return;
    }
    if (!bl_capture.usb) {
        bl_open_view(VIEW_KEYS);
        bl_ui.piano = 1;
        bl_ui.record = 0;
    }
    uint32_t lock = plat_lock();
    bl_capture.count = bl_capture.group = 0;
    bl_capture.sum = bl_capture.signal = bl_capture.predictor = bl_capture.index = 0;
    plat_usb_audio_route(bl_capture.usb);
    bl_capture_running = 1;
    plat_unlock(lock);
    app_say("RECORDING", "");
}

static void bl_close_capture(void)
{
    uint32_t lock = plat_lock();
    bl_capture_running = 0;
    plat_usb_audio_route(0);
    plat_unlock(lock);
    bl_open_view(VIEW_SLICES);
    bl_capture.menu = 1;
}

static void bl_finish_capture(void)
{
    bl_close_capture();
    if (!bl_capture.signal) {
        app_say("NO AUDIO CAPTURED", "");
    } else if (bl_capture_save()) {
        bl_capture.last_sample = bl_capture.slot + 1u;
        app_say("SAMPLE RECORDED", "");
    } else {
        app_say("COULD NOT SAVE SAMPLE", "");
    }
}

static void bl_use_captured_sample(void)
{
    uint32_t frames;
    if (!bl_capture.last_sample || !bl_pcm(bl_capture.last_sample - 1u, &frames))
        return;
    uint32_t lock = plat_lock();
    bl_pattern_t *p = bl_selected_pattern();
    bl_set_source(p, BL_SAMPLE);
    p->sample = bl_capture.last_sample - 1u;
    bl_ui.slice = bl_ui.slice_position = 0;
    bl_ui.slice_play = 1;
    bl_ui.dirty = 1;
    bl_capture.menu = 0;
    plat_unlock(lock);
}

static void bl_place_captured_sample(void)
{
    unsigned sample = bl_capture.last_sample;
    uint32_t frames;
    if (!sample || !bl_pcm((uint8_t)(sample - 1u), &frames))
        return;
    unsigned track = bl_ui.track, slot = bl_ui.slot[track], index = bl_ui.step;
    uint32_t lock = plat_lock();
    int placed = bl_write_step_instrument(track, slot, index, BL_STEP_INSTRUMENT, BL_SAMPLE, sample - 1u);
    if (placed) {
        bl_step_t *step = &bl_selected_pattern()->steps[index];
        if (!step->velocity) {
            step->velocity = 110;
            step->pitch = 0;
            bl_chord_t *chord = bl_step_chord(track, slot, index);
            if (chord)
                *chord = chords[--chord_count];
        }
        bl_ui.dirty = 1;
    }
    plat_unlock(lock);
    app_say(placed ? "TAKE PLACED ON STEP" : "STEP INSTRUMENT LIST FULL", "");
}

static void bl_audition_captured_sample(void)
{
    if (!bl_capture.last_sample)
        return;
    const bl_pattern_t sound = {.source = BL_SAMPLE, .sample = bl_capture.last_sample - 1u, .volume = 104, .pan = 64};
    const bl_step_t note = {.velocity = 110};
    uint32_t lock = plat_lock();
    bl_trigger_fx(&sound, &note, bl_ui.track, ORIGIN_PANEL, 0, 0, 0);
    plat_unlock(lock);
}

static void bl_project_select(void)
{
    if (bl_ui.project_action == PROJECT_SAVE) {
        bl_save_current_project();
        return;
    }
    if (playing) {
        app_say("STOP PLAYBACK FIRST", "");
        return;
    }
    if (bl_ui.dirty && !bl_ui.project_confirm) {
        bl_ui.project_confirm = 1;
        return;
    }
    bl_ui.project_confirm = 0;
    int blank = bl_ui.project_action == PROJECT_NEW;
    if (blank) {
        uint32_t lock = plat_lock();
        bl_init_project();
        bl_reset_project_selection();
        plat_unlock(lock);
    } else if (!bl_load_project()) {
        app_say("NO SAVED PROJECT", "");
        return;
    }
    app_panic();
    uint32_t lock = plat_lock();
    bl_mix_reset();
    plat_unlock(lock);
    bl_ui.track = bl_ui.record = bl_ui.slice_play = 0;
    bl_ui.octave = 0;
    bl_ui.song_length = 4;
    bl_open_view(VIEW_TRACKS);
    app_say(blank ? "NEW BLANK PROJECT" : "PROJECT LOADED", "");
}

static unsigned bl_panel_source(void)
{
    if (bl_ui.preset_mode == PRESET_BROWSE) {
        if (bl_ui.preset_bank == PRESET_FACTORY)
            return bl_factory_presets[bl_ui.preset_index].source;
        const bl_preset_t *entry = &user_presets.slots[bl_ui.preset_index];
        return entry->name[0] ? entry->sound[0] : BL_SOURCES;
    }
    if (bl_ui.view == VIEW_KEYS && !bl_ui.piano) {
        unsigned track = bl_ui.track, slot = bl_ui.slot[track];
        if (bl_note_entry_lock(bl_selected_pattern(), track, slot, bl_ui.step) == &bl_ui.note_entry)
            return bl_ui.note_entry.a;
        return bl_step_source(track, slot, bl_ui.step);
    }
    return bl_selected_pattern()->source;
}

static void bl_change_panel_octave(int delta)
{
    unsigned source = bl_panel_source();
    if (bl_source_is_kit(source)) {
        unsigned kit = source - BL_STUDIO_KIT;
        unsigned key = bl_ui.kit_last_key[kit];
        if (key) {
            int8_t *octave = &bl_ui.kit_octave[kit][key - 1u];
            *octave = (int8_t)clamp(*octave + delta, -3, 3);
        }
    } else if (source < BL_SOURCES) {
        bl_ui.octave = (int8_t)clamp(bl_ui.octave + delta, -3, 3);
    }
}

#include "preset_input.inc"

static void bl_press(unsigned button)
{
    if (button != B_HOME && button != B_EDIT)
        bl_ui.delete_until = 0;
    if (button == B_PLAY && (bl_ui.buttons & (1u << B_HOME))) {
        uint32_t lock = plat_lock();
        bl_stop();
        plat_unlock(lock);
        return;
    }
    if (bl_capture_running && button != B_OCTUP && button != B_OCTDN) {
        if (button == B_REC)
            bl_finish_capture();
        else if (button == B_HOME) {
            bl_close_capture();
            app_say("RECORDING CANCELED", "");
        }
        return;
    }
    if (bl_ui.preset_mode != PRESET_CLOSED) {
        bl_preset_press(button);
        return;
    }
    if (bl_ui.view == VIEW_SLICES && bl_capture.menu) {
        if (button == B_REC)
            bl_start_capture();
        else if (button == B_ARP)
            bl_use_captured_sample();
        else if (button == B_SEL)
            bl_place_captured_sample();
        else if (button == B_PLAY)
            bl_audition_captured_sample();
        else if (button == B_EDIT || button == B_LFO || button == B_HOME)
            bl_capture.menu = 0;
        return;
    }
    if (bl_ui.view == VIEW_PROJECT) {
        if (button == B_SEL)
            bl_project_select();
        else if (button == B_HOME)
            bl_open_view(VIEW_TRACKS);
        return;
    }
    switch (button) {
    case B_PLAY:
        if (bl_ui.view == VIEW_TRACKS || bl_ui.view == VIEW_MIX) {
            bl_launch_focused();
        } else if (bl_ui.view == VIEW_SLICES && (bl_ui.slice_range || (bl_ui.buttons & (1u << B_GLO)))) {
            bl_sampler_preview_step();
        } else {
            bl_transport();
        }
        break;
    case B_HOME:
        bl_open_view(VIEW_TRACKS);
        break;
    case B_SEQ:
        bl_open_view(VIEW_SONG);
        break;
    case B_EDIT:
        if (bl_ui.buttons & (1u << B_HOME)) {
            bl_open_view(VIEW_TRACKS);
            uint32_t lock = plat_lock();
            unsigned track = bl_ui.track, slot = bl_ui.slot[track];
            int clip = playing_clip[track];
            int active = playing && (transport_song
                         ? clip >= 0 && project.clips[clip].pattern == slot
                         : current_slot[track] == slot);
            int confirm = bl_ui.delete_until && (int32_t)(bl_ui.delete_until - plat_ms()) > 0;
            if (!active && confirm)
                bl_delete_pattern(track, slot);
            plat_unlock(lock);
            if (active) {
                bl_ui.delete_until = 0;
                app_say("HOME+PLAY TO STOP", "");
            } else if (confirm) {
                bl_ui.delete_until = 0;
                app_say("PATTERN DELETED", "");
            } else {
                app_say("HOME+EDIT again to delete", "");
                bl_ui.delete_until = bl_ui.msg_until = plat_ms() + 4000u;
            }
        } else if (bl_ui.view == VIEW_MIX) {
            bl_mix_select(MIX_REMOVE);
            bl_ui.mix_edit = 0;
        } else if (bl_ui.view == VIEW_FX && !bl_ui.fx_page) {
            if (bl_ui.buttons & (1u << B_GLO)) {
                uint32_t lock = plat_lock();
                int i = bl_instrument_index(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
                if (i >= 0) {
                    bl_remove_extra((unsigned)i);
                    bl_ui.fx_param = bl_ui.fx_edited = 0;
                    bl_ui.dirty = 1;
                }
                plat_unlock(lock);
            } else {
                bl_fx_select(1);
            }
        } else if (bl_ui.view == VIEW_SLICES) {
            if (bl_ui.buttons & (1u << B_GLO)) {
                bl_capture.menu = 1;
                bl_ui.slice_range = 0;
            } else {
                bl_ui.slice_range ^= 1u;
                bl_ui.slice_play = 0;
            }
        } else if (bl_ui.view == VIEW_KEYS && !bl_ui.piano) {
            bl_clear_note_step();
        }
        break;
    case B_FX:
        if (bl_ui.view == VIEW_MIX) {
            bl_ui.mix_edit = !bl_ui.mix_edit && mixer[bl_ui.track].fx[bl_ui.mix_focus].effect;
            bl_ui.mix_browse = 0;
            bl_ui.mix_param = bl_ui.mix_edited = 0;
        } else if (bl_ui.view == VIEW_FX) {
            bl_ui.fx_param = bl_ui.fx_edited = 0;
            if (bl_ui.fx_page)
                bl_ui.fx_page = 0;
            else
                bl_ui.fx_detail ^= 1u;
        } else {
            bl_open_view(VIEW_FX);
            bl_ui.fx_page = 0;
        }
        break;
    case B_ARP:
        if (bl_ui.view == VIEW_TRACKS && (bl_ui.buttons & (1u << B_HOME))) {
            unsigned track = bl_ui.track, slot = bl_ui.slot[track];
            uint32_t lock = plat_lock();
            const char *error = bl_copy_pattern(track, &slot);
            if (!error) {
                bl_focus_slot(track, slot);
                bl_ui.dirty = 1;
            }
            plat_unlock(lock);
            app_say(error ? error : "PATTERN COPIED", "");
        } else if (bl_ui.view == VIEW_MIX) {
            bl_ui.mix_close_pending = 0;
            if (!bl_ui.mix_edit)
                bl_mix_select(bl_ui.buttons & (1u << B_GLO) ? MIX_REPLACE : MIX_ADD);
        } else if (bl_ui.view == VIEW_FX && !bl_ui.fx_page && !bl_ui.fx_detail) {
            if (!(bl_ui.buttons & (1u << B_GLO)))
                bl_fx_select(0);
        } else if (bl_ui.view == VIEW_SLICES) {
            int remove = (bl_ui.buttons & (1u << B_GLO)) != 0;
            if (bl_ui.slice_range)
                bl_sampler_range_select(remove);
            else
                bl_slice_select(remove);
        }
        break;
    case B_GLO:
        if (bl_ui.view == VIEW_TRACKS)
            bl_open_view(VIEW_MIX);
        else if (bl_ui.view == VIEW_MIX)
            bl_ui.mix_close_pending = !(bl_ui.buttons & (1u << B_SEL));
        break;
    case B_ENV:
        if (bl_ui.view == VIEW_SLICES && (bl_ui.buttons & (1u << B_GLO)))
            bl_ui.slice_end ^= 1u;
        else if (bl_ui.view == VIEW_FX && bl_selected_pattern()->source == BL_SAMPLE &&
                 (bl_ui.buttons & (1u << B_GLO))) {
            bl_ui.fx_page ^= 1u;
            bl_ui.fx_detail = bl_ui.fx_param = bl_ui.fx_edited = 0;
        }
        else {
            int piano = bl_ui.view == VIEW_KEYS && !bl_ui.piano;
            bl_open_view(VIEW_KEYS);
            bl_ui.piano = (uint8_t)piano;
            if (piano) {
                bl_ui.record = 0;
                bl_ui.record_keys = 0;
            }
        }
        break;
    case B_LFO:
        if (bl_ui.view == VIEW_SLICES && !bl_ui.slice_range && (bl_ui.buttons & (1u << B_GLO)))
            bl_ui.slice_play ^= 1u;
        else
            bl_open_view(VIEW_SLICES);
        break;
    case B_REC:
        if (bl_ui.view == VIEW_SLICES) {
            if (bl_ui.buttons & (1u << B_GLO))
                bl_clear_slices();
            else {
                bl_capture.menu = 1;
                bl_ui.slice_range = bl_ui.slice_play = 0;
            }
            break;
        }
        if (bl_ui.view == VIEW_KEYS && !bl_ui.piano && (bl_ui.buttons & (1u << B_GLO))) {
            project.fixed_record_length ^= 1u;
            bl_ui.record_hold_keys = 0;
            bl_ui.dirty = 1;
            break;
        }
        bl_ui.record ^= 1u;
        bl_ui.record_keys = 0;
        if (bl_ui.record) {
            bl_open_view(VIEW_KEYS);
            bl_ui.piano = 0;
        }
        break;
    case B_SAVE:
        if (bl_ui.buttons & (1u << B_HOME)) {
            bl_ui.project_action = PROJECT_SAVE;
            bl_ui.project_confirm = 0;
            bl_open_view(VIEW_PROJECT);
        } else {
            bl_save_current_project();
        }
        break;
    case B_SEL:
        if (bl_ui.view == VIEW_MIX) {
            bl_ui.mix_close_pending = 0;
            bl_mix_select(bl_ui.buttons & (1u << B_GLO) ? MIX_REMOVE : MIX_SELECT);
        } else if ((bl_ui.buttons & (1u << B_GLO)) &&
                   (bl_ui.view == VIEW_FX || (bl_ui.view == VIEW_PARAMS && !bl_ui.param_menu))) {
            bl_open_preset_browser();
        } else if (bl_ui.view == VIEW_PARAMS) {
            bl_params_select();
        } else {
            bl_open_view(VIEW_PARAMS);
            bl_ui.record = 0;
        }
        break;
    case B_OCTDN:
    case B_OCTUP:
        if (bl_ui.view == VIEW_KEYS || bl_ui.view == VIEW_PARAMS) {
            bl_change_panel_octave(button == B_OCTUP ? 1 : -1);
        } else if (bl_ui.view == VIEW_TRACKS) {
            uint32_t lock = plat_lock();
            unsigned track = bl_ui.track;
            unsigned slot = (unsigned)clamp(bl_ui.slot[track] + (button == B_OCTUP ? -1 : 1), 0, BL_PATTERNS - 1);
            bl_focus_slot(track, slot);
            plat_unlock(lock);
        } else if (bl_ui.view == VIEW_MIX) {
            bl_mix_focus_slot(bl_ui.track, (unsigned)clamp(bl_ui.mix_focus + (button == B_OCTUP ? -1 : 1), 0, BL_MIX_SLOTS - 1));
        } else {
            int last = bl_ui.view == VIEW_SONG ? BL_SONG_PAGES - 1 : (bl_selected_pattern()->length - 1) / 16;
            bl_ui.page = (uint8_t)clamp(bl_ui.page + (button == B_OCTUP ? 1 : -1), 0, last);
            if (bl_ui.view == VIEW_SONG)
                bl_ui.song_bar = BL_SONG_BARS;
        }
        break;
    }
}

/* Call with audio locked. Hold is measured in 127ths of a step. */
static int bl_set_note_hold(unsigned track, unsigned slot, unsigned step, unsigned length)
{
    if (length == 127) {
        bl_remove_fx(track, slot, step, BL_GATE);
        return 1;
    }
    unsigned extra = (length - 1u) / 127u;
    if (bl_apply_fx(track, slot, step, BL_GATE, (uint8_t)(length - extra * 127u), (uint8_t)extra))
        return 1;
    app_say("Project step FX list is full", "");
    return 0;
}

static void bl_turn(unsigned encoder, int delta)
{
    bl_ui.delete_until = 0;
    if (encoder == EN_SELECT || encoder == EN_PRESET || encoder == EN_ALGO)
        bl_ui.note_preview_until = 0;
    if (bl_capture_running)
        return;
    if (bl_ui.preset_mode != PRESET_CLOSED) {
        bl_preset_turn(encoder, delta);
        return;
    }
    if (bl_ui.view == VIEW_SLICES && bl_capture.menu) {
        if (encoder == EN_PRESET && bl_capture.last_sample) {
            bl_ui.step = (uint8_t)clamp(bl_ui.step + delta, 0, bl_selected_pattern()->length - 1);
            bl_ui.page = bl_ui.step / 16u;
        }
#ifndef __EMSCRIPTEN__
        if (encoder == EN_SELECT)
            bl_capture.usb = (uint8_t)clamp(bl_capture.usb + delta, 0, 1);
#endif
        return;
    }
    if (bl_ui.view == VIEW_PROJECT) {
        if (encoder == EN_SELECT) {
            bl_ui.project_action = (uint8_t)clamp(bl_ui.project_action + delta, 0, PROJECT_ACTIONS - 1);
            bl_ui.project_confirm = 0;
        }
        return;
    }
    uint32_t lock = plat_lock();
    bl_pattern_t *p = bl_selected_pattern();
    unsigned track = bl_ui.track;
    if (bl_ui.view == VIEW_PARAMS) {
        bl_turn_params(p, encoder, delta);
    } else if (bl_ui.view == VIEW_MIX) {
        bl_turn_mixer(track, encoder, delta);
    } else if (encoder == EN_SELECT && bl_ui.view != VIEW_FX) {
        if (bl_ui.view == VIEW_SLICES) {
            bl_ui.step = (uint8_t)clamp(bl_ui.step + delta, 0, p->length - 1);
            bl_ui.page = bl_ui.step / 16u;
            bl_ui.slice_play = 0;
        } else if (bl_ui.view == VIEW_KEYS) {
            if (!bl_ui.record_keys)
                bl_ui.step = (uint8_t)clamp((int)bl_ui.step + delta, 0, p->length - 1);
        } else {
            unsigned next = (unsigned)clamp((int)track + delta, 0, BL_TRACKS - 1);
            bl_focus_slot(next, bl_ui.slot[next]);
        }
    } else if (encoder == EN_PRESET && bl_ui.view != VIEW_FX) {
        unsigned slot = (unsigned)clamp((int)bl_ui.slot[track] + delta, 0, BL_PATTERNS - 1);
        bl_focus_slot(track, slot);
    } else if (encoder == EN_K4 && (bl_ui.view == VIEW_TRACKS || bl_ui.view == VIEW_SONG)) {
        project.bpm = (uint16_t)clamp(project.bpm + delta, 30, 300);
        bl_ui.dirty = 1;
    } else if (bl_ui.view == VIEW_SLICES) {
        bl_turn_slicer(p, encoder, delta);
    } else if (bl_ui.view == VIEW_SONG) {
        if (encoder == EN_K3)
            bl_ui.song_length = (uint8_t)clamp(bl_ui.song_length + delta, 1, 64);
        else if (encoder == EN_ALGO) {
            bl_ui.page = (uint8_t)clamp(bl_ui.page + delta, 0, BL_SONG_PAGES - 1);
            bl_ui.song_bar = BL_SONG_BARS;
        }
    } else if (bl_ui.view == VIEW_FX) {
        bl_turn_step_fx(p, track, encoder, delta);
    } else {
        int shift = (bl_ui.buttons >> B_GLO) & 1u;
        int changed = 1;
        int notes = bl_ui.view == VIEW_KEYS && !bl_ui.piano;
        unsigned slot = bl_ui.slot[track];
        if (encoder == EN_ALGO) {
            if (notes) {
                bl_turn_step_instrument(p, track, slot, bl_ui.step, delta);
                changed = 0;
            } else {
                changed = bl_set_source(p, bl_source_move(p->source, delta, shift));
            }
        } else if (!bl_ui.piano && encoder == EN_K1 && !shift) {
            p->length = (uint8_t)clamp(p->length + delta, 1, BL_STEPS);
            bl_ui.record_keys = 0;
        } else if (!bl_ui.piano && (encoder == EN_K2 || (encoder == EN_K3 && shift))) {
            bl_step_fx_t fx = bl_step_effects(track, slot, bl_ui.step);
            bl_step_t gate = fx.effect[BL_GATE];
            int unit = encoder == EN_K2 ? shift ? 127 : 8 : 1;
            int before = gate.effect ? gate.b * 127 + gate.a : 127;
            unsigned length = (unsigned)clamp(before + delta * unit, 1, BL_STEPS * 127);
            changed = (int)length != before && bl_set_note_hold(track, slot, bl_ui.step, length);
        } else if (encoder == EN_K1 && shift && !bl_ui.piano)
            p->sync = (uint8_t)clamp(p->sync + delta, 0, BL_STEPS);
        else if (encoder == EN_K2 && shift)
            p->pan = (uint8_t)clamp(p->pan + delta, 0, 127);
        else if (encoder == EN_K2)
            p->volume = (uint8_t)clamp(p->volume + delta, 0, 127);
        else if (notes && (encoder == EN_K3 || encoder == EN_K4) &&
                 bl_note_entry_lock(p, track, slot, bl_ui.step))
            changed = 0;
        else if (encoder == EN_K3 && p->source != BL_SAMPLE)
            p->decay = (uint8_t)clamp(p->decay + delta, 0, 127);
        else if (encoder == EN_K4 && bl_ui.view == VIEW_KEYS) {
            if (p->source == BL_SAMPLE)
                p->sample = (uint8_t)clamp(p->sample + delta, 0, BL_TRACKS - 1);
            else if (shift)
                p->shape = (uint8_t)clamp(p->shape + delta, 0, 127);
            else
                p->tone = (uint8_t)clamp(p->tone + delta, 0, 127);
        }
        else
            changed = 0;
        if (changed)
            bl_ui.dirty = 1;
    }
    bl_update_selection();
    plat_unlock(lock);
}

enum { RECORD_FULL, RECORD_REMOVED, RECORD_ADDED };

static int bl_toggle_recorded_note(unsigned track, unsigned slot, unsigned index, const bl_step_t *note)
{
    bl_step_t *step = &project.patterns[track][slot].steps[index];
    bl_chord_t *chord = bl_step_chord(track, slot, index);
    if (!step->velocity) {
        step->pitch = note->pitch;
        step->velocity = note->velocity;
        if (chord)
            *chord = chords[--chord_count];
        return RECORD_ADDED;
    }
    if (step->pitch == note->pitch) {
        if (!chord) {
            step->velocity = 0;
            step->pitch = 0;
            return RECORD_REMOVED;
        }
        step->pitch = chord->pitch[--chord->count];
        if (!chord->count)
            *chord = chords[--chord_count];
        return RECORD_REMOVED;
    }
    if (chord) {
        for (unsigned i = 0; i < chord->count; i++)
            if (chord->pitch[i] == note->pitch) {
                chord->pitch[i] = chord->pitch[--chord->count];
                if (!chord->count)
                    *chord = chords[--chord_count];
                return RECORD_REMOVED;
            }
        if (chord->count == BL_CHORD_EXTRA)
            return RECORD_FULL;
    } else {
        if (chord_count == BL_CHORD_STEPS)
            return RECORD_FULL;
        chord = &chords[chord_count++];
        *chord = (bl_chord_t){.track = track, .slot = slot, .step = index};
    }
    chord->pitch[chord->count++] = note->pitch;
    return RECORD_ADDED;
}

static unsigned bl_recorded_hold(uint32_t now)
{
    unsigned rate = bl_ui.record_hold_rate;
    uint32_t elapsed = now - bl_ui.record_hold_start;
    unsigned max_ms = BL_STEPS * 240000u / rate;
    if (elapsed > max_ms)
        elapsed = max_ms;
    unsigned length = (elapsed * rate * 127u + 120000u) / 240000u;
    return length ? length : 1u;
}

static void bl_finish_recorded_hold(void)
{
    unsigned length = bl_recorded_hold(plat_ms());
    uint32_t lock = plat_lock();
    unsigned track = bl_ui.track;
    if (bl_set_note_hold(track, bl_ui.slot[track], bl_ui.step, length))
        bl_ui.dirty = 1;
    plat_unlock(lock);
}

static void bl_play_key(unsigned key)
{
    unsigned velocity = (unsigned)clamp(touch_vel(key), 1, 127);
    uint32_t lock = plat_lock();
    bl_pattern_t *p = bl_selected_pattern();
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    if (bl_ui.record && !bl_ui.record_keys && bl_ui.preset_mode == PRESET_CLOSED) {
        if (playing && !transport_song && current_slot[track] == slot && play_step[track] >= 0)
            bl_ui.step = (uint8_t)((unsigned)play_step[track] % p->length);
        bl_scroll_notes();
        bl_ui.record_advance = !playing;
    }
    unsigned source = bl_panel_source();
    int octave = bl_ui.octave;
    if (bl_source_is_kit(source)) {
        unsigned kit = source - BL_STUDIO_KIT;
        bl_ui.kit_last_key[kit] = (uint8_t)(key + 1u);
        octave = bl_ui.kit_octave[kit][key];
    }
    int note = 53 + (int)key + octave * 12;
    bl_step_t s = {.velocity = (uint8_t)velocity, .pitch = (int8_t)(note - 60)};
    int chord_full = 0;
    if (bl_ui.preset_mode == PRESET_BROWSE) {
        bl_audition_preset(&s, ORIGIN_PANEL);
        bl_ui.held_note[key] = (uint8_t)(note + 1);
        bl_ui.held_source[key] = (uint8_t)source;
        plat_unlock(lock);
        plat_midi_out(0x00009009u | (uint32_t)note << 16 | velocity << 24);
        return;
    }
    if (bl_ui.record) {
        if (bl_ui.view == VIEW_KEYS && !bl_ui.piano && !bl_commit_note_entry(p, track, slot, bl_ui.step)) {
            plat_unlock(lock);
            return;
        }
        int result = bl_toggle_recorded_note(track, slot, bl_ui.step, &s);
        chord_full = result == RECORD_FULL;
        bl_ui.record_keys |= 1u << key;
        if (result == RECORD_ADDED && bl_ui.view == VIEW_KEYS && !bl_ui.piano && !project.fixed_record_length) {
            if (!bl_ui.record_hold_keys) {
                bl_ui.record_hold_start = plat_ms();
                bl_ui.record_hold_rate = project.bpm * (p->sync ? p->sync : p->length);
            }
            bl_ui.record_hold_keys |= 1u << key;
        }
        if (!chord_full)
            bl_ui.dirty = 1;
    } else if (bl_ui.view == VIEW_KEYS && !bl_ui.piano) {
        bl_ui.note_preview_pitch = s.pitch;
        bl_ui.note_preview_source = (uint8_t)source;
        bl_ui.note_preview_until = plat_ms() + 1300u;
    }
    if (bl_ui.view == VIEW_KEYS && !bl_ui.piano) {
        bl_pattern_t instrument;
        bl_patch_t patch;
        const bl_extra_fx_t *entry = bl_note_entry_lock(p, track, slot, bl_ui.step);
        const bl_pattern_t *sound = bl_sound_for_instrument(p, track, slot, entry, &instrument, &patch);
        bl_trigger_fx(sound, &s, (uint8_t)track, ORIGIN_PANEL, 0, 0, &patch);
    } else {
        bl_trigger(p, &s, bl_ui.track, ORIGIN_PANEL, 0);
    }
    bl_ui.held_note[key] = (uint8_t)(note + 1);
    bl_ui.held_source[key] = (uint8_t)source;
    plat_unlock(lock);
    if (chord_full)
        app_say("Chord memory or notes full", "");
    plat_midi_out(0x00009009u | (uint32_t)note << 16 | velocity << 24);
}

static void bl_grid_key(unsigned column)
{
    bl_ui.delete_until = 0;
    if (bl_ui.view == VIEW_PROJECT)
        return;
    unsigned first = bl_ui.view == VIEW_KEYS ? bl_ui.note_first : 16u * bl_ui.page;
    unsigned step = first + column;
    bl_pattern_t *p = bl_selected_pattern();
    if (bl_ui.view == VIEW_SLICES && bl_capture.menu) {
        if (bl_capture.last_sample && step < p->length)
            bl_ui.step = (uint8_t)step;
        return;
    }
    if (bl_ui.view == VIEW_TRACKS || bl_ui.view == VIEW_MIX) {
        unsigned track = bl_track_page() + column / BL_VISIBLE_PATTERNS;
        if (column < BL_VISIBLE_PATTERNS * 3u && track < BL_TRACKS &&
            (bl_ui.view != VIEW_MIX || track != bl_ui.track)) {
            uint32_t lock = plat_lock();
            bl_focus_slot(track, bl_ui.first_slot[track] + column % BL_VISIBLE_PATTERNS);
            plat_unlock(lock);
        }
    } else if (bl_ui.view == VIEW_SLICES && bl_ui.slice_play) {
        if (p->source == BL_SAMPLE && column < p->slice_count) {
            uint32_t lock = plat_lock();
            bl_ui.slice = (uint8_t)column;
            bl_ui.slice_position = p->slices[column];
            bl_step_t hit = {.velocity = 127, .effect = BL_SLICE, .a = (uint8_t)column, .b = bl_ui.slice_end};
            bl_trigger(p, &hit, bl_ui.track, ORIGIN_PANEL, 0);
            plat_unlock(lock);
        }
    } else if (bl_ui.view == VIEW_SONG) {
        if (playing)
            app_say("STOP TO EDIT SONG", "");
        else
            bl_place_clip(column, (bl_ui.buttons & (1u << B_GLO)) != 0);
    } else if (step < p->length) {
        uint32_t lock = plat_lock();
        if (step != bl_ui.step)
            bl_ui.fx_param = bl_ui.fx_edited = 0;
        bl_ui.step = (uint8_t)step;
        bl_ui.note_preview_until = 0;
        if (bl_ui.view == VIEW_KEYS) {
            bl_ui.record_keys = 0;
            unsigned track = bl_ui.track, slot = bl_ui.slot[track];
            if (p->steps[step].velocity || bl_commit_note_entry(p, track, slot, step)) {
                p->steps[step].velocity = p->steps[step].velocity ? 0 : 110;
                bl_ui.dirty = 1;
            }
        } else if (bl_ui.view != VIEW_SLICES && p->steps[step].velocity) {
            bl_step_fx_t fx = bl_playback_fx(bl_ui.track, bl_ui.slot[bl_ui.track], step, step);
            bl_play_chord(p, bl_ui.track, bl_ui.slot[bl_ui.track], step, ORIGIN_PANEL, BL_RATE / 4u, &fx, 0, 0, 0);
        }
        plat_unlock(lock);
    }
}

static void bl_grid_keys(uint32_t down)
{
    for (unsigned k = 0; k < 16; k++)
        if (down & (1u << step_keys[k]))
            bl_grid_key(k);
}

static void bl_input(void)
{
    touch_poll();
    uint32_t keys = touch_keys(), buttons = plat_buttons();
    uint32_t pressed = buttons & ~bl_ui.buttons, down = keys & ~bl_ui.keys, up = bl_ui.keys & ~keys;
    uint32_t fx_contacts = keys | plat_keys();
    uint32_t fx_down = fx_contacts & ~bl_ui.fx_contacts;
    bl_ui.fx_contacts = fx_contacts;
    if ((bl_ui.buttons & ~buttons & (1u << B_GLO)) && bl_ui.mix_close_pending)
        bl_open_view(VIEW_TRACKS);
    if (buttons != bl_ui.buttons || keys != bl_ui.keys)
        bl_ui.redraw = 1;
    bl_ui.buttons = buttons;
    bl_ui.keys = keys;
    for (unsigned b = 0; b < NB; b++)
        if (pressed & (1u << b))
            bl_press(b);
    /* Step selection needs the key contact, before velocity settles or an encoder edit runs. */
    int fx_keys = bl_ui.view == VIEW_FX && bl_ui.preset_mode == PRESET_CLOSED;
    if (fx_keys && fx_down) {
        bl_grid_keys(fx_down);
        bl_ui.redraw = 1;
    }
    for (unsigned e = 0; e < NE; e++) {
        int turn = plat_enc((int)e);
        if (turn) {
            bl_turn(e, clamp(turn, -128, 128));
            bl_ui.redraw = 1;
        }
    }
    if (bl_ui.record_keys) {
        if (bl_ui.record_hold_keys) {
            bl_ui.record_hold_keys &= keys;
            if (!bl_ui.record_hold_keys)
                bl_finish_recorded_hold();
        }
        bl_ui.record_keys &= keys;
        if (!bl_ui.record_keys && bl_ui.record_advance) {
            bl_ui.step = (uint8_t)((bl_ui.step + 1u) % bl_selected_pattern()->length);
            bl_scroll_notes();
        }
    } else {
        bl_ui.record_hold_keys = 0;
    }
    int toggle_steps = bl_ui.view == VIEW_KEYS && !bl_ui.piano && (buttons & (1u << B_GLO));
    for (unsigned k = 0; k < NKEYS; k++) {
        if ((up & (1u << k)) && bl_ui.held_note[k]) {
            int note = bl_ui.held_note[k] - 1;
            uint32_t lock = plat_lock();
            bl_release(ORIGIN_PANEL, note, -1);
            plat_unlock(lock);
            plat_midi_out(0x00008008u | (uint32_t)note << 16);
            bl_ui.held_note[k] = 0;
        }
        int play_key = bl_ui.preset_mode == PRESET_BROWSE ||
                       (bl_ui.preset_mode == PRESET_CLOSED &&
                        (bl_ui.view == VIEW_KEYS || bl_ui.view == VIEW_PARAMS) && !toggle_steps);
        if (play_key && (down & (1u << k)))
            bl_play_key(k);
    }
    if (!fx_keys && bl_ui.preset_mode == PRESET_CLOSED &&
        ((bl_ui.view != VIEW_KEYS && bl_ui.view != VIEW_PARAMS) || toggle_steps))
        bl_grid_keys(down);
}

void app_input_only(void) { bl_input(); }
