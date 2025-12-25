#include "Display.h"
#include <cstdio>
#include <algorithm> // for std::max
#include <string>

Display::Display(SDL_Renderer* renderer)
    : m_renderer(renderer)
{
}

void Display::render(const DisplayState& state) {
    // Info row - with inline entry mode support
    // inputMode: 0=None, 1=Sound, 2=Pattern, 3=BPM, 4=Length
    
    // SND display
    drawText(10, 20, "SND");
    if (state.inputMode == 1) {
        // In sound entry mode - show buffer with dashes
        std::string display = state.entryBuffer;
        while (display.length() < 2) display += "-";
        drawEntryText(60, 20, display.c_str());
    } else {
        drawNumber(60, 20, state.selectedSound + 1, 2);
    }
    // PTN display
    drawText(130, 20, "PTN");
    if (state.inputMode == 2) {
        // In pattern entry mode - show buffer with dashes
        std::string display = state.entryBuffer;
        while (display.length() < 2) display += "-";
        drawEntryText(180, 20, display.c_str());
    } else if (state.chainMode) {
        // In chain mode - show pattern at cursor position
        if (state.chainCursorPattern >= 0) {
            drawNumber(180, 20, state.chainCursorPattern + 1, 2);
        } else {
            // No pattern assigned - show dashes
            drawText(180, 20, "--");
        }
    } else {
        drawNumber(180, 20, state.selectedPattern + 1, 2);
    }
    
    // LEN display
    drawText(250, 20, "LEN");
    if (state.inputMode == 4) {
        // In length entry mode - show buffer with dashes
        std::string display = state.entryBuffer;
        while (display.length() < 2) display += "-";
        drawEntryText(300, 20, display.c_str());
    } else {
        drawNumber(300, 20, state.patternLength, 2);
    }
    
    // BPM display
    if (state.inputMode == 3) {
        // In BPM entry mode - show buffer with dashes
        std::string display = state.entryBuffer;
        while (display.length() < 3) display += "-";
        drawEntryText(380, 20, display.c_str());
    } else {
        drawText(380, 20, std::to_string(state.bpm).c_str());
    }
    
    drawModeIndicator(state);
    
    // === STEP GRID ===
    int stepGridStartY = 75;
    int numRows = 1;
    
    if (state.chainMode) {
        // Draw Chain Grid
        SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
        drawText(10, 60, "SONG");
        
        // Show at least 16 slots, or more if chain is longer (User request: show all steps)
        int drawCount = std::max(16, state.patternLength); 
        numRows = (drawCount + 15) / 16;
        
        for (int i = 0; i < drawCount; i++) {
            int stepW = 28;
            int stepH = 14;
            int gap = 1;
            
            // Wrapping logic
            int row = i / 16;
            int col = i % 16;
            
            int x = 10 + col * (stepW + gap);
            int y = stepGridStartY + row * (stepH + gap);
            
            // Check if this slot has a pattern assigned (valid pattern index >= 0)
            bool hasPattern = (i < static_cast<int>(state.chain.size()) && state.chain[i] >= 0);
            bool isCurrent = (i == state.chainPosition);
            bool isWithinLength = (i < state.patternLength);
            bool isEditCursor = (i == state.chainEditStep);
            
            // Highlight current playing position in chain (if playing/chaining)
            if (state.playing && isCurrent && state.patternLength > 0) {
                SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
                SDL_Rect rect = {x, y, stepW, stepH};
                SDL_RenderFillRect(m_renderer, &rect);
            }
            else if (isEditCursor && isWithinLength) {
                // Edit cursor in chain mode (blue/cyan tint, like pattern edit mode)
                if (hasPattern) {
                    // Has pattern at cursor - brighter blue
                    SDL_SetRenderDrawColor(m_renderer, 100, 200, 255, 255);
                } else {
                    // Empty slot at cursor - dimmer blue
                    SDL_SetRenderDrawColor(m_renderer, 80, 150, 200, 255);
                }
                SDL_Rect rect = {x, y, stepW, stepH};
                SDL_RenderFillRect(m_renderer, &rect);
            }
            else if (hasPattern && isWithinLength) {
                // Slot has a pattern assigned
                SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, m_fgColor.a);
                SDL_Rect rect = {x, y, stepW, stepH};
                SDL_RenderFillRect(m_renderer, &rect);
            } 
            else {
                // Empty slot (outline)
                SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, m_dimColor.a);
                SDL_Rect rect = {x, y, stepW, stepH};
                SDL_RenderDrawRect(m_renderer, &rect);
            }
        }
    } else {
        // Normal Pattern Grid
        // Determine number of rows based on pattern length
        numRows = (state.patternLength + 15) / 16;
        if (numRows < 1) numRows = 1;
        
        for (int i = 0; i < state.patternLength; i++) {
            int stepW = 28;
            int stepH = 14;
            int gap = 1;
            
            int row = i / 16;
            int col = i % 16;
            
            int x = 10 + col * (stepW + gap);
            int y = stepGridStartY + row * (stepH + gap);
            
            bool isActive = state.activeSteps[i];
            bool isCurrent = (i == state.currentStep);
            bool isEditCursor = (i == state.editStep);
            
            if (state.playing && isCurrent) {
                // Playhead (bright accent when playing)
                SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
                SDL_Rect rect = {x, y, stepW, stepH};
                SDL_RenderFillRect(m_renderer, &rect);
            } else if (state.writeMode && isEditCursor) {
                // Edit cursor in write mode (different color - blue/cyan tint)
                if (isActive) {
                    // Active step at cursor - brighter
                    SDL_SetRenderDrawColor(m_renderer, 100, 200, 255, 255);
                } else {
                    // Empty step at cursor
                    SDL_SetRenderDrawColor(m_renderer, 80, 150, 200, 255);
                }
                SDL_Rect rect = {x, y, stepW, stepH};
                SDL_RenderFillRect(m_renderer, &rect);
            } else if (isActive) {
                // Active Step
                SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, m_fgColor.a);
                SDL_Rect rect = {x, y, stepW, stepH};
                SDL_RenderFillRect(m_renderer, &rect);
            } else {
                // Inactive Step
                SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, m_dimColor.a);
                SDL_Rect rect = {x, y, stepW, stepH};
                SDL_RenderDrawRect(m_renderer, &rect);
            }
        }
    }
    
    // Draw Sound Slots (below the grid)
    // Show both melodic and drum pads with sound indicators
    int slotsY = stepGridStartY + (numRows * 16) + 25;
    int slotW = 24;
    int slotH = 18;
    int gap = 2;
    
    // Calculate centering offset for 8-column layout
    int maxCols = 8;
    int rowWidth = maxCols * (slotW + gap) - gap;
    int centerX = (480 - rowWidth) / 2;
    
    // Melodic pads label
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, m_dimColor.a);
    drawText(centerX - 18, slotsY, "M");
    
    // Draw melodic pads (up to activeMelodicCount)
    for (int i = 0; i < state.activeMelodicCount; i++) {
        int col = i % 8;
        int row = i / 8;
        int x = centerX + col * (slotW + gap);
        int y = slotsY + row * (slotH + gap);
        
        bool isSelected = (state.currentBank == 0 && i == state.selectedSound);
        bool hasSound = state.soundLoaded[i];  // Melodic slots are 0-15
        
        if (isSelected) {
            // Selected pad
            SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
            SDL_Rect rect = {x, y, slotW, slotH};
            SDL_RenderFillRect(m_renderer, &rect);
        } else if (hasSound) {
            // Has sound loaded - fill with foreground color
            SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, m_fgColor.a);
            SDL_Rect rect = {x, y, slotW, slotH};
            SDL_RenderFillRect(m_renderer, &rect);
        } else {
            // Empty slot
            SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, m_dimColor.a);
            SDL_Rect rect = {x, y, slotW, slotH};
            SDL_RenderDrawRect(m_renderer, &rect);
        }
    }
    
    // Calculate drum pads Y position (below melodic pads)
    int melodicRows = (state.activeMelodicCount + 7) / 8;
    int drumSlotsY = slotsY + (melodicRows * (slotH + gap)) + 8;
    
    // Drum pads label
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, m_dimColor.a);
    drawText(centerX - 18, drumSlotsY, "D");
    
    // Draw drum pads (up to activeDrumCount)
    for (int i = 0; i < state.activeDrumCount; i++) {
        int col = i % 8;
        int row = i / 8;
        int x = centerX + col * (slotW + gap);
        int y = drumSlotsY + row * (slotH + gap);
        
        bool isSelected = (state.currentBank == 1 && i == state.selectedSound);
        bool hasSound = state.soundLoaded[16 + i];  // Drum slots are 16-31
        
        if (isSelected) {
            // Selected pad
            SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
            SDL_Rect rect = {x, y, slotW, slotH};
            SDL_RenderFillRect(m_renderer, &rect);
        } else if (hasSound) {
            // Has sound loaded
            SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, m_fgColor.a);
            SDL_Rect rect = {x, y, slotW, slotH};
            SDL_RenderFillRect(m_renderer, &rect);
        } else {
            // Empty slot
            SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, m_dimColor.a);
            SDL_Rect rect = {x, y, slotW, slotH};
            SDL_RenderDrawRect(m_renderer, &rect);
        }
    }
    
    // Draw sample filename in bottom left corner
    if (!state.selectedSampleName.empty()) {
        int drumRows = (state.activeDrumCount + 7) / 8;
        int filenameY = drumSlotsY + (drumRows * (slotH + gap)) + 5;
        SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, m_fgColor.a);
        drawText(10, filenameY, state.selectedSampleName.c_str());
    }
}

