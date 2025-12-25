#include "AudioDeviceMenu.h"
#include <algorithm>
#include <iostream>

AudioDeviceMenu::AudioDeviceMenu(SDL_Renderer* renderer)
    : m_renderer(renderer)
{
}

void AudioDeviceMenu::show() {
    m_visible = true;
    m_selectedIndex = 0;
    m_scrollOffset = 0;
    refreshDeviceList();
}

void AudioDeviceMenu::refreshDeviceList() {
    if (!m_audio) return;
    
    m_deviceNames = m_audio->getOutputDeviceNames();
    m_currentDevice = m_audio->getCurrentOutputDeviceName();
    
    // Find current device in list and select it
    for (size_t i = 0; i < m_deviceNames.size(); i++) {
        if (m_deviceNames[i] == m_currentDevice) {
            m_selectedIndex = static_cast<int>(i);
            break;
        }
    }
}

bool AudioDeviceMenu::handleInput(const SDL_Event& event) {
    if (!m_visible) return false;
    
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        
        switch (key) {
            case SDLK_ESCAPE:
            case SDLK_BACKQUOTE:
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
                if (m_selectedIndex < static_cast<int>(m_deviceNames.size()) - 1) {
                    m_selectedIndex++;
                    if (m_selectedIndex >= m_scrollOffset + MAX_VISIBLE_ROWS) {
                        m_scrollOffset = m_selectedIndex - MAX_VISIBLE_ROWS + 1;
                    }
                }
                return true;
                
            case SDLK_RETURN:
            case SDLK_SPACE:
                selectDevice(m_selectedIndex);
                return true;
        }
    }
    
    return true;  // Consume all input while menu is open
}

void AudioDeviceMenu::selectDevice(int index) {
    if (!m_audio || index < 0 || index >= static_cast<int>(m_deviceNames.size())) {
        return;
    }
    
    const std::string& deviceName = m_deviceNames[index];
    if (m_audio->setOutputDevice(deviceName)) {
        m_currentDevice = deviceName;
    }
}

void AudioDeviceMenu::render() {
    if (!m_visible) return;
    
    // Draw semi-transparent background
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 220);
    SDL_Rect bg = {0, 0, 480, 320};
    SDL_RenderFillRect(m_renderer, &bg);
    
    // Title
    SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, 255);
    drawText(MENU_X, MENU_Y, "AUDIO OUTPUT");
    
    // Subtitle with current device
    int subtitleY = MENU_Y + 25;
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    drawText(MENU_X, subtitleY, "SELECT DEVICE");
    
    // Draw device list
    int startY = subtitleY + ROW_HEIGHT + 10;
    int visibleEnd = std::min(m_scrollOffset + MAX_VISIBLE_ROWS, static_cast<int>(m_deviceNames.size()));
    
    for (int i = m_scrollOffset; i < visibleEnd; i++) {
        int rowY = startY + (i - m_scrollOffset) * ROW_HEIGHT;
        const auto& name = m_deviceNames[i];
        bool isActive = (name == m_currentDevice);
        
        // Highlight selected row
        if (i == m_selectedIndex) {
            SDL_SetRenderDrawColor(m_renderer, m_highlightColor.r, m_highlightColor.g, m_highlightColor.b, 255);
            SDL_Rect highlight = {MENU_X - 5, rowY - 2, 420, ROW_HEIGHT};
            SDL_RenderFillRect(m_renderer, &highlight);
        }
        
        // Device name
        if (isActive) {
            SDL_SetRenderDrawColor(m_renderer, m_activeColor.r, m_activeColor.g, m_activeColor.b, 255);
        } else {
            SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, 255);
        }
        
        // Truncate long names for display
        std::string displayName = name;
        if (displayName.length() > 28) {
            displayName = displayName.substr(0, 25) + "...";
        }
        drawText(MENU_X, rowY, displayName.c_str());
        
        // Show active indicator
        if (isActive) {
            drawText(MENU_X + 380, rowY, "[ON]");
        }
    }
    
    // Empty list message
    if (m_deviceNames.empty()) {
        SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
        drawText(MENU_X, startY, "NO DEVICES FOUND");
    }
    
    // Draw scroll indicator if needed
    if (m_deviceNames.size() > MAX_VISIBLE_ROWS) {
        SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
        if (m_scrollOffset > 0) {
            drawText(MENU_X + 400, startY, "/\\");
        }
        if (visibleEnd < static_cast<int>(m_deviceNames.size())) {
            drawText(MENU_X + 400, startY + (MAX_VISIBLE_ROWS - 1) * ROW_HEIGHT, "\\/");
        }
    }
}

void AudioDeviceMenu::drawText(int x, int y, const char* text) {
    int cx = x;
    
    while (*text) {
        char c = *text;
        
        // Convert lowercase to uppercase
        if (c >= 'a' && c <= 'z') {
            c = c - 'a' + 'A';
        }
        
        // Draw each letter using pixel rectangles (same style as KeybindMenu)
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

void AudioDeviceMenu::drawRect(int x, int y, int w, int h, bool filled) {
    SDL_Rect rect = {x, y, w, h};
    if (filled) {
        SDL_RenderFillRect(m_renderer, &rect);
    } else {
        SDL_RenderDrawRect(m_renderer, &rect);
    }
}
