#include "Pattern.h"
#include <algorithm>

// Step methods
bool Step::hasSound(int soundSlot) const {
    for (const auto& note : notes) {
        if (note.soundSlot == soundSlot) {
            return true;
        }
    }
    return false;
}

void Step::addNote(int soundSlot, int key) {
    // Check if this sound already exists, update it if so
    for (auto& note : notes) {
        if (note.soundSlot == soundSlot) {
            note.key = key;  // Update key
            return;
        }
    }
    
    // Add new note if under limit
    if (notes.size() < MAX_NOTES) {
        Note note;
        note.soundSlot = soundSlot;
        note.key = key;
        notes.push_back(note);
    }
}

void Step::removeSound(int soundSlot) {
    notes.erase(
        std::remove_if(notes.begin(), notes.end(),
            [soundSlot](const Note& n) { return n.soundSlot == soundSlot; }),
        notes.end()
    );
}

void Step::setEffectForSound(int soundSlot, StepEffect effect, const EffectParams& params) {
    for (auto& note : notes) {
        if (note.soundSlot == soundSlot) {
            note.effect = effect;
            note.effectParams = params;
            return;
        }
    }
}

void Step::setEffectForSound(int soundSlot, StepEffect effect) {
    // Use default params for the effect type
    setEffectForSound(soundSlot, effect, EffectParams::defaultsFor(effect));
}

StepEffect Step::getEffectForSound(int soundSlot) const {
    for (const auto& note : notes) {
        if (note.soundSlot == soundSlot) {
            return note.effect;
        }
    }
    return StepEffect::None;
}

EffectParams* Step::getEffectParamsForSound(int soundSlot) {
    for (auto& note : notes) {
        if (note.soundSlot == soundSlot) {
            return &note.effectParams;
        }
    }
    return nullptr;
}

const EffectParams* Step::getEffectParamsForSound(int soundSlot) const {
    for (const auto& note : notes) {
        if (note.soundSlot == soundSlot) {
            return &note.effectParams;
        }
    }
    return nullptr;
}

bool Step::hasAnyEffect() const {
    for (const auto& note : notes) {
        if (note.effect != StepEffect::None) {
            return true;
        }
    }
    return false;
}

// Pattern methods
void Pattern::clear() {
    for (auto& step : steps) {
        step.clear();
    }
}

void Pattern::setStep(int stepIndex, int soundSlot, int key) {
    stepIndex = std::clamp(stepIndex, 0, length - 1);
    steps[stepIndex].addNote(soundSlot, key);
}

void Pattern::clearStep(int stepIndex) {
    stepIndex = std::clamp(stepIndex, 0, length - 1);
    steps[stepIndex].clear();
}

void Pattern::clearSoundFromStep(int stepIndex, int soundSlot) {
    stepIndex = std::clamp(stepIndex, 0, length - 1);
    steps[stepIndex].removeSound(soundSlot);
}

void Pattern::toggleStep(int stepIndex, int soundSlot, int key) {
    stepIndex = std::clamp(stepIndex, 0, length - 1);
    
    if (steps[stepIndex].hasSound(soundSlot)) {
        steps[stepIndex].removeSound(soundSlot);
    } else {
        steps[stepIndex].addNote(soundSlot, key);
    }
}

void Pattern::setLength(int len) {
    length = std::clamp(len, 1, MAX_STEPS);
}

void Pattern::incrementLength() {
    if (length < MAX_STEPS) {
        length++;
    }
}

void Pattern::decrementLength() {
    if (length > 1) {
        length--;
    }
}
