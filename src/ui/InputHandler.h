#pragma once

#include <SDL2/SDL.h>

// Forward declaration
class InputMapper;

struct InputAction {
    enum class Type {
        None,
        PlayKey,        // value = key 1-16
        TogglePlay,
        ToggleWrite,
        ToggleRecord,   // value = 1 for start, 0 for stop
        CycleFX,
        KnobA,          // value = delta (-1 or +1)
        KnobB,          // value = delta (-1 or +1)
        LoadFile,       // Load WAV file to current slot
        StepLeft,       // Move edit cursor left
        StepRight,      // Move edit cursor right
        StepUp,         // Move edit cursor up one row
        StepDown,       // Move edit cursor down one row
        ClearStep,      // Clear current step (Backspace)
        // Sound pad navigation
        SoundLeft,
        SoundRight,
        SoundUp,
        SoundDown,
        PatternLengthUp,
        PatternLengthDown,
        ToggleChainMode,    // Toggle Pattern Chain (Song) Mode
        ToggleSoundBank,    // Toggle between melodic/drum banks
        ChainAdd,
        ChainClear,
        // Slice edit mode
        ToggleSliceEdit,
        ResetSlices,
        AddSlice,
        // Step effects mode
        ToggleEffectsMode,
        // Numeric entry modes
        EnterSoundMode,    // A key - enter sound selection mode
        EnterPatternMode,  // S key - enter pattern selection mode
        EnterBPMMode,      // D key - enter BPM entry mode
        EnterLengthMode,   // Shift+L - enter length entry mode
        DigitPress,        // value = 0-9 digit
        CancelEntry,       // Escape - cancel numeric entry
    };
    
    Type type = Type::None;
    int value = 0;
};

class InputHandler {
public:
    InputHandler();
    
    /**
     * Set the InputMapper for configurable key bindings.
     * If null, falls back to hardcoded defaults.
     */
    void setMapper(InputMapper* mapper) { m_mapper = mapper; }
    
    InputAction handleEvent(const SDL_Event& event);
    
    // Key holding states for modifier combos
    bool isSoundHeld() const { return m_soundHeld; }
    bool isPatternHeld() const { return m_patternHeld; }
    bool isRecordHeld() const { return m_recordHeld; }
    bool isWriteHeld() const { return m_writeHeld; }
    bool isBpmHeld() const { return m_bpmHeld; }
    bool isFxHeld() const { return m_fxHeld; }

private:
    int keyToNumber(SDL_Keycode key);  // Returns 1-16 or 0 if not a number key
    
    InputMapper* m_mapper = nullptr;
    
    bool m_soundHeld = false;    // A key
    bool m_patternHeld = false;  // S key
    bool m_recordHeld = false;   // X key
    bool m_writeHeld = false;    // Z key
    bool m_bpmHeld = false;      // D key
    bool m_fxHeld = false;       // F key
    
    int m_pendingRecordSlot = -1;
};

