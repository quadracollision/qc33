#pragma once

#include "InputSource.h"
#include <SDL2/SDL.h>
#include <queue>

/**
 * Keyboard input source using SDL2.
 * Translates SDL keyboard events into source-agnostic InputEvents.
 */
class KeyboardSource : public InputSource {
public:
    KeyboardSource() = default;
    ~KeyboardSource() override = default;
    
    InputSourceType getType() const override { return InputSourceType::Keyboard; }
    std::string getName() const override { return "Keyboard"; }
    
    /**
     * Queue an SDL event for processing.
     * Call this from the main event loop when you receive keyboard events.
     */
    void feedEvent(const SDL_Event& event);
    
    /**
     * Poll all queued events.
     * @return Vector of InputEvents from queued SDL events.
     */
    std::vector<InputEvent> poll() override;
    
private:
    std::queue<SDL_Event> m_eventQueue;
    
    // Track modifier states
    bool m_shiftHeld = false;
    bool m_ctrlHeld = false;
    bool m_altHeld = false;
};
