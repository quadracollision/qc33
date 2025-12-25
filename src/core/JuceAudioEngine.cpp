#include "JuceAudioEngine.h"
#include <cstring>
#include <cmath>
#include <algorithm>
#include <iostream>

JuceAudioEngine::JuceAudioEngine() = default;

JuceAudioEngine::~JuceAudioEngine() {
    shutdown();
}

bool JuceAudioEngine::init() {
    if (m_initialized) return true;

    // Initialize JUCE message manager for this thread
    juce::MessageManager::getInstance();

    // Check for PulseAudio and prefer it if available (handles device switching better)
    const auto& types = m_deviceManager.getAvailableDeviceTypes();
    for (auto* type : types) {
        if (type->getTypeName() == "PulseAudio") {
            m_deviceManager.setCurrentAudioDeviceType("PulseAudio", true);
            std::cout << "Setting preferred audio backend to PulseAudio" << std::endl;
            break;
        }
    }

    // Setup audio device
    juce::String error = m_deviceManager.initialise(
        1,              // numInputChannels (for recording)
        2,              // numOutputChannels
        nullptr,        // savedState
        true,           // selectDefaultDeviceOnFailure
        {},             // preferredDefaultDeviceName
        nullptr         // preferredSetupOptions
    );

    if (error.isNotEmpty()) {
        std::cerr << "JUCE Audio Error: " << error.toStdString() << std::endl;
        return false;
    }

    // Set up audio callback
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    m_deviceManager.getAudioDeviceSetup(setup);
    setup.sampleRate = SAMPLE_RATE;
    setup.bufferSize = BUFFER_SIZE;
    
    error = m_deviceManager.setAudioDeviceSetup(setup, true);
    if (error.isNotEmpty()) {
        std::cerr << "JUCE Audio Setup Warning: " << error.toStdString() << std::endl;
        // Continue anyway, will use default settings
    }

    // Add this as the audio callback
    m_deviceManager.addAudioCallback(this);
    
    m_initialized = true;
    std::cout << "JUCE Audio Engine initialized" << std::endl;
    
    // Print device info
    if (auto* device = m_deviceManager.getCurrentAudioDevice()) {
        std::cout << "  Device: " << device->getName().toStdString() << std::endl;
        std::cout << "  Sample rate: " << device->getCurrentSampleRate() << std::endl;
        std::cout << "  Buffer size: " << device->getCurrentBufferSizeSamples() << std::endl;
    }

    return true;
}

void JuceAudioEngine::shutdown() {
    if (!m_initialized) return;
    
    m_deviceManager.removeAudioCallback(this);
    m_deviceManager.closeAudioDevice();
    m_initialized = false;
    
    // Clean up the MessageManager singleton to prevent leak warnings
    juce::MessageManager::deleteInstance();
}

void JuceAudioEngine::playSound(const std::vector<int16_t>& samples, int startSample, int length,
                                 float pitch, float volume) {
    if (samples.empty() || length <= 0) return;

    std::lock_guard<std::mutex> lock(m_voiceMutex);
    
    // Find free voice
    int voiceIndex = -1;
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!m_voices[i].active) {
            voiceIndex = i;
            break;
        }
    }
    

    
    // Voice stealing: find oldest/lowest envelope if no free voice
    if (voiceIndex < 0) {
        float lowestEnvelope = 2.0f;
        for (int i = 0; i < MAX_VOICES; i++) {
            if (m_voices[i].envelope < lowestEnvelope) {
                lowestEnvelope = m_voices[i].envelope;
                voiceIndex = i;
            }
        }
    }
    
    if (voiceIndex < 0) voiceIndex = 0;  // Fallback
    
    Voice& v = m_voices[voiceIndex];
    v.samples = samples.data();
    v.startOffset = startSample;
    v.totalLength = std::min(length, (int)samples.size() - startSample);
    v.position = 0.0f;
    v.pitch = pitch;
    v.volume = volume;
    v.envelope = 0.0f;
    v.releasing = false;
    v.attackRate = m_attack > 0.0f ? 1.0f / (m_attack * static_cast<float>(m_currentSampleRate)) : 1.0f;
    v.releaseRate = m_release > 0.0f ? 1.0f / (m_release * static_cast<float>(m_currentSampleRate)) : 1.0f;
    v.active = true;
    v.active = true;
}

