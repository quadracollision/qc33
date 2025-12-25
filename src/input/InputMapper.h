#pragma once

#include "Action.h"
#include "InputEvent.h"
#include <unordered_map>
#include <vector>
#include <functional>

/**
 * Maps input events to actions.
 * Maintains a binding table from InputBinding -> Action.
 * Supports default bindings and runtime remapping.
 */
class InputMapper {
public:
    // Callback for special mappings that need logic (e.g., key -> value)
    using ValueMapper = std::function<int(const InputEvent&)>;
    
    InputMapper();
    
    /**
     * Set up default keyboard bindings.
     */
    void setupDefaultBindings();
    
    /**
     * Map an input event to an action.
     * @param event The input event to map.
     * @return ActionEvent with the mapped action, or Action::None if no mapping.
     */
    ActionEvent map(const InputEvent& event) const;
    
    /**
     * Bind an input to an action.
     * @param binding The input binding to map from.
     * @param action The action to map to.
     * @param valueMapper Optional function to compute the action value from the event.
     */
    void bind(const InputBinding& binding, Action action, ValueMapper valueMapper = nullptr);
    
    /**
     * Bind a keyboard key to an action (convenience method).
     */
    void bindKey(int sdlKeycode, Action action, ValueMapper valueMapper = nullptr);
    void bindKey(int sdlKeycode, bool shift, Action action, ValueMapper valueMapper = nullptr);
    
    /**
     * Clear all bindings.
     */
    void clearBindings();
    
    /**
     * Remove all bindings that map to a specific action.
     * Used when rebinding keys to prevent old keys from still triggering the action.
     */
    void unbindAction(Action action);
    
    // TODO: Add save/load bindings to/from JSON

private:
    struct BindingEntry {
        Action action = Action::None;
        ValueMapper valueMapper = nullptr;
    };
    
    std::unordered_map<InputBinding, BindingEntry> m_bindings;
};
