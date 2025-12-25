#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <filesystem>
#include <functional>

namespace fs = std::filesystem;

class FileBrowser {
public:
    using OnFileSelectedCallback = std::function<void(const std::string&)>;

    explicit FileBrowser(SDL_Renderer* renderer);

    void setCallback(OnFileSelectedCallback callback) { m_callback = callback; }
    
    // Set file extension filter (e.g., ".wav" or ".qc44")
    void setFilter(const std::string& extension) { m_filterExtension = extension; }
    
    // Show/Hide/Toggle
    void show();
    void hide();
    bool isVisible() const { return m_visible; }
    void toggle() { if (m_visible) hide(); else show(); }

    // Input & Render
    bool handleInput(const SDL_Event& event);
    void render();

private:
    struct FileEntry {
        std::string name;
        std::string path;
        bool isDirectory;
    };

    void refresh();
    void navigateUp();
    void enterSelected();
    
    // Drawing helpers (reused from KeybindMenu style)
    void drawText(int x, int y, const char* text);
    void drawRect(int x, int y, int w, int h, bool filled = true);

    SDL_Renderer* m_renderer;
    OnFileSelectedCallback m_callback;
    
    bool m_visible = false;
    
    fs::path m_currentPath;
    std::vector<FileEntry> m_entries;
    
    int m_selectedIndex = 0;
    int m_scrollOffset = 0;

    // Display constants
    static constexpr int MAX_VISIBLE_ROWS = 10;
    static constexpr int ROW_HEIGHT = 24;
    static constexpr int MENU_X = 20;
    static constexpr int MENU_Y = 30;

    // Colors
    SDL_Color m_bgColor = {20, 30, 20, 240}; // Slightly transparent bg
    SDL_Color m_fgColor = {150, 200, 100, 255};
    SDL_Color m_dimColor = {60, 80, 50, 255};
    SDL_Color m_accentColor = {200, 255, 150, 255};
    SDL_Color m_highlightColor = {80, 120, 60, 255};
    SDL_Color m_dirColor = {220, 220, 100, 255}; // Yellowish for dirs
    
    std::string m_filterExtension = ".wav";  // Default filter
};
