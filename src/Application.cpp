#include "Application.h"
#include "sound/WavLoader.h"
#include "sequencer/StepEffect.h"
#include <iostream>
#include <algorithm>

Application::Application() = default;

Application::~Application() {
    shutdown();
}

bool Application::init() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0) {
        std::cerr << "SDL init failed: " << SDL_GetError() << std::endl;
        return false;
    }

    // Create window - PO-33 style compact display
    m_window = SDL_CreateWindow(
        "QC-33",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        480, 320,  // Compact size
        SDL_WINDOW_SHOWN
    );

    if (!m_window) {
        std::cerr << "Window creation failed: " << SDL_GetError() << std::endl;
        return false;
    }

    m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_ACCELERATED);
    if (!m_renderer) {
        std::cerr << "Renderer creation failed: " << SDL_GetError() << std::endl;
        return false;
    }

    // Initialize subsystems
    m_audio = std::make_unique<AudioEngine>();
    if (!m_audio->init()) {
        std::cerr << "Audio engine init failed" << std::endl;
        return false;
    }

    m_soundBank = std::make_unique<SoundBank>();
    m_sequencer = std::make_unique<Sequencer>(*m_soundBank, *m_audio);
    m_display = std::make_unique<Display>(m_renderer);
    m_waveform = std::make_unique<WaveformDisplay>(m_renderer);
    m_input = std::make_unique<InputHandler>();
    
    // Initialize the new input manager
    m_inputManager = std::make_unique<InputManager>();
    if (!m_inputManager->init()) {
        std::cerr << "Input manager init failed" << std::endl;
        return false;
    }
    
    // Connect InputHandler to the mapper for configurable bindings
    m_input->setMapper(&m_inputManager->getMapper());
    
    // Initialize keybind menu
    m_keybindMenu = std::make_unique<KeybindMenu>(m_renderer);
    m_keybindMenu->setMapper(&m_inputManager->getMapper());

    // Initialize audio device menu
    m_audioDeviceMenu = std::make_unique<AudioDeviceMenu>(m_renderer);
    m_audioDeviceMenu->setAudioEngine(m_audio.get());

    // Initialize file browser
    m_fileBrowser = std::make_unique<FileBrowser>(m_renderer);
    m_fileBrowser->setCallback([this](const std::string& path) {
        switch (m_fileBrowserMode) {
            case FileBrowserMode::LoadSample: {
                int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                auto wavData = WavLoader::load(path);
                if (wavData.valid) {
                    m_soundBank->setSound(slotIndex, std::move(wavData.samples));
                    std::string filename = std::filesystem::path(path).filename().string();
                    m_soundBank->getSound(slotIndex).filename = filename;
                    std::cout << "Loaded " << filename << " to slot " << (m_selectedSound + 1) << std::endl;
                }
                break;
            }
            case FileBrowserMode::LoadProject: {
                // Check if path ends with .qc44 extension
                if (path.size() >= 5 && path.substr(path.size() - 5) == ".qc44") {
                    if (ProjectSerializer::loadProject(path, *m_soundBank, *m_sequencer, 
                                                       m_currentScale, m_octaveOffset)) {
                        m_currentProjectPath = path;
                        std::cout << "Project loaded successfully!" << std::endl;
                    } else {
                        std::cout << "Failed to load project!" << std::endl;
                    }
                } else {
                    std::cout << "Please select a .qc44 file" << std::endl;
                }
                break;
            }
            case FileBrowserMode::SaveProject: {
                // When saving, we use the path as directory and generate filename
                std::string savePath = path;
                // If path doesn't end with .qc44, append default name
                if (savePath.size() < 5 || savePath.substr(savePath.size() - 5) != ".qc44") {
                    // If it's a directory or file without .qc44, create a default filename
                    if (std::filesystem::is_directory(savePath)) {
                        savePath += "/project.qc44";
                    } else {
                        savePath += ".qc44";
                    }
                }
                if (ProjectSerializer::saveProject(savePath, *m_soundBank, *m_sequencer,
                                                   m_currentScale, m_octaveOffset)) {
                    m_currentProjectPath = savePath;
                    std::cout << "Project saved to " << savePath << std::endl;
                } else {
                    std::cout << "Failed to save project!" << std::endl;
                }
                break;
            }
        }
    });

    // Initialize effects menu - when effect is selected, open params menu
    m_effectsMenu = std::make_unique<EffectsMenu>(m_renderer);
    m_effectsMenu->setCallback([this](StepEffect effect) {
        if (effect == StepEffect::None) {
            // Clear effect immediately, no params needed
            int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
            auto& pattern = m_sequencer->getPattern(m_selectedPattern);
            pattern.steps[m_editStep].setEffectForSound(slotIndex, StepEffect::None);
            std::cout << "Step[" << m_editStep << "] Effect CLEARED" << std::endl;
        } else {
            // Open params menu to configure the effect
            int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
            auto& pattern = m_sequencer->getPattern(m_selectedPattern);
            
            // Get existing params if this step already has this effect, else use defaults
            const EffectParams* existingParams = pattern.steps[m_editStep].getEffectParamsForSound(slotIndex);
            EffectParams params;
            if (existingParams && pattern.steps[m_editStep].getEffectForSound(slotIndex) == effect) {
                params = *existingParams;
            } else {
                params = EffectParams::defaultsFor(effect);
            }
            
            m_effectParamsMenu->show(effect, params);
        }
    });

    // Initialize effect params menu - when params are confirmed, save to step
    m_effectParamsMenu = std::make_unique<EffectParamsMenu>(m_renderer);
    m_effectParamsMenu->setCallback([this](StepEffect effect, const EffectParams& params) {
        int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
        auto& pattern = m_sequencer->getPattern(m_selectedPattern);
        pattern.steps[m_editStep].setEffectForSound(slotIndex, effect, params);
        m_effectsMode = false;
        std::cout << "Step[" << m_editStep << "] " << getEffectName(effect) 
                  << " applied with params for Sound " << (m_selectedSound + 1) << std::endl;
    });

    // Initialize main menu (Escape menu)
    m_mainMenu = std::make_unique<MainMenu>(m_renderer);
    m_mainMenu->setCallback([this](MainMenu::MenuOption option) {
        switch (option) {
            case MainMenu::MenuOption::AudioDevices:
                m_audioDeviceMenu->show();
                break;
            case MainMenu::MenuOption::KeyMappings:
                m_keybindMenu->show();
                break;
            case MainMenu::MenuOption::ScaleSettings:
                m_scaleMenu->show(m_currentScale, m_octaveOffset);
                break;
            case MainMenu::MenuOption::SaveProject: {
                // Auto-save with sequential numbering
                std::string projectsDir = std::string(getenv("HOME")) + "/QC33_Projects";
                std::filesystem::create_directories(projectsDir);
                
                // Find next available number
                int nextNum = 1;
                while (std::filesystem::exists(projectsDir + "/" + std::to_string(nextNum) + ".qc44")) {
                    nextNum++;
                }
                
                std::string savePath = projectsDir + "/" + std::to_string(nextNum) + ".qc44";
                if (ProjectSerializer::saveProject(savePath, *m_soundBank, *m_sequencer,
                                                   m_currentScale, m_octaveOffset)) {
                    m_currentProjectPath = savePath;
                    std::cout << "Project saved to " << savePath << std::endl;
                } else {
                    std::cout << "Failed to save project!" << std::endl;
                }
                break;
            }
            case MainMenu::MenuOption::LoadProject:
                m_fileBrowserMode = FileBrowserMode::LoadProject;
                m_fileBrowser->setFilter(".qc44");
                m_fileBrowser->show();
                break;
            default:
                break;
        }
    });

    // Initialize scale menu
    m_scaleMenu = std::make_unique<ScaleMenu>(m_renderer);
    m_scaleMenu->setCallback([this](Scale scale, int octave) {
        m_currentScale = scale;
        m_octaveOffset = octave;
        std::cout << "Scale settings updated: " << getScaleName(scale) 
                  << ", Octave offset: " << octave << std::endl;
    });

    m_running = true;
    return true;
}

