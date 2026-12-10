/* Host-script assertions for sequencer, sound and panel state. */

static const bl_voice_t *bl_recent_sequence_voice(void)
{
    const bl_voice_t *recent = 0;
    for (unsigned i = 0; i < BL_VOICES; i++)
        if (voices[i].active && voices[i].origin == ORIGIN_SEQ && voices[i].track == bl_ui.track &&
            (!recent || voices[i].age < recent->age))
            recent = &voices[i];
    return recent;
}

int app_expect(const char *what, int *got)
{
    const bl_pattern_t *p = bl_selected_pattern();
    if (!strcmp(what, "indexed_palette_peak")) *got = cv_palette_peak;
    else if (!strcmp(what, "indexed_fallbacks")) *got = cv_fallbacks;
    else if (!strcmp(what, "source")) *got = p->source;
    else if (!strcmp(what, "preset_mode")) *got = bl_ui.preset_mode;
    else if (!strcmp(what, "preset_confirm")) *got = bl_ui.preset_confirm;
    else if (!strcmp(what, "user_preset_source"))
        *got = user_presets.slots[bl_ui.preset_index].name[0] ? user_presets.slots[bl_ui.preset_index].sound[0] : -1;
    else if (!strcmp(what, "user_preset_name_head"))
        *got = (uint8_t)user_presets.slots[bl_ui.preset_index].name[0];
    else if (!strcmp(what, "project_preset_count")) *got = (int)project_preset_count;
    else if (!strcmp(what, "audition_instrument")) {
        const bl_voice_t *recent = 0;
        for (unsigned i = 0; i < BL_VOICES; i++) {
            const bl_voice_t *v = &voices[i];
            if (v->active && v->origin != ORIGIN_SEQ && (!recent || v->age < recent->age))
                recent = v;
        }
        *got = recent ? recent->instrument : -1;
    }
    else if (!strcmp(what, "sequence_fm_ratio_2")) {
        const bl_voice_t *voice = bl_recent_sequence_voice();
        *got = voice ? (int)(voice->fm[FM_RATIO_2] * 100.0f + 0.5f) : -1;
    }
    else if (!strcmp(what, "step_instrument")) *got = bl_step_source(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
    else if (!strcmp(what, "step_sample")) {
        bl_pattern_t sound;
        const bl_pattern_t *selected = bl_step_sound(p, bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step, &sound, 0);
        *got = selected->source == BL_SAMPLE ? selected->sample + 1 : -1;
    }
    else if (!strcmp(what, "sample_start") || !strcmp(what, "sample_end")) {
        bl_step_fx_t fx = bl_step_effects(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        *got = !strcmp(what, "sample_start") ? fx.sample_start : fx.sample_end;
    }
    else if (!strcmp(what, "sequence_sample_start") || !strcmp(what, "sequence_sample_end")) {
        const bl_voice_t *voice = bl_recent_sequence_voice();
        *got = voice ? (int)(!strcmp(what, "sequence_sample_start") ? voice->sample_start : voice->sample_end) : -1;
    }
    else if (!strcmp(what, "sequence_instrument")) {
        const bl_voice_t *voice = bl_recent_sequence_voice();
        *got = voice ? (int)voice->instrument : -1;
    }
    else if (!strcmp(what, "playing")) *got = playing;
    else if (!strcmp(what, "step")) *got = play_step[bl_ui.track] + 1;
    else if (!strcmp(what, "view")) *got = bl_ui.view;
    else if (!strcmp(what, "capture_menu")) *got = bl_capture.menu;
    else if (!strcmp(what, "selected_step")) *got = bl_ui.step + 1;
    else if (!strcmp(what, "selected_velocity")) *got = p->steps[bl_ui.step].velocity;
    else if (!strcmp(what, "selected_pitch")) *got = p->steps[bl_ui.step].pitch;
    else if (!strcmp(what, "preview_note"))
        *got = (int32_t)(bl_ui.note_preview_until - plat_ms()) > 0 ? bl_ui.note_preview_pitch + 60 : -1;
    else if (!strcmp(what, "held_panel_notes"))
        *got = (int)bl_held_panel_notes();
    else if (!strcmp(what, "wave_step"))
        *got = bl_wave.count ? bl_wave.step + 1 : 0;
    else if (!strcmp(what, "wave_source"))
        *got = bl_wave.count ? bl_wave.source : -1;
    else if (!strcmp(what, "wave_audible")) {
        *got = 0;
        for (unsigned i = 0; i < bl_wave.count; i++)
            *got |= bl_wave.high[i] > 64 || bl_wave.low[i] < -64;
    }
    else if (!strcmp(what, "pattern_length")) *got = p->length;
    else if (!strcmp(what, "sync")) *got = p->sync;
    else if (!strcmp(what, "notes_first")) *got = bl_ui.note_first + 1;
    else if (!strcmp(what, "fx_detail")) *got = bl_ui.fx_detail;
    else if (!strcmp(what, "fx_param")) *got = bl_ui.fx_param + 1u;
    else if (!strcmp(what, "fx_available") || !strcmp(what, "fx_available_count")) {
        bl_step_fx_t fx = bl_step_effects(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        uint8_t available[BL_FX_MENU_COUNT];
        unsigned focus;
        unsigned count = bl_available_fx(&fx, available, &focus);
        *got = !strcmp(what, "fx_available") ? (count ? available[focus] : BL_NONE) : (int)count;
    }
    else if (!strcmp(what, "fx_aux")) {
        unsigned track = bl_ui.track;
        bl_step_fx_t fx = bl_step_effects(track, bl_ui.slot[track], bl_ui.step);
        *got = fx.aux[bl_fx_focus(&fx)];
    }
    else if (!strcmp(what, "fx_length")) {
        unsigned track = bl_ui.track, slot = bl_ui.slot[track], step = bl_ui.step;
        bl_step_fx_t fx = bl_step_effects(track, slot, step);
        *got = bl_fx_length(track, slot, step, bl_fx_focus(&fx));
    }
    else if (!strcmp(what, "selected_fx") || !strcmp(what, "step_fx_a") || !strcmp(what, "step_fx_b")) {
        bl_step_fx_t fx = bl_step_effects(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        unsigned effect = bl_fx_focus(&fx);
        *got = !strcmp(what, "selected_fx") ? effect : bl_effect_value(&fx.effect[effect], !strcmp(what, "step_fx_b"));
    }
    else if (!strcmp(what, "piano")) *got = bl_ui.piano;
    else if (!strcmp(what, "fm_edit")) *got = bl_ui.view == VIEW_PARAMS && bl_source_is_fm(p->source);
    else if (!strcmp(what, "param_focus")) *got = bl_ui.param_focus;
    else if (!strcmp(what, "param_count")) *got = bl_param_count(p->source);
    else if (!strcmp(what, "param_first")) *got = bl_param_first(p->source) + 1u;
    else if (!strcmp(what, "param_edited")) *got = bl_ui.param_edited;
    else if (!strcmp(what, "engine_param_1")) *got = patches[bl_ui.track][bl_ui.slot[bl_ui.track]].value[0];
    else if (!strcmp(what, "param_menu")) *got = bl_ui.param_menu;
    else if (!strcmp(what, "sample_slot")) *got = p->sample + 1;
    else if (!strcmp(what, "fm_ratio_2")) *got = patches[bl_ui.track][bl_ui.slot[bl_ui.track]].value[FM_RATIO_2];
    else if (!strcmp(what, "fm_sustain")) *got = patches[bl_ui.track][bl_ui.slot[bl_ui.track]].value[FM_SUSTAIN];
    else if (!strcmp(what, "fm_op2_decay")) *got = patches[bl_ui.track][bl_ui.slot[bl_ui.track]].value[FM_PARAMS + 3];
    else if (!strcmp(what, "grain_bank")) {
        *got = 0;
        for (unsigned i = 0; i < BL_VOICES; i++)
            if (voices[i].active && voices[i].source == BL_GRAIN_CLOUD && voices[i].pcm)
                *got = (int)voices[i].sample_end;
    }
    else if (!strcmp(what, "hold_steps")) {
        bl_step_fx_t fx = bl_step_effects(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        *got = fx.effect[BL_GATE].b + 1;
    }
    else if (!strcmp(what, "hold_milli")) {
        bl_step_fx_t fx = bl_step_effects(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        *got = (bl_gate_units(&fx.effect[BL_GATE]) * 1000u + 63u) / 127u;
    }
    else if (!strcmp(what, "hold_bar")) {
        uint8_t tails[16] = {0}, focused[16] = {0};
        bl_note_spans(p, bl_ui.note_first, tails, focused);
        *got = 0;
        for (unsigned i = 0; i < 16; i++)
            *got += focused[i];
    }
    else if (!strcmp(what, "chord_notes")) {
        const bl_chord_t *chord = bl_step_chord(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        *got = p->steps[bl_ui.step].velocity ? (chord ? chord->count + 1 : 1) : 0;
    }
    else if (!strcmp(what, "active_voices")) {
        *got = 0;
        for (unsigned i = 0; i < BL_VOICES; i++)
            *got += voices[i].active;
    }
    else if (!strcmp(what, "sequence_voices")) {
        *got = 0;
        for (unsigned i = 0; i < BL_VOICES; i++)
            *got += voices[i].active && voices[i].origin == ORIGIN_SEQ && voices[i].track == bl_ui.track;
    }
    else if (!strcmp(what, "sequence_tone")) {
        const bl_voice_t *recent = bl_recent_sequence_voice();
        *got = recent ? (int)(recent->tone * 127.0f + 0.5f) : -1;
    }
    else if (!strcmp(what, "sequence_fx_pitch") || !strcmp(what, "sequence_fx_filter")) {
        const bl_voice_t *recent = bl_recent_sequence_voice();
        *got = recent ? (!strcmp(what, "sequence_fx_pitch") ? (int)(recent->pitch_lock * 100.0f + 0.5f) :
                         (int)(recent->post_cutoff * 1000.0f + 0.5f)) : -1;
    }
    else if (!strcmp(what, "panel_drum_pad") || !strcmp(what, "panel_drum_speed")) {
        const bl_voice_t *recent = 0;
        for (unsigned i = 0; i < BL_VOICES; i++)
            if (voices[i].active && voices[i].origin == ORIGIN_PANEL &&
                (!recent || voices[i].age < recent->age))
                recent = &voices[i];
        *got = recent ? (!strcmp(what, "panel_drum_pad") ? (int)recent->note % BL_DRUM_PADS :
                         (int)(recent->speed * BL_RATE + 0.5f)) : -1;
    }
    else if (!strcmp(what, "sequence_ramp") || !strcmp(what, "sequence_pitch_glide") ||
             !strcmp(what, "sequence_ratchet_hit") || !strcmp(what, "sequence_ratchet_taper")) {
        const bl_voice_t *voice = bl_recent_sequence_voice();
        if (!voice)
            *got = -1;
        else if (!strcmp(what, "sequence_ramp"))
            *got = voice->ramp_left && voice->tone > 56.0f / 127.0f;
        else if (!strcmp(what, "sequence_pitch_glide"))
            *got = voice->pitch_left && voice->pitch_ratio > 1.0f;
        else if (!strcmp(what, "sequence_ratchet_hit"))
            *got = voice->ratchet_hit;
        else
            *got = voice->ratchet_gain < 1.0f;
    }
    else if (!strcmp(what, "bpm")) *got = project.bpm;
    else if (!strcmp(what, "song_clips")) *got = project.clip_count;
    else if (!strcmp(what, "song_clip_slot")) {
        int clip = bl_ui.song_bar < BL_SONG_BARS ?
                   bl_clip_at(bl_ui.track, bl_song_page_start() + (uint32_t)bl_ui.song_bar * BL_BAR) : -1;
        *got = clip < 0 ? 0 : project.clips[clip].pattern + 1;
    }
    else if (!strcmp(what, "focused_slot")) *got = bl_ui.slot[bl_ui.track] + 1;
    else if (!strcmp(what, "active_slot")) *got = current_slot[bl_ui.track] == BL_NO_SLOT ? 0 : current_slot[bl_ui.track] + 1;
    else if (!strcmp(what, "queued_slot")) *got = queued_slot[bl_ui.track] >= BL_PATTERNS ? 0 : queued_slot[bl_ui.track] + 1;
    else if (!strcmp(what, "track")) *got = bl_ui.track + 1;
    else if (!strcmp(what, "slices")) *got = p->slice_count;
    else if (!strcmp(what, "effect")) *got = p->steps[bl_ui.step].effect;
    else if (!strcmp(what, "fx_count")) {
        bl_step_fx_t fx = bl_step_effects(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        *got = 0;
        for (unsigned id = 1; id < BL_EFFECTS; id++)
            *got += fx.effect[id].effect != 0;
    } else if (!strcmp(what, "mix_effect")) *got = mixer[bl_ui.track].fx[0].effect;
    else if (!strcmp(what, "mix_selected_effect")) *got = mixer[bl_ui.track].fx[bl_ui.mix_focus].effect;
    else if (!strcmp(what, "mix_extra")) *got = mix_detail[bl_ui.track][bl_ui.mix_focus].value[0];
    else if (!strcmp(what, "mix_extra_2")) *got = mix_detail[bl_ui.track][bl_ui.mix_focus].value[1];
    else if (!strcmp(what, "mix_extra_3")) *got = mix_detail[bl_ui.track][bl_ui.mix_focus].value[2];
    else if (!strcmp(what, "mix_available")) *got = bl_ui.mix_available;
    else if (!strcmp(what, "mix_browse")) *got = bl_ui.mix_browse;
    else if (!strcmp(what, "mix_param")) *got = bl_ui.mix_param + 1;
    else if (!strcmp(what, "mix_edited")) *got = bl_ui.mix_edited;
    else if (!strcmp(what, "mix_edit")) *got = bl_ui.mix_edit;
    else if (!strcmp(what, "mix_bypass")) *got = mix_detail[bl_ui.track][bl_ui.mix_focus].bypass;
    else if (!strcmp(what, "mix_volume")) *got = mixer[bl_ui.track].volume;
    else if (!strcmp(what, "mix_pan")) *got = mixer[bl_ui.track].pan;
    else if (!strcmp(what, "tone")) *got = p->tone;
    else if (!strcmp(what, "shape")) *got = p->shape;
    else if (!strcmp(what, "decay")) *got = p->decay;
    else if (!strcmp(what, "dirty")) *got = bl_ui.dirty;
    else if (!strcmp(what, "bank_frames")) {
        uint32_t frames;
        bl_pcm(p->sample, &frames);
        *got = (int)frames;
    } else return 0;
    return 1;
}
