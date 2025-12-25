#pragma once

/**
 * Step effects that can be applied to individual notes in the sequencer.
 * Effects are per-note (per-instrument per-step) and processed during playback.
 */
enum class StepEffect {
    None = 0,       // No effect
    
    // Filter Effects
    FilterLP,       // Low-pass filter sweep (closes during note)
    FilterHP,       // High-pass filter sweep (opens during note)
    FilterBP,       // Band-pass filter (wah-like)
    
    // Time/Delay Effects
    Delay,          // Echo/delay tail
    Stutter,        // Rapid retrigger (beat repeat)
    
    // Pitch Effects
    PitchUp,        // Pitch bend up
    PitchDown,      // Pitch bend down
    Vibrato,        // Pitch wobble
    
    // Dynamics
    Punch,          // Distortion/compression punch
    Fade,           // Volume fade out
    
    // Playback
    Reverse,        // Play sample in reverse
    HalfSpeed,      // Play at half speed
    DoubleSpeed,    // Play at double speed
    
    // Keep this last for counting
    COUNT
};

// Number of selectable effects (excluding None)
static constexpr int NUM_STEP_EFFECTS = static_cast<int>(StepEffect::COUNT) - 1;

/**
 * Get human-readable name for an effect.
 */
inline const char* getEffectName(StepEffect effect) {
    switch (effect) {
        case StepEffect::None:        return "NONE";
        case StepEffect::FilterLP:    return "FILTER LP";
        case StepEffect::FilterHP:    return "FILTER HP";
        case StepEffect::FilterBP:    return "FILTER BP";
        case StepEffect::Delay:       return "DELAY";
        case StepEffect::Stutter:     return "STUTTER";
        case StepEffect::PitchUp:     return "PITCH UP";
        case StepEffect::PitchDown:   return "PITCH DN";
        case StepEffect::Vibrato:     return "VIBRATO";
        case StepEffect::Punch:       return "PUNCH";
        case StepEffect::Fade:        return "FADE";
        case StepEffect::Reverse:     return "REVERSE";
        case StepEffect::HalfSpeed:   return "HALF SPD";
        case StepEffect::DoubleSpeed: return "DBL SPD";
        case StepEffect::COUNT:       return "???";
        default:                      return "???";
    }
}

/**
 * Get short 2-character code for display on step grid.
 */
inline const char* getEffectShortCode(StepEffect effect) {
    switch (effect) {
        case StepEffect::None:        return "";
        case StepEffect::FilterLP:    return "LP";
        case StepEffect::FilterHP:    return "HP";
        case StepEffect::FilterBP:    return "BP";
        case StepEffect::Delay:       return "DL";
        case StepEffect::Stutter:     return "ST";
        case StepEffect::PitchUp:     return "UP";
        case StepEffect::PitchDown:   return "DN";
        case StepEffect::Vibrato:     return "VB";
        case StepEffect::Punch:       return "PU";
        case StepEffect::Fade:        return "FD";
        case StepEffect::Reverse:     return "RV";
        case StepEffect::HalfSpeed:   return "HF";
        case StepEffect::DoubleSpeed: return "2X";
        case StepEffect::COUNT:       return "??";
        default:                      return "??";
    }
}

/**
 * Parameters for step effects.
 * Each effect uses a subset of these parameters.
 * All values are 0.0 to 1.0 normalized.
 */
struct EffectParams {
    // Filter parameters (LP, HP, BP)
    float cutoff = 0.5f;      // Filter cutoff frequency (0=closed, 1=open)
    float resonance = 0.3f;   // Filter resonance/Q
    float sweep = 0.0f;       // How much to sweep during note (-1 to +1, 0=static)
    
    // Delay parameters
    float delayTime = 0.25f;  // Delay time (0-1 maps to 0-500ms or beat-synced)
    float feedback = 0.4f;    // Delay feedback amount
    float mix = 0.5f;         // Dry/wet mix
    
    // Stutter parameters
    float rate = 0.5f;        // Retrigger rate (0=slow, 1=fast)
    int repeats = 4;          // Number of repeats (1-16)
    
    // Pitch parameters
    float pitchAmount = 0.5f; // Pitch bend amount (semitones, mapped)
    float pitchSpeed = 0.5f;  // How fast to bend
    float vibratoDepth = 0.3f;// Vibrato depth
    float vibratoRate = 0.5f; // Vibrato speed
    
    // Dynamics
    float drive = 0.5f;       // Distortion amount for Punch
    float fadeTime = 0.5f;    // Fade duration
    
    // Get default params for an effect type
    static EffectParams defaultsFor(StepEffect effect);
};

/**
 * Get default parameters for a given effect type.
 */
inline EffectParams EffectParams::defaultsFor(StepEffect effect) {
    EffectParams params;
    
    switch (effect) {
        case StepEffect::FilterLP:
            params.cutoff = 0.8f;
            params.resonance = 0.4f;
            params.sweep = -0.5f;  // Sweep down
            break;
        case StepEffect::FilterHP:
            params.cutoff = 0.2f;
            params.resonance = 0.3f;
            params.sweep = 0.5f;   // Sweep up
            break;
        case StepEffect::FilterBP:
            params.cutoff = 0.5f;
            params.resonance = 0.6f;
            params.sweep = 0.0f;
            break;
        case StepEffect::Delay:
            params.delayTime = 0.25f;
            params.feedback = 0.4f;
            params.mix = 0.5f;
            break;
        case StepEffect::Stutter:
            params.rate = 0.5f;
            params.repeats = 4;
            break;
        case StepEffect::PitchUp:
            params.pitchAmount = 0.5f;  // +6 semitones
            params.pitchSpeed = 0.5f;
            break;
        case StepEffect::PitchDown:
            params.pitchAmount = 0.5f;  // -6 semitones
            params.pitchSpeed = 0.5f;
            break;
        case StepEffect::Vibrato:
            params.vibratoDepth = 0.3f;
            params.vibratoRate = 0.5f;
            break;
        case StepEffect::Punch:
            params.drive = 0.5f;
            break;
        case StepEffect::Fade:
            params.fadeTime = 0.5f;
            break;
        default:
            break;
    }
    
    return params;
}

/**
 * Get parameter names for display (returns 2 main params per effect).
 */
inline void getEffectParamNames(StepEffect effect, const char*& param1, const char*& param2) {
    switch (effect) {
        case StepEffect::FilterLP:
        case StepEffect::FilterHP:
        case StepEffect::FilterBP:
            param1 = "CUTOFF";
            param2 = "RESONANCE";
            break;
        case StepEffect::Delay:
            param1 = "TIME";
            param2 = "FEEDBACK";
            break;
        case StepEffect::Stutter:
            param1 = "RATE";
            param2 = "REPEATS";
            break;
        case StepEffect::PitchUp:
        case StepEffect::PitchDown:
            param1 = "AMOUNT";
            param2 = "SPEED";
            break;
        case StepEffect::Vibrato:
            param1 = "DEPTH";
            param2 = "RATE";
            break;
        case StepEffect::Punch:
            param1 = "DRIVE";
            param2 = "MIX";
            break;
        case StepEffect::Fade:
            param1 = "TIME";
            param2 = "";
            break;
        default:
            param1 = "";
            param2 = "";
            break;
    }
}

