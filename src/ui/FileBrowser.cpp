#include "FileBrowser.h"
#include <algorithm>
#include <iostream>

FileBrowser::FileBrowser(SDL_Renderer* renderer)
    : m_renderer(renderer)
{
    // Start in current directory
    m_currentPath = fs::current_path();
    refresh();
}

void FileBrowser::show() {
    m_visible = true;
    m_selectedIndex = 0;
    m_scrollOffset = 0;
    // Always refresh when showing to get latest files
    refresh();
}

void FileBrowser::hide() {
    m_visible = false;
}

void FileBrowser::refresh() {
    m_entries.clear();
    
    // Add ".." entry if not at root
    if (m_currentPath.has_parent_path() && m_currentPath != m_currentPath.root_path()) {
        m_entries.push_back({"..", m_currentPath.parent_path().string(), true});
    }

    try {
        for (const auto& entry : fs::directory_iterator(m_currentPath)) {
            FileEntry fe;
            fe.path = entry.path().string();
            fe.name = entry.path().filename().string();
            fe.isDirectory = entry.is_directory();
            
            // Filter: Show directories and files matching the filter extension
            if (fe.isDirectory) {
                m_entries.push_back(fe);
            } else {
                std::string ext = entry.path().extension().string();
                // Convert to lowercase for comparison
                std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                std::string filterLower = m_filterExtension;
                std::transform(filterLower.begin(), filterLower.end(), filterLower.begin(), ::tolower);
                
                if (ext == filterLower) {
                    m_entries.push_back(fe);
                }
            }
        }
    } catch (const fs::filesystem_error& e) {
        std::cerr << "Filesystem error: " << e.what() << std::endl;
    }

    // Sort: Directories first, then alphabetical
    std::sort(m_entries.begin(), m_entries.end(), [](const FileEntry& a, const FileEntry& b) {
        if (a.isDirectory != b.isDirectory) {
            return a.isDirectory > b.isDirectory;
        }
        return a.name < b.name;
    });
    
    // Reset selection bounds if needed
    if (m_selectedIndex >= static_cast<int>(m_entries.size())) {
        m_selectedIndex = std::max(0, static_cast<int>(m_entries.size()) - 1);
    }
}

void FileBrowser::navigateUp() {
    if (m_currentPath.has_parent_path() && m_currentPath != m_currentPath.root_path()) {
        m_currentPath = m_currentPath.parent_path();
        m_selectedIndex = 0;
        m_scrollOffset = 0;
        refresh();
    }
}

void FileBrowser::enterSelected() {
    if (m_entries.empty()) return;
    
    if (m_selectedIndex >= 0 && m_selectedIndex < static_cast<int>(m_entries.size())) {
        const auto& entry = m_entries[m_selectedIndex];
        if (entry.isDirectory) {
            // Enter directory
            // Special case for ".." manual entry if we treated it as one, 
            // but we store the target path in 'path', so just use that
            if (entry.name == "..") {
                 // Handled by logic, but let's just use the path
                 m_currentPath = entry.path;
            } else {
                 m_currentPath = entry.path;
            }
            m_selectedIndex = 0;
            m_scrollOffset = 0;
            refresh();
        } else {
            // Select file
            if (m_callback) {
                m_callback(entry.path);
            }
            hide();
        }
    }
}

bool FileBrowser::handleInput(const SDL_Event& event) {
    if (!m_visible) return false;

    if (event.type == SDL_KEYDOWN) {
        switch (event.key.keysym.sym) {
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
                if (m_selectedIndex < static_cast<int>(m_entries.size()) - 1) {
                    m_selectedIndex++;
                    if (m_selectedIndex >= m_scrollOffset + MAX_VISIBLE_ROWS) {
                        m_scrollOffset = m_selectedIndex - MAX_VISIBLE_ROWS + 1;
                    }
                }
                return true;
                
            case SDLK_LEFT:
            case SDLK_BACKSPACE:
                navigateUp();
                return true;
                
            case SDLK_RIGHT:
            case SDLK_RETURN:
            case SDLK_SPACE:
                enterSelected();
                return true;
        }
    }
    
    return true; // Gobble input
}

