#pragma once

#include <vector>
#include <string>
#include <cstdint>

class WavLoader {
public:
    struct WavData {
        std::vector<int16_t> samples;
        int sampleRate = 44100;
        int channels = 1;
        bool valid = false;
    };

    // Load a WAV file and return sample data (converted to mono 16-bit)
    static WavData load(const std::string& filepath);

    // Open a native file dialog and return selected path (empty if cancelled)
    static std::string openFileDialog(const std::string& title = "Select WAV file");
};
