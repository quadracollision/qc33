#include "ScaleMenu.h"
#include <algorithm>
#include <iostream>

ScaleMenu::ScaleMenu(SDL_Renderer* renderer)
    : m_renderer(renderer)
{
}

void ScaleMenu::show(Scale currentScale, int currentOctave) {
    m_visible = true;
    m_selectedRow = 0;
    m_selectedScale = currentScale;
    m_selectedOctave = std::clamp(currentOctave, MIN_OCTAVE, MAX_OCTAVE);
}

void ScaleMenu::hide() {
    m_visible = false;
}

void ScaleMenu::toggle(Scale currentScale, int currentOctave) {
    if (m_visible) {
        hide();
    } else {
        show(currentScale, currentOctave);
    }
}

bool ScaleMenu::handleInput(const SDL_Event& event) {
    if (!m_visible) return false;
    
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        
        switch (key) {
            case SDLK_ESCAPE:
                hide();
                return true;
                
            case SDLK_UP:
                if (m_selectedRow > 0) {
                    m_selectedRow--;
                }
                return true;
                
            case SDLK_DOWN:
                if (m_selectedRow < 1) {  // Only 2 rows: Scale and Octave
                    m_selectedRow++;
                }
                return true;
                
            case SDLK_LEFT:
                if (m_selectedRow == 0) {
                    // Previous scale
                    m_selectedScale = prevScale(m_selectedScale);
                } else {
                    // Decrease octave
                    if (m_selectedOctave > MIN_OCTAVE) {
                        m_selectedOctave--;
                    }
                }
                return true;
                
            case SDLK_RIGHT:
                if (m_selectedRow == 0) {
                    // Next scale
                    m_selectedScale = nextScale(m_selectedScale);
                } else {
                    // Increase octave
                    if (m_selectedOctave < MAX_OCTAVE) {
                        m_selectedOctave++;
                    }
                }
                return true;
                
            case SDLK_RETURN:
            case SDLK_SPACE:
            case SDLK_TAB:
                applySettings();
                hide();
                return true;
        }
    }
    
    return true;  // Consume all input while menu is open
}

void ScaleMenu::applySettings() {
    if (m_callback) {
        m_callback(m_selectedScale, m_selectedOctave);
    }
    std::cout << "Scale: " << getScaleName(m_selectedScale) 
              << ", Octave: " << getOctaveDisplay(m_selectedOctave) << std::endl;
}

std::string ScaleMenu::getOctaveDisplay(int octave) const {
    if (octave == 0) return "C4 (0)";
    if (octave > 0) return "C" + std::to_string(4 + octave) + " (+" + std::to_string(octave) + ")";
    return "C" + std::to_string(4 + octave) + " (" + std::to_string(octave) + ")";
}

void ScaleMenu::render() {
    if (!m_visible) return;
    
    // Draw semi-transparent background
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 220);
    SDL_Rect bg = {0, 0, 480, 320};
    SDL_RenderFillRect(m_renderer, &bg);
    
    // Menu box
    int menuHeight = 160;
    SDL_SetRenderDrawColor(m_renderer, 30, 35, 50, 255);
    SDL_Rect menuBg = {MENU_X - 15, MENU_Y - 10, MENU_WIDTH + 30, menuHeight};
    SDL_RenderFillRect(m_renderer, &menuBg);
    SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
    SDL_RenderDrawRect(m_renderer, &menuBg);
    
    // Title
    SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
    drawText(MENU_X, MENU_Y, "SCALE SETTINGS");
    
    // Subtitle
    int subtitleY = MENU_Y + 20;
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    drawText(MENU_X, subtitleY, "FOR NEW MELODIC NOTES");
    
    // Row 1: Scale selection
    int row1Y = subtitleY + ROW_HEIGHT + 5;
    
    if (m_selectedRow == 0) {
        SDL_SetRenderDrawColor(m_renderer, m_highlightColor.r, m_highlightColor.g, m_highlightColor.b, 255);
        SDL_Rect highlight = {MENU_X - 5, row1Y - 2, MENU_WIDTH + 10, ROW_HEIGHT - 5};
        SDL_RenderFillRect(m_renderer, &highlight);
        SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
        SDL_RenderDrawRect(m_renderer, &highlight);
    }
    
    SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, 255);
    drawText(MENU_X + 5, row1Y, "SCALE");
    
    // Scale value with arrows
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    drawText(MENU_X + 100, row1Y, "<");
    
    SDL_SetRenderDrawColor(m_renderer, m_valueColor.r, m_valueColor.g, m_valueColor.b, 255);
    drawText(MENU_X + 120, row1Y, getScaleName(m_selectedScale));
    
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    drawText(MENU_X + 260, row1Y, ">");
    
    // Row 2: Octave selection
    int row2Y = row1Y + ROW_HEIGHT;
    
    if (m_selectedRow == 1) {
        SDL_SetRenderDrawColor(m_renderer, m_highlightColor.r, m_highlightColor.g, m_highlightColor.b, 255);
        SDL_Rect highlight = {MENU_X - 5, row2Y - 2, MENU_WIDTH + 10, ROW_HEIGHT - 5};
        SDL_RenderFillRect(m_renderer, &highlight);
        SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
        SDL_RenderDrawRect(m_renderer, &highlight);
    }
    
    SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, 255);
    drawText(MENU_X + 5, row2Y, "OCTAVE");
    
    // Octave value with arrows
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    drawText(MENU_X + 100, row2Y, "<");
    
    SDL_SetRenderDrawColor(m_renderer, m_valueColor.r, m_valueColor.g, m_valueColor.b, 255);
    drawText(MENU_X + 120, row2Y, getOctaveDisplay(m_selectedOctave).c_str());
    
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    drawText(MENU_X + 260, row2Y, ">");
}

void ScaleMenu::drawText(int x, int y, const char* text) {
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
            case '<':
                drawRect(cx+6, y, 3, 3); drawRect(cx+3, y+3, 3, 3);
                drawRect(cx, y+6, 3, 3); drawRect(cx+3, y+9, 3, 3);
                drawRect(cx+6, y+12, 3, 3);
                break;
            case '>':
                drawRect(cx, y, 3, 3); drawRect(cx+3, y+3, 3, 3);
                drawRect(cx+6, y+6, 3, 3); drawRect(cx+3, y+9, 3, 3);
                drawRect(cx, y+12, 3, 3);
                break;
            case '-':
                drawRect(cx, y+6, 12, 3);
                break;
            case '+':
                drawRect(cx+4, y, 3, 15); drawRect(cx, y+6, 12, 3);
                break;
            case '(':
                drawRect(cx+6, y, 3, 3); drawRect(cx+3, y+3, 3, 9); drawRect(cx+6, y+12, 3, 3);
                break;
            case ')':
                drawRect(cx+3, y, 3, 3); drawRect(cx+6, y+3, 3, 9); drawRect(cx+3, y+12, 3, 3);
                break;
            default:
                drawRect(cx+2, y+2, 8, 11);
                break;
        }
        
        cx += 14;
        text++;
    }
}

void ScaleMenu::drawRect(int x, int y, int w, int h, bool filled) {
    SDL_Rect rect = {x, y, w, h};
    if (filled) {
        SDL_RenderFillRect(m_renderer, &rect);
    } else {
        SDL_RenderDrawRect(m_renderer, &rect);
    }
}
