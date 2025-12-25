#include "KeyboardSource.h"

void KeyboardSource::feedEvent(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
        m_eventQueue.push(event);
    }
}

std::vector<InputEvent> KeyboardSource::poll() {
    std::vector<InputEvent> events;
    
    while (!m_eventQueue.empty()) {
        const SDL_Event& sdlEvent = m_eventQueue.front();
        
        InputEvent ev;
        ev.source = InputSourceType::Keyboard;
        ev.code = sdlEvent.key.keysym.sym;
        
        if (sdlEvent.type == SDL_KEYDOWN) {
            ev.state = sdlEvent.key.repeat ? InputState::Repeat : InputState::Pressed;
        } else {
            ev.state = InputState::Released;
        }
        
        // Update modifier states
        SDL_Keycode key = sdlEvent.key.keysym.sym;
        if (key == SDLK_LSHIFT || key == SDLK_RSHIFT) {
            m_shiftHeld = (sdlEvent.type == SDL_KEYDOWN);
        }
        if (key == SDLK_LCTRL || key == SDLK_RCTRL) {
            m_ctrlHeld = (sdlEvent.type == SDL_KEYDOWN);
        }
        if (key == SDLK_LALT || key == SDLK_RALT) {
            m_altHeld = (sdlEvent.type == SDL_KEYDOWN);
        }
        
        // Set modifier flags on the event
        ev.shift = m_shiftHeld;
        ev.ctrl = m_ctrlHeld;
        ev.alt = m_altHeld;
        
        events.push_back(ev);
        m_eventQueue.pop();
    }
    
    return events;
}
