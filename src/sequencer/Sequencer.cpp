#include "Sequencer.h"
#include <algorithm>
#include <SDL2/SDL.h>  // For SDL_GetTicks timing

Sequencer::Sequencer(SoundBank& soundBank, AudioEngine& audio)
    : m_soundBank(soundBank)
    , m_audio(audio)
{
}

void Sequencer::togglePlay() {
    m_playing = !m_playing;
    if (m_playing) {
        m_currentStep = 0;
        m_chainPosition = 0;
        m_lastStepTime = SDL_GetTicks();
    } else {
        m_audio.stopAll();
    }
}

void Sequencer::stop() {
    m_playing = false;
    m_currentStep = 0;
    m_chainPosition = 0;
    m_audio.stopAll();
}

void Sequencer::setPattern(int index) {
    m_currentPattern = std::clamp(index, 0, NUM_PATTERNS - 1);
}

Pattern& Sequencer::getPattern(int index) {
    return m_patterns[std::clamp(index, 0, NUM_PATTERNS - 1)];
}

void Sequencer::recordStep(int soundSlot, int key) {
    if (!m_playing) return;
    
    m_patterns[m_currentPattern].setStep(m_currentStep, soundSlot, key);
}

void Sequencer::update() {
    if (!m_playing) return;
    
    uint32_t now = SDL_GetTicks();
    
    // Calculate step duration
    float stepDuration = 60000.0f / m_bpm / 4.0f;  // 16th notes
    
    // Apply swing to even steps
    if (m_currentStep % 2 == 1) {
        stepDuration *= (1.0f + m_swing * 0.5f);
    } else if (m_currentStep % 2 == 0 && m_currentStep > 0) {
        stepDuration *= (1.0f - m_swing * 0.5f);
    }
    
    if (now - m_lastStepTime >= static_cast<uint32_t>(stepDuration)) {
        advanceStep();
        m_lastStepTime = now;
    }
}

void Sequencer::advanceStep() {
    int currentLength = 16;  // Default length
    bool isGap = false;
    
    // Determine pattern context
    if (m_chainLength > 0) {
        // Chain Mode Logic
        int patternIndex = -1;
        if (m_chainPosition < static_cast<int>(m_chain.size())) {
            patternIndex = m_chain[m_chainPosition];
        }
        
        if (patternIndex >= 0 && patternIndex < NUM_PATTERNS) {
            // Valid pattern in chain
            const Pattern& pattern = m_patterns[patternIndex];
            currentLength = pattern.length;
            m_lastValidPatternLength = currentLength;
            
            // Play step
            const Step& step = pattern.steps[m_currentStep];
            if (step.hasNotes()) {
                playStep(step);
            }
        } else {
            // Gap in chain - play silence
            isGap = true;
            currentLength = m_lastValidPatternLength;
        }
    } else {
        // Normal Mode Logic
        const Pattern& pattern = m_patterns[m_currentPattern];
        currentLength = pattern.length;
        
        const Step& step = pattern.steps[m_currentStep];
        if (step.hasNotes()) {
            playStep(step);
        }
    }
    
    // Advance step
    m_currentStep++;
    if (m_currentStep >= currentLength) {
        m_currentStep = 0;
        
        // Advance chain position if in chain mode
        if (m_chainLength > 0) {
            m_chainPosition++;
            if (m_chainPosition >= m_chainLength) {
                m_chainPosition = 0;
            }
        }
    }
}

void Sequencer::playStep(const Step& step) {
    // Play ALL notes in this step (polyphonic)
    for (const Note& note : step.notes) {
        SoundSlot& slot = m_soundBank.getSound(note.soundSlot);
        
        float originalPitch = slot.pitch;
        float originalVolume = slot.volume;
        float originalFilter = slot.filterCutoff;
        float originalResonance = slot.resonance;
        
        if (note.hasPitchLock) slot.pitch = note.pitchLock;
        if (note.hasVolumeLock) slot.volume = note.volumeLock;
        if (note.hasFilterLock) slot.filterCutoff = note.filterLock;
        if (note.hasResonanceLock) slot.resonance = note.resonanceLock;
        
        // Play
        m_soundBank.playSound(note.soundSlot, note.key, m_audio);
        
        // Restore
        slot.pitch = originalPitch;
        slot.volume = originalVolume;
        slot.filterCutoff = originalFilter;
        slot.resonance = originalResonance;
    }
}

void Sequencer::cycleBPM() {
    // Cycle through preset BPMs
    if (m_bpm == 80) m_bpm = 120;
    else if (m_bpm == 120) m_bpm = 140;
    else m_bpm = 80;
}

void Sequencer::setBPM(int bpm) {
    m_bpm = std::clamp(bpm, 60, 240);
}

void Sequencer::clearChain() {
    m_chain.clear();
    m_chainLength = 0;
    m_chainPosition = 0;
}

void Sequencer::addToChain(int patternIndex) {
    if (m_chain.size() >= MAX_CHAIN_LENGTH) return;
    m_chain.push_back(std::clamp(patternIndex, 0, NUM_PATTERNS - 1));
}

void Sequencer::setChainSlot(int slotIndex, int patternIndex) {
    if (slotIndex < 0 || slotIndex >= m_chainLength) return;  // Only allow setting within current length
    
    // Ensure chain vector is big enough for this slot
    if (slotIndex >= static_cast<int>(m_chain.size())) {
        m_chain.resize(slotIndex + 1, -1);  // -1 means "no pattern assigned"
    }
    
    m_chain[slotIndex] = std::clamp(patternIndex, 0, NUM_PATTERNS - 1);
}

void Sequencer::setChainLength(int length) {
    if (length < 1) length = 1;
    if (length > MAX_CHAIN_LENGTH) length = MAX_CHAIN_LENGTH;
    
    m_chainLength = length;
    
    // Clamp chain position if it's now out of bounds
    if (m_chainPosition >= m_chainLength) {
        m_chainPosition = 0;
    }
}

void Sequencer::shrinkChain() {
    setChainLength(m_chainLength - 1);
}

void Sequencer::extendChain() {
    setChainLength(m_chainLength + 1);
}

void Sequencer::copyPattern(int fromPattern, int toPattern) {
    fromPattern = std::clamp(fromPattern, 0, NUM_PATTERNS - 1);
    toPattern = std::clamp(toPattern, 0, NUM_PATTERNS - 1);
    m_patterns[toPattern] = m_patterns[fromPattern];
}

void Sequencer::clearCurrentPattern() {
    m_patterns[m_currentPattern].clear();
}
