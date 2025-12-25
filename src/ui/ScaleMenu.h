#pragma once

#include <SDL2/SDL.h>
#include "../core/ScaleSettings.h"
#include <functional>
#include <string>

/**
 * Scale/Octave selection menu for melodic pad input.
 * Allows user to select a musical scale and octave offset.
 */
class ScaleMenu {
public:
    using SettingsCallback = std::function<void(Scale, int)>;
    
    explicit ScaleMenu(SDL_Renderer* renderer);
    
    /**
     * Set callback for when settings are changed.
     */
    void setCallback(SettingsCallback callback) { m_callback = callback; }
    
    /**
     * Check if the menu is currently visible.
     */
    bool isVisible() const { return m_visible; }
    
    /**
     * Show the menu with current settings.
     */
    void show(Scale currentScale, int currentOctave);
    void hide();
    void toggle(Scale currentScale, int currentOctave);
    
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
     * Get current selections.
     */
    Scale getSelectedScale() const { return m_selectedScale; }
    int getSelectedOctave() const { return m_selectedOctave; }

private:
    void applySettings();
    void drawText(int x, int y, const char* text);
    void drawRect(int x, int y, int w, int h, bool filled = true);
    std::string getOctaveDisplay(int octave) const;

    SDL_Renderer* m_renderer;
    SettingsCallback m_callback;
    
    bool m_visible = false;
    int m_selectedRow = 0;  // 0 = Scale, 1 = Octave
    Scale m_selectedScale = Scale::Chromatic;
    int m_selectedOctave = 0;  // -3 to +3
    
    // Display settings
    static constexpr int ROW_HEIGHT = 35;
    static constexpr int MENU_X = 90;
    static constexpr int MENU_Y = 80;
    static constexpr int MENU_WIDTH = 300;
    
    // Octave range
    static constexpr int MIN_OCTAVE = -3;
    static constexpr int MAX_OCTAVE = 3;
    
    // Colors (purple/blue theme for scale settings)
    SDL_Color m_bgColor = {20, 25, 35, 255};
    SDL_Color m_fgColor = {120, 150, 200, 255};
    SDL_Color m_dimColor = {50, 60, 80, 255};
    SDL_Color m_accentColor = {150, 180, 255, 255};
    SDL_Color m_highlightColor = {60, 80, 120, 255};
    SDL_Color m_valueColor = {200, 220, 255, 255};
};
