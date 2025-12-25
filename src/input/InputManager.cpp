#include "InputManager.h"

InputManager::InputManager() = default;

InputManager::~InputManager() {
    shutdown();
}

bool InputManager::init() {
    m_keyboard = std::make_unique<KeyboardSource>();
    if (!m_keyboard->init()) {
        return false;
    }
    return true;
}

void InputManager::shutdown() {
    if (m_keyboard) {
        m_keyboard->shutdown();
        m_keyboard.reset();
    }
    for (auto& source : m_customSources) {
        source->shutdown();
    }
    m_customSources.clear();
}

void InputManager::feedSDLEvent(const SDL_Event& event) {
    // Route keyboard events to keyboard source
    if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
        if (m_keyboard) {
            m_keyboard->feedEvent(event);
        }
    }
    // Future: route other event types to appropriate sources
}

std::vector<ActionEvent> InputManager::poll() {
    std::vector<ActionEvent> actions;
    
    // Poll keyboard source
    if (m_keyboard) {
        auto events = m_keyboard->poll();
        for (const auto& ev : events) {
            ActionEvent action = m_mapper.map(ev);
            if (action.isValid()) {
                actions.push_back(action);
            }
        }
    }
    
    // Poll custom sources
    for (auto& source : m_customSources) {
        auto events = source->poll();
        for (const auto& ev : events) {
            ActionEvent action = m_mapper.map(ev);
            if (action.isValid()) {
                actions.push_back(action);
            }
        }
    }
    
    return actions;
}

void InputManager::addSource(std::unique_ptr<InputSource> source) {
    if (source && source->init()) {
        m_customSources.push_back(std::move(source));
    }
}
