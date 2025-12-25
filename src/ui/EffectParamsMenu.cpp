#include "EffectParamsMenu.h"
#include <algorithm>
#include <iostream>
#include <cmath>

EffectParamsMenu::EffectParamsMenu(SDL_Renderer* renderer)
    : m_renderer(renderer)
{
}

void EffectParamsMenu::show(StepEffect effect, const EffectParams& params) {
    m_visible = true;
    m_effect = effect;
    m_params = params;
    m_selectedParam = 0;
}

bool EffectParamsMenu::handleInput(const SDL_Event& event) {
    if (!m_visible) return false;
    
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        
        switch (key) {
            case SDLK_ESCAPE:
                hide();
                return true;
                
            case SDLK_UP:
            case SDLK_DOWN:
                // Toggle between param1 and param2
                m_selectedParam = (m_selectedParam + 1) % 2;
                return true;
                
            case SDLK_LEFT:
                adjustParam(-1);
                return true;
                
            case SDLK_RIGHT:
                adjustParam(1);
                return true;
                
            case SDLK_RETURN:
            case SDLK_SPACE:
                confirm();
                return true;
                
            case SDLK_BACKSPACE:
                // Clear effect (set to None) and close
                m_effect = StepEffect::None;
                confirm();
                return true;
        }
    }
    
    return true;  // Consume all input while menu is open
}

void EffectParamsMenu::confirm() {
    if (m_callback) {
        m_callback(m_effect, m_params);
    }
    hide();
}

void EffectParamsMenu::adjustParam(int delta) {
    // Stutter repeats needs integer steps
    if (m_effect == StepEffect::Stutter && m_selectedParam == 1) {
        // Directly adjust repeats as integer
        m_params.repeats = std::clamp(m_params.repeats + delta, 1, 16);
        return;
    }
    
    float step = 0.05f * delta;
    
    if (m_selectedParam == 0) {
        float val = getParam1Value();
        val = std::clamp(val + step, 0.0f, 1.0f);
        setParam1Value(val);
    } else {
        float val = getParam2Value();
        val = std::clamp(val + step, 0.0f, 1.0f);
        setParam2Value(val);
    }
}

float EffectParamsMenu::getParam1Value() const {
    switch (m_effect) {
        case StepEffect::FilterLP:
        case StepEffect::FilterHP:
        case StepEffect::FilterBP:
            return m_params.cutoff;
        case StepEffect::Delay:
            return m_params.delayTime;
        case StepEffect::Stutter:
            return m_params.rate;
        case StepEffect::PitchUp:
        case StepEffect::PitchDown:
            return m_params.pitchAmount;
        case StepEffect::Vibrato:
            return m_params.vibratoDepth;
        case StepEffect::Punch:
            return m_params.drive;
        case StepEffect::Fade:
            return m_params.fadeTime;
        default:
            return 0.5f;
    }
}

float EffectParamsMenu::getParam2Value() const {
    switch (m_effect) {
        case StepEffect::FilterLP:
        case StepEffect::FilterHP:
        case StepEffect::FilterBP:
            return m_params.resonance;
        case StepEffect::Delay:
            return m_params.feedback;
        case StepEffect::Stutter:
            return static_cast<float>(m_params.repeats) / 16.0f;
        case StepEffect::PitchUp:
        case StepEffect::PitchDown:
            return m_params.pitchSpeed;
        case StepEffect::Vibrato:
            return m_params.vibratoRate;
        case StepEffect::Punch:
            return m_params.mix;
        default:
            return 0.5f;
    }
}

void EffectParamsMenu::setParam1Value(float val) {
    switch (m_effect) {
        case StepEffect::FilterLP:
        case StepEffect::FilterHP:
        case StepEffect::FilterBP:
            m_params.cutoff = val;
            break;
        case StepEffect::Delay:
            m_params.delayTime = val;
            break;
        case StepEffect::Stutter:
            m_params.rate = val;
            break;
        case StepEffect::PitchUp:
        case StepEffect::PitchDown:
            m_params.pitchAmount = val;
            break;
        case StepEffect::Vibrato:
            m_params.vibratoDepth = val;
            break;
        case StepEffect::Punch:
            m_params.drive = val;
            break;
        case StepEffect::Fade:
            m_params.fadeTime = val;
            break;
        default:
            break;
    }
}

