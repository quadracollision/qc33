#pragma once

#include <SDL2/SDL.h>
#include "../sequencer/StepEffect.h"
#include <functional>

/**
 * FX selection menu for step effects.
 * Displays available effects and allows user to select one.
 */
class EffectsMenu {
public:
    using SelectCallback = std::function<void(StepEffect)>;
    
    explicit EffectsMenu(SDL_Renderer* renderer);
    
    /**
     * Set callback for when an effect is selected.
     */
    void setCallback(SelectCallback callback) { m_callback = callback; }
    
    /**
     * Check if the menu is currently visible.
     */
    bool isVisible() const { return m_visible; }
    
    /**
     * Show the menu, optionally pre-selecting a specific effect.
     */
    void show(StepEffect currentEffect = StepEffect::None);
    void hide() { m_visible = false; }
    void toggle(StepEffect currentEffect = StepEffect::None) { 
        if (m_visible) hide(); else show(currentEffect); 
    }
    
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
    void selectEffect(StepEffect effect);
    void drawText(int x, int y, const char* text);
    void drawRect(int x, int y, int w, int h, bool filled = true);

    SDL_Renderer* m_renderer;
    SelectCallback m_callback;
    
    bool m_visible = false;
    int m_selectedIndex = 0;
    int m_scrollOffset = 0;
    
    // Display settings
    static constexpr int MAX_VISIBLE_ROWS = 8;
    static constexpr int ROW_HEIGHT = 24;
    static constexpr int MENU_X = 50;
    static constexpr int MENU_Y = 30;
    static constexpr int MENU_WIDTH = 380;
    
    // Colors
    SDL_Color m_bgColor = {20, 30, 20, 255};
    SDL_Color m_fgColor = {150, 200, 100, 255};
    SDL_Color m_dimColor = {60, 80, 50, 255};
    SDL_Color m_accentColor = {255, 180, 80, 255};  // Orange for FX
    SDL_Color m_highlightColor = {80, 100, 60, 255};
    SDL_Color m_categoryColor = {100, 160, 80, 255};
};
