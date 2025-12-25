#include "SoundSlot.h"
#include "../core/AudioEngine.h"
#include <cmath>
#include <algorithm>

SoundSlot::SoundSlot() {
    // Initialize with NO slice markers - just start and end
    // All slices point to start (plays full sample for every key until user adds markers)
    for (int i = 0; i <= 16; i++) {
        slicePoints[i] = (i == 0) ? 0.0f : 1.0f;  // All point to end except first
        sliceThrough[i] = false; // Default: normal slicing (stops at next slice)
    }
}

float SoundSlot::getPitchMultiplier(int key) const {
    // Base pitch from parameter (pitch 0.5 = normal)
    float basePitch = std::pow(2.0f, (pitch - 0.5f) * 2.0f);  // ±12 semitones
    
    if (mode == SoundMode::Melodic) {
        // Key 8 is the root note, each key is a semitone
        int semitones = key - 8;
        return basePitch * std::pow(2.0f, semitones / 12.0f);
    }
    
    return basePitch;
}

void SoundSlot::getSlice(int key, int& startSample, int& length) const {
    if (samples.empty()) {
        startSample = 0;
        length = 0;
        return;
    }
    
    int sliceIndex = std::clamp(key - 1, 0, 15);
    int totalSamples = static_cast<int>(samples.size());
    
    startSample = static_cast<int>(slicePoints[sliceIndex] * totalSamples);
    
    // Determine end point
    int endSample;
    if (sliceThrough[sliceIndex]) {
        // Through mode: play to the very end of the sample
        endSample = totalSamples;
    } else {
        // Normal mode: play to the start of the next slice
        endSample = static_cast<int>(slicePoints[sliceIndex + 1] * totalSamples);
    }
    
    length = endSample - startSample;
}

void SoundSlot::getTrimmed(int& startSample, int& length) const {
    if (samples.empty()) {
        startSample = 0;
        length = 0;
        return;
    }
    
    int totalSamples = static_cast<int>(samples.size());
    startSample = static_cast<int>(trimStart * totalSamples);
    length = static_cast<int>(trimLength * totalSamples);
    
    // Clamp to valid range
    startSample = std::clamp(startSample, 0, totalSamples - 1);
    length = std::clamp(length, 1, totalSamples - startSample);
}

void SoundSlot::autoSlice() {
    if (samples.empty()) return;
    
    // Simple auto-slice: detect transients by looking at amplitude changes
    int totalSamples = static_cast<int>(samples.size());
    int windowSize = totalSamples / 64;  // Analyze in 64 windows
    if (windowSize < 1) windowSize = 1;
    
    std::vector<float> energies;
    for (int i = 0; i < totalSamples; i += windowSize) {
        float energy = 0;
        int end = std::min(i + windowSize, totalSamples);
        for (int j = i; j < end; j++) {
            energy += std::abs(samples[j]);
        }
        energies.push_back(energy / windowSize);
    }
    
    // Find peaks (transients)
    std::vector<int> transients;
    transients.push_back(0);
    
    float threshold = 0.3f;
    float maxEnergy = *std::max_element(energies.begin(), energies.end());
    
    for (size_t i = 1; i < energies.size(); i++) {
        if (energies[i] > energies[i-1] * 1.5f && 
            energies[i] > maxEnergy * threshold) {
            transients.push_back(static_cast<int>(i * windowSize));
        }
    }
    
    // Distribute into 16 slices
    numSlices = 0; // Reset count
    if (transients.size() >= 16) {
        // Use first 16 transients
        for (int i = 0; i < 16; i++) {
            slicePoints[i] = static_cast<float>(transients[i]) / totalSamples;
        }
        numSlices = 15; // 0-15 used
        slicePoints[16] = 1.0f;
    } else {
        // Use found transients
        for (size_t i = 0; i < transients.size(); i++) {
            slicePoints[i] = static_cast<float>(transients[i]) / totalSamples;
        }
        numSlices = transients.size() - 1;
        
        // Fill remaining with equal divisions from the end of transients to 1.0
        float lastPoint = slicePoints[numSlices];
        float remainingSlices = 16 - numSlices;
        float step = (1.0f - lastPoint) / remainingSlices;
        
        for (int i = numSlices + 1; i <= 16; i++) {
            slicePoints[i] = lastPoint + step * (i - numSlices);
        }
    }
    
    // Reset all through modes on auto-slice
    for(int i=0; i<17; ++i) sliceThrough[i] = false;
}

float SoundSlot::getDurationSeconds() const {
    return static_cast<float>(samples.size()) / AudioEngine::SAMPLE_RATE;
}

void SoundSlot::addSliceAt(float position) {
    if (numSlices >= 16) return;  // Max 16 slices
    
    position = std::clamp(position, 0.01f, 0.99f);  // Keep away from edges
    
    // Insert in sorted order
    int insertIdx = 1;  // After the start (0.0)
    for (int i = 1; i <= numSlices; i++) {
        if (slicePoints[i] > position) {
            insertIdx = i;
            break;
        }
        insertIdx = i + 1;
    }
    
    // Shift existing points right
    for (int i = numSlices + 1; i > insertIdx; i--) {
        slicePoints[i] = slicePoints[i - 1];
        sliceThrough[i] = sliceThrough[i - 1]; // Shift property too
    }
    
    // Insert new point
    slicePoints[insertIdx] = position;
    sliceThrough[insertIdx] = false; // New slice defaults to normal
    numSlices++;
    
    // Ensure end is always 1.0
    slicePoints[numSlices + 1] = 1.0f;
}

void SoundSlot::clearSlices() {
    numSlices = 0;
    slicePoints[0] = 0.0f;
    slicePoints[1] = 1.0f;
    for(int i=0; i<17; ++i) sliceThrough[i] = false;
}

void SoundSlot::setSliceThrough(int index, bool through) {
    if (index >= 0 && index < 16) {
        sliceThrough[index] = through;
    }
}

bool SoundSlot::getSliceThrough(int index) const {
    if (index >= 0 && index < 16) {
        return sliceThrough[index];
    }
    return false;
}