void EffectParamsMenu::setParam2Value(float val) {
    switch (m_effect) {
        case StepEffect::FilterLP:
        case StepEffect::FilterHP:
        case StepEffect::FilterBP:
            m_params.resonance = val;
            break;
        case StepEffect::Delay:
            m_params.feedback = val;
            break;
        case StepEffect::Stutter:
            m_params.repeats = static_cast<int>(val * 16.0f);
            if (m_params.repeats < 1) m_params.repeats = 1;
            break;
        case StepEffect::PitchUp:
        case StepEffect::PitchDown:
            m_params.pitchSpeed = val;
            break;
        case StepEffect::Vibrato:
            m_params.vibratoRate = val;
            break;
        case StepEffect::Punch:
            m_params.mix = val;
            break;
        default:
            break;
    }
}

void EffectParamsMenu::render() {
    if (!m_visible) return;
    
    // Draw semi-transparent background
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 230);
    SDL_Rect bg = {0, 0, 480, 320};
    SDL_RenderFillRect(m_renderer, &bg);
    
    // Menu box
    int menuX = 40, menuY = 40, menuW = 400, menuH = 240;
    SDL_SetRenderDrawColor(m_renderer, 40, 50, 40, 255);
    SDL_Rect menuBg = {menuX, menuY, menuW, menuH};
    SDL_RenderFillRect(m_renderer, &menuBg);
    SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
    SDL_RenderDrawRect(m_renderer, &menuBg);
    
    // Title - effect name
    drawText(menuX + 10, menuY + 10, getEffectName(m_effect));
    
    // Subtitle
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    drawText(menuX + 10, menuY + 35, "ADJUST PARAMETERS");
    
    // Get parameter names
    const char* param1Name = "";
    const char* param2Name = "";
    getEffectParamNames(m_effect, param1Name, param2Name);
    
    // Draw parameter sliders
    int sliderY1 = menuY + 80;
    int sliderY2 = menuY + 140;
    int sliderX = menuX + 20;
    int sliderW = menuW - 40;
    
    drawSlider(sliderX, sliderY1, sliderW, getParam1Value(), param1Name, m_selectedParam == 0, false);
    
    if (param2Name[0] != '\0') {
        // Stutter repeats should show as integer count
        bool isStutterRepeats = (m_effect == StepEffect::Stutter);
        drawSlider(sliderX, sliderY2, sliderW, getParam2Value(), param2Name, m_selectedParam == 1, isStutterRepeats);
    }
}

void EffectParamsMenu::drawSlider(int x, int y, int w, float value, const char* label, bool selected, bool showAsInt) {
    // Label
    if (selected) {
        SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
    } else {
        SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, 255);
    }
    drawText(x, y, label);
    
    // Slider track
    int trackY = y + 25;
    int trackH = 12;
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    SDL_Rect track = {x, trackY, w, trackH};
    SDL_RenderFillRect(m_renderer, &track);
    
    // Slider fill
    int fillW = static_cast<int>(value * w);
    if (selected) {
        SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
    } else {
        SDL_SetRenderDrawColor(m_renderer, m_highlightColor.r, m_highlightColor.g, m_highlightColor.b, 255);
    }
    SDL_Rect fill = {x, trackY, fillW, trackH};
    SDL_RenderFillRect(m_renderer, &fill);
    
    // Value indicator
    if (selected) {
        SDL_SetRenderDrawColor(m_renderer, 255, 255, 255, 255);
        SDL_Rect indicator = {x + fillW - 2, trackY - 2, 4, trackH + 4};
        SDL_RenderFillRect(m_renderer, &indicator);
    }
    
    // Value text - show integer for stutter repeats, percentage otherwise
    char valText[16];
    if (showAsInt) {
        // For stutter repeats: show as integer 1-16
        int intVal = static_cast<int>(value * 16.0f);
        if (intVal < 1) intVal = 1;
        snprintf(valText, sizeof(valText), "%dX", intVal);
    } else {
        snprintf(valText, sizeof(valText), "%d%%", static_cast<int>(value * 100));
    }
    SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, 255);
    drawText(x + w - 50, y, valText);
}

