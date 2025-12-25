#pragma once

#include <SDL2/SDL.h>
#include <memory>
#include <string>

#include "core/AudioEngine.h"
#include "sound/SoundBank.h"
#include "sequencer/Sequencer.h"
#include "ui/Display.h"
#include "ui/InputHandler.h"
#include "ui/WaveformDisplay.h"
#include "input/InputManager.h"
#include "ui/KeybindMenu.h"
#include "ui/AudioDeviceMenu.h"
#include "ui/FileBrowser.h"
#include "ui/EffectsMenu.h"
#include "ui/EffectParamsMenu.h"
#include "ui/MainMenu.h"
#include "ui/ScaleMenu.h"
#include "core/ScaleSettings.h"
#include "core/ProjectSerializer.h"

// File browser modes
enum class FileBrowserMode {
    LoadSample,
    LoadProject,
    SaveProject
};

// Input modes for numeric entry
enum class InputMode {
    None,       // Normal operation
    Sound,      // Typing sound number (2 digits)
    Pattern,    // Typing pattern number (2 digits)  
    BPM,        // Typing BPM (3 digits)
    Length      // Typing pattern length (2 digits)
};

class Application {
public:
    Application();
    ~Application();

    bool init();
    void run();
    void shutdown();

private:
    void update();
    void render();
    void handleEvents();
    void handleNumericInput(int digit);  // Handle digit input in entry modes
    void confirmNumericEntry();          // Confirm and apply entry
    void renderSliceEditor();
    
    // UI Helpers
    void drawText(int x, int y, const char* text, int scale = 1);
    void drawRect(int x, int y, int w, int h, bool filled = false);

    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    bool m_running = false;

    std::unique_ptr<AudioEngine> m_audio;
    std::unique_ptr<SoundBank> m_soundBank;
    std::unique_ptr<Sequencer> m_sequencer;
    std::unique_ptr<Display> m_display;
    std::unique_ptr<InputHandler> m_input;
    std::unique_ptr<WaveformDisplay> m_waveform;
    std::unique_ptr<InputManager> m_inputManager;
    std::unique_ptr<KeybindMenu> m_keybindMenu;
    std::unique_ptr<AudioDeviceMenu> m_audioDeviceMenu;
    std::unique_ptr<FileBrowser> m_fileBrowser;
    std::unique_ptr<EffectsMenu> m_effectsMenu;
    std::unique_ptr<EffectParamsMenu> m_effectParamsMenu;
    std::unique_ptr<MainMenu> m_mainMenu;
    std::unique_ptr<ScaleMenu> m_scaleMenu;

    // Current state
    int m_selectedSound = 0;
    int m_selectedPattern = 0;
    bool m_writeMode = false;
    bool m_recording = false;
    int m_fxPage = 0;
    int m_editStep = 0;
    
    // Slice edit mode
    bool m_sliceEditMode = false;
    int m_selectedSlice = 0;
    float m_sliceCursor = 0.5f;
    
    // Step effects edit mode
    bool m_effectsMode = false;
    
    // Pattern Chain Mode (Song Mode)
    bool m_chainMode = false;
    int m_chainEditStep = 0;  // Cursor position in chain when editing
    
    // Sound Bank: 0 = melodic, 1 = drum
    int m_currentBank = 0;
    
    // Scale/Octave settings for melodic input
    Scale m_currentScale = Scale::Chromatic;
    int m_octaveOffset = 0;
    
    // Numeric entry mode
    InputMode m_inputMode = InputMode::None;
    std::string m_entryBuffer;  // Digits being typed
    int m_entryMaxDigits = 2;   // Max digits for current mode
    
    // File browser mode tracking
    FileBrowserMode m_fileBrowserMode = FileBrowserMode::LoadSample;
    std::string m_currentProjectPath;  // Track current project file
};
