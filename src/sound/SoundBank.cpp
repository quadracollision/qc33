#include "SoundBank.h"
#include <algorithm>

SoundBank::SoundBank() {
    updateSlotModes();
}

void SoundBank::updateSlotModes() {
    // Fixed boundary: 0-15 = melodic, 16-31 = drum
    for (int i = 0; i < NUM_MELODIC_SLOTS; i++) {
        m_slots[i].mode = SoundMode::Melodic;
    }
    for (int i = NUM_MELODIC_SLOTS; i < NUM_SLOTS; i++) {
        m_slots[i].mode = SoundMode::Drum;
    }
}

void SoundBank::setActiveMelodicCount(int count) {
    m_activeMelodicCount = std::clamp(count, 1, NUM_MELODIC_SLOTS);
}

void SoundBank::setActiveDrumCount(int count) {
    m_activeDrumCount = std::clamp(count, 1, NUM_DRUM_SLOTS);
}

void SoundBank::adjustActiveMelodicCount(int delta) {
    setActiveMelodicCount(m_activeMelodicCount + delta);
}

void SoundBank::adjustActiveDrumCount(int delta) {
    setActiveDrumCount(m_activeDrumCount + delta);
}

SoundSlot& SoundBank::getSound(int index) {
    return m_slots[std::clamp(index, 0, NUM_SLOTS - 1)];
}

const SoundSlot& SoundBank::getSound(int index) const {
    return m_slots[std::clamp(index, 0, NUM_SLOTS - 1)];
}

int SoundBank::getSlotIndex(int bank, int index) const {
    // Bank 0 = melodic (slots 0-15), Bank 1 = drum (slots 16-31)
    int baseIndex = bank * 16;
    return std::clamp(baseIndex + index, 0, NUM_SLOTS - 1);
}

SoundSlot& SoundBank::getSoundInBank(int bank, int index) {
    return m_slots[getSlotIndex(bank, index)];
}

const SoundSlot& SoundBank::getSoundInBank(int bank, int index) const {
    return m_slots[getSlotIndex(bank, index)];
}

void SoundBank::playSound(int slotIndex, int key, AudioEngine& audio) {
    slotIndex = std::clamp(slotIndex, 0, NUM_SLOTS - 1);
    const SoundSlot& slot = m_slots[slotIndex];
    
    if (slot.isEmpty()) return;

    int startSample, length;
    float pitch = slot.getPitchMultiplier(key);
    
    if (slot.mode == SoundMode::Melodic) {
        slot.getTrimmed(startSample, length);
    } else {
        slot.getSlice(key, startSample, length);
    }
    
    audio.playSound(slot.samples, startSample, length, pitch, slot.volume);
}

void SoundBank::playSoundInBank(int bank, int index, int key, AudioEngine& audio) {
    playSound(getSlotIndex(bank, index), key, audio);
}

void SoundBank::setSound(int slotIndex, std::vector<int16_t> samples) {
    slotIndex = std::clamp(slotIndex, 0, NUM_SLOTS - 1);
    
    // Check memory limit
    float currentUsed = getTotalUsedSeconds();
    float newDuration = static_cast<float>(samples.size()) / AudioEngine::SAMPLE_RATE;
    float existingDuration = m_slots[slotIndex].getDurationSeconds();
    
    if (currentUsed - existingDuration + newDuration > MAX_RECORD_SECONDS) {
        // Truncate to fit
        int maxSamples = static_cast<int>((MAX_RECORD_SECONDS - currentUsed + existingDuration) * 
                                          AudioEngine::SAMPLE_RATE);
        if (maxSamples <= 0) return;
        samples.resize(maxSamples);
    }
    
    m_slots[slotIndex].samples = std::move(samples);
    
    // Auto-slice for drum sounds is disabled by default now
    // User must manually slice or use the "Slice by Transient" function
    // if (!isMelodicSlot(slotIndex)) {
    //     m_slots[slotIndex].autoSlice();
    // }
}

void SoundBank::deleteSound(int slotIndex) {
    slotIndex = std::clamp(slotIndex, 0, NUM_SLOTS - 1);
    m_slots[slotIndex].samples.clear();
}

void SoundBank::copySound(int fromSlot, int toSlot) {
    fromSlot = std::clamp(fromSlot, 0, NUM_SLOTS - 1);
    toSlot = std::clamp(toSlot, 0, NUM_SLOTS - 1);
    
    if (fromSlot == toSlot) return;
    
    m_slots[toSlot] = m_slots[fromSlot];
    
    // Update mode based on destination
    if (isMelodicSlot(toSlot)) {
        m_slots[toSlot].mode = SoundMode::Melodic;
    } else {
        m_slots[toSlot].mode = SoundMode::Drum;
    }
}

void SoundBank::adjustParamA(int slotIndex, int fxPage, int delta) {
    slotIndex = std::clamp(slotIndex, 0, NUM_SLOTS - 1);
    SoundSlot& slot = m_slots[slotIndex];
    
    float step = 0.02f * delta;
    
    switch (fxPage) {
        case 0:  // Pitch
            slot.pitch = std::clamp(slot.pitch + step, 0.0f, 1.0f);
            break;
        case 1:  // Filter cutoff
            slot.filterCutoff = std::clamp(slot.filterCutoff + step, 0.0f, 1.0f);
            break;
        case 2:  // Trim start
            slot.trimStart = std::clamp(slot.trimStart + step, 0.0f, 1.0f - slot.trimLength);
            break;
    }
}

void SoundBank::adjustParamB(int slotIndex, int fxPage, int delta) {
    slotIndex = std::clamp(slotIndex, 0, NUM_SLOTS - 1);
    SoundSlot& slot = m_slots[slotIndex];
    
    float step = 0.02f * delta;
    
    switch (fxPage) {
        case 0:  // Volume
            slot.volume = std::clamp(slot.volume + step, 0.0f, 1.0f);
            break;
        case 1:  // Resonance
            slot.resonance = std::clamp(slot.resonance + step, 0.0f, 1.0f);
            break;
        case 2:  // Trim length
            slot.trimLength = std::clamp(slot.trimLength + step, 0.01f, 1.0f - slot.trimStart);
            break;
    }
}

float SoundBank::getTotalUsedSeconds() const {
    float total = 0;
    for (const auto& slot : m_slots) {
        total += slot.getDurationSeconds();
    }
    return total;
}

float SoundBank::getRemainingSeconds() const {
    return MAX_RECORD_SECONDS - getTotalUsedSeconds();
}