void JuceAudioEngine::stopAll() {
    std::lock_guard<std::mutex> lock(m_voiceMutex);
    for (int i = 0; i < MAX_VOICES; i++) {
        m_voices[i].releasing = true;  // Trigger release instead of hard stop
    }
}

void JuceAudioEngine::startRecording() {
    std::lock_guard<std::mutex> lock(m_recordMutex);
    m_recordBuffer.clear();
    m_recording = true;
}

std::vector<int16_t> JuceAudioEngine::stopRecording() {
    m_recording = false;
    
    std::lock_guard<std::mutex> lock(m_recordMutex);
    
    // Convert float buffer to int16
    std::vector<int16_t> result;
    result.reserve(m_recordBuffer.size());
    
    for (float sample : m_recordBuffer) {
        int16_t s = static_cast<int16_t>(std::clamp(sample * 32767.0f, -32768.0f, 32767.0f));
        result.push_back(s);
    }
    
    m_recordBuffer.clear();
    return result;
}

void JuceAudioEngine::setADSR(float attack, float decay, float sustain, float release) {
    m_attack = std::max(0.001f, attack);
    m_decay = std::max(0.0f, decay);
    m_sustain = std::clamp(sustain, 0.0f, 1.0f);
    m_release = std::max(0.001f, release);
}

void JuceAudioEngine::audioDeviceIOCallbackWithContext(
    const float* const* inputChannelData,
    int numInputChannels,
    float* const* outputChannelData,
    int numOutputChannels,
    int numSamples,
    const juce::AudioIODeviceCallbackContext& /*context*/)
{
    // Clear output buffers
    for (int ch = 0; ch < numOutputChannels; ch++) {
        if (outputChannelData[ch]) {
            std::memset(outputChannelData[ch], 0, sizeof(float) * numSamples);
        }
    }

    // Process voices into output
    if (numOutputChannels >= 2) {
        processVoices(outputChannelData[0], outputChannelData[1], numSamples);
    } else if (numOutputChannels >= 1) {
        processVoices(outputChannelData[0], outputChannelData[0], numSamples);
    }

    // Recording: capture input
    if (m_recording && numInputChannels > 0 && inputChannelData[0]) {
        std::lock_guard<std::mutex> lock(m_recordMutex);
        for (int i = 0; i < numSamples; i++) {
            m_recordBuffer.push_back(inputChannelData[0][i]);
        }
    }
}

void JuceAudioEngine::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    m_currentSampleRate = device->getCurrentSampleRate();
    std::cout << "Audio device starting at " << m_currentSampleRate << " Hz" << std::endl;
}

void JuceAudioEngine::audioDeviceStopped() {
    std::cout << "Audio device stopped" << std::endl;
}

void JuceAudioEngine::processVoices(float* leftChannel, float* rightChannel, int numSamples) {
    std::lock_guard<std::mutex> lock(m_voiceMutex);

    for (int i = 0; i < MAX_VOICES; i++) {
        Voice& v = m_voices[i];
        if (!v.active) continue;

        for (int s = 0; s < numSamples; s++) {
            int pos = v.startOffset + static_cast<int>(v.position);
            
            // Check if we've reached the end
            if (pos >= v.startOffset + v.totalLength - 1) {
                v.releasing = true;
            }

            // Simple ADSR: attack then sustain, release when done
            if (!v.releasing) {
                // Attack phase
                v.envelope += v.attackRate;
                if (v.envelope > 1.0f) v.envelope = 1.0f;
            } else {
                // Release phase
                v.envelope -= v.releaseRate;
                if (v.envelope <= 0.0f) {
                    v.envelope = 0.0f;
                    v.active = false;
                    break;
                }
            }

            // Don't process if at end
            if (pos >= v.startOffset + v.totalLength - 1) {
                continue;
            }

            // Linear interpolation for pitch shifting
            float frac = v.position - std::floor(v.position);
            int16_t sample1 = v.samples[pos];
            int16_t sample2 = v.samples[pos + 1];
            
            // Convert to float [-1, 1]
            float s1 = static_cast<float>(sample1) / 32768.0f;
            float s2 = static_cast<float>(sample2) / 32768.0f;
            float sample = s1 * (1.0f - frac) + s2 * frac;

            // Micro fade-in for de-clicking (~0.7ms at 44.1kHz)
            // Creates a zero-crossing at the start to eliminate pops
            constexpr float DECLICK_SAMPLES = 32.0f;
            if (v.position < DECLICK_SAMPLES) {
                sample *= v.position / DECLICK_SAMPLES;
            }

            // Apply volume and envelope
            sample *= v.volume * v.envelope;

            // Mix into output (mono to stereo)
            leftChannel[s] += sample;
            rightChannel[s] += sample;

            // Advance position by pitch
            v.position += v.pitch;
        }
    }

    // Soft clipping / limiting
    for (int s = 0; s < numSamples; s++) {
        leftChannel[s] = std::tanh(leftChannel[s]);
        rightChannel[s] = std::tanh(rightChannel[s]);
    }
}

