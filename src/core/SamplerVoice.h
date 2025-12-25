#pragma once

// Placeholder for future SamplerVoice implementation using JUCE Synthesiser
// Currently using inline Voice struct in JuceAudioEngine

// This file will be expanded when we add:
// - Full ADSR with decay phase
// - Filter per voice
// - Modulation
// - Loop points

#include <juce_audio_basics/juce_audio_basics.h>

/**
 * Future: Full-featured sampler voice for juce::Synthesiser
 * 
 * This will replace the simple Voice struct when we need:
 * - Complex envelopes
 * - Per-voice filters
 * - Voice modulation
 */
class SamplerVoice : public juce::SynthesiserVoice {
public:
    SamplerVoice() = default;
    
    bool canPlaySound(juce::SynthesiserSound* sound) override { return true; }
    
    void startNote(int midiNoteNumber, float velocity,
                   juce::SynthesiserSound* sound,
                   int currentPitchWheelPosition) override {
        // TODO: Implement when migrating to full Synthesiser
    }
    
    void stopNote(float velocity, bool allowTailOff) override {
        // TODO: Implement
    }
    
    void pitchWheelMoved(int newPitchWheelValue) override {}
    void controllerMoved(int controllerNumber, int newControllerValue) override {}
    
    void renderNextBlock(juce::AudioBuffer<float>& outputBuffer,
                         int startSample, int numSamples) override {
        // TODO: Implement when migrating to full Synthesiser
    }
};