void Application::run() {
    const int FPS = 60;
    const int frameDelay = 1000 / FPS;

    while (m_running) {
        Uint32 frameStart = SDL_GetTicks();

        handleEvents();
        update();
        render();

        Uint32 frameTime = SDL_GetTicks() - frameStart;
        if (frameDelay > frameTime) {
            SDL_Delay(frameDelay - frameTime);
        }
    }
}

void Application::handleEvents() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            m_running = false;
            return;
        }
        
        // Toggle main menu with Escape (when no sub-menus are open)
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE && !event.key.repeat) {
            // Only toggle main menu if no other overlays are active
            if (!m_keybindMenu->isVisible() && !m_audioDeviceMenu->isVisible() && 
                !m_fileBrowser->isVisible() && !m_effectsMenu->isVisible() && 
                !m_effectParamsMenu->isVisible() && !m_scaleMenu->isVisible() &&
                !m_sliceEditMode && m_inputMode == InputMode::None) {
                m_mainMenu->toggle();
                continue;
            }
        }
        
        // If main menu is open, let it handle input
        if (m_mainMenu && m_mainMenu->isVisible()) {
            m_mainMenu->handleInput(event);
            continue;
        }
        
        // If keybind menu is open, let it handle input
        if (m_keybindMenu->isVisible()) {
            m_keybindMenu->handleInput(event);
            continue;
        }
        
        // If audio device menu is open, let it handle input
        if (m_audioDeviceMenu->isVisible()) {
            m_audioDeviceMenu->handleInput(event);
            continue;
        }

        // If file browser is open, let it handle input
        if (m_fileBrowser && m_fileBrowser->isVisible()) {
            m_fileBrowser->handleInput(event);
            continue;
        }

        // If effects menu is open, let it handle input
        if (m_effectsMenu && m_effectsMenu->isVisible()) {
            m_effectsMenu->handleInput(event);
            continue;
        }

        // If effect params menu is open, let it handle input
        if (m_effectParamsMenu && m_effectParamsMenu->isVisible()) {
            m_effectParamsMenu->handleInput(event);
            continue;
        }

        // If scale menu is open, let it handle input
        if (m_scaleMenu && m_scaleMenu->isVisible()) {
            m_scaleMenu->handleInput(event);
            continue;
        }

        // Tab in write mode opens scale/octave menu
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_TAB && !event.key.repeat) {
            if (m_writeMode && !m_chainMode && !m_sliceEditMode) {
                m_scaleMenu->show(m_currentScale, m_octaveOffset);
                continue;
            }
        }

        // Feed events to the new InputManager
        m_inputManager->feedSDLEvent(event);
        
        // Also use the old InputHandler for backward compatibility
        auto action = m_input->handleEvent(event);
        
        switch (action.type) {
            case InputAction::Type::None:
                break;
                
            case InputAction::Type::PlayKey: {
                int key = action.value;
                
                if (m_sliceEditMode) {
                    // In Slice Edit Mode: Play the specific slice corresponding to the key
                    // Key 1 = Slice 1 (index 0), etc.
                    m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, key, *m_audio);
                    // Also select that slice for editing?
                    if (key >= 1 && key <= 16) {
                         m_selectedSlice = key - 1;
                    }
                    break; 
                }

                if (m_chainMode) {
                    // Chain Write Mode: Place selected pattern into chain slot
                    m_sequencer->setChainSlot(key - 1, m_selectedPattern);
                    std::cout << "Chain[" << (key-1) << "] = Pattern " << (m_selectedPattern + 1) << std::endl;
                } else if (m_writeMode && m_sequencer->isPlaying()) {
                    // Real-time record step during playback
                    // Apply scale mapping for melodic pads
                    int mappedKey = (m_currentBank == 0) ? 
                        mapKeyToSemitone(key, m_currentScale, m_octaveOffset) : key;
                    m_sequencer->recordStep(m_selectedSound, mappedKey);
                } else if (m_writeMode && !m_sequencer->isPlaying()) {
                    // Step edit mode: add sound to current edit step
                    int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                    auto& pattern = m_sequencer->getPattern(m_selectedPattern);
                    
                    // Apply scale mapping for melodic pads
                    int mappedKey = (m_currentBank == 0) ? 
                        mapKeyToSemitone(key, m_currentScale, m_octaveOffset) : key;
                    pattern.setStep(m_editStep, slotIndex, mappedKey);
                    
                    std::cout << "Step[" << m_editStep << "] Set Sound " << (key) 
                              << " (mapped: " << mappedKey << ")" << std::endl;

                    // Auto-advance to next step, BUT stop at the end of the pattern
                    // This allows editing the last step without jumping back to start
                    if (m_editStep < pattern.length - 1) {
                         m_editStep++;
                    }
                    
                    // Preview the sound (use mapped key for preview too)
                    m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, mappedKey, *m_audio);
                } else {
                    // Play sound directly
                    // Apply scale mapping for melodic pads if in Melodic bank (Bank 0)
                    int mappedKey = key;
                    if (m_currentBank == 0) {
                        mappedKey = mapKeyToSemitone(key, m_currentScale, m_octaveOffset);
                    }
                    m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, mappedKey, *m_audio);
                }
                break;
            }
            
            // Numeric entry mode handling
            case InputAction::Type::EnterSoundMode:
                if (m_inputMode == InputMode::None) {
                    m_inputMode = InputMode::Sound;
                    m_entryBuffer.clear();
                    m_entryMaxDigits = 2;
                    std::cout << "Sound selection mode (type 2 digits)" << std::endl;
                }
                break;
                
            case InputAction::Type::EnterPatternMode:
                if (m_inputMode == InputMode::None) {
                    m_inputMode = InputMode::Pattern;
                    m_entryBuffer.clear();
                    m_entryMaxDigits = 2;
                    std::cout << "Pattern selection mode (type 2 digits)" << std::endl;
                }
                break;
                
            case InputAction::Type::EnterBPMMode:
                if (m_inputMode == InputMode::None) {
                    m_inputMode = InputMode::BPM;
                    m_entryBuffer.clear();
                    m_entryMaxDigits = 3;
                    std::cout << "BPM entry mode (type 3 digits)" << std::endl;
                }
                break;
                
            case InputAction::Type::EnterLengthMode:
                if (m_inputMode == InputMode::None) {
                    m_inputMode = InputMode::Length;
                    m_entryBuffer.clear();
                    m_entryMaxDigits = 2;
                    std::cout << "Length entry mode (type 2 digits)" << std::endl;
                }
                break;
                
            case InputAction::Type::DigitPress:
                if (m_inputMode != InputMode::None) {
                    // In entry mode: use for numeric input
                    handleNumericInput(action.value);
                } else if (action.value >= 0 && action.value <= 9) {
                    // Not in entry mode: digits 0-9 trigger sounds/chain
                    // Digit 0 maps to key 10, digits 1-9 map to keys 1-9
                    int key = (action.value == 0) ? 10 : action.value;
                    if (m_chainMode) {
                        m_sequencer->setChainSlot(key - 1, m_selectedPattern);
                        std::cout << "Chain[" << (key-1) << "] = Pattern " << (m_selectedPattern + 1) << std::endl;
                    } else if (m_writeMode && m_sequencer->isPlaying()) {
                        // Apply scale mapping for melodic pads
                        int mappedKey = (m_currentBank == 0) ? 
                            mapKeyToSemitone(key, m_currentScale, m_octaveOffset) : key;
                        m_sequencer->recordStep(m_selectedSound, mappedKey);
                    } else if (m_writeMode && !m_sequencer->isPlaying()) {
                        int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                        auto& pattern = m_sequencer->getPattern(m_selectedPattern);
                        
                        // Apply scale mapping for melodic pads
                        int mappedKey = (m_currentBank == 0) ? 
                            mapKeyToSemitone(key, m_currentScale, m_octaveOffset) : key;
                        pattern.setStep(m_editStep, slotIndex, mappedKey);
                        
                        std::cout << "Step[" << m_editStep << "] Set Sound " << (key)
                                  << " (mapped: " << mappedKey << ")" << std::endl;

                        // Auto-advance to next step, BUT stop at the end of the pattern
                        if (m_editStep < pattern.length - 1) {
                            m_editStep++;
                        }
                        
                        // Preview with mapped key
                        m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, mappedKey, *m_audio);
                    } else {
                        // Apply scale mapping for melodic pads if in Melodic bank (Bank 0)
                        int mappedKey = key;
                        if (m_currentBank == 0) {
                            mappedKey = mapKeyToSemitone(key, m_currentScale, m_octaveOffset);
                        }
                        m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, mappedKey, *m_audio);
                    }
                }
                break;
                
            case InputAction::Type::CancelEntry:
                m_inputMode = InputMode::None;
                m_entryBuffer.clear();
                std::cout << "Entry cancelled" << std::endl;
                
                // Also exit slice edit mode if active
                if (m_sliceEditMode) {
                    m_sliceEditMode = false;
                    std::cout << "Slice edit mode OFF" << std::endl;
                }
                break;
                
            case InputAction::Type::TogglePlay:
                if (m_sliceEditMode) break; // Block
                m_sequencer->togglePlay();
                break;
                
            case InputAction::Type::ToggleWrite:
                if (m_sliceEditMode) break; // Block
                m_writeMode = !m_writeMode;
                break;
                
            case InputAction::Type::ToggleRecord:
                if (m_sliceEditMode) break; // Block
                m_recording = action.value;
                if (m_recording) {
                    m_audio->startRecording();
                } else {
                    auto samples = m_audio->stopRecording();
                    m_soundBank->setSound(m_selectedSound, std::move(samples));
                }
                break;
                
            case InputAction::Type::CycleFX:
                if (m_sliceEditMode) {
                     // In slice mode, F (CycleFX) works as ToggleSliceThrough
                     int slotIdx = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                     auto& slot = m_soundBank->getSound(slotIdx);
                     bool current = slot.getSliceThrough(m_selectedSlice);
                     slot.setSliceThrough(m_selectedSlice, !current);
                     std::cout << "Slice " << (m_selectedSlice + 1) << " Through: " << (!current ? "ON" : "OFF") << std::endl;
                } else if (m_writeMode && !m_chainMode) {
                    // In write mode, F opens the effects menu for the current step
                    int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                    auto& pattern = m_sequencer->getPattern(m_selectedPattern);
                    StepEffect currentEffect = pattern.steps[m_editStep].getEffectForSound(slotIndex);
                    m_effectsMenu->show(currentEffect);
                    m_effectsMode = true;
                    std::cout << "Effects Menu opened for Step " << m_editStep << std::endl;
                } else {
                    m_fxPage = (m_fxPage + 1) % 3;
                }
                break;
                
                
            case InputAction::Type::LoadFile: {
                if (m_sliceEditMode) break; // Block
                
                if (m_fileBrowser) {
                    m_fileBrowserMode = FileBrowserMode::LoadSample;  // Reset mode for sample loading
                    m_fileBrowser->setFilter(".wav");  // Show .wav files for sample loading
                    m_fileBrowser->show();
                }
                break;
            }
            
            case InputAction::Type::StepLeft: {
                if (m_sliceEditMode) {
                    // Navigate waveform cursor
                    m_sliceCursor -= 0.01f;
                    m_sliceCursor = std::clamp(m_sliceCursor, 0.01f, 0.99f);
                } else if (m_chainMode) {
                    // Chain mode: navigate chain cursor left
                    int chainLen = m_sequencer->getChainLength();
                    if (chainLen > 0) {
                        m_chainEditStep = (m_chainEditStep + chainLen - 1) % chainLen;
                    }
                } else if (m_writeMode) {
                    // Write mode: navigate pattern steps
                    int len = m_sequencer->getPattern(m_selectedPattern).length;
                    m_editStep = (m_editStep + len - 1) % len;
                } else {
                    // Normal mode: navigate sound pads left within current bank
                    int maxPads = (m_currentBank == 0) ? 
                        m_soundBank->getActiveMelodicCount() : m_soundBank->getActiveDrumCount();
                    m_selectedSound = (m_selectedSound + maxPads - 1) % maxPads;
                }
                break;
            }
                
            case InputAction::Type::StepRight: {
                if (m_sliceEditMode) {
                    // Navigate waveform cursor
                    m_sliceCursor += 0.01f;
                    m_sliceCursor = std::clamp(m_sliceCursor, 0.01f, 0.99f);
                } else if (m_chainMode) {
                    // Chain mode: navigate chain cursor right
                    int chainLen = m_sequencer->getChainLength();
                    if (chainLen > 0) {
                        m_chainEditStep = (m_chainEditStep + 1) % chainLen;
                    }
                } else if (m_writeMode) {
                    // Write mode: navigate pattern steps
                    int len = m_sequencer->getPattern(m_selectedPattern).length;
                    m_editStep = (m_editStep + 1) % len;
                } else {
                    // Normal mode: navigate sound pads right within current bank
                    int maxPads = (m_currentBank == 0) ? 
                        m_soundBank->getActiveMelodicCount() : m_soundBank->getActiveDrumCount();
                    m_selectedSound = (m_selectedSound + 1) % maxPads;
                }
                break;
            }
            
            case InputAction::Type::StepUp: {
                if (m_sliceEditMode) break; // Block
                if (m_chainMode) {
                    // Chain mode: navigate up one row (16 slots)
                    int chainLen = m_sequencer->getChainLength();
                    if (chainLen > 0) {
                        m_chainEditStep = m_chainEditStep - 16;
                        if (m_chainEditStep < 0) {
                            // Wrap to last row
                            int numRows = (chainLen + 15) / 16;
                            m_chainEditStep = (numRows - 1) * 16 + (m_chainEditStep + 16);
                            if (m_chainEditStep >= chainLen) m_chainEditStep = chainLen - 1;
                        }
                    }
                } else if (m_writeMode) {
                    // Write mode: navigate up one row (16 steps)
                    int len = m_sequencer->getPattern(m_selectedPattern).length;
                    m_editStep = (m_editStep + len - 16) % len;
                    if (m_editStep < 0) m_editStep += len;
                } else {
                    // Normal mode: up moves to previous row or switches to melodic bank
                    if (m_currentBank == 1) {
                        // In drum bank
                        if (m_selectedSound >= 8) {
                            // Move up a row within drums
                            m_selectedSound -= 8;
                        } else {
                            // Switch to melodic bank, bottom row
                            m_currentBank = 0;
                            int melodicCount = m_soundBank->getActiveMelodicCount();
                            int melodicRows = (melodicCount + 7) / 8;
                            // Go to same column in last row of melodic
                            int targetRow = melodicRows - 1;
                            int col = m_selectedSound;
                            m_selectedSound = std::min(targetRow * 8 + col, melodicCount - 1);
                        }
                    } else {
                        // In melodic bank, move up a row (wrap to bottom)
                        if (m_selectedSound >= 8) {
                            m_selectedSound -= 8;
                        } else {
                            // At top of melodic, wrap to bottom
                            int melodicCount = m_soundBank->getActiveMelodicCount();
                            int melodicRows = (melodicCount + 7) / 8;
                            int col = m_selectedSound;
                            m_selectedSound = std::min((melodicRows - 1) * 8 + col, melodicCount - 1);
                        }
                    }
                }
                break;
            }
            
            case InputAction::Type::StepDown: {
                if (m_sliceEditMode) break; // Block
                if (m_chainMode) {
                    // Chain mode: navigate down one row (16 slots)
                    int chainLen = m_sequencer->getChainLength();
                    if (chainLen > 0) {
                        m_chainEditStep = m_chainEditStep + 16;
                        if (m_chainEditStep >= chainLen) {
                            // Wrap to first row, same column
                            int col = m_chainEditStep % 16;
                            m_chainEditStep = std::min(col, chainLen - 1);
                        }
                    }
                } else if (m_writeMode) {
                    // Write mode: navigate down one row (16 steps)
                    int len = m_sequencer->getPattern(m_selectedPattern).length;
                    m_editStep = (m_editStep + 16) % len;
                } else {
                    // Normal mode: down moves to next row or switches to drum bank
                    if (m_currentBank == 0) {
                        // In melodic bank
                        int melodicCount = m_soundBank->getActiveMelodicCount();
                        int nextPos = m_selectedSound + 8;
                        if (nextPos < melodicCount) {
                            // Move down within melodic
                            m_selectedSound = nextPos;
                        } else {
                            // Switch to drum bank, top row
                            m_currentBank = 1;
                            int col = m_selectedSound % 8;
                            int drumCount = m_soundBank->getActiveDrumCount();
                            m_selectedSound = std::min(col, drumCount - 1);
                        }
                    } else {
                        // In drum bank, move down a row (wrap to top)
                        int drumCount = m_soundBank->getActiveDrumCount();
                        int nextPos = m_selectedSound + 8;
                        if (nextPos < drumCount) {
                            m_selectedSound = nextPos;
                        } else {
                            // Wrap to top of drums
                            int col = m_selectedSound % 8;
                            m_selectedSound = std::min(col, drumCount - 1);
                        }
                    }
                }
                break;
            }
                
            case InputAction::Type::ClearStep:
                if (m_sliceEditMode) break; // Block
                if (m_chainMode) {
                    m_sequencer->setChainSlot(m_chainEditStep, -1);
                } else {
                    int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                    m_sequencer->getPattern(m_selectedPattern).clearSoundFromStep(m_editStep, slotIndex);
                }
                break;
                
            case InputAction::Type::PatternLengthUp:
                if (m_sliceEditMode) break; // Block
                if (m_chainMode) {
                    m_sequencer->extendChain();
                } else if (m_writeMode) {
                    m_sequencer->getPattern(m_selectedPattern).incrementLength();
                } else {
                    // Not in write mode: adjust active pad count
                    int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                    if (m_soundBank->isMelodicSlot(slotIndex)) {
                        m_soundBank->adjustActiveMelodicCount(1);
                        std::cout << "Melodic pads: " << m_soundBank->getActiveMelodicCount() << std::endl;
                    } else {
                        m_soundBank->adjustActiveDrumCount(1);
                        std::cout << "Drum pads: " << m_soundBank->getActiveDrumCount() << std::endl;
                    }
                }
                break;
                
            case InputAction::Type::PatternLengthDown:
                if (m_chainMode) {
                    m_sequencer->shrinkChain();
                } else if (m_writeMode) {
                    m_sequencer->getPattern(m_selectedPattern).decrementLength();
                    // Make sure edit cursor is still valid
                    if (m_editStep >= m_sequencer->getPattern(m_selectedPattern).length) {
                        m_editStep = m_sequencer->getPattern(m_selectedPattern).length - 1;
                    }
                } else {
                    // Not in write mode: adjust active pad count
                    int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                    if (m_soundBank->isMelodicSlot(slotIndex)) {
                        m_soundBank->adjustActiveMelodicCount(-1);
                        std::cout << "Melodic pads: " << m_soundBank->getActiveMelodicCount() << std::endl;
                    } else {
                        m_soundBank->adjustActiveDrumCount(-1);
                        std::cout << "Drum pads: " << m_soundBank->getActiveDrumCount() << std::endl;
                    }
                }
                break;
                
            case InputAction::Type::ToggleChainMode:
                if (m_sliceEditMode) break; // Block
                m_chainMode = !m_chainMode;
                m_sequencer->setChainActive(m_chainMode);
                if (m_chainMode && m_sequencer->getChainLength() == 0) {
                    // Initialize chain with default length of 16 when first entering chain mode
                    m_sequencer->setChainLength(16);
                    m_chainEditStep = 0;
                }
                std::cout << "Chain Mode: " << (m_chainMode ? "ON" : "OFF") << std::endl;
                break;
                
            case InputAction::Type::ToggleSoundBank:
                // No longer used - pad count is adjusted via +/- keys instead
                break;
                
            case InputAction::Type::ChainAdd:
                m_sequencer->addToChain(action.value);
                std::cout << "Added pattern " << (action.value + 1) << " to chain" << std::endl;
                break;
                


            case InputAction::Type::ChainClear:
                m_sequencer->clearChain();
                std::cout << "Chain cleared" << std::endl;
                break;
                
            case InputAction::Type::ToggleSliceEdit:
                // Only allow slice edit when in drum bank
                if (m_currentBank == 1) {
                    m_sliceEditMode = !m_sliceEditMode;
                    m_selectedSlice = 0;
                    if (m_sliceEditMode) {
                        std::cout << "Slice edit mode ON" << std::endl;
                    } else {
                        std::cout << "Slice edit mode OFF" << std::endl;
                    }
                }
                break;
                
            case InputAction::Type::ResetSlices:
                if (m_sliceEditMode) {
                    int slotIdx = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                    auto& slot = m_soundBank->getSound(slotIdx);
                    
                    // Logic: If slices exist, clear them. If no slices, auto-slice.
                    if (slot.numSlices > 0) {
                        slot.clearSlices();
                        m_selectedSlice = 0;
                        std::cout << "Cleared all slices" << std::endl;
                    } else {
                        slot.autoSlice();
                        m_selectedSlice = 0;  // Reset selection
                        std::cout << "Auto-sliced using transient detection" << std::endl;
                    }
                }
                break;
                
            case InputAction::Type::AddSlice:
                if (m_sliceEditMode) {
                    int slotIdx = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                    auto& slot = m_soundBank->getSound(slotIdx);
                    // Add a slice at the current cursor position
                    slot.addSliceAt(m_sliceCursor);
                    std::cout << "Added slice at " << m_sliceCursor << " (total: " << slot.numSlices << ")" << std::endl;
                }
                break;
                
            case InputAction::Type::KnobA:
                if (m_sliceEditMode) {
                    // In slice edit mode, Arrow keys move the cursor along the waveform
                    float delta = action.value * 0.02f;  // Move cursor
                    m_sliceCursor += delta;
                    m_sliceCursor = std::clamp(m_sliceCursor, 0.01f, 0.99f);
                } else {
                    m_soundBank->adjustParamA(m_selectedSound, m_fxPage, action.value);
                }
                break;
                
            case InputAction::Type::KnobB:
                if (m_sliceEditMode) {
                    // In slice edit mode, knob B selects slice (up/down)
                    m_selectedSlice += action.value;
                    m_selectedSlice = std::clamp(m_selectedSlice, 0, 15);
                } else {
                    m_soundBank->adjustParamB(m_selectedSound, m_fxPage, action.value);
                }
                break;
        }
    }

    // Brace removed
    
    // Process actions from the new InputManager (Keybind support)
    auto newActions = m_inputManager->poll();
    for (const auto& actionEvent : newActions) {
        // Handle explicit ToggleSliceThrough action (separately from CycleFX)
        if (actionEvent.action == Action::ToggleSliceThrough) {
             if (m_sliceEditMode) {
                 int slotIdx = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                 auto& slot = m_soundBank->getSound(slotIdx);
                 bool current = slot.getSliceThrough(m_selectedSlice);
                 slot.setSliceThrough(m_selectedSlice, !current);
                 std::cout << "Slice " << (m_selectedSlice + 1) << " Through: " << (!current ? "ON" : "OFF") << std::endl;
             }
        }
        
        // Blocking logic within loop if needed, but here we just handle specific new actions
        // Legacy loop above handles most, we should eventually migrate all here.
        // For now, checking if we need to block other new input manager actions?
        // Currently only ChainInsert and ToggleSliceThrough are generated here.
        
        if (!m_sliceEditMode && actionEvent.action == Action::ChainInsert) {
             // ... chain insert logic (only if not in slice mode, strictly speaking)
        }
        
        if (actionEvent.action == Action::ChainInsert) {
            if (m_chainMode && !m_sliceEditMode) {
                // Insert selected pattern at cursor
                m_sequencer->setChainSlot(m_chainEditStep, m_selectedPattern);
                std::cout << "Chain[" << m_chainEditStep << "] = Pattern " << (m_selectedPattern + 1) << std::endl;
                // Auto-advance cursor
                int chainLen = m_sequencer->getChainLength();
                if (chainLen > 0) {
                    m_chainEditStep = (m_chainEditStep + 1) % chainLen;
                }
            }
        }
        
        // Step Volume Control (Write Mode Only)
        if (m_writeMode && !m_chainMode && !m_sliceEditMode) {
            bool volumeChanged = false;
            float volumeChange = 0.0f;
            
            if (actionEvent.action == Action::StepVolumeUp) {
                volumeChange = 0.1f;
                volumeChanged = true;
            } else if (actionEvent.action == Action::StepVolumeDown) {
                volumeChange = -0.1f;
                volumeChanged = true;
            }
            
            if (volumeChanged) {
                int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                auto& pattern = m_sequencer->getPattern(m_selectedPattern);
                Step& step = pattern.steps[m_editStep];
                
                // Find note for this sound
                bool noteFound = false;
                for (auto& note : step.notes) {
                    if (note.soundSlot == slotIndex) {
                        // Found it!
                        if (!note.hasVolumeLock) {
                            // Initialize with default if not locked yet
                            // Use the sound's base volume as start point
                            note.volumeLock = m_soundBank->getSound(slotIndex).volume;
                        }
                        
                        // Apply change
                        note.volumeLock = std::clamp(note.volumeLock + volumeChange, 0.0f, 1.0f);
                        note.hasVolumeLock = true;
                        
                        std::cout << "Step[" << m_editStep << "] Volume: " << note.volumeLock << std::endl;
                        noteFound = true;
                        break;
                    }
                }
                
                // If no note, we could optionally add one? but requests said "on that step", implying existing note.
                // Or maybe it should adjust volume for the future note added? 
                // "lower or raise teh volume of the sample on that step" -> implies sample exists.
                if (!noteFound) {
                    std::cout << "No note on this step for current sound (step empty)" << std::endl;
                }
            }
        }
    }
}

