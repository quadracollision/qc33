#include "KeybindMenu.h"
#include <SDL2/SDL.h>
#include <algorithm>

KeybindMenu::KeybindMenu(SDL_Renderer* renderer)
    : m_renderer(renderer)
{
}

void KeybindMenu::buildBindingList() {
    m_bindings.clear();
    
    // List of actions that can be rebound
    static const Action rebindableActions[] = {
        Action::TogglePlay,
        Action::ToggleWrite,
        Action::CycleFX,
        Action::LoadFile,
        Action::StepLeft,
        Action::StepRight,
        Action::StepUp,
        Action::StepDown,
        Action::ClearStep,
        Action::PatternLengthUp,
        Action::PatternLengthDown,
        Action::ToggleChainMode,
        Action::ChainInsert,
        Action::ToggleSoundBank,
        Action::ToggleSliceEdit,
        Action::ResetSlices,
        Action::AddSlice,
        Action::ToggleSliceThrough,
        Action::EnterSoundMode,
        Action::EnterPatternMode,
        Action::EnterBPMMode,
        Action::EnterLengthMode,
        Action::CancelEntry,
    };
    
    // Hardcoded default bindings for display (we'd query m_mapper in a full impl)
    static const std::pair<Action, int> defaultBindings[] = {
        {Action::TogglePlay, SDLK_SPACE},
        {Action::ToggleWrite, SDLK_z},
        {Action::CycleFX, SDLK_f},
        {Action::LoadFile, SDLK_l},
        {Action::StepLeft, SDLK_LEFT},
        {Action::StepRight, SDLK_RIGHT},
        {Action::StepUp, SDLK_UP},
        {Action::StepDown, SDLK_DOWN},
        {Action::ClearStep, SDLK_BACKSPACE},
        {Action::PatternLengthUp, SDLK_EQUALS},
        {Action::PatternLengthDown, SDLK_MINUS},
        {Action::ToggleChainMode, SDLK_c},
        {Action::ChainInsert, SDLK_RETURN},
        {Action::ToggleSoundBank, SDLK_b},
        {Action::ToggleSliceEdit, SDLK_e},
        {Action::ResetSlices, SDLK_r},
        {Action::AddSlice, SDLK_t},
        {Action::ToggleSliceThrough, SDLK_f}, // F used for Cycle FX usually, but context dependent
        {Action::EnterSoundMode, SDLK_a},
        {Action::EnterPatternMode, SDLK_s},
        {Action::EnterBPMMode, SDLK_d},
        {Action::EnterLengthMode, SDLK_g},
        {Action::CancelEntry, SDLK_ESCAPE},
    };
    
    for (const auto& [action, key] : defaultBindings) {
        BindingEntry entry;
        entry.action = action;
        entry.actionName = getActionName(action);
        entry.currentKey = key;
        entry.keyName = getKeyName(key);
        m_bindings.push_back(entry);
    }
}

bool KeybindMenu::handleInput(const SDL_Event& event) {
    if (!m_visible) return false;
    
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        
        if (m_waitingForKey) {
            // Capture the new key binding
            if (key != SDLK_ESCAPE) {  // Escape cancels rebind
                rebindSelected(key);
            }
            m_waitingForKey = false;
            return true;
        }
        
        switch (key) {
            case SDLK_ESCAPE:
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
                if (m_selectedIndex < static_cast<int>(m_bindings.size()) - 1) {
                    m_selectedIndex++;
                    if (m_selectedIndex >= m_scrollOffset + MAX_VISIBLE_ROWS) {
                        m_scrollOffset = m_selectedIndex - MAX_VISIBLE_ROWS + 1;
                    }
                }
                return true;
                
            case SDLK_RETURN:
            case SDLK_SPACE:
                m_waitingForKey = true;
                return true;
        }
    }
    
    return true;  // Consume all input while menu is open
}

void KeybindMenu::rebindSelected(int newKey) {
    if (m_selectedIndex < 0 || m_selectedIndex >= static_cast<int>(m_bindings.size())) {
        return;
    }
    
    auto& entry = m_bindings[m_selectedIndex];
    entry.currentKey = newKey;
    entry.keyName = getKeyName(newKey);
    
    // Update the actual mapper
    if (m_mapper) {
        // First remove all existing bindings for this action (so old key doesn't work)
        m_mapper->unbindAction(entry.action);
        // Then bind the new key
        m_mapper->bindKey(newKey, entry.action);
    }
}