void EffectParamsMenu::drawText(int x, int y, const char* text) {
    int cx = x;
    
    while (*text) {
        char c = *text;
        
        // Convert lowercase to uppercase
        if (c >= 'a' && c <= 'z') {
            c = c - 'a' + 'A';
        }
        
        // Draw each letter using pixel rectangles (same as other menus)
        switch (c) {
            case 'A':
                drawRect(cx, y+3, 3, 12); drawRect(cx+9, y+3, 3, 12);
                drawRect(cx, y, 12, 3); drawRect(cx, y+6, 12, 3);
                break;
            case 'B':
                drawRect(cx, y, 3, 15); drawRect(cx, y, 12, 3);
                drawRect(cx, y+6, 12, 3); drawRect(cx, y+12, 12, 3);
                drawRect(cx+9, y, 3, 6); drawRect(cx+9, y+9, 3, 6);
                break;
            case 'C':
                drawRect(cx, y, 3, 15); drawRect(cx, y, 12, 3); drawRect(cx, y+12, 12, 3);
                break;
            case 'D':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y+3, 3, 9);
                drawRect(cx, y, 12, 3); drawRect(cx, y+12, 12, 3);
                break;
            case 'E':
                drawRect(cx, y, 3, 15); drawRect(cx, y, 12, 3);
                drawRect(cx, y+6, 9, 3); drawRect(cx, y+12, 12, 3);
                break;
            case 'F':
                drawRect(cx, y, 3, 15); drawRect(cx, y, 12, 3); drawRect(cx, y+6, 9, 3);
                break;
            case 'G':
                drawRect(cx, y, 12, 3); drawRect(cx, y, 3, 15); drawRect(cx, y+12, 12, 3);
                drawRect(cx+9, y+6, 3, 9); drawRect(cx+6, y+6, 6, 3);
                break;
            case 'H':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y, 3, 15); drawRect(cx, y+6, 12, 3);
                break;
            case 'I':
                drawRect(cx, y, 12, 3); drawRect(cx+4, y, 3, 15); drawRect(cx, y+12, 12, 3);
                break;
            case 'J':
                drawRect(cx+9, y, 3, 15); drawRect(cx, y+12, 12, 3); drawRect(cx, y+9, 3, 6);
                break;
            case 'K':
                drawRect(cx, y, 3, 15); drawRect(cx+3, y+6, 3, 3);
                drawRect(cx+6, y+3, 3, 3); drawRect(cx+9, y, 3, 3);
                drawRect(cx+6, y+9, 3, 3); drawRect(cx+9, y+12, 3, 3);
                break;
            case 'L':
                drawRect(cx, y, 3, 15); drawRect(cx, y+12, 12, 3);
                break;
            case 'M':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y, 3, 15);
                drawRect(cx+3, y+3, 3, 3); drawRect(cx+6, y+3, 3, 3);
                break;
            case 'N':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y, 3, 15);
                drawRect(cx+3, y+3, 3, 3); drawRect(cx+6, y+6, 3, 3);
                break;
            case 'O':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y, 3, 15);
                drawRect(cx, y, 12, 3); drawRect(cx, y+12, 12, 3);
                break;
            case 'P':
                drawRect(cx, y, 3, 15); drawRect(cx, y, 12, 3);
                drawRect(cx, y+6, 12, 3); drawRect(cx+9, y, 3, 9);
                break;
            case 'Q':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y, 3, 12);
                drawRect(cx, y, 12, 3); drawRect(cx, y+12, 12, 3);
                drawRect(cx+6, y+9, 3, 3); drawRect(cx+9, y+12, 3, 3);
                break;
            case 'R':
                drawRect(cx, y, 3, 15); drawRect(cx, y, 12, 3);
                drawRect(cx, y+6, 12, 3); drawRect(cx+9, y, 3, 9);
                drawRect(cx+6, y+9, 3, 3); drawRect(cx+9, y+12, 3, 3);
                break;
            case 'S':
                drawRect(cx, y, 12, 3); drawRect(cx, y+6, 12, 3); drawRect(cx, y+12, 12, 3);
                drawRect(cx, y, 3, 9); drawRect(cx+9, y+6, 3, 9);
                break;
            case 'T':
                drawRect(cx, y, 12, 3); drawRect(cx+4, y, 3, 15);
                break;
            case 'U':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y, 3, 15);
                drawRect(cx, y+12, 12, 3);
                break;
            case 'V':
                drawRect(cx, y, 3, 12); drawRect(cx+9, y, 3, 12);
                drawRect(cx+3, y+9, 3, 3); drawRect(cx+6, y+9, 3, 3);
                drawRect(cx+4, y+12, 3, 3);
                break;
            case 'W':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y, 3, 15);
                drawRect(cx+4, y+9, 3, 6); drawRect(cx, y+12, 12, 3);
                break;
            case 'X':
                drawRect(cx, y, 3, 6); drawRect(cx+9, y, 3, 6);
                drawRect(cx+3, y+6, 6, 3);
                drawRect(cx, y+9, 3, 6); drawRect(cx+9, y+9, 3, 6);
                break;
            case 'Y':
                drawRect(cx, y, 3, 6); drawRect(cx+9, y, 3, 6);
                drawRect(cx+3, y+6, 6, 3); drawRect(cx+4, y+6, 3, 9);
                break;
            case 'Z':
                drawRect(cx, y, 12, 3); drawRect(cx, y+12, 12, 3);
                drawRect(cx+6, y+3, 3, 3); drawRect(cx+3, y+6, 3, 3); drawRect(cx, y+9, 3, 3);
                break;
            case '0':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y, 3, 15);
                drawRect(cx, y, 12, 3); drawRect(cx, y+12, 12, 3);
                break;
            case '1':
                drawRect(cx+4, y, 3, 15);
                break;
            case '2':
                drawRect(cx, y, 12, 3); drawRect(cx+9, y, 3, 9);
                drawRect(cx, y+6, 12, 3);
                drawRect(cx, y+6, 3, 9); drawRect(cx, y+12, 12, 3);
                break;
            case '3':
                drawRect(cx, y, 12, 3); drawRect(cx, y+6, 12, 3); drawRect(cx, y+12, 12, 3);
                drawRect(cx+9, y, 3, 15);
                break;
            case '4':
                drawRect(cx, y, 3, 9); drawRect(cx, y+6, 12, 3);
                drawRect(cx+9, y, 3, 15);
                break;
            case '5':
                drawRect(cx, y, 12, 3); drawRect(cx, y, 3, 9);
                drawRect(cx, y+6, 12, 3);
                drawRect(cx+9, y+6, 3, 9); drawRect(cx, y+12, 12, 3);
                break;
            case '6':
                drawRect(cx, y, 12, 3); drawRect(cx, y, 3, 15);
                drawRect(cx, y+6, 12, 3); drawRect(cx, y+12, 12, 3);
                drawRect(cx+9, y+6, 3, 9);
                break;
            case '7':
                drawRect(cx, y, 12, 3); drawRect(cx+9, y, 3, 15);
                break;
            case '8':
                drawRect(cx, y, 3, 15); drawRect(cx+9, y, 3, 15);
                drawRect(cx, y, 12, 3); drawRect(cx, y+6, 12, 3); drawRect(cx, y+12, 12, 3);
                break;
            case '9':
                drawRect(cx, y, 3, 9); drawRect(cx+9, y, 3, 15);
                drawRect(cx, y, 12, 3); drawRect(cx, y+6, 12, 3); drawRect(cx, y+12, 12, 3);
                break;
            case ' ':
                break;
            case '/':
                drawRect(cx+9, y, 3, 3); drawRect(cx+6, y+4, 3, 3);
                drawRect(cx+3, y+8, 3, 3); drawRect(cx, y+12, 3, 3);
                break;
            case '-':
                drawRect(cx, y+6, 12, 3);
                break;
            case '%':
                drawRect(cx, y, 3, 3); drawRect(cx+9, y+12, 3, 3);
                drawRect(cx+6, y+4, 3, 3); drawRect(cx+3, y+8, 3, 3);
                break;
            default:
                break;
        }
        
        cx += 14;
        text++;
    }
}

void EffectParamsMenu::drawRect(int x, int y, int w, int h, bool filled) {
    SDL_Rect rect = {x, y, w, h};
    if (filled) {
        SDL_RenderFillRect(m_renderer, &rect);
    } else {
        SDL_RenderDrawRect(m_renderer, &rect);
    }
}
