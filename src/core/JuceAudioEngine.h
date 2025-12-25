#pragma once

// JUCE module includes for audio engine
// Include individual JUCE modules directly

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>

#include <vector>
#include <cstdint>
#include <memory>
#include <atomic>
#include <mutex>

/**
 * JUCE-based audio engine for professional sample playback.
 * Provides polyphonic playback, ADSR envelopes, and prepares for future DSP.
 */
class JuceAudioEngine : public juce::AudioIODeviceCallback {
public:
    static constexpr int SAMPLE_RATE = 44100;
    static constexpr int CHANNELS = 2;
    static constexpr int BUFFER_SIZE = 512;
    static constexpr int MAX_VOICES = 64;

    JuceAudioEngine();
    ~JuceAudioEngine() override;

    bool init();
    void shutdown();

    // Play a sound (samples, start position, length, pitch multiplier, volume)
    void playSound(const std::vector<int16_t>& samples, int startSample, int length,
                   float pitch = 1.0f, float volume = 1.0f);
    
    // Stop all playing sounds
    void stopAll();

    // Recording
    void startRecording();
    std::vector<int16_t> stopRecording();
    bool isRecording() const { return m_recording.load(); }

    // ADSR envelope settings (for future use)
    void setADSR(float attack, float decay, float sustain, float release);

    // Audio device selection
    std::vector<std::string> getOutputDeviceNames();
    std::string getCurrentOutputDeviceName() const;
    bool setOutputDevice(const std::string& deviceName);

    // juce::AudioIODeviceCallback overrides
    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) override;
    
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

private:
    // Voice structure for polyphonic playback
    struct Voice {
        const int16_t* samples = nullptr;
        int totalLength = 0;
        int startOffset = 0;
        float position = 0.0f;  // Fractional position for pitch interpolation
        float pitch = 1.0f;
        float volume = 1.0f;
        bool active = false;
        
        // Simple ADSR state
        float envelope = 0.0f;
        float attackRate = 0.01f;
        float releaseRate = 0.001f;
        bool releasing = false;
    };

    void processVoices(float* leftChannel, float* rightChannel, int numSamples);
    
    juce::AudioDeviceManager m_deviceManager;
    
    Voice m_voices[MAX_VOICES];
    std::mutex m_voiceMutex;
    
    // ADSR settings
    float m_attack = 0.001f;   // Attack time in seconds
    float m_decay = 0.0f;      // Decay time
    float m_sustain = 1.0f;    // Sustain level
    float m_release = 0.01f;   // Release time
    
    // Recording
    std::atomic<bool> m_recording{false};
    std::vector<float> m_recordBuffer;
    std::mutex m_recordMutex;
    
    // Current sample rate from device
    double m_currentSampleRate = SAMPLE_RATE;
    
    bool m_initialized = false;
};