void Display::drawNumber(int x, int y, int number, int digits) {
    int div = 1;
    for (int i = 1; i < digits; i++) div *= 10;
    
    for (int i = 0; i < digits; i++) {
        int digit = (number / div) % 10;
        draw7Segment(x + i * 30, y, digit);
        div /= 10;
        if (div == 0) div = 1;
    }
}

void Display::drawText(int x, int y, const char* text) {
    SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, m_dimColor.a);
    
    int cx = x;
    while (*text) {
        char c = *text;
        
        // Convert lowercase to uppercase
        if (c >= 'a' && c <= 'z') {
            c = c - 'a' + 'A';
        }
        
        switch (c) {
            // Small uniform digits (same size as letters)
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
                drawRect(cx+4, y+12, 4, 3);
                break;
            case ' ':
                // Space - do nothing
                break;
            default:
                // Unknown char - draw small box
                drawRect(cx+2, y+4, 8, 7, false);
                break;
        }
        cx += 14;
        text++;
    }
}

void Display::drawEntryText(int x, int y, const char* text) {
    // Draw entry text using accent color for visual feedback
    SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
    
    int cx = x;
    while (*text) {
        char c = *text;
        if (c >= '0' && c <= '9') {
            // Draw digit using 7-segment style
            draw7Segment(cx, y - 10, c - '0');
            cx += 30;
        } else if (c == '-') {
            // Draw dash (middle segment only)
            drawRect(cx, y + 6, 12, 3);
            cx += 30;  // Same spacing as digits
        } else {
            // Skip other characters
            cx += 16;
        }
        text++;
    }
}

