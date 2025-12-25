#pragma once

#include <cstdint>

/**
 * Logical actions that the application can perform.
 * These are decoupled from input sources - any input (keyboard, MIDI, gamepad)
 * can trigger any action through the InputMapper.
 */
enum class Action {
    None = 0,
    
    // Sound triggers (1-16 keys on the virtual pad)
    PlayKey,            // value = 1-16 for which key
    
    // Transport
    TogglePlay,
    ToggleWrite,
    ToggleRecord,       // value = 1 for start, 0 for stop
    
    // Navigation & Effects
    CycleFX,
    KnobA,              // value = delta (-1 or +1)
    KnobB,              // value = delta (-1 or +1)
    
    // File Operations
    LoadFile,
    
    // Step Editing (pattern navigation in write mode)
    StepLeft,
    StepRight,
    StepUp,             // Move up one row (16 steps)
    StepDown,           // Move down one row (16 steps)
    ClearStep,
    
    // Sound Selection (sample pad navigation in normal mode)
    SoundLeft,
    SoundRight,
    SoundUp,
    SoundDown,
    
    // Pattern/Chain
    PatternLengthUp,
    PatternLengthDown,
    ToggleChainMode,
    ToggleSoundBank,    // Switch between melodic/drum banks
    ChainAdd,           // value = pattern index
    ChainInsert,        // Insert current pattern at cursor
    ChainClear,
    
    // Slice Editing
    ToggleSliceEdit,
    ResetSlices, // Renamed to "Slice by Transient" in GUI
    AddSlice,
    ToggleSliceThrough,
    
    // Step Effects Editing
    ToggleEffectsMode,  // Toggle step effects editing mode
    
    // Step Volume Control
    StepVolumeUp,
    StepVolumeDown,
    
    // Numeric Entry Modes
    EnterSoundMode,
    EnterPatternMode,
    EnterBPMMode,
    EnterLengthMode,
    DigitPress,         // value = 0-9 digit
    CancelEntry,
    
    // Quit
    Quit,
};

/**
 * An action event with an optional value.
 * Some actions carry additional data (e.g., PlayKey needs which key 1-16,
 * KnobA needs delta direction).
 */
struct ActionEvent {
    Action action = Action::None;
    int value = 0;
    
    ActionEvent() = default;
    ActionEvent(Action a, int v = 0) : action(a), value(v) {}
    
    bool isValid() const { return action != Action::None; }
    operator bool() const { return isValid(); }
};
