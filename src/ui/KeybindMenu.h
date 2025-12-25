#pragma once

#include <SDL2/SDL.h>
#include "../input/Action.h"
#include "../input/InputMapper.h"
#include <vector>
#include <string>

/**
 * Keybind configuration UI screen.
 * Displays current bindings and allows rebinding.
 */
class KeybindMenu {
public:
    explicit KeybindMenu(SDL_Renderer* renderer);
    
    /**
     * Set the InputMapper to configure.
     */
    void setMapper(InputMapper* mapper) { m_mapper = mapper; }
    
    /**
     * Check if the menu is currently visible.
     */
    bool isVisible() const { return m_visible; }
    
    /**
     * Show/hide the menu.
     */
    void show() { m_visible = true; m_selectedIndex = 0; m_waitingForKey = false; }
    void hide() { m_visible = false; m_waitingForKey = false; }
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
     * Get action name for display.
     */
    static const char* getActionName(Action action);
    
    /**
     * Get key name for display.
     */
    static std::string getKeyName(int sdlKeycode);

private:
    struct BindingEntry {
        Action action;
        std::string actionName;
        int currentKey;
        std::string keyName;
    };
    
    void buildBindingList();
    void rebindSelected(int newKey);
    void drawText(int x, int y, const char* text);
    void drawRect(int x, int y, int w, int h, bool filled = true);

    SDL_Renderer* m_renderer;
    InputMapper* m_mapper = nullptr;
    
    bool m_visible = false;
    bool m_waitingForKey = false;
    int m_selectedIndex = 0;
    int m_scrollOffset = 0;
    
    std::vector<BindingEntry> m_bindings;
    
    // Display settings
    static constexpr int MAX_VISIBLE_ROWS = 10;
    static constexpr int ROW_HEIGHT = 24;
    static constexpr int MENU_X = 20;
    static constexpr int MENU_Y = 30;
    
    // Colors
    SDL_Color m_bgColor = {20, 30, 20, 255};
    SDL_Color m_fgColor = {150, 200, 100, 255};
    SDL_Color m_dimColor = {60, 80, 50, 255};
    SDL_Color m_accentColor = {200, 255, 150, 255};
    SDL_Color m_highlightColor = {80, 120, 60, 255};
};