std::vector<std::string> JuceAudioEngine::getOutputDeviceNames() {
    std::vector<std::string> result;
    
    try {
        // Iterate through ALL available device types (ALSA, Pulse, etc.)
        // This ensures we see Bluetooth devices which route through PulseAudio/PipeWire
        const auto& deviceTypes = m_deviceManager.getAvailableDeviceTypes();
        
        for (auto* deviceType : deviceTypes) {
            if (!deviceType) continue;
            
            try {
                juce::String typeName = deviceType->getTypeName();
                juce::StringArray deviceNames = deviceType->getDeviceNames(false);  // false = output devices
                
                for (const auto& name : deviceNames) {
                    // Prefix with device type for clarity
                    std::string fullName = "[" + typeName.toStdString() + "] " + name.toStdString();
                    result.push_back(fullName);
                }
            } catch (...) {
                // Device type enumeration can fail if PulseAudio context is invalidated
                // (e.g., Bluetooth device disconnected mid-enumeration)
                std::cerr << "Warning: Failed to enumerate devices for type: " 
                          << (deviceType ? deviceType->getTypeName().toStdString() : "unknown") << std::endl;
            }
        }
    } catch (...) {
        std::cerr << "Warning: Failed to get audio device types" << std::endl;
    }
    
    return result;
}

std::string JuceAudioEngine::getCurrentOutputDeviceName() const {
    auto* device = m_deviceManager.getCurrentAudioDevice();
    auto* deviceType = m_deviceManager.getCurrentDeviceTypeObject();
    if (device && deviceType) {
        return "[" + deviceType->getTypeName().toStdString() + "] " + device->getName().toStdString();
    }
    return "";
}

bool JuceAudioEngine::setOutputDevice(const std::string& deviceName) {
    // Parse the "[Type] DeviceName" format
    std::string typeName;
    std::string actualDeviceName = deviceName;
    
    if (deviceName.size() > 2 && deviceName[0] == '[') {
        size_t closePos = deviceName.find(']');
        if (closePos != std::string::npos) {
            typeName = deviceName.substr(1, closePos - 1);
            actualDeviceName = deviceName.substr(closePos + 2);  // Skip "] "
        }
    }
    
    // Switch to the correct device type first if needed
    if (!typeName.empty()) {
        auto* currentType = m_deviceManager.getCurrentDeviceTypeObject();
        if (!currentType || currentType->getTypeName().toStdString() != typeName) {
            // Need to switch device type
            m_deviceManager.setCurrentAudioDeviceType(juce::String(typeName), true);
        }
    }
    
    juce::AudioDeviceManager::AudioDeviceSetup setup;
    m_deviceManager.getAudioDeviceSetup(setup);
    
    setup.outputDeviceName = juce::String(actualDeviceName);
    
    juce::String error = m_deviceManager.setAudioDeviceSetup(setup, true);
    
    if (error.isEmpty()) {
        std::cout << "Switched to audio device: " << actualDeviceName << " (" << typeName << ")" << std::endl;
        return true;
    } else {
        std::cerr << "Failed to switch audio device: " << error.toStdString() << std::endl;
        return false;
    }
}
