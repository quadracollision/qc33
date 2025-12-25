#include "WaveformDisplay.h"
#include <algorithm>
#include <cmath>

WaveformDisplay::WaveformDisplay(SDL_Renderer* renderer)
    : m_renderer(renderer)
{
}

void WaveformDisplay::render(const std::vector<int16_t>& samples,
                              const std::array<float, 17>& slicePoints,
                              const std::array<bool, 17>& sliceThrough,
                              int selectedSlice,
                              float cursorPosition,
                              int x, int y, int width, int height) {
    // Draw background
    SDL_SetRenderDrawColor(m_renderer, m_bgColor.r, m_bgColor.g, m_bgColor.b, m_bgColor.a);
    SDL_Rect bgRect = {x, y, width, height};
    SDL_RenderFillRect(m_renderer, &bgRect);
    
    // Draw waveform
    drawWaveform(samples, x, y, width, height);
    
    // Draw slice markers on top
    // Draw slice markers on top
    drawSliceMarkers(slicePoints, selectedSlice, x, y, width, height);
    
    // Draw through mode indicator (a simple line or overlay for the selected slice if through is on)
    if (sliceThrough[selectedSlice] && selectedSlice < 16) {
        // Draw an arrow or indicator showing it goes through
        int startX = x + static_cast<int>(slicePoints[selectedSlice] * width);
        int endX = x + width; // Through goes to end
        
        SDL_SetRenderDrawColor(m_renderer, 255, 100, 100, 100); // Semi-transparent red
        SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
        SDL_Rect throughRect = {startX, y + height - 5, endX - startX, 5};
        SDL_RenderFillRect(m_renderer, &throughRect);
        SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_NONE);
    }
    
    // Draw cursor
    int cursorX = x + static_cast<int>(cursorPosition * width);
    SDL_SetRenderDrawColor(m_renderer, 255, 255, 255, 255); // White cursor
    SDL_RenderDrawLine(m_renderer, cursorX, y, cursorX, y + height);
}

void WaveformDisplay::drawWaveform(const std::vector<int16_t>& samples,
                                    int x, int y, int width, int height) {
    if (samples.empty()) return;
    
    SDL_SetRenderDrawColor(m_renderer, m_waveColor.r, m_waveColor.g, m_waveColor.b, m_waveColor.a);
    
    int centerY = y + height / 2;
    int halfHeight = height / 2 - 2;
    
    // Draw waveform by sampling at each pixel
    for (int px = 0; px < width; px++) {
        // Calculate sample range for this pixel
        float startFrac = static_cast<float>(px) / width;
        float endFrac = static_cast<float>(px + 1) / width;
        
        size_t startSample = static_cast<size_t>(startFrac * samples.size());
        size_t endSample = static_cast<size_t>(endFrac * samples.size());
        endSample = std::max(endSample, startSample + 1);
        endSample = std::min(endSample, samples.size());
        
        // Find min/max in this range
        int16_t minVal = 0, maxVal = 0;
        for (size_t i = startSample; i < endSample; i++) {
            minVal = std::min(minVal, samples[i]);
            maxVal = std::max(maxVal, samples[i]);
        }
        
        // Convert to screen coords
        int minY = centerY - static_cast<int>(minVal * halfHeight / 32768.0f);
        int maxY = centerY - static_cast<int>(maxVal * halfHeight / 32768.0f);
        
        // Draw vertical line from min to max
        SDL_RenderDrawLine(m_renderer, x + px, minY, x + px, maxY);
    }
}

void WaveformDisplay::drawSliceMarkers(const std::array<float, 17>& slicePoints,
                                        int selectedSlice,
                                        int x, int y, int width, int height) {
    for (int i = 0; i <= 16; i++) {
        int markerX = x + static_cast<int>(slicePoints[i] * width);
        
        // Different color for selected slice marker
        if (i == selectedSlice || i == selectedSlice + 1) {
            SDL_SetRenderDrawColor(m_renderer, m_selectedMarkerColor.r, m_selectedMarkerColor.g, 
                                   m_selectedMarkerColor.b, m_selectedMarkerColor.a);
        } else {
            SDL_SetRenderDrawColor(m_renderer, m_markerColor.r, m_markerColor.g, 
                                   m_markerColor.b, m_markerColor.a);
        }
        
        // Draw vertical line
        SDL_RenderDrawLine(m_renderer, markerX, y, markerX, y + height);
        
        // Draw small triangle at top
        if (i < 16) {
            SDL_Rect handle = {markerX - 2, y, 5, 5};
            SDL_RenderFillRect(m_renderer, &handle);
        }
    }
}

int WaveformDisplay::getSliceFromX(int mouseX, int displayX, int displayWidth) const {
    float frac = static_cast<float>(mouseX - displayX) / displayWidth;
    return std::clamp(static_cast<int>(frac * 16), 0, 15);
}
