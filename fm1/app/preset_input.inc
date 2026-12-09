/* The same browser targets the pattern in Params or the selected step in FX. */
static void bl_open_preset_browser(void)
{
    uint32_t lock = plat_lock();
    bl_ui.preset_bank = PRESET_FACTORY;
    bl_ui.preset_index = 0;
    if (bl_ui.view == VIEW_FX) {
        const bl_extra_fx_t *entry = bl_instrument_lock(bl_ui.track, bl_ui.slot[bl_ui.track], bl_ui.step);
        if (entry && entry->effect == BL_STEP_PRESET) {
            if (entry->a < BL_PROJECT_PRESET_BASE) {
                bl_ui.preset_index = entry->a;
            } else {
                const bl_preset_t *preset = &project_presets[entry->a - BL_PROJECT_PRESET_BASE];
                for (unsigned i = 0; i < BL_USER_PRESETS; i++)
                    if (bl_same_preset(preset, &user_presets.slots[i])) {
                        bl_ui.preset_bank = PRESET_USER;
                        bl_ui.preset_index = (uint8_t)i;
                        break;
                    }
            }
        }
    }
    bl_ui.preset_mode = PRESET_BROWSE;
    bl_ui.record = 0;
    bl_ui.record_keys = 0;
    plat_unlock(lock);
}

static void bl_fill_preset_name(void)
{
    const bl_preset_t *slot = &user_presets.slots[bl_ui.preset_index];
    if (slot->name[0]) {
        memcpy(bl_ui.preset_name, slot->name, sizeof bl_ui.preset_name);
    } else {
        unsigned number = bl_ui.preset_index + 1u;
        memset(bl_ui.preset_name, 0, sizeof bl_ui.preset_name);
        memcpy(bl_ui.preset_name, "User ", 5);
        bl_ui.preset_name[5] = (char)('0' + number / 10u);
        bl_ui.preset_name[6] = (char)('0' + number % 10u);
    }
    bl_ui.preset_cursor = bl_ui.preset_confirm = 0;
}

static void bl_preset_start_save(void)
{
    uint32_t lock = plat_lock();
    if (bl_ui.preset_bank != PRESET_USER) {
        unsigned slot = 0;
        while (slot + 1u < BL_USER_PRESETS && user_presets.slots[slot].name[0])
            slot++;
        bl_ui.preset_index = (uint8_t)slot;
    }
    bl_ui.preset_bank = PRESET_USER;
    bl_ui.preset_mode = PRESET_SAVE;
    bl_fill_preset_name();
    plat_unlock(lock);
}

static void bl_preset_save_user(void)
{
    if (playing) {
        app_say("STOP PLAYBACK TO SAVE", "");
        return;
    }
    bl_preset_t *entry = &user_presets.slots[bl_ui.preset_index];
    if (entry->name[0] && !bl_ui.preset_confirm) {
        bl_ui.preset_confirm = 1;
        return;
    }
    bl_preset_t preset = {0};
    memcpy(preset.name, bl_ui.preset_name, sizeof preset.name);
    unsigned end = 0;
    while (preset.name[end])
        end++;
    while (end && preset.name[end - 1u] == ' ')
        preset.name[--end] = 0;
    if (!end) {
        app_say("ENTER A PRESET NAME", "");
        return;
    }
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    const bl_pattern_t *sound = bl_selected_pattern();
    bl_patch_t patch = patches[track][slot];
    bl_pattern_t instrument;
    if (bl_ui.view == VIEW_FX)
        sound = bl_step_sound(sound, track, slot, bl_ui.step, &instrument, &patch);
    bl_save_preset_sound(&preset, sound, &patch);
    bl_preset_t previous = *entry;
    *entry = preset;
    if (plat_store_save(OBJ_PRESET_BANK, &user_presets, sizeof user_presets)) {
        *entry = previous;
        app_say("PRESET SAVE FAILED", "");
        return;
    }
    bl_ui.preset_mode = PRESET_BROWSE;
    app_say("PRESET SAVED", "");
}