void Application::update() {
    m_sequencer->update();
}

void Application::render() {
    // Dark background like PO-33 LCD
    SDL_SetRenderDrawColor(m_renderer, 20, 25, 20, 255);
    SDL_RenderClear(m_renderer);

    if (m_sliceEditMode) {
        // Render slice editor with waveform
        renderSliceEditor();
    } else {
        // Render normal display
        DisplayState state;
        state.bpm = m_sequencer->getBPM();
        state.currentStep = m_sequencer->getCurrentStep();
        state.editStep = m_editStep;
        state.selectedSound = m_selectedSound;
        state.selectedPattern = m_selectedPattern;
        state.writeMode = m_writeMode;
        state.recording = m_recording;
        state.playing = m_sequencer->isPlaying();
        state.fxPage = m_fxPage;
        state.remainingSeconds = m_soundBank->getRemainingSeconds();
        
        state.chainMode = m_chainMode;
        if (m_chainMode) {
            state.chain = m_sequencer->getChain();
            state.chainPosition = m_sequencer->getChainPosition();
            state.chainEditStep = m_chainEditStep;
            // Get the pattern at the cursor position
            const auto& chain = m_sequencer->getChain();
            if (m_chainEditStep < static_cast<int>(chain.size())) {
                state.chainCursorPattern = chain[m_chainEditStep];
            } else {
                state.chainCursorPattern = -1;  // No pattern assigned
            }
        }
        
        // Numeric entry mode state for visual feedback
        state.inputMode = static_cast<int>(m_inputMode);
        state.entryBuffer = m_entryBuffer;
        
        // Populate active steps from current pattern - ONLY for the selected sound
        // This gives a per-sound track view (like separate lanes for each instrument)
        const auto& pattern = m_sequencer->getPattern(m_selectedPattern);
        
        if (m_chainMode) {
            state.patternLength = m_sequencer->getChainLength();
        } else {
            state.patternLength = pattern.length;
        }

        int currentSlotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
        for (int i = 0; i < pattern.length; i++) {
            state.activeSteps[i] = pattern.steps[i].hasSound(currentSlotIndex);
        }
        
        // Populate sound pad info
        state.activeMelodicCount = m_soundBank->getActiveMelodicCount();
        state.activeDrumCount = m_soundBank->getActiveDrumCount();
        state.currentBank = m_currentBank;
        for (int i = 0; i < SoundBank::NUM_SLOTS; i++) {
            state.soundLoaded[i] = !m_soundBank->getSound(i).isEmpty();
        }
        
        // Get selected sample name
        int selectedSlot = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
        state.selectedSampleName = m_soundBank->getSound(selectedSlot).filename;
        
        m_display->render(state);
    }
    
    // Render keybind menu overlay if visible
    if (m_keybindMenu->isVisible()) {
        m_keybindMenu->render();
    }
    
    // Render audio device menu overlay if visible
    if (m_audioDeviceMenu->isVisible()) {
        m_audioDeviceMenu->render();
    }

    // Render file browser overlay if visible
    if (m_fileBrowser && m_fileBrowser->isVisible()) {
        m_fileBrowser->render();
    }

    // Render effects menu overlay if visible
    if (m_effectsMenu && m_effectsMenu->isVisible()) {
        m_effectsMenu->render();
    }

    // Render effect params menu overlay if visible
    if (m_effectParamsMenu && m_effectParamsMenu->isVisible()) {
        m_effectParamsMenu->render();
    }

    // Render main menu overlay if visible
    if (m_mainMenu && m_mainMenu->isVisible()) {
        m_mainMenu->render();
    }

    // Render scale menu overlay if visible
    if (m_scaleMenu && m_scaleMenu->isVisible()) {
        m_scaleMenu->render();
    }

    SDL_RenderPresent(m_renderer);
}

