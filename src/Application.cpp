#include "Application.h"
#include "sound/WavLoader.h"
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
    
    // Initialize keybind menu
    m_keybindMenu = std::make_unique<KeybindMenu>(m_renderer);
    m_keybindMenu->setMapper(&m_inputManager->getMapper());

    // Initialize audio device menu
    m_audioDeviceMenu = std::make_unique<AudioDeviceMenu>(m_renderer);
    m_audioDeviceMenu->setAudioEngine(m_audio.get());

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
        
        // Toggle keybind menu with Tab
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_TAB && !event.key.repeat) {
            m_keybindMenu->toggle();
            continue;
        }
        
        // Toggle audio device menu with backtick (`)
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_BACKQUOTE && !event.key.repeat) {
            m_audioDeviceMenu->toggle();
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

        // Feed events to the new InputManager
        m_inputManager->feedSDLEvent(event);
        
        // Also use the old InputHandler for backward compatibility
        auto action = m_input->handleEvent(event);
        
        switch (action.type) {
            case InputAction::Type::None:
                break;
                
            case InputAction::Type::PlayKey: {
                int key = action.value;
                if (m_chainMode) {
                    // Chain Write Mode: Place selected pattern into chain slot
                    m_sequencer->setChainSlot(key - 1, m_selectedPattern);
                    std::cout << "Chain[" << (key-1) << "] = Pattern " << (m_selectedPattern + 1) << std::endl;
                } else if (m_writeMode && m_sequencer->isPlaying()) {
                    // Real-time record step during playback
                    m_sequencer->recordStep(m_selectedSound, key);
                } else if (m_writeMode && !m_sequencer->isPlaying()) {
                    // Step edit mode: add sound to current edit step
                    int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                    auto& pattern = m_sequencer->getPattern(m_selectedPattern);
                    pattern.setStep(m_editStep, slotIndex, key);
                    // Auto-advance to next step, wrapping at pattern length
                    m_editStep = (m_editStep + 1) % pattern.length;
                    // Preview the sound
                    m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, key, *m_audio);
                } else {
                    // Play sound directly
                    m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, key, *m_audio);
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
                } else if (action.value >= 1 && action.value <= 9) {
                    // Not in entry mode: digits 1-9 trigger sounds/chain
                    int key = action.value;  // 1-9 maps to keys 1-9
                    if (m_chainMode) {
                        m_sequencer->setChainSlot(key - 1, m_selectedPattern);
                        std::cout << "Chain[" << (key-1) << "] = Pattern " << (m_selectedPattern + 1) << std::endl;
                    } else if (m_writeMode && m_sequencer->isPlaying()) {
                        m_sequencer->recordStep(m_selectedSound, key);
                    } else if (m_writeMode && !m_sequencer->isPlaying()) {
                        int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                        auto& pattern = m_sequencer->getPattern(m_selectedPattern);
                        pattern.setStep(m_editStep, slotIndex, key);
                        m_editStep = (m_editStep + 1) % pattern.length;
                        m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, key, *m_audio);
                    } else {
                        m_soundBank->playSoundInBank(m_currentBank, m_selectedSound, key, *m_audio);
                    }
                }
                // digit 0 does nothing when not in entry mode
                break;
                
            case InputAction::Type::CancelEntry:
                m_inputMode = InputMode::None;
                m_entryBuffer.clear();
                std::cout << "Entry cancelled" << std::endl;
                break;
                
            case InputAction::Type::TogglePlay:
                m_sequencer->togglePlay();
                break;
                
            case InputAction::Type::ToggleWrite:
                m_writeMode = !m_writeMode;
                break;
                
            case InputAction::Type::ToggleRecord:
                m_recording = action.value;
                if (m_recording) {
                    m_audio->startRecording();
                } else {
                    auto samples = m_audio->stopRecording();
                    m_soundBank->setSound(m_selectedSound, std::move(samples));
                }
                break;
                
            case InputAction::Type::CycleFX:
                m_fxPage = (m_fxPage + 1) % 3;
                break;
                
            case InputAction::Type::LoadFile: {
                int slotIndex = m_soundBank->getSlotIndex(m_currentBank, m_selectedSound);
                std::string filepath = WavLoader::openFileDialog("Load sample to slot " + std::to_string(m_selectedSound + 1));
                if (!filepath.empty()) {
                    auto wavData = WavLoader::load(filepath);
                    if (wavData.valid) {
                        m_soundBank->setSound(slotIndex, std::move(wavData.samples));
                        // Extract just the filename from the path
                        size_t lastSlash = filepath.find_last_of("/\\");
                        std::string filename = (lastSlash != std::string::npos) ? 
                            filepath.substr(lastSlash + 1) : filepath;
                        m_soundBank->getSound(slotIndex).filename = filename;
                        std::cout << "Loaded " << filename << " to slot " << (m_selectedSound + 1) << std::endl;
                    }
                }
                break;
            }
            
            case InputAction::Type::StepLeft: {
                if (m_chainMode) {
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
                if (m_chainMode) {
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
                if (m_chainMode) {
                    m_sequencer->setChainSlot(m_chainEditStep, -1);
                } else {
                    m_sequencer->getPattern(m_selectedPattern).clearStep(m_editStep);
                }
                break;
                
            case InputAction::Type::PatternLengthUp:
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
                m_chainMode = !m_chainMode;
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
                    m_soundBank->getSound(m_selectedSound).autoSlice();
                    m_selectedSlice = 0;  // Reset selection
                    std::cout << "Auto-sliced using transient detection" << std::endl;
                }
                break;
                
            case InputAction::Type::AddSlice:
                if (m_sliceEditMode) {
                    auto& slot = m_soundBank->getSound(m_selectedSound);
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

    // Process actions from the new InputManager (Keybind support)
    auto newActions = m_inputManager->poll();
    for (const auto& actionEvent : newActions) {
        if (actionEvent.action == Action::ChainInsert) {
            if (m_chainMode) {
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

        for (int i = 0; i < pattern.length; i++) {
            state.activeSteps[i] = pattern.steps[i].hasSound(m_selectedSound);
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
    const auto& slot = m_soundBank->getSound(m_selectedSound);
    
    // Title
    SDL_SetRenderDrawColor(m_renderer, 150, 200, 100, 255);
    // Simple text would need the display, but we'll do a simple header
    
    // Render waveform with slice markers
    m_waveform->render(
        slot.samples,
        slot.slicePoints,
        m_selectedSlice,
        10, 30,   // x, y
        460, 150  // width, height
    );
    
    // Show selected slice number
    SDL_SetRenderDrawColor(m_renderer, 200, 255, 150, 255);
    SDL_Rect sliceRect = {10, 200, 100, 30};
    SDL_RenderDrawRect(m_renderer, &sliceRect);
    
    // Instructions at bottom
    SDL_SetRenderDrawColor(m_renderer, 100, 150, 80, 255);
    SDL_Rect helpRect = {10, 240, 460, 20};
    SDL_RenderDrawRect(m_renderer, &helpRect);
}

void Application::handleNumericInput(int digit) {
    if (m_inputMode == InputMode::None) {
        // Not in entry mode, digit might trigger sound (handled elsewhere)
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
            std::cout << "Selected pattern: " << (value + 1) << std::endl;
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
