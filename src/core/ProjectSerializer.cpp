#include "ProjectSerializer.h"
#include <iostream>
#include <cstring>

// Static member definition
constexpr char ProjectSerializer::MAGIC[4];

bool ProjectSerializer::saveProject(
    const std::string& path,
    const SoundBank& soundBank,
    const Sequencer& sequencer,
    Scale scale,
    int octaveOffset
) {
    std::ofstream file(path, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "ProjectSerializer: Failed to open file for writing: " << path << std::endl;
        return false;
    }
    
    try {
        // Write header
        file.write(MAGIC, 4);
        file.write(reinterpret_cast<const char*>(&FORMAT_VERSION), sizeof(FORMAT_VERSION));
        
        // Write settings
        int bpm = sequencer.getBPM();
        float swing = sequencer.getSwing();
        int scaleInt = static_cast<int>(scale);
        int activeMelodic = soundBank.getActiveMelodicCount();
        int activeDrum = soundBank.getActiveDrumCount();
        
        file.write(reinterpret_cast<const char*>(&bpm), sizeof(bpm));
        file.write(reinterpret_cast<const char*>(&swing), sizeof(swing));
        file.write(reinterpret_cast<const char*>(&scaleInt), sizeof(scaleInt));
        file.write(reinterpret_cast<const char*>(&octaveOffset), sizeof(octaveOffset));
        file.write(reinterpret_cast<const char*>(&activeMelodic), sizeof(activeMelodic));
        file.write(reinterpret_cast<const char*>(&activeDrum), sizeof(activeDrum));
        
        // Write sound bank (32 slots)
        for (int i = 0; i < SoundBank::NUM_SLOTS; i++) {
            writeSoundSlot(file, soundBank.getSound(i));
        }
        
        // Write patterns (99 patterns)
        for (int i = 0; i < Sequencer::NUM_PATTERNS; i++) {
            writePattern(file, const_cast<Sequencer&>(sequencer).getPattern(i));
        }
        
        // Write chain data
        const auto& chain = sequencer.getChain();
        int chainLength = sequencer.getChainLength();
        bool chainActive = sequencer.isChainActive();
        int chainSize = static_cast<int>(chain.size());
        
        file.write(reinterpret_cast<const char*>(&chainLength), sizeof(chainLength));
        file.write(reinterpret_cast<const char*>(&chainActive), sizeof(chainActive));
        file.write(reinterpret_cast<const char*>(&chainSize), sizeof(chainSize));
        
        for (int patternIdx : chain) {
            file.write(reinterpret_cast<const char*>(&patternIdx), sizeof(patternIdx));
        }
        
        std::cout << "ProjectSerializer: Saved project to " << path << std::endl;
        return true;
        
    } catch (const std::exception& e) {
        std::cerr << "ProjectSerializer: Error saving project: " << e.what() << std::endl;
        return false;
    }
}

