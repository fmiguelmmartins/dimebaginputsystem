// Filipe Martins 01/05/2025
#pragma once
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <SFML/Window/Mouse.hpp>

#include <array>
#include <functional>
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <vector>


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
    EGameAction action; // the enum of actions e.g. Gameplay::Jump or simply Player::Jump
    bool isPressed = {false}; // is the button being pressed?
};


struct MouseState
{
    sf::Vector2i position{0, 0}; // window coords
    sf::Vector2i delta{0, 0}; // per-frame delta (reset in update())
    float wheelDelta = 0.f; // per-frame wheel delta (reset in update())

    [[nodiscard]]
    sf::Vector2f positionF() const
    {
        return {static_cast<float>(position.x), static_cast<float>(position.y)};
    }
};


template <GameActionEnum EGameAction>
class InputMapper
{
private:
    std::unordered_map<sf::Keyboard::Key, EGameAction> m_keyBindings;
    std::unordered_map<sf::Mouse::Button, EGameAction> m_mouseBindings;

public:
    void bindKey(const sf::Keyboard::Key key, const EGameAction gameAction)
    {
        m_keyBindings[key] = gameAction;
    }

    void bindMouseButton(const sf::Mouse::Button mouseButton, const EGameAction gameAction)
    {
        m_mouseBindings[mouseButton] = gameAction;
    }

    [[nodiscard]]
    std::optional<EGameAction> getActionForKey(const sf::Keyboard::Key key) const
    {
        auto it = m_keyBindings.find(key);
        if (it != m_keyBindings.end())
            return it->second;

        return std::nullopt;
    }

    [[nodiscard]]
    std::optional<EGameAction> getActionForMouseButton(const sf::Mouse::Button button) const
    {
        auto it = m_mouseBindings.find(button);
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

    // Function callbacks if I decide to use the subscription method
    using ListenerFn = std::function<void(const Event&)>;

private:
    static constexpr size_t ActionEnumCount = static_cast<size_t>(EGameAction::COUNT);

    // Used to map keys to actions and if the button is being pressed.
    InputMapper<EGameAction> m_inputMapper;

    // For continuous states, e.g., while a button is being pressed (held down) - accelerate. Or, if the button is held down (pressed) - jump higher
    std::array<bool, ActionEnumCount> m_actionStates{};
    std::array<bool, ActionEnumCount> m_previousActionStates{};

    // For Mouse Positions
    MouseState m_mouse{};
    std::vector<ListenerFn> m_listeners;

public:
    // Binding Configuration (Binding Keyboard keys and Mouse buttons to contexts)
    void bindKey(sf::Keyboard::Key key, EGameAction action)
    {
        m_inputMapper.bindKey(key, action);
    }

    void bindMouseButton(sf::Mouse::Button btn, EGameAction action)
    {
        m_inputMapper.bindMouseButton(btn, action);
    }

    // Event Subscription (Optional)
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
    bool isActionPressed(EGameAction a) const
    {
        return m_actionStates[actionIndex(a)];
    }

    [[nodiscard]]
    bool wasActionJustPressed(EGameAction a) const
    {
        const auto i = actionIndex(a);
        return m_actionStates[i] && !m_previousActionStates[i];
    }

    [[nodiscard]]
    bool wasActionJustReleased(EGameAction a) const
    {
        const auto i = actionIndex(a);
        return !m_actionStates[i] && m_previousActionStates[i];
    }

    // Mouse queries
    [[nodiscard]]
    const MouseState& mouse() const
    {
        return m_mouse;
    }

    // Call once per frame (end of update) Goes in the game loop
    void update()
    {
        m_previousActionStates = m_actionStates;
        m_mouse.delta = {0, 0};
        m_mouse.wheelDelta = 0.f;
    }

    void process_event(const sf::Event& event)
    {
        // Keyboard
        if (const auto* keyPressedEvent = event.getIf<sf::Event::KeyPressed>())
        {
            if (const auto action = m_inputMapper.getActionForKey(keyPressedEvent->code))
                dispatch(*action, true);
        }
        else if (const auto* keyReleasedEvent = event.getIf<sf::Event::KeyReleased>())
        {
            if (const auto action = m_inputMapper.getActionForKey(keyReleasedEvent->code))
                dispatch(*action, false);
        }
        // Mouse buttons
        else if (const auto* mouseButtonPressedEvent = event.getIf<sf::Event::MouseButtonPressed>())
        {
            if (const auto action = m_inputMapper.getActionForMouseButton(mouseButtonPressedEvent->button))
                dispatch(*action, true);
        }
        else if (const auto* mouseButtonReleasedEvent = event.getIf<sf::Event::MouseButtonReleased>())
        {
            if (const auto action = m_inputMapper.getActionForMouseButton(mouseButtonReleasedEvent->button))
                dispatch(*action, false);
        }
        // Mouse move — ABSOLUTE position (resolution-dependent, clamps at window edge).
        // Use this for UI / cursor / hover.
        else if (const auto* mouseMovedEvent = event.getIf<sf::Event::MouseMoved>())
        {
            m_mouse.position = {mouseMovedEvent->position.x, mouseMovedEvent->position.y};
        }
        // Mouse move RAW — relative motion (resolution-independent, no edge clamping).
        // Use this for camera look / velocity-based input.
        else if (const auto* mouseMovedRawEvent = event.getIf<sf::Event::MouseMovedRaw>())
        {
            m_mouse.delta += {mouseMovedRawEvent->delta.x, mouseMovedRawEvent->delta.y};
        }
    }

private:
    static constexpr size_t actionIndex(EGameAction a)
    {
        return static_cast<size_t>(a);
    }

    void dispatch(EGameAction action, bool pressed)
    {
        const size_t idx = actionIndex(action);
        if (m_actionStates[idx] == pressed) return;
        m_actionStates[idx] = pressed;

        const Event e{action, pressed};
        for (auto& fn : m_listeners)
            fn(e);
    }
};
}