void FileBrowser::render() {
    if (!m_visible) return;

    // Draw background
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(m_renderer, m_bgColor.r, m_bgColor.g, m_bgColor.b, m_bgColor.a);
    SDL_Rect bg = {0, 0, 480, 320};
    SDL_RenderFillRect(m_renderer, &bg);
    
    // Title / Current Path
    SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, 255);
    std::string pathStr = m_currentPath.string();
    if (pathStr.length() > 30) {
        pathStr = "..." + pathStr.substr(pathStr.length() - 27);
    }
    drawText(MENU_X, 10, ("DIR: " + pathStr).c_str());
    
    // Header
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
    SDL_RenderDrawLine(m_renderer, MENU_X, 25, 460, 25);

    int startY = MENU_Y;
    int visibleEnd = std::min(m_scrollOffset + MAX_VISIBLE_ROWS, static_cast<int>(m_entries.size()));

    for (int i = m_scrollOffset; i < visibleEnd; i++) {
        int rowY = startY + (i - m_scrollOffset) * ROW_HEIGHT;
        const auto& entry = m_entries[i];
        
        // Highlight selected
        if (i == m_selectedIndex) {
            SDL_SetRenderDrawColor(m_renderer, m_highlightColor.r, m_highlightColor.g, m_highlightColor.b, 255);
            SDL_Rect highlight = {MENU_X - 5, rowY - 2, 440, ROW_HEIGHT};
            SDL_RenderFillRect(m_renderer, &highlight);
        }
        
        // Icon/Text
        SDL_Color itemColor = entry.isDirectory ? m_dirColor : m_accentColor;
        SDL_SetRenderDrawColor(m_renderer, itemColor.r, itemColor.g, itemColor.b, 255);
        
        std::string display = entry.isDirectory ? "[" + entry.name + "]" : entry.name;
        drawText(MENU_X, rowY, display.c_str());
    }
    
    // Scrollbar indicators
    if (m_entries.size() > MAX_VISIBLE_ROWS) {
        SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, 255);
        if (m_scrollOffset > 0) {
            drawText(450, startY, "^");
        }
        if (visibleEnd < static_cast<int>(m_entries.size())) {
            drawText(450, startY + (MAX_VISIBLE_ROWS - 1) * ROW_HEIGHT, "v");
        }
    }
}

void FileBrowser::drawText(int x, int y, const char* text) {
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
            case '.':
                drawRect(cx+5, y+12, 3, 3);
                break;
            case ':':
                drawRect(cx+5, y+3, 3, 3); drawRect(cx+5, y+9, 3, 3);
                break;
            case '[':
                drawRect(cx, y, 6, 3); drawRect(cx, y, 3, 15); drawRect(cx, y+12, 6, 3);
                break;
            case ']':
                drawRect(cx+6, y, 6, 3); drawRect(cx+9, y, 3, 15); drawRect(cx+6, y+12, 6, 3);
                break;
            case '^':
                drawRect(cx+6, y, 3, 3); drawRect(cx+3, y+3, 3, 3); drawRect(cx+9, y+3, 3, 3); 
                drawRect(cx+6, y-3, 3, 3); // Simple arrow up ish
                break;
            default:
                // Unknown char - draw small box outline
                drawRect(cx+2, y+2, 8, 11, false);
                break;
        }
        
        cx += 14;
        text++;
    }
}

void FileBrowser::drawRect(int x, int y, int w, int h, bool filled) {
    SDL_Rect rect = {x, y, w, h};
    if (filled) {
        SDL_RenderFillRect(m_renderer, &rect);
    } else {
        SDL_RenderDrawRect(m_renderer, &rect);
    }
}
