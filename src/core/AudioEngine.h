#pragma once

#include <vector>
#include <cstdint>
#include <memory>

// Forward declaration
class JuceAudioEngine;

/**
 * AudioEngine wrapper that maintains API compatibility while using JUCE internally.
 * 
 * This class provides the same interface as the original SDL-based engine,
 * allowing existing code (SoundBank, Sequencer) to work unchanged.
 */
class AudioEngine {
public:
    static constexpr int SAMPLE_RATE = 44100;
    static constexpr int CHANNELS = 2;
    static constexpr int BUFFER_SIZE = 512;

    AudioEngine();
    ~AudioEngine();

    bool init();
    void shutdown();

    // Play a sound (samples, start position, length, pitch multiplier, volume)
    void playSound(const std::vector<int16_t>& samples, int startSample, int length,
                   float pitch = 1.0f, float volume = 1.0f);
    
    // Stop all sounds
    void stopAll();

    // Recording
    void startRecording();
    std::vector<int16_t> stopRecording();
    bool isRecording() const;

    // New: ADSR envelope control (for future use)
    void setADSR(float attack, float decay, float sustain, float release);

    // Audio device selection
    std::vector<std::string> getOutputDeviceNames();
    std::string getCurrentOutputDeviceName() const;
    bool setOutputDevice(const std::string& deviceName);

private:
    std::unique_ptr<JuceAudioEngine> m_impl;
};
