#include "AudioEngine.h"
#include "JuceAudioEngine.h"

AudioEngine::AudioEngine() 
    : m_impl(std::make_unique<JuceAudioEngine>()) {
}

AudioEngine::~AudioEngine() = default;

bool AudioEngine::init() {
    return m_impl->init();
}

void AudioEngine::shutdown() {
    m_impl->shutdown();
}

void AudioEngine::playSound(const std::vector<int16_t>& samples, int startSample, int length,
                            float pitch, float volume) {
    m_impl->playSound(samples, startSample, length, pitch, volume);
}

void AudioEngine::stopAll() {
    m_impl->stopAll();
}

void AudioEngine::startRecording() {
    m_impl->startRecording();
}

std::vector<int16_t> AudioEngine::stopRecording() {
    return m_impl->stopRecording();
}

bool AudioEngine::isRecording() const {
    return m_impl->isRecording();
}

void AudioEngine::setADSR(float attack, float decay, float sustain, float release) {
    m_impl->setADSR(attack, decay, sustain, release);
}

std::vector<std::string> AudioEngine::getOutputDeviceNames() {
    return m_impl->getOutputDeviceNames();
}

std::string AudioEngine::getCurrentOutputDeviceName() const {
    return m_impl->getCurrentOutputDeviceName();
}

bool AudioEngine::setOutputDevice(const std::string& deviceName) {
    return m_impl->setOutputDevice(deviceName);
}
