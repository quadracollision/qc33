#include "EffectsMenu.h"
#include <algorithm>
#include <iostream>

// Effect categories for organized display
struct EffectEntry {
    StepEffect effect;
    const char* name;
    const char* category;  // For grouping in UI
};

static const EffectEntry EFFECTS_LIST[] = {
    // None option
    {StepEffect::None, "NONE (CLEAR)", ""},
    
    // Filter effects
    {StepEffect::FilterLP, "LOW-PASS FILTER", "FILTER"},
    {StepEffect::FilterHP, "HIGH-PASS FILTER", "FILTER"},
    {StepEffect::FilterBP, "BAND-PASS (WAH)", "FILTER"},
    
    // Time/delay effects
    {StepEffect::Delay, "ECHO/DELAY", "TIME"},
    {StepEffect::Stutter, "STUTTER/REPEAT", "TIME"},
    
    // Pitch effects
    {StepEffect::PitchUp, "PITCH BEND UP", "PITCH"},
    {StepEffect::PitchDown, "PITCH BEND DOWN", "PITCH"},
    {StepEffect::Vibrato, "VIBRATO", "PITCH"},
    
    // Dynamics
    {StepEffect::Punch, "PUNCH/DISTORT", "DYNAMICS"},
    {StepEffect::Fade, "FADE OUT", "DYNAMICS"},
    
    // Playback
    {StepEffect::Reverse, "REVERSE", "PLAYBACK"},
    {StepEffect::HalfSpeed, "HALF SPEED", "PLAYBACK"},
    {StepEffect::DoubleSpeed, "DOUBLE SPEED", "PLAYBACK"},
};

static constexpr int NUM_EFFECT_ENTRIES = sizeof(EFFECTS_LIST) / sizeof(EFFECTS_LIST[0]);

EffectsMenu::EffectsMenu(SDL_Renderer* renderer)
    : m_renderer(renderer)
{
}

void EffectsMenu::show(StepEffect currentEffect) {
    m_visible = true;
    m_scrollOffset = 0;
    
    // Find the current effect in the list and select it
    m_selectedIndex = 0;
    for (int i = 0; i < NUM_EFFECT_ENTRIES; i++) {
        if (EFFECTS_LIST[i].effect == currentEffect) {
            m_selectedIndex = i;
            // Adjust scroll to show selected item
            if (m_selectedIndex >= MAX_VISIBLE_ROWS) {
                m_scrollOffset = m_selectedIndex - MAX_VISIBLE_ROWS / 2;
            }
            break;
        }
    }
}

bool EffectsMenu::handleInput(const SDL_Event& event) {
    if (!m_visible) return false;
    
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        
        switch (key) {
            case SDLK_ESCAPE:
            case SDLK_f:  // F also closes menu
                hide();
                return true;
                
            case SDLK_UP:
                if (m_selectedIndex > 0) {
                    m_selectedIndex--;
                    if (m_selectedIndex < m_scrollOffset) {
                        m_scrollOffset = m_selectedIndex;
                    }
                }
                return true;
                
            case SDLK_DOWN:
                if (m_selectedIndex < NUM_EFFECT_ENTRIES - 1) {
                    m_selectedIndex++;
                    if (m_selectedIndex >= m_scrollOffset + MAX_VISIBLE_ROWS) {
                        m_scrollOffset = m_selectedIndex - MAX_VISIBLE_ROWS + 1;
                    }
                }
                return true;
                
            case SDLK_RETURN:
            case SDLK_SPACE:
                selectEffect(EFFECTS_LIST[m_selectedIndex].effect);
                hide();
                return true;
                
            case SDLK_BACKSPACE:
            case SDLK_0:
                // Quick clear - select None
                selectEffect(StepEffect::None);
                hide();
                return true;
        }
    }
    
    return true;  // Consume all input while menu is open
}

void EffectsMenu::selectEffect(StepEffect effect) {
    if (m_callback) {
        m_callback(effect);
    }
    std::cout << "Selected effect: " << getEffectName(effect) << std::endl;
}