bool ProjectSerializer::loadProject(
    const std::string& path,
    SoundBank& soundBank,
    Sequencer& sequencer,
    Scale& scale,
    int& octaveOffset
) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "ProjectSerializer: Failed to open file for reading: " << path << std::endl;
        return false;
    }
    
    try {
        // Read and verify header
        char magic[4];
        file.read(magic, 4);
        if (std::memcmp(magic, MAGIC, 4) != 0) {
            std::cerr << "ProjectSerializer: Invalid file format (bad magic number)" << std::endl;
            return false;
        }
        
        uint8_t version;
        file.read(reinterpret_cast<char*>(&version), sizeof(version));
        if (version > FORMAT_VERSION) {
            std::cerr << "ProjectSerializer: File version " << (int)version 
                      << " is newer than supported version " << (int)FORMAT_VERSION << std::endl;
            return false;
        }
        
        // Read settings
        int bpm, scaleInt, activeMelodic, activeDrum;
        float swing;
        
        file.read(reinterpret_cast<char*>(&bpm), sizeof(bpm));
        file.read(reinterpret_cast<char*>(&swing), sizeof(swing));
        file.read(reinterpret_cast<char*>(&scaleInt), sizeof(scaleInt));
        file.read(reinterpret_cast<char*>(&octaveOffset), sizeof(octaveOffset));
        file.read(reinterpret_cast<char*>(&activeMelodic), sizeof(activeMelodic));
        file.read(reinterpret_cast<char*>(&activeDrum), sizeof(activeDrum));
        
        // Apply settings
        sequencer.setBPM(bpm);
        sequencer.setSwing(swing);
        scale = static_cast<Scale>(scaleInt);
        soundBank.setActiveMelodicCount(activeMelodic);
        soundBank.setActiveDrumCount(activeDrum);
        
        // Read sound bank (32 slots)
        for (int i = 0; i < SoundBank::NUM_SLOTS; i++) {
            readSoundSlot(file, soundBank.getSound(i));
        }
        
        // Read patterns (99 patterns)
        for (int i = 0; i < Sequencer::NUM_PATTERNS; i++) {
            readPattern(file, sequencer.getPattern(i));
        }
        
        // Read chain data
        int chainLength, chainSize;
        bool chainActive;
        
        file.read(reinterpret_cast<char*>(&chainLength), sizeof(chainLength));
        file.read(reinterpret_cast<char*>(&chainActive), sizeof(chainActive));
        file.read(reinterpret_cast<char*>(&chainSize), sizeof(chainSize));
        
        // Clear and rebuild chain
        sequencer.clearChain();
        sequencer.setChainLength(chainLength);
        
        for (int i = 0; i < chainSize; i++) {
            int patternIdx;
            file.read(reinterpret_cast<char*>(&patternIdx), sizeof(patternIdx));
            if (i < chainLength) {
                sequencer.setChainSlot(i, patternIdx);
            }
        }
        
        sequencer.setChainActive(chainActive);
        
        std::cout << "ProjectSerializer: Loaded project from " << path << std::endl;
        return true;
        
    } catch (const std::exception& e) {
        std::cerr << "ProjectSerializer: Error loading project: " << e.what() << std::endl;
        return false;
    }
}

void ProjectSerializer::writeString(std::ofstream& file, const std::string& str) {
    uint32_t len = static_cast<uint32_t>(str.length());
    file.write(reinterpret_cast<const char*>(&len), sizeof(len));
    if (len > 0) {
        file.write(str.c_str(), len);
    }
}

std::string ProjectSerializer::readString(std::ifstream& file) {
    uint32_t len;
    file.read(reinterpret_cast<char*>(&len), sizeof(len));
    if (len == 0) return "";
    
    std::string str(len, '\0');
    file.read(&str[0], len);
    return str;
}

void ProjectSerializer::writeSoundSlot(std::ofstream& file, const SoundSlot& slot) {
    // Write filename
    writeString(file, slot.filename);
    
    // Write mode
    int mode = static_cast<int>(slot.mode);
    file.write(reinterpret_cast<const char*>(&mode), sizeof(mode));
    
    // Write parameters
    file.write(reinterpret_cast<const char*>(&slot.pitch), sizeof(slot.pitch));
    file.write(reinterpret_cast<const char*>(&slot.volume), sizeof(slot.volume));
    file.write(reinterpret_cast<const char*>(&slot.filterCutoff), sizeof(slot.filterCutoff));
    file.write(reinterpret_cast<const char*>(&slot.resonance), sizeof(slot.resonance));
    file.write(reinterpret_cast<const char*>(&slot.trimStart), sizeof(slot.trimStart));
    file.write(reinterpret_cast<const char*>(&slot.trimLength), sizeof(slot.trimLength));
    
    // Write slice data
    file.write(reinterpret_cast<const char*>(&slot.numSlices), sizeof(slot.numSlices));
    for (int i = 0; i < 17; i++) {
        file.write(reinterpret_cast<const char*>(&slot.slicePoints[i]), sizeof(float));
        file.write(reinterpret_cast<const char*>(&slot.sliceThrough[i]), sizeof(bool));
    }
    
    // Write sample data
    uint32_t sampleCount = static_cast<uint32_t>(slot.samples.size());
    file.write(reinterpret_cast<const char*>(&sampleCount), sizeof(sampleCount));
    if (sampleCount > 0) {
        file.write(reinterpret_cast<const char*>(slot.samples.data()), 
                   sampleCount * sizeof(int16_t));
    }
}

