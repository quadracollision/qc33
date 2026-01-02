#include "InputHandler.h"

InputHandler::InputHandler() = default;

InputAction InputHandler::handleEvent(const SDL_Event& event) {
    InputAction action;
    
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        
        // Mode entry keys (no longer modifiers)
        if (key == SDLK_a && !event.key.repeat) {
            action.type = InputAction::Type::EnterSoundMode;
            return action;
        }
        if (key == SDLK_s && !event.key.repeat) {
            action.type = InputAction::Type::EnterPatternMode;
            return action;
        }
        if (key == SDLK_d && !event.key.repeat) {
            action.type = InputAction::Type::EnterBPMMode;
            return action;
        }
        if (key == SDLK_g && !event.key.repeat) {
            action.type = InputAction::Type::EnterLengthMode;
            return action;
        }
        
        // Escape = cancel entry
        if (key == SDLK_ESCAPE && !event.key.repeat) {
            action.type = InputAction::Type::CancelEntry;
            return action;
        }
        
        // Digit keys 0-9 for numeric entry
        int digit = -1;
        if (key >= SDLK_0 && key <= SDLK_9) {
            digit = key - SDLK_0;
        }
        if (key >= SDLK_KP_0 && key <= SDLK_KP_9) {
            digit = key - SDLK_KP_0;
        }
        if (digit >= 0 && !event.key.repeat) {
            action.type = InputAction::Type::DigitPress;
            action.value = digit;
            return action;
        }
        
        // Sound trigger keys (letter keys Q-Y and number keys when not in entry mode)
        // This is now handled in Application based on mode
        int num = keyToNumber(key);
        if (num > 0) {
            // PlayKey for sound triggers
            action.type = InputAction::Type::PlayKey;
            action.value = num;
        }
        
        // Space = Play/Stop
        if (key == SDLK_SPACE) {
            action.type = InputAction::Type::TogglePlay;
        }
        
        // Z alone = toggle write
        if (key == SDLK_z) {
            if (!event.key.repeat) action.type = InputAction::Type::ToggleWrite;
            m_writeHeld = true;
        }
        
        // F alone = cycle FX
        if (key == SDLK_f && !event.key.repeat) {
            action.type = InputAction::Type::CycleFX;
        }
        
        // Arrow keys = navigation (context-sensitive: sound select or step edit)
        // Application decides based on write mode
        if (key == SDLK_LEFT && !event.key.repeat) {
            action.type = InputAction::Type::StepLeft;  // or SoundLeft - App decides
        } else if (key == SDLK_RIGHT && !event.key.repeat) {
            action.type = InputAction::Type::StepRight;
        } else if (key == SDLK_UP && !event.key.repeat) {
            action.type = InputAction::Type::StepUp;
        } else if (key == SDLK_DOWN && !event.key.repeat) {
            action.type = InputAction::Type::StepDown;
        }
        
        // [ and ] = Knobs (moved from arrows)
        if (key == SDLK_LEFTBRACKET) {
            action.type = InputAction::Type::KnobA;
            action.value = -1;
        }
        if (key == SDLK_RIGHTBRACKET) {
            action.type = InputAction::Type::KnobA;
            action.value = 1;
        }
        
        // L = Load file to current slot
        if (key == SDLK_l && !event.key.repeat) {
            action.type = InputAction::Type::LoadFile;
        }
        
        // Backspace = Clear current step
        if (key == SDLK_BACKSPACE && !event.key.repeat) {
            action.type = InputAction::Type::ClearStep;
        }
        
        // + and - (or = and -) = Pattern length adjustment
        if ((key == SDLK_EQUALS || key == SDLK_PLUS) && !event.key.repeat) {
            action.type = InputAction::Type::PatternLengthUp;
        }
        if (key == SDLK_MINUS && !event.key.repeat) {
            action.type = InputAction::Type::PatternLengthDown;
        }
        
        // C = Toggle Chain Mode (Song Mode)
        if (key == SDLK_c && !event.key.repeat) {
            action.type = InputAction::Type::ToggleChainMode;
        }
        
        // B = Toggle Sound Bank (Melodic/Drum)
        if (key == SDLK_b && !event.key.repeat) {
            action.type = InputAction::Type::ToggleSoundBank;
        }
        
        // E = Toggle slice edit mode (for drum pads)
        if (key == SDLK_e && !event.key.repeat) {
            action.type = InputAction::Type::ToggleSliceEdit;
        }
        
        // R = Reset slices to equal divisions
        if (key == SDLK_r && !event.key.repeat) {
            action.type = InputAction::Type::ResetSlices;
        }
        
        // T = Add slice at cursor position
        if (key == SDLK_t && !event.key.repeat) {
            action.type = InputAction::Type::AddSlice;
        }
        
        // X + number key = record
        if (m_recordHeld && num > 0) {
            action.type = InputAction::Type::ToggleRecord;
            action.value = 1;  // Start recording
        }
    }
    else if (event.type == SDL_KEYUP) {
        SDL_Keycode key = event.key.keysym.sym;
        
        // Release modifiers
        if (key == SDLK_a) m_soundHeld = false;
        else if (key == SDLK_s) m_patternHeld = false;
        else if (key == SDLK_d) m_bpmHeld = false;
        else if (key == SDLK_f) m_fxHeld = false;
        else if (key == SDLK_z) m_writeHeld = false;
        
        // X release = stop recording
        if (key == SDLK_x) {
            m_recordHeld = false;
            if (m_pendingRecordSlot >= 0) {
                action.type = InputAction::Type::ToggleRecord;
                action.value = 0;  // Stop recording
                m_pendingRecordSlot = -1;
            }
        }
    }
    
    return action;
}

int InputHandler::keyToNumber(SDL_Keycode key) {
    // Keys 1-9 = 1-9
    if (key >= SDLK_1 && key <= SDLK_9) {
        return key - SDLK_1 + 1;
    }
    // 0 = 10
    if (key == SDLK_0) return 10;
    
    // Q-T = 11-15, Y = 16
    switch (key) {
        case SDLK_q: return 11;
        case SDLK_w: return 12;
        case SDLK_e: return 13;
        case SDLK_r: return 14;
        case SDLK_t: return 15;
        case SDLK_y: return 16;
        default: return 0;
    }
}
