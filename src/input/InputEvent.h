#pragma once

#include <cstdint>
#include <string>

/**
 * Input event state - whether a key/button was pressed or released.
 */
enum class InputState {
    Pressed,
    Released,
    Repeat,     // Key held down (repeat event)
};

/**
 * Identifies which type of input source generated the event.
 */
enum class InputSourceType {
    Keyboard,
    MIDI,
    Gamepad,
    OSC,
    Custom,
};

/**
 * A source-agnostic input event.
 * Any input source (keyboard, MIDI, gamepad, etc.) can produce these.
 */
struct InputEvent {
    InputSourceType source = InputSourceType::Keyboard;
    
    // Source-specific code (e.g., SDL_Keycode, MIDI note number, button index)
    int code = 0;
    
    // Press/Release state
    InputState state = InputState::Pressed;
    
    // Optional value (e.g., MIDI velocity, analog stick position)
    int value = 0;
    
    // Modifier keys held during this event (for keyboard)
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
    
    InputEvent() = default;
    InputEvent(InputSourceType src, int c, InputState s, int v = 0)
        : source(src), code(c), state(s), value(v) {}
};

/**
 * A binding key that uniquely identifies an input for mapping purposes.
 * Used as a key in the binding map.
 */
struct InputBinding {
    InputSourceType source = InputSourceType::Keyboard;
    int code = 0;
    bool requireShift = false;
    bool requireCtrl = false;
    bool requireAlt = false;
    
    bool operator==(const InputBinding& other) const {
        return source == other.source && 
               code == other.code &&
               requireShift == other.requireShift &&
               requireCtrl == other.requireCtrl &&
               requireAlt == other.requireAlt;
    }
};

// Hash function for InputBinding to use in unordered_map
namespace std {
    template<>
    struct hash<InputBinding> {
        size_t operator()(const InputBinding& b) const {
            size_t h = static_cast<size_t>(b.source);
            h ^= std::hash<int>()(b.code) << 1;
            h ^= std::hash<bool>()(b.requireShift) << 2;
            h ^= std::hash<bool>()(b.requireCtrl) << 3;
            h ^= std::hash<bool>()(b.requireAlt) << 4;
            return h;
        }
    };
}
