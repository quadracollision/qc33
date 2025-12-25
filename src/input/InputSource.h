#pragma once

#include "InputEvent.h"
#include <vector>
#include <string>

/**
 * Abstract base class for input sources.
 * Implement this to add support for new input types (MIDI, gamepad, etc.).
 */
class InputSource {
public:
    virtual ~InputSource() = default;
    
    /**
     * Get the type of this input source.
     */
    virtual InputSourceType getType() const = 0;
    
    /**
     * Get a human-readable name for this input source.
     */
    virtual std::string getName() const = 0;
    
    /**
     * Poll for pending input events.
     * Called every frame by InputManager.
     * @return Vector of input events since last poll.
     */
    virtual std::vector<InputEvent> poll() = 0;
    
    /**
     * Initialize the input source.
     * @return true if initialization succeeded.
     */
    virtual bool init() { return true; }
    
    /**
     * Shutdown the input source and release resources.
     */
    virtual void shutdown() {}
};
