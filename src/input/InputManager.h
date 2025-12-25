#pragma once

#include "Action.h"
#include "InputSource.h"
#include "InputMapper.h"
#include "KeyboardSource.h"
#include <vector>
#include <memory>

/**
 * Central input manager that coordinates all input sources.
 * Polls each source, routes events through the mapper, and returns actions.
 */
class InputManager {
public:
    InputManager();
    ~InputManager();
    
    /**
     * Initialize the input manager.
     * Creates default input sources (keyboard).
     */
    bool init();
    
    /**
     * Shutdown and release resources.
     */
    void shutdown();
    
    /**
     * Feed an SDL event to the appropriate input source.
     * Call this from the main SDL event loop.
     */
    void feedSDLEvent(const SDL_Event& event);
    
    /**
     * Poll all input sources and map to actions.
     * @return Vector of action events since last poll.
     */
    std::vector<ActionEvent> poll();
    
    /**
     * Get the input mapper for binding configuration.
     */
    InputMapper& getMapper() { return m_mapper; }
    const InputMapper& getMapper() const { return m_mapper; }
    
    /**
     * Register a custom input source.
     */
    void addSource(std::unique_ptr<InputSource> source);
    
private:
    InputMapper m_mapper;
    std::unique_ptr<KeyboardSource> m_keyboard;
    std::vector<std::unique_ptr<InputSource>> m_customSources;
};
