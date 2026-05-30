// Filipe Martins 01/05/2025
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <functional>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <vector>
#include "MathVector.h"

namespace dimebag
{
/*****************************************
 * Concept for the GameActionEnum Template
 * ***************************************/
template <typename T>
concept GameActionEnum = std::is_enum_v<T> && requires
{
    T::COUNT;
};


/**********************************************
 * Struct Setup & Input Mapper for key binding
 * ********************************************/
template <GameActionEnum EGameAction>
struct InputEvent
{
    EGameAction action;
    bool isPressed;
};


struct MouseState
{
    // Window coordinates.
    v2 position{};

    // Per-frame relative motion.
    v2 delta{};

    // Per-frame wheel motion.
    // y = vertical wheel, x = horizontal wheel / trackpad.
    v2 wheel{};

    [[nodiscard]]
    v2 positionF() const
    {
        return position;
    }
};


template <GameActionEnum EGameAction>
class InputMapper
{
private:
    // For gameplay controls we use Scancode where physical key position, independent of keyboard layout.
    std::unordered_map<SDL_Scancode, EGameAction> m_keyBindings;

    // SDL mouse button constants are Uint8: SDL_BUTTON_LEFT, etc.
    std::unordered_map<Uint8, EGameAction> m_mouseBindings;

public:
    void bindKey(const SDL_Scancode key, const EGameAction gameAction)
    {
        m_keyBindings[key] = gameAction;
    }

    void bindMouseButton(const Uint8 mouseButton, const EGameAction gameAction)
    {
        m_mouseBindings[mouseButton] = gameAction;
    }

    [[nodiscard]]
    std::optional<EGameAction> getActionForKey(const SDL_Scancode key) const
    {
        const auto it = m_keyBindings.find(key);
        if (it != m_keyBindings.end())
            return it->second;

        return std::nullopt;
    }

    [[nodiscard]]
    std::optional<EGameAction> getActionForMouseButton(const Uint8 button) const
    {
        const auto it = m_mouseBindings.find(button);
        if (it != m_mouseBindings.end())
            return it->second;

        return std::nullopt;
    }
};

/*****************************************
 * The Input System
 * ***************************************/
template <GameActionEnum EGameAction>
class InputSystem
{
public:
    using Event = InputEvent<EGameAction>;
    using ListenerFn = std::function<void(const Event&)>;

private:
    static constexpr size_t ActionEnumCount = static_cast<size_t>(EGameAction::COUNT);

    InputMapper<EGameAction> m_inputMapper;

    std::array<bool, ActionEnumCount> m_actionStates{};
    std::array<bool, ActionEnumCount> m_previousActionStates{};

    MouseState m_mouse{};
    std::vector<ListenerFn> m_listeners;

public:
    // Binding configuration
    void bindKey(const SDL_Scancode key, const EGameAction action)
    {
        m_inputMapper.bindKey(key, action);
    }

    void bindMouseButton(const Uint8 button, const EGameAction action)
    {
        m_inputMapper.bindMouseButton(button, action);
    }

    // Event subscription, optional
    void subscribe(ListenerFn fn)
    {
        m_listeners.push_back(std::move(fn));
    }

    void clearSubscriptions()
    {
        m_listeners.clear();
    }

    // Polling queries
    [[nodiscard]]
    bool isActionPressed(const EGameAction action) const
    {
        return m_actionStates[actionIndex(action)];
    }

    [[nodiscard]]
    bool wasActionJustPressed(const EGameAction action) const
    {
        const auto i = actionIndex(action);
        return m_actionStates[i] && !m_previousActionStates[i];
    }

    [[nodiscard]]
    bool wasActionJustReleased(const EGameAction action) const
    {
        const auto i = actionIndex(action);
        return !m_actionStates[i] && m_previousActionStates[i];
    }

    // Mouse queries
    [[nodiscard]]
    const MouseState& mouse() const
    {
        return m_mouse;
    }

    // Call once per frame, after game logic has queried input.
    void update()
    {
        m_previousActionStates = m_actionStates;
        m_mouse.delta = {};
        m_mouse.wheel = {};
    }

    // Keep the same naming style as your SFML version.
    void process_event(const SDL_Event& event)
    {
        switch (event.type)
        {
            case SDL_EVENT_KEY_DOWN: // Key Pressed
            {
                // Ignore OS key-repeat events. dispatch() also prevents duplicate
                // callbacks, but this makes the intent explicit.
                if (event.key.repeat)
                    break;

                if (const auto action = m_inputMapper.getActionForKey(event.key.scancode))
                    dispatch(*action, true);

                break;
            }
            case SDL_EVENT_KEY_UP: // Key Released
            {
                if (const auto action = m_inputMapper.getActionForKey(event.key.scancode))
                    dispatch(*action, false);
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            {
                if (const auto action = m_inputMapper.getActionForMouseButton(event.button.button))
                    dispatch(*action, true);
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_UP:
            {
                if (const auto action = m_inputMapper.getActionForMouseButton(event.button.button))
                    dispatch(*action, false);
                break;
            }
            case SDL_EVENT_MOUSE_MOTION:
            {
                // Absolute window-space mouse position.
                m_mouse.position = {event.motion.x, event.motion.y};

                // Relative movement since the previous mouse motion event.
                // In normal mouse mode this is still relative event motion.
                // In relative mouse mode it is the camera-look style input we may want
                m_mouse.delta.x += event.motion.xrel;
                m_mouse.delta.y += event.motion.yrel;
                break;
            }
            case SDL_EVENT_MOUSE_WHEEL:
            {
                m_mouse.wheel.x += event.wheel.x;
                m_mouse.wheel.y += event.wheel.y;

                // Keep the wheel event's cursor position in sync too.
                m_mouse.position = {event.wheel.mouse_x, event.wheel.mouse_y};
                break;
            }
            default: break;
        }
    }

    // Optional convenience helper for FPS. Display/Window class can also own this.
    static bool setRelativeMouseMode(SDL_Window* window, const bool enabled)
    {
        return SDL_SetWindowRelativeMouseMode(window, enabled);
    }

private:
    static constexpr size_t actionIndex(const EGameAction action)
    {
        return static_cast<size_t>(action);
    }

    void dispatch(const EGameAction action, const bool pressed)
    {
        const size_t idx = actionIndex(action);

        if (m_actionStates[idx] == pressed)
            return;

        m_actionStates[idx] = pressed;

        const Event e{action, pressed};
        for (auto& fn : m_listeners)
            fn(e);
    }
};
}