void Display::drawStepIndicator(int step, bool isCurrent, bool hasSound) {
    drawStepIndicatorAt(step, 0, isCurrent, hasSound);
}

void Display::drawStepIndicatorAt(int col, int row, bool isCurrent, bool hasSound) {
    int stepW = 26;
    int stepH = 16;
    int gap = 2;
    int startY = 115;
    int startX = 15;
    
    int x = startX + col * (stepW + gap);
    int y = startY + row * (stepH + gap);
    
    if (isCurrent) {
        SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
        SDL_Rect rect = {x, y, stepW, stepH};
        SDL_RenderFillRect(m_renderer, &rect);
    } else if (hasSound) {
        SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, m_fgColor.a);
        SDL_Rect rect = {x, y, stepW, stepH};
        SDL_RenderFillRect(m_renderer, &rect);
    } else {
        SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, m_dimColor.a);
        SDL_Rect rect = {x, y, stepW, stepH};
        SDL_RenderDrawRect(m_renderer, &rect);
    }
}

void Display::drawSoundSlots(int selected) {
    drawSoundSlotsAt(selected, 200);
}

void Display::drawSoundSlotsAt(int selected, int startY) {
    // This is the simplified version - the full version is called from render()
    // with the DisplayState which has more info
    int slotW = 28;
    int slotH = 22;
    int gap = 1;
    int totalWidth = 8 * (slotW + gap) - gap;
    int startX = (480 - totalWidth) / 2;
    
    for (int row = 0; row < 2; row++) {
        for (int col = 0; col < 8; col++) {
            int i = row * 8 + col;
            int x = startX + col * (slotW + gap);
            int slotY = startY + row * (slotH + gap);
            
            if (i == selected) {
                SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
                SDL_Rect rect = {x, slotY, slotW, slotH};
                SDL_RenderFillRect(m_renderer, &rect);
            } else {
                SDL_SetRenderDrawColor(m_renderer, m_dimColor.r, m_dimColor.g, m_dimColor.b, m_dimColor.a);
                SDL_Rect rect = {x, slotY, slotW, slotH};
                SDL_RenderDrawRect(m_renderer, &rect);
            }
        }
    }
}