void ProjectSerializer::readSoundSlot(std::ifstream& file, SoundSlot& slot) {
    // Read filename
    slot.filename = readString(file);
    
    // Read mode
    int mode;
    file.read(reinterpret_cast<char*>(&mode), sizeof(mode));
    slot.mode = static_cast<SoundMode>(mode);
    
    // Read parameters
    file.read(reinterpret_cast<char*>(&slot.pitch), sizeof(slot.pitch));
    file.read(reinterpret_cast<char*>(&slot.volume), sizeof(slot.volume));
    file.read(reinterpret_cast<char*>(&slot.filterCutoff), sizeof(slot.filterCutoff));
    file.read(reinterpret_cast<char*>(&slot.resonance), sizeof(slot.resonance));
    file.read(reinterpret_cast<char*>(&slot.trimStart), sizeof(slot.trimStart));
    file.read(reinterpret_cast<char*>(&slot.trimLength), sizeof(slot.trimLength));
    
    // Read slice data
    file.read(reinterpret_cast<char*>(&slot.numSlices), sizeof(slot.numSlices));
    for (int i = 0; i < 17; i++) {
        file.read(reinterpret_cast<char*>(&slot.slicePoints[i]), sizeof(float));
        file.read(reinterpret_cast<char*>(&slot.sliceThrough[i]), sizeof(bool));
    }
    
    // Read sample data
    uint32_t sampleCount;
    file.read(reinterpret_cast<char*>(&sampleCount), sizeof(sampleCount));
    if (sampleCount > 0) {
        slot.samples.resize(sampleCount);
        file.read(reinterpret_cast<char*>(slot.samples.data()), 
                  sampleCount * sizeof(int16_t));
    } else {
        slot.samples.clear();
    }
}

void ProjectSerializer::writePattern(std::ofstream& file, const Pattern& pattern) {
    // Write pattern length
    file.write(reinterpret_cast<const char*>(&pattern.length), sizeof(pattern.length));
    
    // Write all steps (always write MAX_STEPS for consistency)
    for (int i = 0; i < Pattern::MAX_STEPS; i++) {
        const Step& step = pattern.steps[i];
        
        // Write note count
        uint8_t noteCount = static_cast<uint8_t>(step.notes.size());
        file.write(reinterpret_cast<const char*>(&noteCount), sizeof(noteCount));
        
        // Write each note
        for (const Note& note : step.notes) {
            writeNote(file, note);
        }
    }
}

void ProjectSerializer::readPattern(std::ifstream& file, Pattern& pattern) {
    // Read pattern length
    file.read(reinterpret_cast<char*>(&pattern.length), sizeof(pattern.length));
    
    // Read all steps
    for (int i = 0; i < Pattern::MAX_STEPS; i++) {
        Step& step = pattern.steps[i];
        step.notes.clear();
        
        // Read note count
        uint8_t noteCount;
        file.read(reinterpret_cast<char*>(&noteCount), sizeof(noteCount));
        
        // Read each note
        for (uint8_t j = 0; j < noteCount; j++) {
            Note note;
            readNote(file, note);
            step.notes.push_back(note);
        }
    }
}

void ProjectSerializer::writeNote(std::ofstream& file, const Note& note) {
    file.write(reinterpret_cast<const char*>(&note.soundSlot), sizeof(note.soundSlot));
    file.write(reinterpret_cast<const char*>(&note.key), sizeof(note.key));
    
    // Write effect
    int effect = static_cast<int>(note.effect);
    file.write(reinterpret_cast<const char*>(&effect), sizeof(effect));
    writeEffectParams(file, note.effectParams);
    
    // Write parameter locks
    file.write(reinterpret_cast<const char*>(&note.hasPitchLock), sizeof(note.hasPitchLock));
    file.write(reinterpret_cast<const char*>(&note.hasVolumeLock), sizeof(note.hasVolumeLock));
    file.write(reinterpret_cast<const char*>(&note.hasFilterLock), sizeof(note.hasFilterLock));
    file.write(reinterpret_cast<const char*>(&note.hasResonanceLock), sizeof(note.hasResonanceLock));
    
    file.write(reinterpret_cast<const char*>(&note.pitchLock), sizeof(note.pitchLock));
    file.write(reinterpret_cast<const char*>(&note.volumeLock), sizeof(note.volumeLock));
    file.write(reinterpret_cast<const char*>(&note.filterLock), sizeof(note.filterLock));
    file.write(reinterpret_cast<const char*>(&note.resonanceLock), sizeof(note.resonanceLock));
}

