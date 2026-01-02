#pragma once

#include <array>
#include <vector>

// A single note event (sound + key)
struct Note {
    int soundSlot = 0;
    int key = 1;        // 1-16
    int effectId = -1;  // -1 = no effect
    
    // Parameter locks
    bool hasPitchLock = false;
    bool hasVolumeLock = false;
    bool hasFilterLock = false;
    bool hasResonanceLock = false;
    
    float pitchLock = 0.5f;
    float volumeLock = 0.75f;
    float filterLock = 1.0f;
    float resonanceLock = 0.0f;
};

// A step can contain multiple notes (polyphonic)
struct Step {
    static constexpr int MAX_NOTES = 8;  // Max notes per step
    
    std::vector<Note> notes;  // All notes on this step
    
    bool hasNotes() const { return !notes.empty(); }
    bool hasSound(int soundSlot) const;
    void addNote(int soundSlot, int key);
    void removeSound(int soundSlot);
    void clear() { notes.clear(); }
};

struct Pattern {
    static constexpr int MAX_STEPS = 64;
    static constexpr int DEFAULT_LENGTH = 16;
    
    std::array<Step, MAX_STEPS> steps;
    int length = DEFAULT_LENGTH;  // Active step count (1-64)
    
    void clear();
    void setStep(int stepIndex, int soundSlot, int key);
    void clearStep(int stepIndex);
    void clearSoundFromStep(int stepIndex, int soundSlot);
    void toggleStep(int stepIndex, int soundSlot, int key);
    
    // Length adjustment
    void setLength(int len);
    void incrementLength();
    void decrementLength();
};
