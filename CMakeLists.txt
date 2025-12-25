cmake_minimum_required(VERSION 3.16)
project(PO33Clone VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Fetch JUCE
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

# Find SDL2
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)
pkg_check_modules(SDL2_TTF sdl2_ttf)

# Source files
set(SOURCES
    src/main.cpp
    src/core/AudioEngine.cpp
    src/core/JuceAudioEngine.cpp
    src/core/SamplerVoice.cpp
    src/sound/SoundSlot.cpp
    src/sound/SoundBank.cpp
    src/sound/WavLoader.cpp
    src/sequencer/Pattern.cpp
    src/sequencer/Sequencer.cpp
    src/ui/Display.cpp
    src/ui/InputHandler.cpp
    src/ui/WaveformDisplay.cpp
    src/ui/KeybindMenu.cpp
    src/ui/AudioDeviceMenu.cpp
    src/ui/FileBrowser.cpp
    src/ui/EffectsMenu.cpp
    src/ui/EffectParamsMenu.cpp
    src/ui/MainMenu.cpp
    src/ui/ScaleMenu.cpp
    src/input/KeyboardSource.cpp
    src/input/InputMapper.cpp
    src/input/InputManager.cpp
    src/core/ProjectSerializer.cpp
    src/Application.cpp
)

# Headers
set(HEADERS
    src/core/AudioEngine.h
    src/core/JuceAudioEngine.h
    src/core/SamplerVoice.h
    src/core/RingBuffer.h
    src/sound/SoundSlot.h
    src/sound/SoundBank.h
    src/sound/WavLoader.h
    src/sequencer/Pattern.h
    src/sequencer/Sequencer.h
    src/ui/Display.h
    src/ui/InputHandler.h
    src/ui/WaveformDisplay.h
    src/ui/KeybindMenu.h
    src/ui/AudioDeviceMenu.h
    src/ui/FileBrowser.h
    src/ui/EffectsMenu.h
    src/ui/EffectParamsMenu.h
    src/ui/MainMenu.h
    src/ui/ScaleMenu.h
    src/core/ScaleSettings.h
    src/sequencer/StepEffect.h
    src/input/Action.h
    src/input/InputEvent.h
    src/input/InputSource.h
    src/input/KeyboardSource.h
    src/input/InputMapper.h
    src/input/InputManager.h
    src/core/ProjectSerializer.h
    src/Application.h
)

# Use juce_add_console_app for non-GUI JUCE usage, then we'll customize
juce_add_console_app(po33
    PRODUCT_NAME "PO33Clone"
    VERSION "1.0.0"
)

# Add our source files
target_sources(po33 PRIVATE ${SOURCES} ${HEADERS})

# Link JUCE modules
target_link_libraries(po33 PRIVATE
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_core
    juce::juce_data_structures
    juce::juce_dsp
    juce::juce_events
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)

# JUCE compile definitions
target_compile_definitions(po33 PRIVATE
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_ALSA=1
)

# Include directories
target_include_directories(po33 PRIVATE
    ${SDL2_INCLUDE_DIRS}
    ${SDL2_TTF_INCLUDE_DIRS}
    ${CMAKE_SOURCE_DIR}/src
)

# Link SDL libraries
target_link_libraries(po33 PRIVATE
    ${SDL2_LIBRARIES}
    ${SDL2_TTF_LIBRARIES}
)

# Compiler flags
target_compile_options(po33 PRIVATE ${SDL2_CFLAGS_OTHER})