void ProjectSerializer::readNote(std::ifstream& file, Note& note) {
    file.read(reinterpret_cast<char*>(&note.soundSlot), sizeof(note.soundSlot));
    file.read(reinterpret_cast<char*>(&note.key), sizeof(note.key));
    
    // Read effect
    int effect;
    file.read(reinterpret_cast<char*>(&effect), sizeof(effect));
    note.effect = static_cast<StepEffect>(effect);
    readEffectParams(file, note.effectParams);
    
    // Read parameter locks
    file.read(reinterpret_cast<char*>(&note.hasPitchLock), sizeof(note.hasPitchLock));
    file.read(reinterpret_cast<char*>(&note.hasVolumeLock), sizeof(note.hasVolumeLock));
    file.read(reinterpret_cast<char*>(&note.hasFilterLock), sizeof(note.hasFilterLock));
    file.read(reinterpret_cast<char*>(&note.hasResonanceLock), sizeof(note.hasResonanceLock));
    
    file.read(reinterpret_cast<char*>(&note.pitchLock), sizeof(note.pitchLock));
    file.read(reinterpret_cast<char*>(&note.volumeLock), sizeof(note.volumeLock));
    file.read(reinterpret_cast<char*>(&note.filterLock), sizeof(note.filterLock));
    file.read(reinterpret_cast<char*>(&note.resonanceLock), sizeof(note.resonanceLock));
}

void ProjectSerializer::writeEffectParams(std::ofstream& file, const EffectParams& params) {
    file.write(reinterpret_cast<const char*>(&params.cutoff), sizeof(params.cutoff));
    file.write(reinterpret_cast<const char*>(&params.resonance), sizeof(params.resonance));
    file.write(reinterpret_cast<const char*>(&params.sweep), sizeof(params.sweep));
    file.write(reinterpret_cast<const char*>(&params.delayTime), sizeof(params.delayTime));
    file.write(reinterpret_cast<const char*>(&params.feedback), sizeof(params.feedback));
    file.write(reinterpret_cast<const char*>(&params.mix), sizeof(params.mix));
    file.write(reinterpret_cast<const char*>(&params.rate), sizeof(params.rate));
    file.write(reinterpret_cast<const char*>(&params.repeats), sizeof(params.repeats));
    file.write(reinterpret_cast<const char*>(&params.pitchAmount), sizeof(params.pitchAmount));
    file.write(reinterpret_cast<const char*>(&params.pitchSpeed), sizeof(params.pitchSpeed));
    file.write(reinterpret_cast<const char*>(&params.vibratoDepth), sizeof(params.vibratoDepth));
    file.write(reinterpret_cast<const char*>(&params.vibratoRate), sizeof(params.vibratoRate));
    file.write(reinterpret_cast<const char*>(&params.drive), sizeof(params.drive));
    file.write(reinterpret_cast<const char*>(&params.fadeTime), sizeof(params.fadeTime));
}

void ProjectSerializer::readEffectParams(std::ifstream& file, EffectParams& params) {
    file.read(reinterpret_cast<char*>(&params.cutoff), sizeof(params.cutoff));
    file.read(reinterpret_cast<char*>(&params.resonance), sizeof(params.resonance));
    file.read(reinterpret_cast<char*>(&params.sweep), sizeof(params.sweep));
    file.read(reinterpret_cast<char*>(&params.delayTime), sizeof(params.delayTime));
    file.read(reinterpret_cast<char*>(&params.feedback), sizeof(params.feedback));
    file.read(reinterpret_cast<char*>(&params.mix), sizeof(params.mix));
    file.read(reinterpret_cast<char*>(&params.rate), sizeof(params.rate));
    file.read(reinterpret_cast<char*>(&params.repeats), sizeof(params.repeats));
    file.read(reinterpret_cast<char*>(&params.pitchAmount), sizeof(params.pitchAmount));
    file.read(reinterpret_cast<char*>(&params.pitchSpeed), sizeof(params.pitchSpeed));
    file.read(reinterpret_cast<char*>(&params.vibratoDepth), sizeof(params.vibratoDepth));
    file.read(reinterpret_cast<char*>(&params.vibratoRate), sizeof(params.vibratoRate));
    file.read(reinterpret_cast<char*>(&params.drive), sizeof(params.drive));
    file.read(reinterpret_cast<char*>(&params.fadeTime), sizeof(params.fadeTime));
}