void Display::drawModeIndicator(const DisplayState& state) {
    int x = 300;
    int y = 20;
    
    if (state.writeMode) {
        SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
        drawText(x, y, "W");
    }
    
    if (state.recording) {
        SDL_SetRenderDrawColor(m_renderer, 255, 80, 80, 255);
        SDL_Rect rect = {x + 30, y, 15, 15};
        SDL_RenderFillRect(m_renderer, &rect);
    }
    
    if (state.playing) {
        SDL_SetRenderDrawColor(m_renderer, m_accentColor.r, m_accentColor.g, m_accentColor.b, m_accentColor.a);
        SDL_Point points[4] = {{x + 60, y}, {x + 60, y + 15}, {x + 75, y + 7}, {x + 60, y}};
        SDL_RenderDrawLines(m_renderer, points, 4);
    }
}

void Display::draw7Segment(int x, int y, int digit) {
    const bool segments[10][7] = {
        {true, true, true, true, true, true, false},   // 0
        {false,true, true, false,false,false,false},   // 1
        {true, true, false,true, true, false,true},    // 2
        {true, true, true, true, false,false,true},    // 3
        {false,true, true, false,false,true, true},    // 4
        {true, false,true, true, false,true, true},    // 5
        {true, false,true, true, true, true, true},    // 6
        {true, true, true, false,false,false,false},   // 7
        {true, true, true, true, true, true, true},    // 8
        {true, true, true, true, false,true, true},    // 9
    };
    
    if (digit < 0 || digit > 9) return;
    
    int w = 18;
    int h = 28;
    int thick = 4;
    
    SDL_SetRenderDrawColor(m_renderer, m_fgColor.r, m_fgColor.g, m_fgColor.b, m_fgColor.a);
    
    if (segments[digit][0]) { SDL_Rect r = {x + thick, y, w - 2*thick, thick}; SDL_RenderFillRect(m_renderer, &r); }
    if (segments[digit][1]) { SDL_Rect r = {x + w - thick, y + thick, thick, h/2 - thick}; SDL_RenderFillRect(m_renderer, &r); }
    if (segments[digit][2]) { SDL_Rect r = {x + w - thick, y + h/2, thick, h/2 - thick}; SDL_RenderFillRect(m_renderer, &r); }
    if (segments[digit][3]) { SDL_Rect r = {x + thick, y + h - thick, w - 2*thick, thick}; SDL_RenderFillRect(m_renderer, &r); }
    if (segments[digit][4]) { SDL_Rect r = {x, y + h/2, thick, h/2 - thick}; SDL_RenderFillRect(m_renderer, &r); }
    if (segments[digit][5]) { SDL_Rect r = {x, y + thick, thick, h/2 - thick}; SDL_RenderFillRect(m_renderer, &r); }
    if (segments[digit][6]) { SDL_Rect r = {x + thick, y + h/2 - thick/2, w - 2*thick, thick}; SDL_RenderFillRect(m_renderer, &r); }
}

void Display::drawRect(int x, int y, int w, int h, bool filled) {
    SDL_Rect rect = {x, y, w, h};
    if (filled) SDL_RenderFillRect(m_renderer, &rect);
    else SDL_RenderDrawRect(m_renderer, &rect);
}
