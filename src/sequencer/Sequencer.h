#pragma once

#include "Pattern.h"
#include "../sound/SoundBank.h"
#include "../core/AudioEngine.h"
#include <array>
#include <vector>
#include <cstdint>

class Sequencer {
public:
    static constexpr int NUM_PATTERNS = 99;
    static constexpr int MAX_CHAIN_LENGTH = 128;

    Sequencer(SoundBank& soundBank, AudioEngine& audio);

    // Playback control
    void togglePlay();
    void stop();
    bool isPlaying() const { return m_playing; }

    // Pattern selection
    void setPattern(int index);
    int getCurrentPatternIndex() const { return m_currentPattern; }
    Pattern& getPattern(int index);

    // Step recording
    void recordStep(int soundSlot, int key);

    // Update (call each frame)
    void update();

    // Position
    int getCurrentStep() const { return m_currentStep; }

    // BPM
    void cycleBPM();
    void setBPM(int bpm);
    int getBPM() const { return m_bpm; }
    void setSwing(float swing) { m_swing = swing; }
    float getSwing() const { return m_swing; }

    // Pattern chaining
    void clearChain();
    void addToChain(int patternIndex);
    void setChainSlot(int slotIndex, int patternIndex);  // Set specific slot
    void setChainLength(int length); // Resize chain
    void shrinkChain(); // Decrease chain length
    void extendChain(); // Increase chain length
    bool isChaining() const { return m_chainLength > 0; }
    const std::vector<int>& getChain() const { return m_chain; }
    int getChainPosition() const { return m_chainPosition; }
    int getChainLength() const { return m_chainLength; }
    
    // Copy pattern
    void copyPattern(int fromPattern, int toPattern);
    
    // Clear current pattern
    void clearCurrentPattern();

    // Chain playback control
    void setChainActive(bool active);
    bool isChainActive() const { return m_chainActive; }

private:
    void advanceStep();
    void playStep(const Step& step);
    void applyStepEffect(SoundSlot& slot, StepEffect effect, const EffectParams& params);
    
    SoundBank& m_soundBank;
    AudioEngine& m_audio;
    
    std::array<Pattern, NUM_PATTERNS> m_patterns;
    int m_currentPattern = 0;
    int m_currentStep = 0;
    bool m_playing = false;
    
    // Timing
    int m_bpm = 120;
    float m_swing = 0.0f;
    uint32_t m_lastStepTime = 0;
    
    // Pattern chain
    std::vector<int> m_chain;     // Sparse: only slots with assigned patterns
    int m_chainLength = 0;        // How many slots to display/loop through
    int m_chainPosition = 0;
    bool m_chainActive = false;   // Whether to play the chain loop or single pattern
    
    int m_lastValidPatternLength = 16;
};