void KeybindMenu::render() {
    if (!m_visible) return;
    
    // Rebuild binding list if empty
    if (m_bindings.empty()) {
        buildBindingList();
    }
    
    // Draw semi-transparent background
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 200);
    SDL_Rect bg = {0, 0, 480, 320};
    SDL_RenderFillRect(m_renderer, &bg);
    
    // Title
    SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
    drawText(MENU_X, MENU_Y, "SETTINGS");
    
    // Draw header
    int headerY = MENU_Y + 30;
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    drawText(MENU_X, headerY, "ACTION");
    drawText(MENU_X + 200, headerY, "KEY");
    
    // Draw binding rows
    int startY = headerY + ROW_HEIGHT + 5;
    int visibleEnd = std::min(m_scrollOffset + MAX_VISIBLE_ROWS, static_cast<int>(m_bindings.size()));
    
    for (int i = m_scrollOffset; i < visibleEnd; i++) {
        int rowY = startY + (i - m_scrollOffset) * ROW_HEIGHT;
        const auto& entry = m_bindings[i];
        
        // Highlight selected row
        if (i == m_selectedIndex) {
            SDL_SetRenderDrawColor(m_renderer, m_highlightColor.r, m_highlightColor.g, m_highlightColor.b, 255);
            SDL_Rect highlight = {MENU_X - 5, rowY - 2, 440, ROW_HEIGHT};
            SDL_RenderFillRect(m_renderer, &highlight);
        }
        
        // Action name
        SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, 255);
        drawText(MENU_X, rowY, entry.actionName.c_str());
        
        // Key binding
        if (i == m_selectedIndex && m_waitingForKey) {
            SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
            drawText(MENU_X + 200, rowY, "PRESS KEY");
        } else {
            SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
            drawText(MENU_X + 200, rowY, entry.keyName.c_str());
        }
    }
    
    // Draw scroll indicator if needed
    if (m_bindings.size() > MAX_VISIBLE_ROWS) {
        SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
        if (m_scrollOffset > 0) {
            drawText(MENU_X + 380, startY, "/\\");
        }
        if (visibleEnd < static_cast<int>(m_bindings.size())) {
            drawText(MENU_X + 380, startY + (MAX_VISIBLE_ROWS - 1) * ROW_HEIGHT, "\\/");
        }
    }
}

const char* KeybindMenu::getActionName(Action action) {
    switch (action) {
        case Action::TogglePlay: return "PLAY/STOP";
        case Action::ToggleWrite: return "WRITE MODE";
        case Action::CycleFX: return "CYCLE FX";
        case Action::LoadFile: return "LOAD FILE";
        case Action::StepLeft: return "STEP LEFT";
        case Action::StepRight: return "STEP RIGHT";
        case Action::StepUp: return "STEP UP";
        case Action::StepDown: return "STEP DOWN";
        case Action::ClearStep: return "CLEAR STEP";
        case Action::PatternLengthUp: return "LENGTH UP";
        case Action::PatternLengthDown: return "LENGTH DOWN";
        case Action::ToggleChainMode: return "CHAIN MODE";
        case Action::ToggleSoundBank: return "SOUND BANK";
        case Action::ToggleSliceEdit: return "SLICE EDIT";
        case Action::ResetSlices: return "SLICE BY TRANSIENT";
        case Action::AddSlice: return "ADD SLICE";
        case Action::ToggleSliceThrough: return "THROUGH MODE";
        case Action::EnterSoundMode: return "SOUND SELECT";
        case Action::EnterPatternMode: return "PATTERN SELECT";
        case Action::EnterBPMMode: return "BPM ENTRY";
        case Action::EnterLengthMode: return "LENGTH ENTRY";
        case Action::CancelEntry: return "CANCEL";
        case Action::PlayKey: return "PLAY KEY";
        case Action::ToggleRecord: return "RECORD";
        case Action::KnobA: return "KNOB A";
        case Action::KnobB: return "KNOB B";
        case Action::ChainAdd: return "CHAIN ADD";
        case Action::ChainInsert: return "CHAIN INSERT";
        case Action::ChainClear: return "CHAIN CLEAR";
        case Action::DigitPress: return "DIGIT";
        case Action::Quit: return "QUIT";
        default: return "UNKNOWN";
    }
}

std::string KeybindMenu::getKeyName(int sdlKeycode) {
    const char* name = SDL_GetKeyName(static_cast<SDL_Keycode>(sdlKeycode));
    if (name && name[0] != '\0') {
        return std::string(name);
    }
    return "???";
}

void KeybindMenu::drawText(int x, int y, const char* text) {
    int cx = x;
    
    while (*text) {
        char c = *text;
        
        // Convert lowercase to uppercase
        if (c >= 'a' && c <= 'z') {
            c = c - 'a' + 'A';
        }
        
        // Draw each letter using pixel rectangles (same style as Display.cpp)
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
                // Space - do nothing
                break;
            case '/':
                drawRect(cx+9, y, 3, 3); drawRect(cx+6, y+4, 3, 3);
                drawRect(cx+3, y+8, 3, 3); drawRect(cx, y+12, 3, 3);
                break;
            case '-':
                drawRect(cx, y+6, 12, 3);
                break;
            case '_':
                drawRect(cx, y+12, 12, 3);
                break;
            case '[':
                drawRect(cx, y, 6, 3); drawRect(cx, y, 3, 15); drawRect(cx, y+12, 6, 3);
                break;
            case ']':
                drawRect(cx+6, y, 6, 3); drawRect(cx+9, y, 3, 15); drawRect(cx+6, y+12, 6, 3);
                break;
            default:
                // Unknown char - draw small box outline
                drawRect(cx+2, y+2, 8, 11);
                break;
        }
        
        cx += 14;
        text++;
    }
}

void KeybindMenu::drawRect(int x, int y, int w, int h, bool filled) {
    SDL_Rect rect = {x, y, w, h};
    if (filled) {
        SDL_RenderFillRect(m_renderer, &rect);
    } else {
        SDL_RenderDrawRect(m_renderer, &rect);
    }
}