void EffectsMenu::render() {
    if (!m_visible) return;
    
    // Draw semi-transparent background
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 230);
    SDL_Rect bg = {0, 0, 480, 320};
    SDL_RenderFillRect(m_renderer, &bg);
    
    // Menu box
    SDL_SetRenderDrawColor(m_renderer, 40, 50, 40, 255);
    SDL_Rect menuBg = {MENU_X - 10, MENU_Y - 5, MENU_WIDTH + 20, 280};
    SDL_RenderFillRect(m_renderer, &menuBg);
    SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
    SDL_RenderDrawRect(m_renderer, &menuBg);
    
    // Title
    drawText(MENU_X, MENU_Y, "STEP FX");
    
    // Subtitle
    int subtitleY = MENU_Y + 20;
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    drawText(MENU_X, subtitleY, "SELECT EFFECT FOR STEP");
    
    // Draw effect list
    int startY = subtitleY + ROW_HEIGHT + 5;
    int visibleEnd = std::min(m_scrollOffset + MAX_VISIBLE_ROWS, NUM_EFFECT_ENTRIES);
    
    const char* lastCategory = "";
    
    for (int i = m_scrollOffset; i < visibleEnd; i++) {
        int rowY = startY + (i - m_scrollOffset) * ROW_HEIGHT;
        const auto& entry = EFFECTS_LIST[i];
        
        // Draw category header if changed (and not empty)
        if (entry.category[0] != '\0' && strcmp(entry.category, lastCategory) != 0) {
            // Category separators are visual, skip for now to fit more items
            lastCategory = entry.category;
        }
        
        // Highlight selected row
        if (i == m_selectedIndex) {
            SDL_SetRenderDrawColor(m_renderer, m_highlightColor.r, m_highlightColor.g, m_highlightColor.b, 255);
            SDL_Rect highlight = {MENU_X - 5, rowY - 2, MENU_WIDTH, ROW_HEIGHT};
            SDL_RenderFillRect(m_renderer, &highlight);
            
            // Selected item border
            SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
            SDL_RenderDrawRect(m_renderer, &highlight);
        }
        
        // Effect name
        if (entry.effect == StepEffect::None) {
            SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
        } else {
            SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, 255);
        }
        drawText(MENU_X + 5, rowY, entry.name);
        
        // Show short code on the right
        if (entry.effect != StepEffect::None) {
            SDL_SetRenderDrawColor(m_renderer, m_categoryColor.r, m_categoryColor.g, m_categoryColor.b, 255);
            drawText(MENU_X + MENU_WIDTH - 50, rowY, getEffectShortCode(entry.effect));
        }
    }
    
    // Scroll indicators
    if (NUM_EFFECT_ENTRIES > MAX_VISIBLE_ROWS) {
        SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
        if (m_scrollOffset > 0) {
            drawText(MENU_X + MENU_WIDTH - 20, MENU_Y + 25, "/\\");
        }
        if (visibleEnd < NUM_EFFECT_ENTRIES) {
            int bottomY = startY + (MAX_VISIBLE_ROWS - 1) * ROW_HEIGHT + ROW_HEIGHT;
            drawText(MENU_X + MENU_WIDTH - 20, bottomY, "\\/");
        }
    }
}

void EffectsMenu::drawText(int x, int y, const char* text) {
    int cx = x;
    
    while (*text) {
        char c = *text;
        
        // Convert lowercase to uppercase
        if (c >= 'a' && c <= 'z') {
            c = c - 'a' + 'A';
        }
        
        // Draw each letter using pixel rectangles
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
            case '\\':
                drawRect(cx, y, 3, 3); drawRect(cx+3, y+4, 3, 3);
                drawRect(cx+6, y+8, 3, 3); drawRect(cx+9, y+12, 3, 3);
                break;
            case '-':
                drawRect(cx, y+6, 12, 3);
                break;
            case '_':
                drawRect(cx, y+12, 12, 3);
                break;
            case '(':
                drawRect(cx+6, y, 3, 3); drawRect(cx+3, y+3, 3, 9); drawRect(cx+6, y+12, 3, 3);
                break;
            case ')':
                drawRect(cx+3, y, 3, 3); drawRect(cx+6, y+3, 3, 9); drawRect(cx+3, y+12, 3, 3);
                break;
            case '[':
                drawRect(cx, y, 6, 3); drawRect(cx, y, 3, 15); drawRect(cx, y+12, 6, 3);
                break;
            case ']':
                drawRect(cx+6, y, 6, 3); drawRect(cx+9, y, 3, 15); drawRect(cx+6, y+12, 6, 3);
                break;
            case '.':
                drawRect(cx+4, y+12, 3, 3);
                break;
            default:
                drawRect(cx+2, y+2, 8, 11);
                break;
        }
        
        cx += 14;
        text++;
    }
}

void EffectsMenu::drawRect(int x, int y, int w, int h, bool filled) {
    SDL_Rect rect = {x, y, w, h};
    if (filled) {
        SDL_RenderFillRect(m_renderer, &rect);
    } else {
        SDL_RenderDrawRect(m_renderer, &rect);
    }
}
