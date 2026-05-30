# InputSystem SFML 3 — Reference & Usage Guide 


A reusable, action-agnostic input handling system for the engine. Maps physical input (keyboard keys, mouse buttons, mouse movement) to abstract game actions defined per-project, then exposes them via two independent APIs: **polling** (synchronous, frame-based queries) and **subscription** (event-driven callbacks).

The system is templated on a project-defined action enum (any type satisfying the `engine::GameActionEnum` concept). The engine ships no built-in `GameAction` — each game defines its own.

---

## Table of Contents

1. [Mental Model](#1-mental-model)
2. [Project Setup: Defining Your Action Enum](#2-project-setup-defining-your-action-enum)
3. [Quick Start](#3-quick-start)
4. [Game Loop Integration](#4-game-loop-integration)
5. [The Polling API](#5-the-polling-api)
6. [The Subscription API](#6-the-subscription-api)
7. [Mixing Both APIs](#7-mixing-both-apis)
8. [Class-Owned Input (Self-Registering Handlers)](#8-class-owned-input-self-registering-handlers)
9. [Combos & Modifier Keys (Shift + W)](#9-combos--modifier-keys-shift--w)
10. [Multiple Action Enums (Gameplay + Camera + Menu)](#10-multiple-action-enums-gameplay--camera--menu)
11. [Mouse Input](#11-mouse-input)
12. [Adding New Actions](#12-adding-new-actions)
13. [Common Patterns Cookbook](#13-common-patterns-cookbook)
14. [Gotchas & Things to Remember](#14-gotchas--things-to-remember)
15. [Internal Architecture](#15-internal-architecture)
16. [API Reference](#16-api-reference)

---

## 1. Mental Model

The system has **three layers**:

```
Physical Input (sf::Keyboard::Key::W)
        ↓                                ← InputMapper translates here
Abstract Action (game::Action::MoveUp)
        ↓                                ← InputSystem stores & dispatches here
Game Code (player.move(...))
```

The whole point of the indirection is so your gameplay code says `game::Action::Shoot`, not `sf::Mouse::Button::Left`. You can remap keys without touching gameplay logic, and the same action can be triggered by multiple inputs (e.g., both `Space` and a gamepad button → `Jump`).

Once an input is resolved into an action, the system does **two things in parallel** on every state change:

1. Updates an internal state array → consumed by **polling** queries
2. Fires every subscribed listener → consumed by **subscription** callbacks

These two paths are independent. Using one does not affect the other. You can use either, both, or neither for any given action.

### A Note on the Template

The `InputSystem` is a class template parameterized on your action enum:

```cpp
template <GameActionEnum EGameAction>
class InputSystem { ... };
```

`GameActionEnum` is a C++20 concept (defined in `input_system.h`) that requires:
- `T` is an enum type (`std::is_enum_v<T>`)
- `T` has a member named `COUNT`

The engine itself ships no action enum. Each project defines its own, satisfying the concept, and instantiates the template against that type. Two projects (e.g., your zombie arena and your bee sim) can use entirely different action enums, with the compiler enforcing they never mix at runtime.

---

## 2. Project Setup: Defining Your Action Enum

Every project that uses `InputSystem` must define its own action enum. The convention is:

```cpp
// game/input/actions.h
#pragma once
#include <cstdint>

namespace game
{

enum class Action : std::uint8_t
{
    // Gameplay
    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    Shoot,
    Reload,
    Exit,

    // ⚠️ COUNT must be the LAST entry — it sizes the state arrays
    COUNT
};

// Optional but recommended: project-side alias for cleaner call sites
using Input = engine::InputSystem<Action>;

} // namespace game
```

### Rules for the Action Enum

1. **Must be `enum class`** (scoped), not plain `enum`. Required for type safety.
2. **Must have `COUNT` as the final entry.** This is enforced by the `GameActionEnum` concept. The internal state arrays are sized as `std::array<bool, static_cast<size_t>(Action::COUNT)>`.
3. **`COUNT` must actually be last** — the concept can verify it *exists* but not that it's positioned last. If you put entries after `COUNT`, you get undefined behavior when those actions are queried (their integer value exceeds the array size).
4. **`uint8_t` as the underlying type** supports up to 256 actions. Bump to `uint16_t` if you genuinely need more (you won't).

### Why the Alias?

The `using Input = engine::InputSystem<Action>;` line is optional but pays off. Without it, every reference to the system in game code reads:

```cpp
engine::InputSystem<game::Action> input;
input.subscribe([&](const engine::InputSystem<game::Action>::Event& e) { ... });
```

With it:

```cpp
game::Input input;
input.subscribe([&](const game::Input::Event& e) { ... });
```

Examples throughout this doc assume you've created the alias.

### The Example File

The engine ships an example enum in `engine/input/game_input_config.h` under the `demoAction` namespace. **This is documentation, not engine code** — don't use it directly. Copy the pattern into your project's own file with your project's namespace.

---

## 3. Quick Start

Assuming you have a `game::Action` enum and `game::Input` alias set up as shown above:

```cpp
#include "engine/input/input_system.h"
#include "game/input/actions.h"

game::Input input;

// Bind physical keys/buttons to abstract actions
input.bindKey(sf::Keyboard::Key::W,      game::Action::MoveUp);
input.bindKey(sf::Keyboard::Key::S,      game::Action::MoveDown);
input.bindKey(sf::Keyboard::Key::A,      game::Action::MoveLeft);
input.bindKey(sf::Keyboard::Key::D,      game::Action::MoveRight);
input.bindKey(sf::Keyboard::Key::R,      game::Action::Reload);
input.bindKey(sf::Keyboard::Key::Escape, game::Action::Exit);

input.bindMouseButton(sf::Mouse::Button::Left, game::Action::Shoot);

// In the game loop: feed events in, query state out
while (window.isOpen())
{
    while (const std::optional event = window.pollEvent())
        input.process_event(*event);

    if (input.isActionPressed(game::Action::MoveUp))
        player.y -= speed * dt;

    if (input.wasActionJustPressed(game::Action::Shoot))
        weapon.fire();

    input.update(); // Always last!
}
```

That's the whole system. Everything below is detail.

---

## 4. Game Loop Integration

The InputSystem expects a very specific call ordering. Get this wrong and edge detection (`wasActionJustPressed` / `wasActionJustReleased`) silently breaks.

### The Correct Pattern

```cpp
sf::RenderWindow window(sf::VideoMode({1280, 720}), "GabyEngine");
window.setKeyRepeatEnabled(false);  // Recommended (see Gotchas section)

game::Input input;
// ... bindings ...

while (window.isOpen())
{
    // === PHASE 1: Pump events into the input system ===
    while (const std::optional event = window.pollEvent())
    {
        if (event->is<sf::Event::Closed>())
            window.close();

        input.process_event(*event);
    }

    // === PHASE 2: Game logic (read input here) ===
    updateGame(input, deltaTime);

    // === PHASE 3: Render ===
    window.clear();
    renderScene();
    window.display();

    // === PHASE 4: End-of-frame snapshot — MUST be last ===
    input.update();
}
```

### Why `input.update()` MUST be at the end

`update()` does two things:

```cpp
m_previousActionStates = m_actionStates;  // Snapshot current → previous
m_mouse.delta = {0, 0};                   // Reset per-frame mouse delta
m_mouse.wheelDelta = 0.f;                 // Reset per-frame wheel delta
```

The edge-detection logic is:

| Query | Returns true when |
|---|---|
| `wasActionJustPressed` | `current=true` AND `previous=false` |
| `wasActionJustReleased` | `current=false` AND `previous=true` |

If you call `update()` *before* reading input, you've already copied `current → previous`, so they're equal, and no edge will ever be detected. **The snapshot must happen after all reads for the frame.**

---

## 5. The Polling API

Use polling when you have code that **runs every frame anyway** and just needs to ask "what's the state right now?" This is the natural fit for movement, weapon updates, animation state machines — anything inside an existing `update(dt)` method.

### Three Query Types

```cpp
bool isActionPressed(Action action) const;        // True every frame while held
bool wasActionJustPressed(Action action) const;   // True for ONE frame on press
bool wasActionJustReleased(Action action) const;  // True for ONE frame on release
```

### Visual Timeline

Imagine the player holds the `Shoot` key for 4 frames:

```
Frame:                   1     2     3     4     5     6
Physical key:           [DOWN][HELD][HELD][HELD][UP] [---]
                        
isActionPressed:        true  true  true  true  false false
wasActionJustPressed:   true  false false false false false   ← fires once
wasActionJustReleased:  false false false false true  false   ← fires once
```

### Example: Continuous Movement

```cpp
void Player::update(const game::Input& input, float dt)
{
    using game::Action;
    vec2f velocity{0, 0};

    if (input.isActionPressed(Action::MoveUp))    velocity.y -= 1.f;
    if (input.isActionPressed(Action::MoveDown))  velocity.y += 1.f;
    if (input.isActionPressed(Action::MoveLeft))  velocity.x -= 1.f;
    if (input.isActionPressed(Action::MoveRight)) velocity.x += 1.f;

    // Normalize so diagonal movement isn't faster
    if (velocity.x != 0.f || velocity.y != 0.f)
        velocity = normalize(velocity);

    position += velocity * speed * dt;
}
```

### Example: One-Shot Actions

```cpp
void Weapon::update(const game::Input& input)
{
    // Fires exactly once on the frame R goes down — not 60 times if held
    if (input.wasActionJustPressed(game::Action::Reload))
        startReload();
}
```

### Example: Toggles

```cpp
void RenderSettings::update(const game::Input& input)
{
    // Assuming your project enum has RENDER_WIRE and CULL_BACKFACE entries
    if (input.wasActionJustPressed(game::Action::RENDER_WIRE))
        m_mode = RenderMode::Wireframe;

    if (input.wasActionJustPressed(game::Action::CULL_BACKFACE))
        m_backfaceCull = !m_backfaceCull;
}
```

### When NOT to use polling

When the consumer has no `update()` loop of its own and would otherwise not be running. See the subscription API for that case.

---

## 6. The Subscription API

Use subscriptions when code needs to **react to a discrete input moment** but doesn't have an update loop. Audio systems, achievements, analytics, network notifications, UI toasts — they don't poll every frame, they just want to know "the player pressed Shoot, do my thing."

### The Callback Signature

Each `InputSystem<T>` exposes a nested `Event` type and `ListenerFn` alias matching its action enum:

```cpp
// Inside InputSystem<EGameAction>:
using Event      = InputEvent<EGameAction>;
using ListenerFn = std::function<void(const Event&)>;

// And InputEvent<EGameAction> is:
template <GameActionEnum EGameAction>
struct InputEvent
{
    EGameAction action;   // Which action
    bool        isPressed; // true = pressed, false = released
};
```

For `game::Input` (i.e., `engine::InputSystem<game::Action>`), the event type is `game::Input::Event`.

### Subscribing

```cpp
input.subscribe([&audio](const game::Input::Event& e)
{
    if (e.action == game::Action::Shoot && e.isPressed)
        audio.playSound("gunshot");
});
```

### When Listeners Fire

Listeners fire **synchronously** during `process_event`, which means during your `window.pollEvent()` loop, which means before your game logic runs that frame. They fire **once per state transition** (not on key-repeat — see `dispatch` de-duplication in Gotchas).

A listener fires for **both press and release** by default. Filter inside the callback:

```cpp
input.subscribe([](const game::Input::Event& e)
{
    if (!e.isPressed) return;  // Only react to presses, ignore releases

    switch (e.action)
    {
        case game::Action::Exit:
            std::cout << "Exit pressed\n";
            break;
        case game::Action::Reload:
            std::cout << "Reload pressed\n";
            break;
        default:
            break;
    }
});
```

### Example: Decoupled Audio System

```cpp
class AudioSystem
{
public:
    void hookInto(game::Input& input)
    {
        input.subscribe([this](const game::Input::Event& e)
        {
            if (!e.isPressed) return;

            switch (e.action)
            {
                case game::Action::Shoot:  playSound("gunshot.wav"); break;
                case game::Action::Reload: playSound("reload.wav");  break;
                default: break;
            }
        });
    }
};

// In setup:
AudioSystem audio;
audio.hookInto(input);
// AudioSystem now reacts to input without ever polling, without any
// update() loop, without input.h needing to know audio.h exists.
```

### Example: Debug Logger

```cpp
input.subscribe([](const game::Input::Event& e)
{
    std::cout << "[Input] action=" << static_cast<int>(e.action)
              << " pressed=" << e.isPressed << '\n';
});
```

### Capturing `this` from a Class

```cpp
class Inventory
{
    void registerInput(game::Input& input)
    {
        input.subscribe([this](const game::Input::Event& e)
        {
            if (e.action == game::Action::Select && e.isPressed)
                this->useSelectedItem();
        });
    }
};
```

**Lifetime warning:** the lambda captures `this` by pointer. If the `Inventory` is destroyed but the `InputSystem` still holds the listener, the next press will call into a destroyed object → crash. Either ensure `InputSystem` outlives the subscriber, or call `input.clearSubscriptions()` before destruction. (See Gotchas and section 8.)

### Clearing Subscriptions

```cpp
input.clearSubscriptions();  // Removes ALL listeners
```

There's currently no API to remove a single listener. If you need that, this is the place to extend the system (e.g., return a handle from `subscribe()` and add `unsubscribe(handle)`).

---

## 7. Mixing Both APIs

The two APIs are completely independent. The same action can be polled by one system and subscribed to by another, simultaneously, with zero conflict. This is the killer combo.

### Worked Example: Charged Shot

A weapon that charges while you hold the button and fires a stronger shot the longer you held it. Audio plays the moment you press, animation plays the moment you release.

```cpp
// Audio reacts via subscription (no update loop)
input.subscribe([&audio](const game::Input::Event& e)
{
    if (e.action == game::Action::Shoot && e.isPressed)
        audio.playSound("charge_start.wav");
});

// Weapon polls every frame (has an update loop)
class Weapon
{
    bool  m_charging   = false;
    float m_chargeTime = 0.f;
    static constexpr float MAX_CHARGE = 2.0f;

public:
    void update(const game::Input& input, float dt)
    {
        using game::Action;

        // Press edge: start the charge
        if (input.wasActionJustPressed(Action::Shoot))
        {
            m_charging = true;
            m_chargeTime = 0.f;
        }

        // Held: accumulate charge
        if (m_charging && input.isActionPressed(Action::Shoot))
            m_chargeTime = std::min(m_chargeTime + dt, MAX_CHARGE);

        // Release edge: fire
        if (input.wasActionJustReleased(Action::Shoot) && m_charging)
        {
            const float ratio  = m_chargeTime / MAX_CHARGE;
            const float damage = 10.f + ratio * 40.f;
            spawnProjectile(damage);
            m_charging = false;
        }
    }
};
```

**What's happening for one Shoot press:**

1. SFML fires `MouseButtonPressed`
2. `process_event` resolves it to `game::Action::Shoot`
3. `dispatch(Shoot, true)` runs once and does TWO things:
   - Sets `m_actionStates[Shoot] = true` → `Weapon::update` will see this via polling
   - Calls the audio listener → "charge_start.wav" plays immediately
4. Next time `Weapon::update` runs, `wasActionJustPressed(Shoot)` returns true and the charge begins

The polling and subscription paths never know about each other. They just both see the same dispatched event.

### When to Pick Which (Rule of Thumb)

| Consumer has an `update(dt)` loop? | Use |
|---|---|
| Yes | **Polling** — simpler call site, no lifetime concerns |
| No | **Subscription** — decoupled, fires automatically |
| Both fit | Either — pick whichever reads cleaner |

---

## 8. Class-Owned Input (Self-Registering Handlers)

A natural way to organize input in a larger codebase is to let each class handle its own inputs. The Player handles player actions, the Camera handles camera controls, the DebugConsole handles its own toggle key — each class registers what it cares about, and the game loop doesn't need to know who listens to what.

The subscription API is built for exactly this.

### The Basic Pattern

```cpp
class Player
{
public:
    void registerInput(game::Input& input)
    {
        input.subscribe([this](const game::Input::Event& e)
        {
            if (!e.isPressed) return;  // Only react to presses

            switch (e.action)
            {
                case game::Action::Shoot:  fireWeapon();  break;
                case game::Action::Reload: startReload(); break;
                default: break;  // Not a player action — ignore it
            }
        });
    }

    void fireWeapon();
    void startReload();
};

// Setup:
Player player;
player.registerInput(input);
// Player now reacts to its own inputs forever. Game loop doesn't care.
```

The benefits are real: the Player class is self-contained, you can add a new action by adding one `case`, and you can compose multiple input-handling classes without any of them knowing about each other.

### The Trap: Don't Reinvent Polling

The naive version of this pattern stores input state inside the class:

```cpp
// ⚠️ ANTI-PATTERN — duplicates state that InputSystem already tracks
class Player
{
    bool m_moveUp = false, m_moveDown = false;
    bool m_moveLeft = false, m_moveRight = false;

    void registerInput(game::Input& input)
    {
        input.subscribe([this](const game::Input::Event& e)
        {
            switch (e.action)
            {
                case game::Action::MoveUp:    m_moveUp    = e.isPressed; break;
                case game::Action::MoveDown:  m_moveDown  = e.isPressed; break;
                // ... etc
            }
        });
    }
};
```

This works, but you've just rebuilt `m_actionStates` inside the Player. The InputSystem already tracks "is this action held?" — there's no reason to mirror that state in every class that cares about movement.

### The Right Hybrid

Use **subscriptions for discrete actions** (Shoot, Reload, Jump, Dash, Interact — things that fire once on press) and **polling for continuous state** (movement, aim direction, charge — things you check every frame). Each API for the job it's actually good at:

```cpp
class Player
{
private:
    vec2f m_position{0, 0};
    float m_speed = 200.f;

public:
    void registerInput(game::Input& input)
    {
        // Subscriptions: one-shot discrete actions
        input.subscribe([this](const game::Input::Event& e)
        {
            if (!e.isPressed) return;

            switch (e.action)
            {
                case game::Action::Shoot:  fireWeapon();  break;
                case game::Action::Reload: startReload(); break;
                default: break;
            }
        });
    }

    void update(const game::Input& input, float dt)
    {
        // Polling: continuous per-frame movement state
        vec2f velocity{0, 0};
        if (input.isActionPressed(game::Action::MoveUp))    velocity.y -= 1.f;
        if (input.isActionPressed(game::Action::MoveDown))  velocity.y += 1.f;
        if (input.isActionPressed(game::Action::MoveLeft))  velocity.x -= 1.f;
        if (input.isActionPressed(game::Action::MoveRight)) velocity.x += 1.f;

        if (velocity.x != 0.f || velocity.y != 0.f)
            velocity = normalize(velocity);

        m_position += velocity * m_speed * dt;
    }
};
```

The class is still self-contained for its discrete actions, and movement uses the storage that already exists inside the InputSystem instead of mirroring it.

### Composing Multiple Self-Registering Classes

Once you've got this pattern, every input-driven system in your engine can use it:

```cpp
Player        player;
Camera        camera;
DebugConsole  console;
Inventory     inventory;

player.registerInput(input);
camera.registerInput(input);
console.registerInput(input);
inventory.registerInput(input);

// Game loop has no idea who's listening — and doesn't need to.
while (window.isOpen())
{
    while (const std::optional event = window.pollEvent())
        input.process_event(*event);

    player.update(input, dt);
    camera.update(input, dt);
    // console and inventory don't have update loops — they're purely reactive
    
    render();
    input.update();
}
```

Each class owns its input concerns. Adding a fifth system is a one-line change.

### ⚠️ Lifetime: The Captured `this` Problem

This pattern has one serious gotcha. The lambda captures `this` by pointer:

```cpp
input.subscribe([this](const game::Input::Event& e) { ... });
```

If the captured object dies but the InputSystem keeps living, the next input event calls into a destroyed object. Undefined behavior. Almost certainly a crash.

**When this happens in practice:**
- Player dies and is removed from the scene
- Scene transitions (gameplay → main menu)
- Pooled objects (enemies, projectiles) are recycled
- Any object whose lifetime is shorter than the InputSystem's

**Three ways to handle it:**

**Option A — InputSystem outlives all subscribers (easiest).** If your ownership naturally looks like `Engine → Scene → Player`, and the InputSystem lives at the engine level, then players, cameras, and other scene-scoped objects always die before the InputSystem. No special handling needed. For a single-session game like the zombie arena, this usually just works.

**Option B — Clear subscriptions on scene transitions.** When tearing down a scene, call:

```cpp
input.clearSubscriptions();
```

Then have the next scene's objects re-register on setup. Clean and explicit. Downside: all-or-nothing — you can't drop just one listener.

**Option C — Per-listener handles (most correct, requires extension).** Extend `InputSystem` to return a handle from `subscribe()` and add `unsubscribe(handle)`:

```cpp
// Inside the engine, extend InputSystem:
using ListenerHandle = std::size_t;
ListenerHandle subscribe(ListenerFn fn);
void unsubscribe(ListenerHandle handle);

// Then in game code:
class Player
{
    game::Input::ListenerHandle m_handle = 0;
    game::Input* m_input = nullptr;

public:
    void registerInput(game::Input& input)
    {
        m_input = &input;
        m_handle = input.subscribe([this](const game::Input::Event& e) { ... });
    }

    ~Player()
    {
        if (m_input) m_input->unsubscribe(m_handle);
    }
};
```

Now the Player cleans up after itself. This is what you'll want once you have multiple subscribers with different lifetimes — respawning players, transient enemies, modal UIs that come and go.

### Rule of Thumb

| Object lifetime | Recommended approach |
|---|---|
| Same as InputSystem | Option A — just subscribe and don't worry |
| Per-scene | Option B — clear on scene teardown |
| Dynamic (respawning, pooled, transient) | Option C — extend with handles |

For your current zombie arena, Option A is fine. The moment you add scene transitions or a respawning player, revisit this.

---

## 9. Combos & Modifier Keys (Shift + W)

There are two distinct things people mean by "combo," and they need different solutions:

- **Type A — modifier + key** (Shift+W = run). The modifier *qualifies* another action: while Shift is held, W means "run forward" instead of "walk forward."
- **Type B — simultaneous chord** (A+D = special move). Two gameplay keys pressed together produce a third distinct action, like a fighting-game input.

### Don't bake combos into the input system

It's tempting to add a first-class `bindCombo(Shift, W, Run)` to `InputMapper`. Don't. It explodes fast — you'd need combo state tracking, ordering rules (is Shift-then-W different from W-then-Shift?), timing windows, and conflict resolution against the single-key bindings. That's a lot of machinery in the engine for something the gameplay layer handles cleanly. The input system's job is to resolve physical input → actions; *combining* actions is gameplay logic.

### Approach 1: Combine at the query site (recommended for Type A)

The system already gives you everything you need. Bind the modifier as its own action, then check both at the query site. The "combo" is just a boolean AND.

```cpp
// In your action enum:
enum class Action : std::uint8_t
{
    MoveForward,
    RunModifier,   // bound to Shift
    // ...
    COUNT
};

// Bindings:
input.bindKey(sf::Keyboard::Key::W,      game::Action::MoveForward);
input.bindKey(sf::Keyboard::Key::LShift, game::Action::RunModifier);

// At the query site — the combo is just a boolean AND:
void Player::update(const game::Input& input, float dt)
{
    if (input.isActionPressed(game::Action::MoveForward))
    {
        const bool running = input.isActionPressed(game::Action::RunModifier);
        const float speed = running ? m_runSpeed : m_walkSpeed;
        m_position.y -= speed * dt;
    }
}
```

This is genuinely the right answer for modifier-style combos. The combo is an emergent property of querying two actions together, not something the input system needs to know about. It composes naturally — Shift+W = run, Ctrl+W = sneak, Shift+Ctrl+W = something else, all by ANDing more modifier checks.

### Approach 2: A reusable chord helper

If you find yourself writing `isActionPressed(X) && isActionPressed(Modifier)` a lot, add a small helper. Keep it in gameplay/utility code, **not** in the engine's `InputSystem` — it's a convenience over the existing API, not a new capability.

```cpp
// A free function — works for any project's action enum thanks to the concept
template <engine::GameActionEnum T>
bool isChordPressed(const engine::InputSystem<T>& input,
                    std::initializer_list<T> actions)
{
    for (T a : actions)
        if (!input.isActionPressed(a))
            return false;
    return true;  // all held
}

// Usage:
if (isChordPressed(input, {game::Action::MoveForward, game::Action::RunModifier}))
    runForward();
```

The `GameActionEnum` concept constrains the helper to valid action types, so misuse is a compile error.

### Type B: Timed chords (fighting-game style)

A "press A+D within a few frames → special move" combo is a different beast — it needs edge detection plus a timing window. That's a **combo detector** system that sits *on top of* the input system and consumes its events (via subscription) or polls its edges. It's a small state machine, and it belongs in gameplay code, not the engine. The input system gives it the raw material (`wasActionJustPressed` edges and timestamps); the detector does the sequencing.

If you build one, the rough shape is: subscribe to input events, push `(action, timestamp)` onto a short ring buffer on each press, and after each push scan the buffer for known patterns within the timing window. Out of scope for this doc, but the input system already exposes everything such a detector needs.

### Summary

| Combo type | Solution |
|---|---|
| Modifier + key (Shift+W) | Bind modifier as an action, AND at the query site (Approach 1) |
| Repeated modifier checks | Add an `isChordPressed` helper in gameplay code (Approach 2) |
| Timed sequence (A→D special) | A separate combo-detector system consuming input events |

In all cases, the combining logic lives in gameplay code. The input system stays simple.

---

## 10. Multiple Action Enums (Gameplay + Camera + Menu)

A natural organizational instinct: instead of one giant `Action` enum with 40 entries, split it by subsystem — `GameplayAction`, `CameraAction`, `MenuAction`. Each subsystem owns its own enum.

But there's tension here worth understanding. **`InputSystem` is templated on a single enum type.** `InputSystem<GameplayAction>` and `InputSystem<CameraAction>` are *different types* with separate state arrays and separate binding tables. So "multiple enums" forces a decision about how they coexist. Two approaches work well; pick based on whether the subsystems share physical keys.

### Option A: One InputSystem per enum

Instantiate a separate system for each enum and feed events to all of them:

```cpp
engine::InputSystem<GameplayAction> gameplayInput;
engine::InputSystem<CameraAction>   cameraInput;

// Bindings are per-system:
gameplayInput.bindKey(sf::Keyboard::Key::W, GameplayAction::MoveForward);
cameraInput.bindKey(sf::Keyboard::Key::Q,   CameraAction::RotateLeft);

// Feed events to BOTH in the poll loop:
while (const std::optional event = window.pollEvent())
{
    gameplayInput.process_event(*event);
    cameraInput.process_event(*event);
}

// ... later, each subsystem queries its own:
player.update(gameplayInput, dt);
camera.update(cameraInput, dt);

// Both need their own end-of-frame update():
gameplayInput.update();
cameraInput.update();
```

**Pros:** Complete type isolation — you literally cannot pass a `GameplayAction` to the camera system; it's a compile error. Each subsystem is fully self-contained and transplantable. Clean separation of concerns.

**Cons & the one thing to watch:**
- Every event is processed by every system. With 2–3 systems this is negligible (a handful of hash lookups per event), but it is redundant work.
- **Shared keys fire in multiple systems.** If `W` is bound in both `gameplayInput` and `cameraInput`, both will register it independently. Sometimes that's what you want (W moves the player *and* nudges the camera); often it's a bug. Be deliberate about which physical keys each system owns.
- You have N separate `update()` calls to remember. Forgetting one breaks edge detection for that subsystem only — a confusing bug to track down.

**Best when:** the subsystems use *disjoint* physical keys (gameplay on WASD, camera on arrow keys/QE, menu only active when gameplay isn't) and you value the hard type boundary. This is a great fit for your engine if camera controls and gameplay controls don't overlap.

### Option B: One unified enum, organized internally

Keep a single `Action` enum but group it with section comments — exactly what the example enum already does:

```cpp
enum class Action : std::uint8_t
{
    // --- Gameplay ---
    MoveUp, MoveDown, MoveLeft, MoveRight, Shoot, Reload,

    // --- Camera ---
    CameraRotateLeft, CameraRotateRight, CameraTiltUp, CameraForward,

    // --- Menu ---
    NavigateUp, NavigateDown, Select, Back,

    COUNT
};
```

**Pros:** One `InputSystem`, one binding table, one `update()`, one source of truth. A physical key resolves to exactly one action, so there's no double-firing question. Simplest to reason about. This is what most engines actually do, and it's your current setup.

**Cons:** No type-level separation — nothing stops you passing `Action::Shoot` to a camera function. The enum gets long as the project grows.

**Best when:** you want maximum simplicity and a single source of truth, and you're fine enforcing subsystem boundaries by convention rather than by the type system.

### Optional: Per-subsystem query wrappers (works with Option B)

If you go with Option B but still want camera code to only "see" camera-relevant queries, add thin namespaced wrappers. This gives the organizational benefit of separate enums with none of the multi-system overhead:

```cpp
namespace camera_input
{
    inline bool rotateLeft(const game::Input& in) {
        return in.isActionPressed(game::Action::CameraRotateLeft);
    }
    inline bool tiltUp(const game::Input& in) {
        return in.isActionPressed(game::Action::CameraTiltUp);
    }
}

// Camera code reads cleanly, never touches gameplay actions:
void Camera::update(const game::Input& input, float dt)
{
    if (camera_input::rotateLeft(input)) yaw   -= rotSpeed * dt;
    if (camera_input::tiltUp(input))     pitch += rotSpeed * dt;
}
```

Zero changes to the input system, no performance cost, no template gymnastics — just a readability layer.

### Choosing between A and B

| | Option A (system per enum) | Option B (one unified enum) |
|---|---|---|
| Type isolation | ✅ Compiler-enforced | ❌ Convention only |
| Shared-key handling | ⚠️ Fires in every system | ✅ One key → one action |
| Event processing cost | N× (one per system) | 1× |
| `update()` calls | One per system | One total |
| Simplicity | Moderate | Highest |
| Best for | Disjoint key sets, hard boundaries | Single source of truth, simplicity |

Both are legitimate. Start with **B** for simplicity; move to **A** if you have subsystems with genuinely independent, non-overlapping key sets and you want the compiler to enforce the boundary (e.g., a camera-debug mode whose controls should never leak into gameplay).

---

## 11. Mouse Input

Mouse state is **always available via polling** (there's no event-style API for it currently). Access it through `input.mouse()`:

```cpp
const engine::MouseState& m = input.mouse();

m.position    // sf::Vector2i — absolute window coords
m.delta       // sf::Vector2i — pixels moved since last frame (reset by update())
m.wheelDelta  // float        — wheel scroll this frame (reset by update())
m.positionF() // vec2f        — convenience float version of position
```

Note that `MouseState` is **not templated** — mouse data has nothing to do with action enums, so it lives as a plain struct in `engine::` and works identically across all `InputSystem<T>` instantiations.

### Example: FPS Camera Look

```cpp
void Camera::update(const game::Input& input, float dt)
{
    const auto& m = input.mouse();

    // Use DELTA for rotation, not position
    yaw   += m.delta.x * sensitivity;
    pitch += m.delta.y * sensitivity;
    pitch = std::clamp(pitch, -89.f, 89.f);

    // Wheel for zoom
    if (m.wheelDelta != 0.f)
        fov = std::clamp(fov - m.wheelDelta * zoomSpeed, 30.f, 110.f);
}
```

### Example: UI Hover Detection

```cpp
const auto& m = input.mouse();
if (button.bounds.contains(m.positionF()))
    button.setHovered(true);
```

### Mouse Buttons Go Through the Action System

Mouse buttons are bound to actions just like keys, and queried the same way:

```cpp
input.bindMouseButton(sf::Mouse::Button::Left, game::Action::Shoot);

if (input.wasActionJustPressed(game::Action::Shoot)) { ... }
```

Don't query `sf::Mouse::isButtonPressed(...)` directly — that bypasses the action layer and you lose remappability.

---

## 12. Adding New Actions

To add a new action to your project:

### Step 1: Add the enum value

In your project's `actions.h`:

```cpp
namespace game
{
enum class Action : std::uint8_t
{
    // ... existing ...
    Dash,  // <-- new
    
    COUNT  // ALWAYS last — used to size the state arrays
};
}
```

**Critical:** `COUNT` must remain the last entry. The state arrays inside `InputSystem<game::Action>` are sized as `std::array<bool, static_cast<size_t>(Action::COUNT)>`. Adding values before `COUNT` automatically resizes them at compile time. Adding values *after* `COUNT` is a silent bug — those actions will index out of bounds when queried.

### Step 2: Bind a key to it

```cpp
input.bindKey(sf::Keyboard::Key::LShift, game::Action::Dash);
```

### Step 3: Use it

```cpp
if (input.wasActionJustPressed(game::Action::Dash))
    player.dash();
```

That's it. No registration step, no string lookup, no map insertion. The `GameActionEnum` concept ensures your enum still satisfies the template's requirements, and the array size is recomputed at compile time on the next build.

### Adding Actions Per Project

Different games have different actions. The zombie arena cares about `Shoot` and `Reload`; the bee sim cares about `HarvestPollen` and `Waggle`. Each project defines its own enum:

```cpp
// zombie_arena/input/actions.h
namespace zombie_arena
{
    enum class Action : std::uint8_t
    {
        MoveUp, MoveDown, Shoot, Reload, Exit,
        COUNT
    };
    using Input = engine::InputSystem<Action>;
}

// bee_sim/input/actions.h
namespace bee_sim
{
    enum class Action : std::uint8_t
    {
        FlyForward, TurnLeft, TurnRight, HarvestPollen, ReturnToHive, Waggle,
        COUNT
    };
    using Input = engine::InputSystem<Action>;
}
```

The compiler enforces these don't mix. Passing a `zombie_arena::Action` to a `bee_sim::Input` is a hard compile error — exactly the type safety you want for project separation.

---

## 13. Common Patterns Cookbook

### Double-Tap Detection

```cpp
class DoubleTapDetector
{
    float m_lastPressTime = -1.f;
    static constexpr float WINDOW = 0.3f; // seconds

public:
    bool check(const game::Input& input,
               game::Action action, float currentTime)
    {
        if (!input.wasActionJustPressed(action))
            return false;

        bool isDoubleTap = (currentTime - m_lastPressTime) < WINDOW;
        m_lastPressTime = currentTime;
        return isDoubleTap;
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
                game::Action action, float dt)
    {
        if (input.isActionPressed(action))
        {
            m_heldFor += dt;
            if (m_heldFor >= REQUIRED) { m_heldFor = 0.f; return true; }
        }
        else
        {
            m_heldFor = 0.f;  // Reset on release
        }
        return false;
    }
};

// Usage: "Hold E to interact"
if (holdConfirm.update(input, game::Action::Interact, dt))
    door.open();
```

### Chord (Multiple Keys at Once)

```cpp
// "Ctrl + S" style
bool ctrlHeld     = input.isActionPressed(game::Action::ModifierCtrl);
bool sJustPressed = input.wasActionJustPressed(game::Action::QuickSave);
if (ctrlHeld && sJustPressed)
    saveGame();
```

> See [Section 9: Combos & Modifier Keys](#9-combos--modifier-keys-shift--w) for the full treatment, including the reusable `isChordPressed` helper and timed fighting-game-style sequences.

### Generic Helpers Across Projects

Because the input system is templated, you can write helpers that work for *any* project's action enum:

```cpp
template <engine::GameActionEnum T>
bool isAnyOf(const engine::InputSystem<T>& input,
             std::initializer_list<T> actions)
{
    for (T a : actions)
        if (input.isActionPressed(a))
            return true;
    return false;
}

// Works for any project:
if (isAnyOf(input, {game::Action::MoveUp, game::Action::MoveDown}))
    player.startWalkAnim();
```

The `GameActionEnum` concept lets you constrain such helpers to valid action types only.

### Disable All Input Temporarily (cutscene, etc.)

There's no built-in disable. Easiest patterns:

**Option A — gate at the call site:**

```cpp
if (!inCutscene)
    player.update(input, dt);
```

**Option B — clear subscriptions and skip polling:**

```cpp
input.clearSubscriptions();
// Reinstall after cutscene ends
```

If you find yourself doing this often, add a `bool m_enabled = true` to `InputSystem` and check it at the top of `process_event` and the query methods.

### Rebinding at Runtime

```cpp
// Just call bindKey again with the same action
input.bindKey(sf::Keyboard::Key::Up, game::Action::MoveUp);
// Note: this does NOT remove the old binding for W → MoveUp.
// Both W and Up will now trigger MoveUp until you also rebind W elsewhere.
```

If you need true "unbind W," you'll have to extend `InputMapper` with an `unbind(key)` method that erases from `m_keyBindings`.

---

## 14. Gotchas & Things to Remember

### ⚠️ `update()` must be the LAST input call of the frame

If you call it mid-frame, edge detection breaks for the rest of that frame. Make this part of the loop discipline.

### ⚠️ Disable key-repeat on the SFML window

```cpp
window.setKeyRepeatEnabled(false);
```

By default, holding a key produces repeated `KeyPressed` events from the OS. The system has a guard in `dispatch` that prevents repeated dispatches when state doesn't change:

```cpp
if (m_actionStates[idx] == pressed)
    return;
```

This protects you, but it's cleaner to disable repeat at the source and not rely on the guard.

### ⚠️ Subscriber lifetime

Lambdas capturing `this` will dangle if the captured object is destroyed before the InputSystem. Either:
- Make sure InputSystem dies first, or
- Call `clearSubscriptions()` before destroying subscribers, or
- Capture a `std::weak_ptr` and check it inside the lambda

### ⚠️ Listeners fire during the event poll loop

Long-running work in a listener stalls `window.pollEvent()` and causes input lag. Keep listeners fast. If you need heavy work, queue a job instead of doing it inline.

### ⚠️ `mouse().delta` is zero outside the polling phase

It's reset by `update()`. If you read it after `update()` (e.g., in a "post-frame" hook), you'll get zeros. Read mouse delta in the same phase as everything else — during the logic update.

### ⚠️ `COUNT` must stay last in your action enum

The `GameActionEnum` concept can verify `COUNT` *exists*, but not that it's positioned last. The language gives no reflection into enum member order. If someone moves `COUNT` or adds entries after it, those entries will have integer values exceeding the state array size, causing undefined behavior when queried.

**Defensive measure:** consider adding a debug assertion inside the query methods:

```cpp
assert(static_cast<size_t>(a) < ActionEnumCount && "Action value exceeds COUNT");
```

It costs nothing in release builds and turns a UB crash into a clear assertion failure during development.

### ⚠️ Subscriptions fire ONLY on state change

Because of the `dispatch` de-duplication guard, listeners fire on press and release, but **not** on every frame the button is held. If you want a "do this every frame while held" via subscription, you're using the wrong API — use polling with `isActionPressed`.

### ⚠️ Two `InputSystem` instantiations with different action enums are different types

`InputSystem<game::Action>` and `InputSystem<menu::Action>` are *completely different types* from the compiler's perspective, even though they share all the same code. You cannot pass one where the other is expected. This is a feature (type safety, project isolation), but worth remembering when designing functions that take input by reference — they need to be templated on the action enum too, or take a specific instantiation.

---

## 15. Internal Architecture

### Class Diagram

```
┌─────────────────────────────────────────────────────────────────┐
│  template <GameActionEnum EGameAction>                          │
│  InputSystem<EGameAction>                                       │
│  ┌─────────────────────────────────────────────────────────┐    │
│  │  InputMapper<EGameAction> m_inputMapper                 │    │
│  │   ├─ unordered_map<Keyboard::Key,  EGameAction>         │    │
│  │   └─ unordered_map<Mouse::Button,  EGameAction>         │    │
│  └─────────────────────────────────────────────────────────┘    │
│                                                                 │
│  array<bool, COUNT> m_actionStates           ← polled           │
│  array<bool, COUNT> m_previousActionStates   ← polled (edge)    │
│  MouseState         m_mouse                  ← NOT templated    │
│  vector<ListenerFn> m_listeners              ← subscriptions    │
└─────────────────────────────────────────────────────────────────┘
```

### The Concept

```cpp
template <typename T>
concept GameActionEnum = std::is_enum_v<T> && requires
{
    T::COUNT;
};
```

This constrains every templated entity in the system (`InputEvent`, `InputMapper`, `InputSystem`). Trying to instantiate any of them with a non-enum or an enum lacking `COUNT` produces a clear compiler error naming the failed constraint, rather than a wall of template instantiation errors.

### Event Flow

```
window.pollEvent()
       │
       ▼
input.process_event(event)
       │
       ├─→ getIf<KeyPressed>      ─→ mapper.getActionForKey()      ─┐
       ├─→ getIf<KeyReleased>     ─→ mapper.getActionForKey()      ─┤
       ├─→ getIf<MouseButton...>  ─→ mapper.getActionForMouseBtn() ─┤
       │                                                            │
       │   (returns std::optional<EGameAction>)                     │
       │                                                            ▼
       │                                              dispatch(action, pressed)
       │                                                            │
       │                                          ┌─────────────────┴─────────────────┐
       │                                          ▼                                   ▼
       │                              m_actionStates[idx] = pressed     for (fn : m_listeners) fn(e)
       │                                          │                                   │
       │                                          ▼                                   ▼
       │                                 (polling reads this)               (subscribers react)
       │
       ├─→ getIf<MouseMoved>      ─→ m_mouse.position, m_mouse.delta
       └─→ getIf<MouseWheel...>   ─→ m_mouse.wheelDelta
```

### Why Array, Not Map, for Action States

The state arrays are `std::array<bool, EGameAction::COUNT>` — fixed-size at compile time, indexed by `static_cast<size_t>(action)`. This is O(1) with zero allocation and excellent cache locality. A `unordered_map<EGameAction, bool>` would work too but adds hashing, allocation, and pointer chasing for what is fundamentally a tiny dense array.

The binding maps inside `InputMapper` *are* hash maps because the key space (every possible `sf::Keyboard::Key`) is much larger and bindings are sparse.

### Why Templated, Not Type-Erased

The decision to use a class template (rather than a runtime-sized vector keyed by `uint16_t`) gives:

- **Compile-time array sizing.** Zero allocations for state arrays, perfect cache locality.
- **Compile-time type safety.** You cannot accidentally pass a `bee_sim::Action` to a `zombie_arena::Input`.
- **Cross-system constraint sharing.** Any future engine system that needs to take an action enum (rebinder, serializer, debug inspector) can use the same `GameActionEnum` concept.

The tradeoff is that `input_system.h` is header-only — all definitions live in the header because templates must be visible at instantiation. For a system this size, this is fine; if it ever becomes a compile-time concern, explicit instantiation in a `.cpp` is the escape valve.

---

## 16. API Reference

### Concept: `engine::GameActionEnum`

```cpp
template <typename T>
concept GameActionEnum = std::is_enum_v<T> && requires { T::COUNT; };
```

Any type satisfying this concept can be used as the action enum parameter to `InputSystem`, `InputMapper`, and `InputEvent`. Requirements:

- Must be an enum type (preferably `enum class`).
- Must have a `COUNT` member (must be the last entry, though the language can't enforce that).

### `template <GameActionEnum EGameAction> class InputSystem`

#### Nested Type Aliases

```cpp
using Event      = InputEvent<EGameAction>;
using ListenerFn = std::function<void(const Event&)>;
```

Subscribers receive `const Event&`. The `Event` type bundles the action and a pressed/released flag.

#### Bindings

```cpp
void bindKey(sf::Keyboard::Key key, EGameAction action);
```
Maps a physical key to an action. Calling with the same key replaces the previous binding.

```cpp
void bindMouseButton(sf::Mouse::Button button, EGameAction action);
```
Maps a physical mouse button to an action. Same replacement semantics.

#### Subscriptions

```cpp
void subscribe(ListenerFn fn);
```
Registers a callback for input events. Fires for both press and release transitions. Multiple listeners are supported; they fire in registration order.

```cpp
void clearSubscriptions();
```
Removes all registered listeners. There is no per-listener unsubscribe.

#### Polling Queries

```cpp
[[nodiscard]] bool isActionPressed(EGameAction action) const;
```
Returns true every frame while the action is held.

```cpp
[[nodiscard]] bool wasActionJustPressed(EGameAction action) const;
```
Returns true for exactly one frame, on the frame the action transitioned to pressed.

```cpp
[[nodiscard]] bool wasActionJustReleased(EGameAction action) const;
```
Returns true for exactly one frame, on the frame the action transitioned to released.

#### Mouse

```cpp
[[nodiscard]] const MouseState& mouse() const;
```
Returns the current mouse state. Delta and wheelDelta are per-frame and reset by `update()`.

#### Frame Lifecycle

```cpp
void process_event(const sf::Event& event);
```
Feed every SFML event into this. Usually called in a tight loop inside `window.pollEvent()`. Fires subscriptions synchronously.

```cpp
void update();
```
**Call once per frame, at the very end of the frame**, after all input reads. Snapshots current state into previous state (enabling edge detection) and resets per-frame mouse deltas.

### `template <GameActionEnum EGameAction> struct InputEvent`

```cpp
template <GameActionEnum EGameAction>
struct InputEvent
{
    EGameAction action;     // Which abstract action
    bool        isPressed;  // true = press, false = release
};
```

Usually accessed via the `InputSystem<T>::Event` alias rather than spelled out.

### `struct MouseState` (not templated)

```cpp
struct MouseState
{
    sf::Vector2i position{0, 0};   // Absolute window coords
    sf::Vector2i delta{0, 0};      // Per-frame movement, reset by update()
    float        wheelDelta = 0;   // Per-frame wheel scroll, reset by update()
    vec2f        positionF() const; // Float-typed convenience
};
```

Lives at namespace scope (not nested in `InputSystem`) and is shared across all instantiations.

### Project-Side Convention

```cpp
namespace your_game
{
    enum class Action : std::uint8_t { /* ... */ COUNT };
    using Input = engine::InputSystem<Action>;
}
```

Define your action enum and an `Input` alias in your project. Use `your_game::Input` everywhere in game code instead of spelling out `engine::InputSystem<your_game::Action>`.

---

*Last updated: built against SFML 3, requires C++20 (for concepts). Templated on a project-defined action enum satisfying `engine::GameActionEnum`.*
