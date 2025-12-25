#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <array>
#include <vector>

struct DisplayState {
    int bpm = 120;
    int currentStep = 0;
    int editStep = 0;           // Edit cursor position (when not playing)
    int selectedSound = 0;
    int selectedPattern = 0;
    int patternLength = 16;     // Current pattern length
    bool writeMode = false;
    bool recording = false;
    bool playing = false;
    int fxPage = 0;
    float remainingSeconds = 40.0f;
    std::array<bool, 64> activeSteps = {};  // Which steps have sounds (up to 64)
    
    // Sound pad display info
    std::array<bool, 32> soundLoaded = {};  // Which pads have sounds loaded (0-15 melodic, 16-31 drum)
    int activeMelodicCount = 8;  // Number of visible melodic pads
    int activeDrumCount = 8;     // Number of visible drum pads
    int currentBank = 0;         // Which bank the selected sound is in (0=melodic, 1=drum)
    std::string selectedSampleName;  // Filename of sample in selected pad
    
    // Numeric entry mode
    int inputMode = 0;  // 0=None, 1=Sound, 2=Pattern, 3=BPM, 4=Length
    std::string entryBuffer;  // What user is typing
    
    // Pattern Chain
    bool chainMode = false;
    std::vector<int> chain;
    int chainPosition = 0;
    int chainEditStep = 0;  // Chain cursor position for editing
    int chainCursorPattern = -1;  // Pattern at cursor position (-1 = none)
};

class Display {
public:
    explicit Display(SDL_Renderer* renderer);
    
    void render(const DisplayState& state);

private:
    void drawNumber(int x, int y, int number, int digits = 2);
    void drawText(int x, int y, const char* text);
    void drawStepIndicator(int step, bool isCurrent, bool hasSound);
    void drawStepIndicatorAt(int col, int row, bool isCurrent, bool hasSound);
    void drawSoundSlots(int selected);
    void drawSoundSlotsAt(int selected, int startY);
    void drawModeIndicator(const DisplayState& state);
    
    // Draw entry text with accent color (for inline editing mode)
    void drawEntryText(int x, int y, const char* text);
    
    // Draw a 7-segment style digit
    void draw7Segment(int x, int y, int digit);
    
    // Draw a filled rectangle
    void drawRect(int x, int y, int w, int h, bool filled = true);
    
    SDL_Renderer* m_renderer;
    
    // Colors (PO-33 LCD style: greenish on dark)
    SDL_Color m_bgColor = {20, 30, 20, 255};
    SDL_Color m_fgColor = {150, 200, 100, 255};
    SDL_Color m_dimColor = {60, 80, 50, 255};
    SDL_Color m_accentColor = {200, 255, 150, 255};
};
