#pragma once

#include <SDL2/SDL.h>
#include <vector>
#include <cstdint>
#include <array>

class WaveformDisplay {
public:
    explicit WaveformDisplay(SDL_Renderer* renderer);
    
    // Render waveform with slice markers
    // Render waveform with slice markers
    void render(const std::vector<int16_t>& samples, 
                const std::array<float, 17>& slicePoints,
                const std::array<bool, 17>& sliceThrough,
                int selectedSlice,
                float cursorPosition,
                int x, int y, int width, int height);
    
    // Get slice index from x coordinate (for mouse interaction later)
    int getSliceFromX(int mouseX, int displayX, int displayWidth) const;

private:
    void drawWaveform(const std::vector<int16_t>& samples, 
                      int x, int y, int width, int height);
    void drawSliceMarkers(const std::array<float, 17>& slicePoints,
                          int selectedSlice,
                          int x, int y, int width, int height);
    
    SDL_Renderer* m_renderer;
    
    // Colors
    SDL_Color m_waveColor = {100, 180, 100, 255};
    SDL_Color m_markerColor = {200, 200, 100, 255};
    SDL_Color m_selectedMarkerColor = {255, 255, 150, 255};
    SDL_Color m_bgColor = {30, 40, 30, 255};
};