void Application::shutdown() {
    if (m_inputManager) m_inputManager->shutdown();
    if (m_audio) m_audio->shutdown();
    if (m_renderer) SDL_DestroyRenderer(m_renderer);
    if (m_window) SDL_DestroyWindow(m_window);
    SDL_Quit();
}

void Application::renderSliceEditor() {
    int slotIdx = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
    const auto& slot = m_soundBank->getSound(slotIdx);
    
    // Title
    SDL_SetRenderDrawColor(m_renderer, 150, 200, 100, 255);
    drawText(10, 10, "SLICE EDITOR");
    
    if (slot.isEmpty()) {
        SDL_SetRenderDrawColor(m_renderer, 255, 100, 100, 255);
        drawText(100, 80, "NO SAMPLE LOADED");
        drawText(100, 100, "PRESS L TO LOAD");
        return;
    }
    
    // Render waveform with slice markers
    m_waveform->render(
        slot.samples,
        slot.slicePoints,
        slot.sliceThrough,
        m_selectedSlice,
        m_sliceCursor,
        10, 30,   // x, y
        460, 150  // width, height
    );
    
    // Show selected slice info
    SDL_SetRenderDrawColor(m_renderer, 200, 255, 150, 255);
    SDL_Rect sliceRect = {10, 200, 140, 35};
    SDL_RenderDrawRect(m_renderer, &sliceRect);
    
    std::string sliceText = "SLICE " + std::to_string(m_selectedSlice + 1);
    if (slot.getSliceThrough(m_selectedSlice)) {
        sliceText += " (THRU)";
    }
    drawText(20, 210, sliceText.c_str());
    
    // Instructions at bottom
    SDL_SetRenderDrawColor(m_renderer, 100, 150, 80, 255);
    SDL_Rect helpRect = {10, 250, 460, 60};
    SDL_RenderDrawRect(m_renderer, &helpRect);
    
    drawText(20, 255, "ARROWS: MOVE CURSOR");
    drawText(20, 275, "T: ADD SLICE  |  R: SLICE BY TRANSIENT");
    drawText(20, 295, "F: TOGGLE THRU |  [: PREV | ]: NEXT");
}

