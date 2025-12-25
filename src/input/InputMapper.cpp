#include "InputMapper.h"
#include <SDL2/SDL.h>

InputMapper::InputMapper() {
    setupDefaultBindings();
}

void InputMapper::setupDefaultBindings() {
    clearBindings();
    
    // --- Mode Entry Keys ---
    bindKey(SDLK_a, Action::EnterSoundMode);
    bindKey(SDLK_s, Action::EnterPatternMode);
    bindKey(SDLK_d, Action::EnterBPMMode);
    bindKey(SDLK_g, Action::EnterLengthMode);
    bindKey(SDLK_ESCAPE, Action::CancelEntry);
    
    // --- Digit Keys (0-9) for numeric entry and sound triggers ---
    for (int i = 0; i <= 9; ++i) {
        bindKey(SDLK_0 + i, Action::DigitPress, [i](const InputEvent&) { return i; });
        bindKey(SDLK_KP_0 + i, Action::DigitPress, [i](const InputEvent&) { return i; });
    }
    
    // --- Sound Trigger Keys (1-9 -> PlayKey 1-9, 0 -> PlayKey 10) ---
    // Note: These overlap with DigitPress - Application decides which to use based on mode
    // We'll handle this by having the number row produce BOTH DigitPress and potentially PlayKey
    // Actually, let's use Q-Y row for PlayKey 11-16, and let number keys be handled by Application
    
    // Q-Y row = keys 11-16
    bindKey(SDLK_q, Action::PlayKey, [](const InputEvent&) { return 11; });
    bindKey(SDLK_w, Action::PlayKey, [](const InputEvent&) { return 12; });
    // Note: E is slice edit toggle, R is reset slices, T is add slice, Y is 16
    bindKey(SDLK_y, Action::PlayKey, [](const InputEvent&) { return 16; });
    
    // --- Transport ---
    bindKey(SDLK_SPACE, Action::TogglePlay);
    bindKey(SDLK_z, Action::ToggleWrite);
    
    // --- FX ---
    bindKey(SDLK_f, Action::CycleFX);
    
    // --- Arrow Keys (Step/Pad Navigation) ---
    bindKey(SDLK_LEFT, Action::StepLeft);
    bindKey(SDLK_RIGHT, Action::StepRight);
    bindKey(SDLK_UP, Action::StepUp);
    bindKey(SDLK_DOWN, Action::StepDown);
    
    // --- Step Volume Control (Shift + Up/Down) ---
    bindKey(SDLK_UP, true, Action::StepVolumeUp, nullptr);
    bindKey(SDLK_DOWN, true, Action::StepVolumeDown, nullptr);
    
    // --- Brackets for Knobs ---
    bindKey(SDLK_LEFTBRACKET, Action::KnobA, [](const InputEvent&) { return -1; });
    bindKey(SDLK_RIGHTBRACKET, Action::KnobA, [](const InputEvent&) { return 1; });
    
    // --- File Operations ---
    bindKey(SDLK_l, Action::LoadFile);
    
    // --- Step Editing ---
    bindKey(SDLK_BACKSPACE, Action::ClearStep);
    
    // --- Pattern Length ---
    bindKey(SDLK_EQUALS, Action::PatternLengthUp);
    bindKey(SDLK_PLUS, Action::PatternLengthUp);
    bindKey(SDLK_MINUS, Action::PatternLengthDown);
    
    // --- Chain Mode ---
    bindKey(SDLK_c, Action::ToggleChainMode);
    bindKey(SDLK_RETURN, Action::ChainInsert);
    
    // --- Sound Bank Toggle ---
    bindKey(SDLK_b, Action::ToggleSoundBank);
    
    // --- Slice Edit Mode ---
    bindKey(SDLK_e, Action::ToggleSliceEdit);
    bindKey(SDLK_r, Action::ResetSlices);
    bindKey(SDLK_t, Action::AddSlice);
}

ActionEvent InputMapper::map(const InputEvent& event) const {
    // Only map key-down events (not repeats for most actions)
    if (event.state == InputState::Released) {
        // Some actions need release events (like record toggle)
        // For now, we ignore releases at mapper level
        return ActionEvent();
    }
    
    // Create binding key from event
    InputBinding binding;
    binding.source = event.source;
    binding.code = event.code;
    binding.requireShift = event.shift;
    binding.requireCtrl = event.ctrl;
    binding.requireAlt = event.alt;
    
    // Try exact match first (with modifiers)
    auto it = m_bindings.find(binding);
    if (it == m_bindings.end()) {
        // Try without modifiers
        binding.requireShift = false;
        binding.requireCtrl = false;
        binding.requireAlt = false;
        it = m_bindings.find(binding);
    }
    
    if (it != m_bindings.end()) {
        const auto& entry = it->second;
        int value = 0;
        if (entry.valueMapper) {
            value = entry.valueMapper(event);
        }
        return ActionEvent(entry.action, value);
    }
    
    return ActionEvent();
}

void InputMapper::bind(const InputBinding& binding, Action action, ValueMapper valueMapper) {
    BindingEntry entry;
    entry.action = action;
    entry.valueMapper = valueMapper;
    m_bindings[binding] = entry;
}

void InputMapper::bindKey(int sdlKeycode, Action action, ValueMapper valueMapper) {
    InputBinding binding;
    binding.source = InputSourceType::Keyboard;
    binding.code = sdlKeycode;
    bind(binding, action, valueMapper);
}

void InputMapper::bindKey(int sdlKeycode, bool shift, Action action, ValueMapper valueMapper) {
    InputBinding binding;
    binding.source = InputSourceType::Keyboard;
    binding.code = sdlKeycode;
    binding.requireShift = shift;
    bind(binding, action, valueMapper);
}

void InputMapper::clearBindings() {
    m_bindings.clear();
}

void InputMapper::unbindAction(Action action) {
    // Iterate through bindings and remove those that map to this action
    for (auto it = m_bindings.begin(); it != m_bindings.end(); ) {
        if (it->second.action == action) {
            it = m_bindings.erase(it);
        } else {
            ++it;
        }
    }
}
