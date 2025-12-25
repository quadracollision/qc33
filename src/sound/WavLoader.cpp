#include "WavLoader.h"
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <array>
#include <iostream>

WavLoader::WavData WavLoader::load(const std::string& filepath) {
    WavData result;
    
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Failed to open: " << filepath << std::endl;
        return result;
    }

    // Read RIFF header
    char riff[4];
    file.read(riff, 4);
    if (std::strncmp(riff, "RIFF", 4) != 0) {
        std::cerr << "Not a valid WAV file (no RIFF)" << std::endl;
        return result;
    }

    uint32_t fileSize;
    file.read(reinterpret_cast<char*>(&fileSize), 4);

    char wave[4];
    file.read(wave, 4);
    if (std::strncmp(wave, "WAVE", 4) != 0) {
        std::cerr << "Not a valid WAV file (no WAVE)" << std::endl;
        return result;
    }

    // Find fmt chunk
    uint16_t audioFormat = 0;
    uint16_t numChannels = 0;
    uint32_t sampleRate = 0;
    uint16_t bitsPerSample = 0;

    while (file.good()) {
        char chunkId[4];
        uint32_t chunkSize;
        file.read(chunkId, 4);
        file.read(reinterpret_cast<char*>(&chunkSize), 4);

        if (std::strncmp(chunkId, "fmt ", 4) == 0) {
            file.read(reinterpret_cast<char*>(&audioFormat), 2);
            file.read(reinterpret_cast<char*>(&numChannels), 2);
            file.read(reinterpret_cast<char*>(&sampleRate), 4);
            file.seekg(6, std::ios::cur);  // Skip byte rate and block align
            file.read(reinterpret_cast<char*>(&bitsPerSample), 2);
            
            // Skip any extra format bytes
            if (chunkSize > 16) {
                file.seekg(chunkSize - 16, std::ios::cur);
            }
        }
        else if (std::strncmp(chunkId, "data", 4) == 0) {
            // Read sample data
            if (audioFormat != 1) {
                std::cerr << "Only PCM WAV supported" << std::endl;
                return result;
            }

            result.sampleRate = sampleRate;
            result.channels = numChannels;

            size_t numSamples = chunkSize / (bitsPerSample / 8) / numChannels;
            result.samples.reserve(numSamples);

            for (size_t i = 0; i < numSamples; i++) {
                int32_t sample = 0;
                
                // Read all channels and average to mono
                for (int ch = 0; ch < numChannels; ch++) {
                    int32_t chSample = 0;
                    
                    if (bitsPerSample == 8) {
                        uint8_t s;
                        file.read(reinterpret_cast<char*>(&s), 1);
                        chSample = (static_cast<int32_t>(s) - 128) * 256;
                    }
                    else if (bitsPerSample == 16) {
                        int16_t s;
                        file.read(reinterpret_cast<char*>(&s), 2);
                        chSample = s;
                    }
                    else if (bitsPerSample == 24) {
                        uint8_t bytes[3];
                        file.read(reinterpret_cast<char*>(bytes), 3);
                        chSample = (bytes[2] << 16) | (bytes[1] << 8) | bytes[0];
                        if (chSample & 0x800000) chSample |= 0xFF000000;  // Sign extend
                        chSample >>= 8;  // Convert to 16-bit
                    }
                    else if (bitsPerSample == 32) {
                        int32_t s;
                        file.read(reinterpret_cast<char*>(&s), 4);
                        chSample = s >> 16;  // Convert to 16-bit
                    }
                    
                    sample += chSample;
                }
                
                // Average channels
                sample /= numChannels;
                result.samples.push_back(static_cast<int16_t>(sample));
            }

            result.valid = true;
            break;
        }
        else {
            // Skip unknown chunk
            file.seekg(chunkSize, std::ios::cur);
        }
    }

    // Resample if needed (simple linear interpolation)
    if (result.valid && result.sampleRate != 44100) {
        float ratio = static_cast<float>(result.sampleRate) / 44100.0f;
        size_t newSize = static_cast<size_t>(result.samples.size() / ratio);
        std::vector<int16_t> resampled(newSize);
        
        for (size_t i = 0; i < newSize; i++) {
            float srcPos = i * ratio;
            size_t srcIdx = static_cast<size_t>(srcPos);
            float frac = srcPos - srcIdx;
            
            if (srcIdx + 1 < result.samples.size()) {
                resampled[i] = static_cast<int16_t>(
                    result.samples[srcIdx] * (1.0f - frac) +
                    result.samples[srcIdx + 1] * frac
                );
            } else {
                resampled[i] = result.samples[srcIdx];
            }
        }
        
        result.samples = std::move(resampled);
        result.sampleRate = 44100;
    }

    std::cout << "Loaded: " << filepath << " (" << result.samples.size() << " samples)" << std::endl;
    return result;
}

std::string WavLoader::openFileDialog(const std::string& title) {
    // Use zenity on Linux (GTK file dialog)
    std::string command = "zenity --file-selection --title=\"" + title + 
                          "\" --file-filter=\"WAV files (*.wav)|*.wav\" 2>/dev/null";
    
    std::array<char, 512> buffer;
    std::string result;
    
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) {
        // Fallback to kdialog if zenity not available
        command = "kdialog --getopenfilename . \"*.wav\" --title \"" + title + "\" 2>/dev/null";
        pipe = popen(command.c_str(), "r");
    }
    
    if (pipe) {
        while (fgets(buffer.data(), buffer.size(), pipe) != nullptr) {
            result += buffer.data();
        }
        pclose(pipe);
        
        // Remove trailing newline
        while (!result.empty() && (result.back() == '\n' || result.back() == '\r')) {
            result.pop_back();
        }
    }
    
    return result;
}
