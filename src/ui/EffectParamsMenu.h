#pragma once

#include <SDL2/SDL.h>
#include "../sequencer/StepEffect.h"
#include <functional>

/**
 * Effect parameter editing menu.
 * Displayed after selecting an effect to adjust its parameters.
 */
class EffectParamsMenu {
public:
    using ConfirmCallback = std::function<void(StepEffect, const EffectParams&)>;
    
    explicit EffectParamsMenu(SDL_Renderer* renderer);
    
    /**
     * Set callback for when parameters are confirmed.
     */
    void setCallback(ConfirmCallback callback) { m_callback = callback; }
    
    /**
     * Check if the menu is currently visible.
     */
    bool isVisible() const { return m_visible; }
    
    /**
     * Show the menu for editing an effect's parameters.
     * @param effect The effect type being edited
     * @param params The current parameters (or defaults)
     */
    void show(StepEffect effect, const EffectParams& params);
    void hide() { m_visible = false; }
    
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
    void confirm();
    void adjustParam(int delta);
    float getParam1Value() const;
    float getParam2Value() const;
    void setParam1Value(float val);
    void setParam2Value(float val);
    void drawText(int x, int y, const char* text);
    void drawRect(int x, int y, int w, int h, bool filled = true);
    void drawSlider(int x, int y, int w, float value, const char* label, bool selected, bool showAsInt = false);

    SDL_Renderer* m_renderer;
    ConfirmCallback m_callback;
    
    bool m_visible = false;
    StepEffect m_effect = StepEffect::None;
    EffectParams m_params;
    int m_selectedParam = 0;  // 0 = param1, 1 = param2
    
    // Colors
    SDL_Color m_bgColor = {20, 30, 20, 255};
    SDL_Color m_fgColor = {150, 200, 100, 255};
    SDL_Color m_dimColor = {60, 80, 50, 255};
    SDL_Color m_accentColor = {255, 180, 80, 255};  // Orange for FX
    SDL_Color m_highlightColor = {100, 160, 80, 255};
};
