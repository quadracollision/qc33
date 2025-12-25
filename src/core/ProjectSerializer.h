#pragma once

#include <string>
#include <fstream>
#include "../sound/SoundBank.h"
#include "../sequencer/Sequencer.h"
#include "../core/ScaleSettings.h"

/**
 * Handles saving and loading project state to .qc44 files.
 * 
 * File format (binary):
 * - Header: Magic "QC44" (4 bytes), Version (1 byte)
 * - Settings section: BPM, swing, scale, octave, pad counts
 * - SoundBank section: 32 slots with metadata and sample data
 * - Patterns section: 99 patterns with steps/notes/effects
 * - Chain section: Chain data and settings
 */
class ProjectSerializer {
public:
    static constexpr uint8_t FORMAT_VERSION = 1;
    static constexpr char MAGIC[4] = {'Q', 'C', '4', '4'};
    
    /**
     * Save current project state to a file.
     * 
     * @param path Output file path (.qc44)
     * @param soundBank Sound bank with all samples and settings
     * @param sequencer Sequencer with patterns and chain data
     * @param scale Current scale setting
     * @param octaveOffset Current octave offset
     * @return true on success, false on failure
     */
    static bool saveProject(
        const std::string& path,
        const SoundBank& soundBank,
        const Sequencer& sequencer,
        Scale scale,
        int octaveOffset
    );
    
    /**
     * Load project state from a file.
     * 
     * @param path Input file path (.qc44)
     * @param soundBank Sound bank to load into
     * @param sequencer Sequencer to load into
     * @param scale Output scale setting
     * @param octaveOffset Output octave offset
     * @return true on success, false on failure
     */
    static bool loadProject(
        const std::string& path,
        SoundBank& soundBank,
        Sequencer& sequencer,
        Scale& scale,
        int& octaveOffset
    );

private:
    // Helper methods for writing
    static void writeString(std::ofstream& file, const std::string& str);
    static void writeSoundSlot(std::ofstream& file, const SoundSlot& slot);
    static void writePattern(std::ofstream& file, const Pattern& pattern);
    static void writeNote(std::ofstream& file, const Note& note);
    static void writeEffectParams(std::ofstream& file, const EffectParams& params);
    
    // Helper methods for reading
    static std::string readString(std::ifstream& file);
    static void readSoundSlot(std::ifstream& file, SoundSlot& slot);
    static void readPattern(std::ifstream& file, Pattern& pattern);
    static void readNote(std::ifstream& file, Note& note);
    static void readEffectParams(std::ifstream& file, EffectParams& params);
};