static void bl_preset_apply_selection(void)
{
    bl_preset_t factory;
    const bl_preset_t *preset = bl_browsed_preset(&factory);
    if (!preset) {
        app_say("EMPTY PRESET SLOT", "");
        return;
    }
    unsigned track = bl_ui.track, slot = bl_ui.slot[track];
    uint32_t lock = plat_lock();
    int applied = 1;
    if (bl_ui.view == VIEW_FX) {
        applied = bl_assign_step_preset(track, slot, bl_ui.step, bl_ui.preset_index,
                                        bl_ui.preset_bank == PRESET_USER ? preset : 0);
    } else {
        bl_pattern_t *p = bl_selected_pattern();
        bl_read_preset_sound(preset, p, &patches[track][slot], p->length, p->sync);
        bl_ui.param_focus = bl_ui.param_edited = 0;
    }
    if (applied) {
        bl_ui.preset_mode = PRESET_CLOSED;
        bl_ui.dirty = 1;
        bl_ui.fx_param = bl_ui.fx_edited = 0;
    }
    plat_unlock(lock);
    app_say(applied ? "LOADED" : "PROJECT PRESET MEMORY FULL", applied ? preset->name : "");
}

static void bl_preset_press(unsigned button)
{
    if (button == B_HOME) {
        bl_ui.preset_mode = PRESET_CLOSED;
        bl_open_view(VIEW_TRACKS);
    } else if (button == B_EDIT || (button == B_SEL && (bl_ui.buttons & (1u << B_GLO)))) {
        bl_ui.preset_mode = bl_ui.preset_mode == PRESET_SAVE ? PRESET_BROWSE : PRESET_CLOSED;
        bl_ui.preset_confirm = 0;
    } else if (button == B_PLAY && playing) {
        uint32_t lock = plat_lock();
        bl_stop();
        plat_unlock(lock);
    } else if (bl_ui.preset_mode == PRESET_SAVE) {
        if (button == B_SEL)
            bl_preset_save_user();
    } else if (button == B_SAVE) {
        bl_preset_start_save();
    } else if (button == B_SEL) {
        bl_preset_apply_selection();
    } else if (button == B_ARP) {
        uint32_t lock = plat_lock();
        bl_ui.preset_bank ^= 1u;
        bl_ui.preset_index = 0;
        plat_unlock(lock);
    } else if (button == B_OCTDN || button == B_OCTUP) {
        bl_change_panel_octave(button == B_OCTUP ? 1 : -1);
    }
}

static void bl_preset_turn(unsigned encoder, int delta)
{
    if (bl_ui.preset_mode == PRESET_BROWSE) {
        if (encoder == EN_SELECT) {
            int count = bl_ui.preset_bank == PRESET_FACTORY ? BL_FACTORY_PRESETS : BL_USER_PRESETS;
            uint32_t lock = plat_lock();
            bl_ui.preset_index = (uint8_t)clamp(bl_ui.preset_index + delta, 0, count - 1);
            plat_unlock(lock);
        }
        return;
    }
    bl_ui.preset_confirm = 0;
    if (encoder == EN_PRESET) {
        bl_ui.preset_index = (uint8_t)clamp(bl_ui.preset_index + delta, 0, BL_USER_PRESETS - 1);
        bl_fill_preset_name();
    } else if (encoder == EN_SELECT) {
        bl_ui.preset_cursor = (uint8_t)clamp(bl_ui.preset_cursor + delta, 0, BL_PRESET_NAME - 2);
    } else if (encoder == EN_ALGO) {
        static const char alphabet[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
        unsigned cursor = bl_ui.preset_cursor;
        char ch = bl_ui.preset_name[cursor];
        unsigned index = 0;
        while (ch && alphabet[index] && alphabet[index] != ch)
            index++;
        bl_ui.preset_name[cursor] = alphabet[clamp((int)index + delta, 0, sizeof alphabet - 2u)];
        for (unsigned i = 0; i < cursor; i++)
            if (!bl_ui.preset_name[i])
                bl_ui.preset_name[i] = ' ';
    }
}