void Application::drawText(int x, int y, const char* text, int scale) {
    int cx = x;
    while (*text) {
        char c = *text;
        if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
        
        // Simple 3x5 font logic (similar to KeybindMenu but inline here)
        // Only implementing subset for brevity, copying from KeybindMenu logic roughly
        // Or better: use a simplified block font
        
        // We'll reuse the logic from KeybindMenu but simplified for "all caps" feel
        // Drawing just a few key chars
        
        auto drawPixel = [&](int dx, int dy) {
            SDL_Rect r = {cx + dx * scale, y + dy * scale, scale, scale};
            SDL_RenderFillRect(m_renderer, &r);
        };
        
        // This is a placeholder font renderer - ideally should share with KeybindMenu
        // For now, drawing simple boxes for letters to debug layout? No, user wants GUI.
        // I will copy the KeybindMenu::drawText logic here since I can't easily include it.
        // Actually, copying the switch case is best.
        
        // ... (Omitting full font for brevity in prompt, but in real code I'd paste the switch)
        // I will paste the simplified font logic here.
        
        switch (c) {
            case 'A':
                drawRect(cx, y+3, 3, 12, true); drawRect(cx+9, y+3, 3, 12, true);
                drawRect(cx, y, 12, 3, true); drawRect(cx, y+6, 12, 3, true);
                break;
            case 'B':
                drawRect(cx, y, 3, 15, true); drawRect(cx, y, 12, 3, true);
                drawRect(cx, y+6, 12, 3, true); drawRect(cx, y+12, 12, 3, true);
                drawRect(cx+9, y, 3, 6, true); drawRect(cx+9, y+9, 3, 6, true);
                break;
            case 'C':
                drawRect(cx, y, 3, 15, true); drawRect(cx, y, 12, 3, true); drawRect(cx, y+12, 12, 3, true);
                break;
            case 'D':
                drawRect(cx, y, 3, 15, true); drawRect(cx+9, y+3, 3, 9, true);
                drawRect(cx, y, 12, 3, true); drawRect(cx, y+12, 12, 3, true);
                break;
            case 'E':
                drawRect(cx, y, 3, 15, true); drawRect(cx, y, 12, 3, true);
                drawRect(cx, y+6, 9, 3, true); drawRect(cx, y+12, 12, 3, true);
                break;
            case 'F':
                drawRect(cx, y, 3, 15, true); drawRect(cx, y, 12, 3, true); drawRect(cx, y+6, 9, 3, true);
                break;
            case 'G':
                drawRect(cx, y, 12, 3, true); drawRect(cx, y, 3, 15, true); drawRect(cx, y+12, 12, 3, true);
                drawRect(cx+9, y+6, 3, 9, true); drawRect(cx+6, y+6, 6, 3, true);
                break;
            case 'H':
                drawRect(cx, y, 3, 15, true); drawRect(cx+9, y, 3, 15, true); drawRect(cx, y+6, 12, 3, true);
                break;
            case 'I':
                drawRect(cx, y, 12, 3, true); drawRect(cx+4, y, 3, 15, true); drawRect(cx, y+12, 12, 3, true);
                break;
            case 'J':
                drawRect(cx+9, y, 3, 15, true); drawRect(cx, y+12, 12, 3, true); drawRect(cx, y+9, 3, 6, true);
                break;
            case 'K':
                drawRect(cx, y, 3, 15, true); drawRect(cx+3, y+6, 3, 3, true);
                drawRect(cx+6, y+3, 3, 3, true); drawRect(cx+9, y, 3, 3, true);
                drawRect(cx+6, y+9, 3, 3, true); drawRect(cx+9, y+12, 3, 3, true);
                break;
            case 'L':
                drawRect(cx, y, 3, 15, true); drawRect(cx, y+12, 12, 3, true);
                break;
            case 'M':
                drawRect(cx, y, 3, 15, true); drawRect(cx+9, y, 3, 15, true);
                drawRect(cx+3, y+3, 3, 3, true); drawRect(cx+6, y+3, 3, 3, true);
                break;
            case 'N':
                drawRect(cx, y, 3, 15, true); drawRect(cx+9, y, 3, 15, true);
                drawRect(cx+3, y+3, 3, 3, true); drawRect(cx+6, y+6, 3, 3, true);
                break;
            case 'O':
                drawRect(cx, y, 3, 15, true); drawRect(cx+9, y, 3, 15, true);
                drawRect(cx, y, 12, 3, true); drawRect(cx, y+12, 12, 3, true);
                break;
            case 'P':
                drawRect(cx, y, 3, 15, true); drawRect(cx, y, 12, 3, true);
                drawRect(cx, y+6, 12, 3, true); drawRect(cx+9, y, 3, 9, true);
                break;
            case 'Q':
                drawRect(cx, y, 3, 15, true); drawRect(cx+9, y, 3, 12, true);
                drawRect(cx, y, 12, 3, true); drawRect(cx, y+12, 12, 3, true);
                drawRect(cx+6, y+9, 3, 3, true); drawRect(cx+9, y+12, 3, 3, true);
                break;
            case 'R':
                drawRect(cx, y, 3, 15, true); drawRect(cx, y, 12, 3, true);
                drawRect(cx, y+6, 12, 3, true); drawRect(cx+9, y, 3, 9, true);
                drawRect(cx+6, y+9, 3, 3, true); drawRect(cx+9, y+12, 3, 3, true);
                break;
            case 'S':
                drawRect(cx, y, 12, 3, true); drawRect(cx, y+6, 12, 3, true); drawRect(cx, y+12, 12, 3, true);
                drawRect(cx, y, 3, 9, true); drawRect(cx+9, y+6, 3, 9, true);
                break;
            case 'T':
                drawRect(cx, y, 12, 3, true); drawRect(cx+4, y, 3, 15, true);
                break;
            case 'U':
                drawRect(cx, y, 3, 15, true); drawRect(cx+9, y, 3, 15, true);
                drawRect(cx, y+12, 12, 3, true);
                break;
            case 'V':
                drawRect(cx, y, 3, 12, true); drawRect(cx+9, y, 3, 12, true);
                drawRect(cx+3, y+9, 3, 3, true); drawRect(cx+6, y+9, 3, 3, true);
                drawRect(cx+4, y+12, 3, 3, true);
                break;
            case 'W':
                drawRect(cx, y, 3, 15, true); drawRect(cx+9, y, 3, 15, true);
                drawRect(cx+4, y+9, 3, 6, true); drawRect(cx, y+12, 12, 3, true);
                break;
            case 'X':
                drawRect(cx, y, 3, 6, true); drawRect(cx+9, y, 3, 6, true);
                drawRect(cx+3, y+6, 6, 3, true);
                drawRect(cx, y+9, 3, 6, true); drawRect(cx+9, y+9, 3, 6, true);
                break;
            case 'Y':
                drawRect(cx, y, 3, 6, true); drawRect(cx+9, y, 3, 6, true);
                drawRect(cx+3, y+6, 6, 3, true); drawRect(cx+4, y+6, 3, 9, true);
                break;
            case 'Z':
                drawRect(cx, y, 12, 3, true); drawRect(cx, y+12, 12, 3, true);
                drawRect(cx+6, y+3, 3, 3, true); drawRect(cx+3, y+6, 3, 3, true); drawRect(cx, y+9, 3, 3, true);
                break;
            case '0': case '1': case '2': case '3': case '4':
            case '5': case '6': case '7': case '8': case '9':
                drawRect(cx, y, 10, 3, true); drawRect(cx, y+12, 10, 3, true);
                drawRect(cx, y, 3, 15, true); drawRect(cx+7, y, 3, 15, true);
                break;
            case ' ': break;
            case ':':
                drawRect(cx+2, y+3, 3, 3, true); drawRect(cx+2, y+9, 3, 3, true);
                break;
            case '|':
                drawRect(cx+4, y-2, 3, 18, true);
                break;
            case '(':
                drawRect(cx+4, y, 3, 15, true); drawRect(cx+7, y, 3, 3, true); drawRect(cx+7, y+12, 3, 3, true);
                break;
            case ')':
                drawRect(cx+4, y, 3, 15, true); drawRect(cx+1, y, 3, 3, true); drawRect(cx+1, y+12, 3, 3, true);
                break;
            default:
                drawRect(cx, y, 3, 5, false); // Outline box for unknown
                break;
        }
        text++;
        cx += 14 * scale;
    }
}

