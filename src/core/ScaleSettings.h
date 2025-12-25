#pragma once

#include <array>

/**
 * Musical scales available for melodic pad input.
 * Each scale defines which semitones are included relative to the root.
 */
enum class Scale {
    Chromatic = 0,  // All 12 semitones (default)
    Major,          // W-W-H-W-W-W-H (Ionian)
    Minor,          // W-H-W-W-H-W-W (Aeolian/Natural Minor)
    PentatonicMaj,  // Major pentatonic (5 notes)
    PentatonicMin,  // Minor pentatonic (5 notes)
    Blues,          // Blues scale (6 notes)
    Dorian,         // Dorian mode
    Mixolydian,     // Mixolydian mode
    COUNT
};

/**
 * Get the display name for a scale.
 */
inline const char* getScaleName(Scale scale) {
    switch (scale) {
        case Scale::Chromatic:     return "CHROMATIC";
        case Scale::Major:         return "MAJOR";
        case Scale::Minor:         return "MINOR";
        case Scale::PentatonicMaj: return "PENTA MAJ";
        case Scale::PentatonicMin: return "PENTA MIN";
        case Scale::Blues:         return "BLUES";
        case Scale::Dorian:        return "DORIAN";
        case Scale::Mixolydian:    return "MIXOLYDIAN";
        default:                   return "UNKNOWN";
    }
}

/**
 * Get semitone intervals for each scale.
 * Returns array of semitone offsets from root for each scale degree.
 * Array size is fixed at 16 to cover all possible keys.
 */
inline std::array<int, 16> getScaleIntervals(Scale scale) {
    switch (scale) {
        case Scale::Chromatic:
            // 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
            return {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
            
        case Scale::Major:
            // W-W-H-W-W-W-H: C D E F G A B C D E F G A B C D
            // Intervals: 0, 2, 4, 5, 7, 9, 11, 12(+octave), ...
            return {0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24, 26};
            
        case Scale::Minor:
            // W-H-W-W-H-W-W: A B C D E F G A B C D E F G A B
            // Intervals: 0, 2, 3, 5, 7, 8, 10, 12, ...
            return {0, 2, 3, 5, 7, 8, 10, 12, 14, 15, 17, 19, 20, 22, 24, 26};
            
        case Scale::PentatonicMaj:
            // Major pentatonic: 1, 2, 3, 5, 6 (no 4th or 7th)
            // Intervals: 0, 2, 4, 7, 9, 12, 14, 16, 19, 21, ...
            return {0, 2, 4, 7, 9, 12, 14, 16, 19, 21, 24, 26, 28, 31, 33, 36};
            
        case Scale::PentatonicMin:
            // Minor pentatonic: 1, b3, 4, 5, b7
            // Intervals: 0, 3, 5, 7, 10, 12, 15, 17, 19, 22, ...
            return {0, 3, 5, 7, 10, 12, 15, 17, 19, 22, 24, 27, 29, 31, 34, 36};
            
        case Scale::Blues:
            // Blues: 1, b3, 4, #4/b5, 5, b7
            // Intervals: 0, 3, 5, 6, 7, 10, 12, 15, 17, 18, 19, 22, ...
            return {0, 3, 5, 6, 7, 10, 12, 15, 17, 18, 19, 22, 24, 27, 29, 30};
            
        case Scale::Dorian:
            // Dorian: W-H-W-W-W-H-W
            // Intervals: 0, 2, 3, 5, 7, 9, 10, 12, ...
            return {0, 2, 3, 5, 7, 9, 10, 12, 14, 15, 17, 19, 21, 22, 24, 26};
            
        case Scale::Mixolydian:
            // Mixolydian: W-W-H-W-W-H-W
            // Intervals: 0, 2, 4, 5, 7, 9, 10, 12, ...
            return {0, 2, 4, 5, 7, 9, 10, 12, 14, 16, 17, 19, 21, 22, 24, 26};
            
        default:
            return {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    }
}

/**
 * Map a raw key (1-16) to the actual semitone offset based on scale and octave.
 * 
 * @param key Raw key input (1-16)
 * @param scale The musical scale to use
 * @param octaveOffset Octave offset (-3 to +3), each unit = 12 semitones
 * @return The mapped key value for storage in the Note struct
 * 
 * The returned value is designed to work with SoundSlot::getPitchMultiplier(),
 * where key 8 is the root note and each unit is a semitone.
 */
inline int mapKeyToSemitone(int key, Scale scale, int octaveOffset) {
    // Clamp key to valid range
    key = (key < 1) ? 1 : (key > 16) ? 16 : key;
    
    // Get the scale intervals
    auto intervals = getScaleIntervals(scale);
    
    // Key 1 maps to intervals[0], key 16 maps to intervals[15]
    int scaleOffset = intervals[key - 1];
    
    // Apply octave offset (12 semitones per octave)
    int totalOffset = scaleOffset + (octaveOffset * 12);
    
    // The pitch calculation uses key 8 as root (0 semitones)
    // So we add 8 to center around the root
    // Key 1 with chromatic scale and octave 0 should give key=8 (root)
    // Actually, let's make key 1 = root. So mapped key = 8 + totalOffset
    int mappedKey = 8 + totalOffset;
    
    // Clamp to reasonable MIDI-like range (though the system can handle beyond)
    // Keep it in a range that makes sense for pitch multiplier
    return mappedKey;
}

/**
 * Get the number of scales available.
 */
inline int getScaleCount() {
    return static_cast<int>(Scale::COUNT);
}

/**
 * Cycle to the next scale.
 */
inline Scale nextScale(Scale current) {
    int next = (static_cast<int>(current) + 1) % static_cast<int>(Scale::COUNT);
    return static_cast<Scale>(next);
}

/**
 * Cycle to the previous scale.
 */
inline Scale prevScale(Scale current) {
    int prev = static_cast<int>(current) - 1;
    if (prev < 0) prev = static_cast<int>(Scale::COUNT) - 1;
    return static_cast<Scale>(prev);
}
