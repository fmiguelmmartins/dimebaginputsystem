# InputSystem SDL3 — Reference & Usage Guide

A reusable, action-agnostic input handling system for the engine. It maps SDL3 physical input — keyboard scancodes, mouse buttons, mouse motion, and mouse wheel events — to abstract game actions defined per project.

The system exposes two independent APIs:

1. **Polling** — frame-based queries such as `isActionPressed(...)`
2. **Subscription** — event-driven callbacks fired on action transitions

The system is templated on a project-defined action enum satisfying the `engine::GameActionEnum` concept. The engine ships no built-in `GameAction`; each game defines its own.

---

## Table of Contents

1. [Mental Model](#1-mental-model)
2. [Project Setup: Defining Your Action Enum](#2-project-setup-defining-your-action-enum)
3. [Quick Start](#3-quick-start)
4. [Game Loop Integration](#4-game-loop-integration)
5. [SDL3 Event Model](#5-sdl3-event-model)
6. [The Polling API](#6-the-polling-api)
7. [The Subscription API](#7-the-subscription-api)
8. [Mixing Both APIs](#8-mixing-both-apis)
9. [Class-Owned Input](#9-class-owned-input)
10. [Combos & Modifier Keys](#10-combos--modifier-keys)
11. [Multiple Action Enums](#11-multiple-action-enums)
12. [Mouse Input](#12-mouse-input)
13. [Adding New Actions](#13-adding-new-actions)
14. [Common Patterns Cookbook](#14-common-patterns-cookbook)
15. [Gotchas & Things to Remember](#15-gotchas--things-to-remember)
16. [Internal Architecture](#16-internal-architecture)
17. [API Reference](#17-api-reference)

---

## 1. Mental Model

The system has three layers:

```text
Physical SDL3 Input (SDL_SCANCODE_W / SDL_BUTTON_LEFT)
        ↓                                ← InputMapper translates here
Abstract Action (game::Action::MoveUp / Shoot)
        ↓                                ← InputSystem stores & dispatches here
Game Code (player.move(...), weapon.fire(), camera.look(...))
```

The point of the indirection is that gameplay code talks in terms of actions:

```cpp
game::Action::Shoot
game::Action::MoveForward
game::Action::Jump
```

not raw SDL constants like:

```cpp
SDL_SCANCODE_SPACE
SDL_BUTTON_LEFT
```

That means you can remap controls without rewriting gameplay code.

Once an SDL event is resolved into an action, the system does two things:

1. Updates an internal state array, consumed by the polling API.
2. Fires every subscribed listener, consumed by the subscription API.

These paths are independent. You can poll an action, subscribe to it, or do both.

### A Note on the Template

The `InputSystem` is a class template parameterized on your action enum:

```cpp
template <GameActionEnum EGameAction>
class InputSystem { ... };
```

`GameActionEnum` requires:

```cpp
template <typename T>
concept GameActionEnum = std::is_enum_v<T> && requires
{
    T::COUNT;
};
```

So your action type must be an enum and must contain a `COUNT` member.

---

## 2. Project Setup: Defining Your Action Enum

Every project using this input system defines its own action enum:

```cpp
// game/input/actions.h
#pragma once

#include "engine/input/InputSystemSDL3.h"
#include <cstdint>

namespace game
{

enum class Action : std::uint8_t
{
    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    Jump,
    Shoot,
    Reload,
    Exit,

    // Must be last. Used to size the input state arrays.
    COUNT
};

using Input = engine::InputSystem<Action>;

} // namespace game
```

### Rules for the Action Enum

1. Prefer `enum class`, not plain `enum`.
2. `COUNT` must exist.
3. `COUNT` must be the final entry.
4. Use `std::uint8_t` unless you genuinely need more than 255 real actions.

The concept can check that `COUNT` exists, but it cannot prove that `COUNT` is last. That part is your responsibility.

---

## 3. Quick Start

```cpp
#include "engine/input/InputSystemSDL3.h"
#include "game/input/actions.h"

game::Input input;

// Keyboard bindings.
// Use SDL_Scancode for gameplay controls.
input.bindKey(SDL_SCANCODE_W,      game::Action::MoveUp);
input.bindKey(SDL_SCANCODE_S,      game::Action::MoveDown);
input.bindKey(SDL_SCANCODE_A,      game::Action::MoveLeft);
input.bindKey(SDL_SCANCODE_D,      game::Action::MoveRight);
input.bindKey(SDL_SCANCODE_SPACE,  game::Action::Jump);
input.bindKey(SDL_SCANCODE_R,      game::Action::Reload);
input.bindKey(SDL_SCANCODE_ESCAPE, game::Action::Exit);

// Mouse bindings.
input.bindMouseButton(SDL_BUTTON_LEFT, game::Action::Shoot);
```

Basic SDL3 loop:

```cpp
bool running = true;

while (running)
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
            running = false;

        input.process_event(event);
    }

    if (input.isActionPressed(game::Action::MoveUp))
        player.y -= speed * dt;

    if (input.wasActionJustPressed(game::Action::Shoot))
        weapon.fire();

    input.update(); // Always last.
}
```

That is the core usage pattern: pump SDL events into the input system, read input during game logic, then call `input.update()` at the end of the frame.

---

## 4. Game Loop Integration

The call order matters. Edge queries such as `wasActionJustPressed(...)` and `wasActionJustReleased(...)` depend on comparing the current frame state with the previous frame state.

### Correct Pattern

```cpp
bool running = true;

game::Input input;
// ... bindings ...

while (running)
{
    // Phase 1: SDL event pump.
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
        {
            running = false;
            continue;
        }

        input.process_event(event);
    }

    // Phase 2: Game logic.
    updateGame(input, deltaTime);

    // Phase 3: Render.
    renderFrame();

    // Phase 4: End-of-frame input snapshot.
    input.update();
}
```

### Why `input.update()` Must Be Last

`update()` does this:

```cpp
m_previousActionStates = m_actionStates;
m_mouse.delta = {};
m_mouse.wheel = {};
```

The edge-detection logic is:

| Query | True when |
|---|---|
| `wasActionJustPressed(action)` | current is `true`, previous was `false` |
| `wasActionJustReleased(action)` | current is `false`, previous was `true` |

If you call `update()` before your gameplay code reads input, current and previous become equal too early. Your edge queries will not behave correctly.

---

## 5. SDL3 Event Model

SDL3 uses a single `SDL_Event` union. You inspect `event.type`, then read the matching sub-struct.

This input system handles:

```cpp
SDL_EVENT_KEY_DOWN
SDL_EVENT_KEY_UP
SDL_EVENT_MOUSE_BUTTON_DOWN
SDL_EVENT_MOUSE_BUTTON_UP
SDL_EVENT_MOUSE_MOTION
SDL_EVENT_MOUSE_WHEEL
```

The core event processing shape is:

```cpp
void process_event(const SDL_Event& event)
{
    switch (event.type)
    {
        case SDL_EVENT_KEY_DOWN:
            // event.key.scancode
            break;

        case SDL_EVENT_KEY_UP:
            // event.key.scancode
            break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            // event.button.button
            break;

        case SDL_EVENT_MOUSE_MOTION:
            // event.motion.x, y, xrel, yrel
            break;

        case SDL_EVENT_MOUSE_WHEEL:
            // event.wheel.x, y, mouse_x, mouse_y
            break;

        default:
            break;
    }
}
```

### `SDL_Scancode` vs `SDL_Keycode`

For gameplay controls, this input system uses `SDL_Scancode`.

A scancode represents a physical key position. That is usually what you want for movement keys like WASD. For example, `SDL_SCANCODE_W` means the physical key where W is on a US/QWERTY layout.

A keycode represents the interpreted character or symbol after keyboard layout rules. That is useful for text input and UI shortcuts where the actual character matters.

Rule of thumb:

| Use case | Prefer |
|---|---|
| Gameplay movement | `SDL_Scancode` |
| Physical controls | `SDL_Scancode` |
| Text input | SDL text input APIs |
| Character-based shortcuts | `SDL_Keycode` may be more appropriate |

This system is aimed at gameplay, so it binds keys by `SDL_Scancode`.

---

## 6. The Polling API

Use polling when code already runs every frame and needs to ask "what is the state right now?"

```cpp
bool isActionPressed(Action action) const;
bool wasActionJustPressed(Action action) const;
bool wasActionJustReleased(Action action) const;
```

### Visual Timeline

Imagine the player holds `Shoot` for four frames:

```text
Frame:                   1     2     3     4     5     6
Physical input:         DOWN  HELD  HELD  HELD  UP    ---

isActionPressed:        true  true  true  true  false false
wasActionJustPressed:   true  false false false false false
wasActionJustReleased:  false false false false true  false
```

### Continuous Movement

```cpp
void Player::update(const game::Input& input, float dt)
{
    using game::Action;

    vec2f velocity{0.f, 0.f};

    if (input.isActionPressed(Action::MoveUp))    velocity.y -= 1.f;
    if (input.isActionPressed(Action::MoveDown))  velocity.y += 1.f;
    if (input.isActionPressed(Action::MoveLeft))  velocity.x -= 1.f;
    if (input.isActionPressed(Action::MoveRight)) velocity.x += 1.f;

    if (velocity.x != 0.f || velocity.y != 0.f)
        velocity = normalize(velocity);

    position += velocity * speed * dt;
}
```

### One-Shot Actions

```cpp
void Weapon::update(const game::Input& input)
{
    if (input.wasActionJustPressed(game::Action::Reload))
        startReload();
}
```

### Toggles

```cpp
void DebugRenderer::update(const game::Input& input)
{
    if (input.wasActionJustPressed(game::Action::ToggleWireframe))
        m_wireframe = !m_wireframe;
}
```

---

## 7. The Subscription API

Use subscriptions when something wants to react to an input transition but does not naturally poll every frame.

Examples:

- Play a sound on shoot
- Toggle a debug console
- Send a UI notification
- Trigger an achievement
- Log input events

### Callback Signature

```cpp
using Event = InputEvent<EGameAction>;
using ListenerFn = std::function<void(const Event&)>;
```

The event contains:

```cpp
template <GameActionEnum EGameAction>
struct InputEvent
{
    EGameAction action;
    bool isPressed;
};
```

`isPressed == true` means press/down.  
`isPressed == false` means release/up.

### Subscribing

```cpp
input.subscribe([&audio](const game::Input::Event& e)
{
    if (e.action == game::Action::Shoot && e.isPressed)
        audio.playSound("gunshot.wav");
});
```

Listeners fire synchronously during `input.process_event(event)`, which normally means they fire inside your `SDL_PollEvent` loop.

Keep listeners fast. Do not do expensive work inside them. Queue work if needed.

---

## 8. Mixing Both APIs

Polling and subscription are independent. The same action can be consumed through both.

### Charged Shot Example

```cpp
input.subscribe([&audio](const game::Input::Event& e)
{
    if (e.action == game::Action::Shoot && e.isPressed)
        audio.playSound("charge_start.wav");
});

class Weapon
{
    bool  m_charging = false;
    float m_chargeTime = 0.f;

public:
    void update(const game::Input& input, float dt)
    {
        using game::Action;

        if (input.wasActionJustPressed(Action::Shoot))
        {
            m_charging = true;
            m_chargeTime = 0.f;
        }

        if (m_charging && input.isActionPressed(Action::Shoot))
            m_chargeTime += dt;

        if (input.wasActionJustReleased(Action::Shoot) && m_charging)
        {
            fireChargedShot(m_chargeTime);
            m_charging = false;
        }
    }
};
```

What happens:

1. SDL receives `SDL_EVENT_MOUSE_BUTTON_DOWN`.
2. `process_event` maps `SDL_BUTTON_LEFT` to `game::Action::Shoot`.
3. `dispatch(Shoot, true)` updates internal state and notifies listeners.
4. Audio reacts immediately.
5. Gameplay reads the updated state during its normal update.

---

## 9. Class-Owned Input

A useful pattern is to let classes register their own input callbacks for discrete actions and use polling for continuous state.

```cpp
class Player
{
public:
    void registerInput(game::Input& input)
    {
        input.subscribe([this](const game::Input::Event& e)
        {
            if (!e.isPressed)
                return;

            switch (e.action)
            {
                case game::Action::Shoot:
                    fireWeapon();
                    break;

                case game::Action::Reload:
                    startReload();
                    break;

                default:
                    break;
            }
        });
    }

    void update(const game::Input& input, float dt)
    {
        vec2f velocity{0.f, 0.f};

        if (input.isActionPressed(game::Action::MoveUp))    velocity.y -= 1.f;
        if (input.isActionPressed(game::Action::MoveDown))  velocity.y += 1.f;
        if (input.isActionPressed(game::Action::MoveLeft))  velocity.x -= 1.f;
        if (input.isActionPressed(game::Action::MoveRight)) velocity.x += 1.f;

        position += normalizeOrZero(velocity) * speed * dt;
    }

private:
    void fireWeapon();
    void startReload();

    vec2f position{};
    float speed = 200.f;
};
```

### The Captured `this` Problem

This is dangerous if the object can die before the `InputSystem`:

```cpp
input.subscribe([this](const game::Input::Event& e)
{
    // Uses this.
});
```

If the object is destroyed and the listener remains registered, the next input event calls through a dangling pointer.

Safe approaches:

| Lifetime situation | Recommended solution |
|---|---|
| Object lives as long as input system | Simple capture is fine |
| Scene-level objects | Call `input.clearSubscriptions()` when changing scene |
| Dynamic objects | Extend `subscribe()` to return a handle and add `unsubscribe(handle)` |

---

## 10. Combos & Modifier Keys

Do not put combo logic inside the low-level input mapper. Keep the mapper simple: physical input maps to one action.

### Modifier + Key

Bind the modifier as its own action:

```cpp
enum class Action : std::uint8_t
{
    MoveForward,
    RunModifier,
    COUNT
};

input.bindKey(SDL_SCANCODE_W,      game::Action::MoveForward);
input.bindKey(SDL_SCANCODE_LSHIFT, game::Action::RunModifier);
```

Then combine actions at the gameplay query site:

```cpp
void Player::update(const game::Input& input, float dt)
{
    if (input.isActionPressed(game::Action::MoveForward))
    {
        const bool running = input.isActionPressed(game::Action::RunModifier);
        const float speed = running ? m_runSpeed : m_walkSpeed;

        position.y -= speed * dt;
    }
}
```

### Reusable Chord Helper

```cpp
template <engine::GameActionEnum T>
bool isChordPressed(const engine::InputSystem<T>& input,
                    std::initializer_list<T> actions)
{
    for (T action : actions)
    {
        if (!input.isActionPressed(action))
            return false;
    }

    return true;
}
```

Usage:

```cpp
if (isChordPressed(input, {game::Action::MoveForward,
                           game::Action::RunModifier}))
{
    runForward();
}
```

### Timed Combos

For fighting-game-style sequences, build a separate combo detector on top of the input system. It can subscribe to press events, store `(action, timestamp)` pairs in a short buffer, and compare the buffer against known patterns.

Do not make the base input system responsible for that.

---

## 11. Multiple Action Enums

Because `InputSystem` is templated on one action enum, you have two clean options.

### Option A: One InputSystem Per Enum

```cpp
engine::InputSystem<GameplayAction> gameplayInput;
engine::InputSystem<CameraAction>   cameraInput;

gameplayInput.bindKey(SDL_SCANCODE_W, GameplayAction::MoveForward);
cameraInput.bindKey(SDL_SCANCODE_Q,   CameraAction::RotateLeft);

SDL_Event event;

while (SDL_PollEvent(&event))
{
    gameplayInput.process_event(event);
    cameraInput.process_event(event);
}

player.update(gameplayInput, dt);
camera.update(cameraInput, dt);

gameplayInput.update();
cameraInput.update();
```

Pros:

- Strong type separation
- Gameplay actions cannot accidentally be passed to camera input
- Good for genuinely separate subsystems

Cons:

- Every SDL event is processed by every input system
- Shared physical keys can fire in multiple systems
- You must remember one `update()` call per system

### Option B: One Unified Enum

```cpp
enum class Action : std::uint8_t
{
    // Gameplay
    MoveUp,
    MoveDown,
    Shoot,

    // Camera
    CameraYawLeft,
    CameraYawRight,

    // UI
    MenuUp,
    MenuDown,
    Select,

    COUNT
};
```

Pros:

- One input system
- One binding table
- One `update()` call
- Simpler to reason about

Cons:

- No compiler-enforced subsystem separation
- The enum can grow large

Start with one unified enum unless you have a strong reason to split it.

---

## 12. Mouse Input

Mouse state is available through:

```cpp
const engine::MouseState& mouse() const;
```

The SDL3 version uses small engine-owned vector types rather than SDL or SFML vector classes:

```cpp
struct v2f
{
    float x = 0.f;
    float y = 0.f;
};

struct MouseState
{
    v2f position{}; // absolute window coordinates
    v2f delta{};    // relative movement this frame
    v2f wheel{};    // wheel movement this frame
};
```

### Absolute Mouse Position

Use `mouse.position` for UI, cursor, hover checks, picking, and editor tools:

```cpp
const auto& m = input.mouse();

if (button.bounds.contains(m.position.x, m.position.y))
    button.setHovered(true);
```

SDL3 mouse motion events provide absolute window-space coordinates through:

```cpp
event.motion.x
event.motion.y
```

### Relative Mouse Motion

Use `mouse.delta` for camera look or mouse velocity:

```cpp
void Camera::update(const game::Input& input, float dt)
{
    const auto& m = input.mouse();

    yaw   += m.delta.x * sensitivity;
    pitch += m.delta.y * sensitivity;

    pitch = std::clamp(pitch, -89.f, 89.f);
}
```

The input system accumulates:

```cpp
event.motion.xrel
event.motion.yrel
```

into `m_mouse.delta` during the frame.

### Relative Mouse Mode

For FPS-camera-style mouse look, enable SDL relative mouse mode:

```cpp
engine::InputSystem<game::Action>::setRelativeMouseMode(window, true);
```

or call SDL directly:

```cpp
SDL_SetWindowRelativeMouseMode(window, true);
```

Relative mouse mode is usually what you want for camera look because the cursor no longer hits the edge of the window.

### Mouse Wheel

SDL3 exposes horizontal and vertical wheel movement. This input system stores both:

```cpp
const auto& m = input.mouse();

if (m.wheel.y != 0.f)
    camera.zoom(-m.wheel.y);

if (m.wheel.x != 0.f)
    scrollHorizontally(m.wheel.x);
```

`wheel.y` is the usual vertical scroll wheel.  
`wheel.x` is horizontal wheel or trackpad motion.

### Mouse Buttons Go Through the Action System

```cpp
input.bindMouseButton(SDL_BUTTON_LEFT, game::Action::Shoot);
input.bindMouseButton(SDL_BUTTON_RIGHT, game::Action::Aim);

if (input.wasActionJustPressed(game::Action::Shoot))
    weapon.fire();
```

Avoid querying SDL mouse button state directly in gameplay code. That bypasses the action mapping layer and makes rebinding harder.

---

## 13. Adding New Actions

### Step 1: Add the enum value

```cpp
enum class Action : std::uint8_t
{
    MoveUp,
    MoveDown,
    Dash,

    COUNT
};
```

`COUNT` must remain last.

### Step 2: Bind a physical input

```cpp
input.bindKey(SDL_SCANCODE_LSHIFT, game::Action::Dash);
```

### Step 3: Use it

```cpp
if (input.wasActionJustPressed(game::Action::Dash))
    player.dash();
```

No registration step is needed. The state array size is determined from `Action::COUNT`.

---

## 14. Common Patterns Cookbook

### Double-Tap Detection

```cpp
class DoubleTapDetector
{
    float m_lastPressTime = -1.f;
    static constexpr float WINDOW = 0.3f;

public:
    bool check(const game::Input& input,
               game::Action action,
               float currentTime)
    {
        if (!input.wasActionJustPressed(action))
            return false;

        const bool doubleTap = (currentTime - m_lastPressTime) < WINDOW;
        m_lastPressTime = currentTime;

        return doubleTap;
    }
};
```

### Hold-To-Confirm

```cpp
class HoldConfirm
{
    float m_heldFor = 0.f;
    static constexpr float REQUIRED = 1.5f;

public:
    bool update(const game::Input& input,
                game::Action action,
                float dt)
    {
        if (input.isActionPressed(action))
        {
            m_heldFor += dt;

            if (m_heldFor >= REQUIRED)
            {
                m_heldFor = 0.f;
                return true;
            }
        }
        else
        {
            m_heldFor = 0.f;
        }

        return false;
    }
};
```

Usage:

```cpp
if (holdConfirm.update(input, game::Action::Interact, dt))
    door.open();
```

### Ctrl + S Style Chord

```cpp
const bool ctrlHeld = input.isActionPressed(game::Action::ModifierCtrl);

if (ctrlHeld && input.wasActionJustPressed(game::Action::QuickSave))
    saveGame();
```

### Generic Helper Across Projects

```cpp
template <engine::GameActionEnum T>
bool isAnyOf(const engine::InputSystem<T>& input,
             std::initializer_list<T> actions)
{
    for (T action : actions)
    {
        if (input.isActionPressed(action))
            return true;
    }

    return false;
}
```

Usage:

```cpp
if (isAnyOf(input, {game::Action::MoveUp,
                    game::Action::MoveDown,
                    game::Action::MoveLeft,
                    game::Action::MoveRight}))
{
    player.startWalkAnimation();
}
```

### Disable All Input Temporarily

Simple option: gate the gameplay systems:

```cpp
if (!inCutscene)
    player.update(input, dt);
```

For subscriptions, clear and re-register:

```cpp
input.clearSubscriptions();
// Re-register scene listeners when input should become active again.
```

If this becomes common, add an `m_enabled` flag to `InputSystem` and early-out from `process_event(...)`.

### Runtime Rebinding

Calling `bindKey(...)` again with the same physical key replaces that key's action:

```cpp
input.bindKey(SDL_SCANCODE_UP, game::Action::MoveUp);
```

This does not automatically remove old bindings that point to the same action. If both `SDL_SCANCODE_W` and `SDL_SCANCODE_UP` are bound to `MoveUp`, both will trigger it.

If you need true rebinding, add unbind helpers:

```cpp
void unbindKey(SDL_Scancode key);
void unbindMouseButton(Uint8 button);
void clearBindingsForAction(EGameAction action);
```

---

## 15. Gotchas & Things to Remember

### `input.update()` Must Be Last

Call it after all gameplay code has read input.

Good:

```cpp
processEvents();
updateGame(input, dt);
render();
input.update();
```

Bad:

```cpp
processEvents();
input.update();
updateGame(input, dt); // edge queries are now broken
render();
```

### SDL Key Repeat

SDL key-down events can be repeated by the OS. SDL exposes this through:

```cpp
event.key.repeat
```

The input system ignores repeated key-down events:

```cpp
if (event.key.repeat)
    break;
```

`dispatch(...)` also deduplicates state changes:

```cpp
if (m_actionStates[idx] == pressed)
    return;
```

So repeated key events should not spam your listeners.

### Listeners Fire During the SDL Event Loop

Listeners run inside `process_event(...)`, which means they usually run here:

```cpp
while (SDL_PollEvent(&event))
{
    input.process_event(event);
}
```

Keep them fast. They should react or enqueue work, not perform heavy operations.

### Mouse Delta and Wheel Are Per-Frame

`mouse.delta` and `mouse.wheel` are reset by `input.update()`.

Read them during the gameplay update phase, before `input.update()`.

### `COUNT` Must Stay Last

This is valid:

```cpp
enum class Action : std::uint8_t
{
    Jump,
    Shoot,
    COUNT
};
```

This is broken:

```cpp
enum class Action : std::uint8_t
{
    Jump,
    COUNT,
    Shoot // broken: state array is too small
};
```

Consider adding assertions inside query methods:

```cpp
assert(static_cast<size_t>(action) < ActionEnumCount);
```

### Two InputSystem Instantiations Are Different Types

These are different types:

```cpp
engine::InputSystem<GameplayAction>
engine::InputSystem<CameraAction>
```

That is useful for type safety, but it also means a function expecting one will not accept the other unless it is templated.

### SDL Text Input Is Separate

Do not use this action system for actual text entry. For text fields, names, console commands, and chat input, use SDL's text input events/APIs. This input system is for game actions.

---

## 16. Internal Architecture

### Class Diagram

```text
template <GameActionEnum EGameAction>
InputSystem<EGameAction>
│
├─ InputMapper<EGameAction> m_inputMapper
│  ├─ unordered_map<SDL_Scancode, EGameAction> m_keyBindings
│  └─ unordered_map<Uint8,        EGameAction> m_mouseBindings
│
├─ array<bool, COUNT> m_actionStates
├─ array<bool, COUNT> m_previousActionStates
├─ MouseState         m_mouse
└─ vector<ListenerFn> m_listeners
```

### Event Flow

```text
SDL_PollEvent(&event)
        │
        ▼
input.process_event(event)
        │
        ├─ SDL_EVENT_KEY_DOWN          ─→ event.key.scancode       ─┐
        ├─ SDL_EVENT_KEY_UP            ─→ event.key.scancode       ─┤
        ├─ SDL_EVENT_MOUSE_BUTTON_DOWN ─→ event.button.button      ─┤
        ├─ SDL_EVENT_MOUSE_BUTTON_UP   ─→ event.button.button      ─┤
        │                                                           │
        │                                      mapper returns optional action
        │                                                           │
        │                                                           ▼
        │                                             dispatch(action, pressed)
        │                                                           │
        │                              ┌────────────────────────────┴────────────────────────────┐
        │                              ▼                                                         ▼
        │                 m_actionStates[idx] = pressed                         for (fn : listeners) fn(e)
        │                              │                                                         │
        │                              ▼                                                         ▼
        │                     polling reads this                                      subscribers react
        │
        ├─ SDL_EVENT_MOUSE_MOTION ─→ m_mouse.position + m_mouse.delta
        └─ SDL_EVENT_MOUSE_WHEEL  ─→ m_mouse.wheel + m_mouse.position
```

### Why Arrays for Action State?

The action state is dense and small:

```cpp
std::array<bool, ActionEnumCount> m_actionStates{};
std::array<bool, ActionEnumCount> m_previousActionStates{};
```

The index is just:

```cpp
static_cast<size_t>(action)
```

That gives:

- O(1) lookup
- no heap allocation
- simple cache-friendly storage
- compile-time sizing

A map would work, but it is unnecessary overhead for action state.

### Why Maps for Bindings?

The physical key/mouse-button space is sparse. You usually bind a small number of physical inputs out of SDL's full input space.

So bindings use maps:

```cpp
std::unordered_map<SDL_Scancode, EGameAction> m_keyBindings;
std::unordered_map<Uint8, EGameAction>        m_mouseBindings;
```

### Why Header-Only?

The system is templated on the project-defined action enum. Template definitions generally need to be visible at the point of instantiation, so this is naturally a header-only system.

---

## 17. API Reference

### Include

```cpp
#include "engine/input/InputSystemSDL3.h"
```

The SDL3 input system header includes:

```cpp
#include <SDL3/SDL.h>
```

### Concept: `engine::GameActionEnum`

```cpp
template <typename T>
concept GameActionEnum = std::is_enum_v<T> && requires
{
    T::COUNT;
};
```

Requirements:

- enum type
- has `COUNT`
- `COUNT` must be last by convention

### `struct engine::v2f`

```cpp
struct v2f
{
    float x = 0.f;
    float y = 0.f;
};
```

Tiny float vector used by the SDL3 input system so mouse state does not depend on a rendering/windowing vector type.

### `struct engine::MouseState`

```cpp
struct MouseState
{
    v2f position{};
    v2f delta{};
    v2f wheel{};

    [[nodiscard]]
    v2f positionF() const;
};
```

Fields:

| Field | Meaning |
|---|---|
| `position` | Absolute mouse position in window coordinates |
| `delta` | Relative mouse movement accumulated this frame |
| `wheel` | Mouse wheel movement accumulated this frame |

`delta` and `wheel` are reset by `InputSystem::update()`.

### `template <GameActionEnum EGameAction> struct InputEvent`

```cpp
template <GameActionEnum EGameAction>
struct InputEvent
{
    EGameAction action;
    bool isPressed;
};
```

### `template <GameActionEnum EGameAction> class InputMapper`

#### `bindKey`

```cpp
void bindKey(SDL_Scancode key, EGameAction action);
```

Maps a physical keyboard scancode to an action.

#### `bindMouseButton`

```cpp
void bindMouseButton(Uint8 mouseButton, EGameAction action);
```

Maps an SDL mouse button constant to an action.

Examples:

```cpp
input.bindMouseButton(SDL_BUTTON_LEFT,  game::Action::Shoot);
input.bindMouseButton(SDL_BUTTON_RIGHT, game::Action::Aim);
```

### `template <GameActionEnum EGameAction> class InputSystem`

#### Type aliases

```cpp
using Event = InputEvent<EGameAction>;
using ListenerFn = std::function<void(const Event&)>;
```

#### Bindings

```cpp
void bindKey(SDL_Scancode key, EGameAction action);
void bindMouseButton(Uint8 button, EGameAction action);
```

#### Subscriptions

```cpp
void subscribe(ListenerFn fn);
void clearSubscriptions();
```

`subscribe(...)` registers a listener.  
`clearSubscriptions()` removes all listeners.

#### Polling

```cpp
[[nodiscard]]
bool isActionPressed(EGameAction action) const;

[[nodiscard]]
bool wasActionJustPressed(EGameAction action) const;

[[nodiscard]]
bool wasActionJustReleased(EGameAction action) const;
```

#### Mouse

```cpp
[[nodiscard]]
const MouseState& mouse() const;
```

#### Frame Lifecycle

```cpp
void process_event(const SDL_Event& event);
void update();
```

Call `process_event(...)` for every SDL event.  
Call `update()` once per frame, after gameplay has read input.

#### Relative Mouse Mode Helper

```cpp
[[nodiscard]]
static bool setRelativeMouseMode(SDL_Window* window, bool enabled);
```

Convenience wrapper around:

```cpp
SDL_SetWindowRelativeMouseMode(window, enabled);
```

You can use the helper or call SDL directly from your window/display layer.

---

## Minimal Full Example

```cpp
#include <SDL3/SDL.h>

#include "engine/input/InputSystemSDL3.h"

#include <cstdint>

namespace game
{
enum class Action : std::uint8_t
{
    MoveLeft,
    MoveRight,
    Jump,
    Shoot,
    Exit,
    COUNT
};

using Input = engine::InputSystem<Action>;
}

int main()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;

    SDL_Window* window = SDL_CreateWindow("Input Test", 1280, 720, 0);

    if (!window)
    {
        SDL_Quit();
        return 1;
    }

    game::Input input;

    input.bindKey(SDL_SCANCODE_A,      game::Action::MoveLeft);
    input.bindKey(SDL_SCANCODE_D,      game::Action::MoveRight);
    input.bindKey(SDL_SCANCODE_SPACE,  game::Action::Jump);
    input.bindKey(SDL_SCANCODE_ESCAPE, game::Action::Exit);

    input.bindMouseButton(SDL_BUTTON_LEFT, game::Action::Shoot);

    bool running = true;

    while (running)
    {
        SDL_Event event;

        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT)
                running = false;

            input.process_event(event);
        }

        if (input.wasActionJustPressed(game::Action::Exit))
            running = false;

        if (input.isActionPressed(game::Action::MoveLeft))
        {
            // move left
        }

        if (input.wasActionJustPressed(game::Action::Jump))
        {
            // jump once
        }

        if (input.wasActionJustPressed(game::Action::Shoot))
        {
            // shoot once
        }

        input.update();
    }

    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
```

---

*Last updated: dedicated SDL3 version. Requires C++20 for concepts and SDL3 for `SDL_Event`, `SDL_Scancode`, mouse button constants, and relative mouse mode.*
