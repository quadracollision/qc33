#pragma once

#include <SDL2/SDL.h>
#include "../core/AudioEngine.h"
#include <vector>
#include <string>

/**
 * Audio device selection UI menu.
 * Displays available output devices and allows switching.
 */
class AudioDeviceMenu {
public:
    explicit AudioDeviceMenu(SDL_Renderer* renderer);
    
    /**
     * Set the AudioEngine to control.
     */
    void setAudioEngine(AudioEngine* engine) { m_audio = engine; }
    
    /**
     * Check if the menu is currently visible.
     */
    bool isVisible() const { return m_visible; }
    
    /**
     * Show/hide the menu.
     */
    void show();
    void hide() { m_visible = false; }
    void toggle() { if (m_visible) hide(); else show(); }
    
    /**
     * Handle input while menu is open.
     * @return true if input was consumed by the menu.
     */
    bool handleInput(const SDL_Event& event);
    
    /**
     * Render the menu.
     */
    void render();

private:
    void refreshDeviceList();
    void selectDevice(int index);
    void drawText(int x, int y, const char* text);
    void drawRect(int x, int y, int w, int h, bool filled = true);

    SDL_Renderer* m_renderer;
    AudioEngine* m_audio = nullptr;
    
    bool m_visible = false;
    int m_selectedIndex = 0;
    int m_scrollOffset = 0;
    
    std::vector<std::string> m_deviceNames;
    std::string m_currentDevice;
    
    // Display settings
    static constexpr int MAX_VISIBLE_ROWS = 8;
    static constexpr int ROW_HEIGHT = 26;
    static constexpr int MENU_X = 30;
    static constexpr int MENU_Y = 40;
    
    // Colors
    SDL_Color m_bgColor = {20, 30, 20, 255};
    SDL_Color m_fgColor = {150, 200, 100, 255};
    SDL_Color m_dimColor = {60, 80, 50, 255};
    SDL_Color m_accentColor = {200, 255, 150, 255};
    SDL_Color m_highlightColor = {80, 120, 60, 255};
    SDL_Color m_activeColor = {100, 200, 100, 255};
};
