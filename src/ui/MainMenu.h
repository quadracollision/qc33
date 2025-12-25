#pragma once

#include <SDL2/SDL.h>
#include <functional>
#include <string>

/**
 * Main menu triggered by Escape key.
 * Provides access to Audio Devices and Key Mappings sub-menus.
 */
class MainMenu {
public:
    enum class MenuOption {
        AudioDevices,
        KeyMappings,
        ScaleSettings,
        SaveProject,
        LoadProject,
        COUNT
    };

    explicit MainMenu(SDL_Renderer* renderer);
    
    /**
     * Check if the menu is currently visible.
     */
    bool isVisible() const { return m_visible; }
    
    /**
     * Show/hide the menu.
     */
    void show() { m_visible = true; m_selectedIndex = 0; }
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
    
    /**
     * Set callback for when a menu option is selected.
     */
    void setCallback(std::function<void(MenuOption)> callback) { m_callback = callback; }

private:
    void selectOption(MenuOption option);
    void drawText(int x, int y, const char* text);
    void drawRect(int x, int y, int w, int h, bool filled = true);

    SDL_Renderer* m_renderer;
    
    bool m_visible = false;
    int m_selectedIndex = 0;
    
    std::function<void(MenuOption)> m_callback;
    
    // Display settings
    static constexpr int MENU_WIDTH = 200;
    static constexpr int ROW_HEIGHT = 30;
    static constexpr int MENU_X = 140;
    static constexpr int MENU_Y = 100;
    
    // Colors (matching other menus)
    SDL_Color m_bgColor = {20, 30, 20, 255};
    SDL_Color m_fgColor = {150, 200, 100, 255};
    SDL_Color m_dimColor = {60, 80, 50, 255};
    SDL_Color m_accentColor = {200, 255, 150, 255};
    SDL_Color m_highlightColor = {80, 120, 60, 255};
};
