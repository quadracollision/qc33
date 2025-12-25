#include "InputHandler.h"
#include "../input/InputMapper.h"
#include "../input/Action.h"
#include "../input/InputEvent.h"
#include <iostream>

InputHandler::InputHandler() = default;

// Helper to convert SDL event to InputEvent for the mapper
static InputEvent sdlToInputEvent(const SDL_Event& event) {
    InputEvent ie;
    ie.source = InputSourceType::Keyboard;
    ie.code = event.key.keysym.sym;
    ie.state = (event.type == SDL_KEYDOWN) ? 
               (event.key.repeat ? InputState::Repeat : InputState::Pressed) : 
               InputState::Released;
    
    // Check modifier state
    SDL_Keymod mod = SDL_GetModState();
    ie.shift = (mod & KMOD_SHIFT) != 0;
    ie.ctrl = (mod & KMOD_CTRL) != 0;
    ie.alt = (mod & KMOD_ALT) != 0;
    
    return ie;
}

// Convert Action enum to InputAction::Type
static InputAction::Type actionToType(Action action) {
    switch (action) {
        case Action::TogglePlay: return InputAction::Type::TogglePlay;
        case Action::ToggleWrite: return InputAction::Type::ToggleWrite;
        case Action::ToggleRecord: return InputAction::Type::ToggleRecord;
        case Action::CycleFX: return InputAction::Type::CycleFX;
        case Action::KnobA: return InputAction::Type::KnobA;
        case Action::KnobB: return InputAction::Type::KnobB;
        case Action::LoadFile: return InputAction::Type::LoadFile;
        case Action::StepLeft: return InputAction::Type::StepLeft;
        case Action::StepRight: return InputAction::Type::StepRight;
        case Action::StepUp: return InputAction::Type::StepUp;
        case Action::StepDown: return InputAction::Type::StepDown;
        case Action::ClearStep: return InputAction::Type::ClearStep;
        case Action::PatternLengthUp: return InputAction::Type::PatternLengthUp;
        case Action::PatternLengthDown: return InputAction::Type::PatternLengthDown;
        case Action::ToggleChainMode: return InputAction::Type::ToggleChainMode;
        case Action::ToggleSoundBank: return InputAction::Type::ToggleSoundBank;
        case Action::ChainAdd: return InputAction::Type::ChainAdd;
        case Action::ChainClear: return InputAction::Type::ChainClear;
        case Action::ToggleSliceEdit: return InputAction::Type::ToggleSliceEdit;
        case Action::ResetSlices: return InputAction::Type::ResetSlices;
        case Action::AddSlice: return InputAction::Type::AddSlice;
        case Action::EnterSoundMode: return InputAction::Type::EnterSoundMode;
        case Action::EnterPatternMode: return InputAction::Type::EnterPatternMode;
        case Action::EnterBPMMode: return InputAction::Type::EnterBPMMode;
        case Action::EnterLengthMode: return InputAction::Type::EnterLengthMode;
        case Action::DigitPress: return InputAction::Type::DigitPress;
        case Action::CancelEntry: return InputAction::Type::CancelEntry;
        case Action::PlayKey: return InputAction::Type::PlayKey;
        default: return InputAction::Type::None;
    }
}

InputAction InputHandler::handleEvent(const SDL_Event& event) {
    InputAction action;
    
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        
        // If we have a mapper, use it for most bindings
        if (m_mapper && !event.key.repeat) {
            InputEvent ie = sdlToInputEvent(event);
            ActionEvent mapped = m_mapper->map(ie);
            
            std::cout << "DEBUG: Key " << SDL_GetKeyName(key) << " -> Action " << static_cast<int>(mapped.action) << std::endl;
            
            if (mapped.isValid()) {
                action.type = actionToType(mapped.action);
                action.value = mapped.value;
                
                // Track held state for ToggleWrite
                if (mapped.action == Action::ToggleWrite) {
                    m_writeHeld = true;
                }
                
                return action;
            }
        }
        
        // Fallback for unmapped keys or when no mapper is set
        
        // Digit keys 0-9 for numeric entry (always active)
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
        int num = keyToNumber(key);
        if (num > 0) {
            action.type = InputAction::Type::PlayKey;
            action.value = num;
        }
        
        // X + number key = record (legacy, X held tracking)
        if (key == SDLK_x) {
            m_recordHeld = true;
        }
        if (m_recordHeld && num > 0) {
            action.type = InputAction::Type::ToggleRecord;
            action.value = 1;
        }
    }
    else if (event.type == SDL_KEYUP) {
        SDL_Keycode key = event.key.keysym.sym;
        
        // Release modifiers - we need to track these regardless of mapper
        if (key == SDLK_a) m_soundHeld = false;
        else if (key == SDLK_s) m_patternHeld = false;
        else if (key == SDLK_d) m_bpmHeld = false;
        else if (key == SDLK_f) m_fxHeld = false;
        
        // For write key, we need to check what key is bound to ToggleWrite
        // For now, just release on any key that was bound to write
        m_writeHeld = false;
        
        // X release = stop recording
        if (key == SDLK_x) {
            m_recordHeld = false;
            if (m_pendingRecordSlot >= 0) {
                action.type = InputAction::Type::ToggleRecord;
                action.value = 0;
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
