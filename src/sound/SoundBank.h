#pragma once

#include "SoundSlot.h"
#include "../core/AudioEngine.h"
#include <array>

class SoundBank {
public:
    // 32 total slots: 16 melodic (0-15) + 16 drum (16-31)
    static constexpr int NUM_MELODIC_SLOTS = 16;
    static constexpr int NUM_DRUM_SLOTS = 16;
    static constexpr int NUM_SLOTS = NUM_MELODIC_SLOTS + NUM_DRUM_SLOTS;
    static constexpr float MAX_RECORD_SECONDS = 40.0f;

    SoundBank();

    // Sound access
    SoundSlot& getSound(int index);
    const SoundSlot& getSound(int index) const;
    
    // Get sound in a specific bank (0=melodic, 1=drum)
    SoundSlot& getSoundInBank(int bank, int index);
    const SoundSlot& getSoundInBank(int bank, int index) const;
    int getSlotIndex(int bank, int index) const;

    // Play a sound
    void playSound(int slotIndex, int key, AudioEngine& audio);
    void playSoundInBank(int bank, int index, int key, AudioEngine& audio);

    // Set/replace a sound
    void setSound(int slotIndex, std::vector<int16_t> samples);

    // Delete a sound
    void deleteSound(int slotIndex);

    // Copy sound
    void copySound(int fromSlot, int toSlot);

    // Parameter adjustment (fxPage: 0=pitch/vol, 1=filter, 2=trim)
    void adjustParamA(int slotIndex, int fxPage, int delta);
    void adjustParamB(int slotIndex, int fxPage, int delta);

    // Memory tracking
    float getTotalUsedSeconds() const;
    float getRemainingSeconds() const;
    
    // Active pad counts (how many pads are shown/usable in each bank)
    int getActiveMelodicCount() const { return m_activeMelodicCount; }
    int getActiveDrumCount() const { return m_activeDrumCount; }
    void setActiveMelodicCount(int count);
    void setActiveDrumCount(int count);
    void adjustActiveMelodicCount(int delta);
    void adjustActiveDrumCount(int delta);
    
    // Check slot type (uses fixed boundary: 0-15=melodic, 16-31=drum)
    bool isMelodicSlot(int index) const { return index < NUM_MELODIC_SLOTS; }
    bool isDrumSlot(int index) const { return index >= NUM_MELODIC_SLOTS; }

private:
    std::array<SoundSlot, NUM_SLOTS> m_slots;
    int m_activeMelodicCount = 8;  // Active melodic pads (1-16)
    int m_activeDrumCount = 8;     // Active drum pads (1-16)
    
    void updateSlotModes();
};