void Application::drawRect(int x, int y, int w, int h, bool filled) {
    SDL_Rect rect = {x, y, w, h};
    if (filled) SDL_RenderFillRect(m_renderer, &rect);
    else SDL_RenderDrawRect(m_renderer, &rect);
}

void Application::handleNumericInput(int digit) {
    if (m_inputMode == InputMode::None) {
        // Not in entry mode, digit triggers sound 1-10 (0=10)
        // This allows playing slices/sounds with number keys
        int key = digit;
        if (key == 0) key = 10; // Map 0 to 10
        
        // Check mode to decide behavior
        if (m_sliceEditMode) {
             m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, key, *m_audio);
             m_selectedSlice = key - 1; // Select the slice
        } else {
             // Normal playback - treat as PlayKey
             // We can reuse the PlayKey logic or just call play directly
             // For consistency with PlayKey action:
             m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, key, *m_audio);
        }
        return;
    }
    
    // Add digit to buffer
    m_entryBuffer += std::to_string(digit);
    std::cout << "Entry: " << m_entryBuffer << std::endl;
    
    // Auto-confirm when max digits reached
    if (static_cast<int>(m_entryBuffer.length()) >= m_entryMaxDigits) {
        confirmNumericEntry();
    }
}

void Application::confirmNumericEntry() {
    if (m_entryBuffer.empty()) {
        m_inputMode = InputMode::None;
        return;
    }
    
    int value = std::stoi(m_entryBuffer);
    
    switch (m_inputMode) {
        case InputMode::Sound:
            // Sound slots are 1-16, convert to 0-indexed
            value = std::clamp(value, 1, 16) - 1;
            m_selectedSound = value;
            std::cout << "Selected sound: " << (value + 1) << std::endl;
            break;
            
        case InputMode::Pattern:
            // Pattern slots are 1-99, convert to 0-indexed
            value = std::clamp(value, 1, 99) - 1;
            m_selectedPattern = value;
            m_sequencer->setPattern(m_selectedPattern);
            
            // If in chain mode, also place this pattern at the current chain cursor
            if (m_chainMode) {
                m_sequencer->setChainSlot(m_chainEditStep, m_selectedPattern);
                std::cout << "Chain[" << m_chainEditStep << "] = Pattern " << (m_selectedPattern + 1) << std::endl;
                
                // Auto-advance cursor
                int chainLen = m_sequencer->getChainLength();
                if (chainLen > 0) {
                    m_chainEditStep = (m_chainEditStep + 1) % chainLen;
                }
            } else {
                std::cout << "Selected pattern: " << (value + 1) << std::endl;
            }
            break;
            
        case InputMode::BPM:
            value = std::clamp(value, 40, 240);
            m_sequencer->setBPM(value);
            std::cout << "Set BPM: " << value << std::endl;
            break;
            
        case InputMode::Length:
            value = std::clamp(value, 1, 64);
            if (m_chainMode) {
                m_sequencer->setChainLength(value);
                std::cout << "Set Chain length: " << value << std::endl;
            } else {
                m_sequencer->getPattern(m_selectedPattern).setLength(value);
                std::cout << "Set length: " << value << std::endl;
            }
            break;
            
        default:
            break;
    }
    
    m_inputMode = InputMode::None;
    m_entryBuffer.clear();
}
