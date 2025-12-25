#pragma once

#include <vector>
#include <array>
#include <cstdint>
#include <string>

enum class SoundMode {
    Melodic,  // Keys 1-16 = chromatic scale
    Drum      // Keys 1-16 = 16 slices
};

struct SoundSlot {
    std::vector<int16_t> samples;
    std::string filename;  // Name of loaded sample (e.g., "kick.wav")
    SoundMode mode = SoundMode::Drum;
    
    // Parameters (0.0 - 1.0 range, mapped appropriately)
    float pitch = 0.5f;      // 0.5 = normal, 0 = -12 semitones, 1 = +12 semitones
    float volume = 0.75f;
    float filterCutoff = 1.0f;
    float resonance = 0.0f;
    float trimStart = 0.0f;
    float trimLength = 1.0f;
    
    // Drum mode: slice points (as fractions of total length)
    std::array<float, 17> slicePoints;  // 17 points for up to 16 slices
    int numSlices = 0;  // Number of active slices (0 = no slicing, full sample plays)
    std::array<bool, 17> sliceThrough; // Through mode for each slice (plays to end of sample)

    SoundSlot();
    
    // Get actual pitch multiplier
    float getPitchMultiplier(int key = 8) const;
    
    // Get slice boundaries for drum mode
    void getSlice(int key, int& startSample, int& length) const;
    
    // Get trimmed boundaries for melodic mode
    void getTrimmed(int& startSample, int& length) const;
    
    // Auto-slice for drum mode (transient detection)
    void autoSlice();
    
    // Manual slice management
    void addSliceAt(float position);  // Add a slice at position (0.0-1.0)
    void clearSlices();               // Remove all slices
    
    // Through mode management
    void setSliceThrough(int index, bool through);
    bool getSliceThrough(int index) const;
    
    bool isEmpty() const { return samples.empty(); }
    float getDurationSeconds() const;
};
