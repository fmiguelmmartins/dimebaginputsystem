# Dimebag Input System

**Dimebag Input System** is a small C++23 input-system helper for **SFML 3** and **SDL 3**.

It is designed around action mapping rather than hard-coding input checks everywhere in your game loop. You define your own action enum, bind keyboard keys or mouse buttons to those actions, then query the input system using action names such as `MoveLeft`, `Jump`, `Shoot`, or `Quit`.

Backend-specific documentation can be found here:

- [SDL 3 Input System Documentation](documentation/InputSystem_SDL3.md)
- [SFML 3 Input System Documentation](documentation/InputSystem_SFML3.md)

## Overview

The project provides two backend-specific headers:

```text
include/
├── InputSystemSFML3.h
└── InputSystemSDL3.h
```

The SFML 3 version works with SFML events, keyboard keys, mouse buttons, and SFML vector types.

The SDL 3 version works with SDL events, SDL scancodes, SDL mouse buttons, and the included `MathVector` types (but feel free to use your own impl).

The general usage pattern is the same for both backends:

1. Define an enum class for your game actions.
2. Add a final `COUNT` entry to that enum.
3. Create `dimebag::InputSystem<YourActionEnum>`.
4. Bind keys and mouse buttons to actions.
5. Pass window events into `process_event(...)`.
6. Query actions using `isActionPressed(...)`, `wasActionJustPressed(...)`, or `wasActionJustReleased(...)`.
7. Call `update()` once per frame after input has been queried.

## Example Action Enum

```cpp
enum class GameAction
{
    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    Jump,
    Shoot,
    Quit,

    COUNT
};
```

The `COUNT` value is required because the input system stores action states internally in fixed-size arrays.

## Features

- Header-focused input system.
- SFML 3 backend.
- SDL 3 backend.
- Keyboard binding.
- Mouse button binding.
- Action-based input mapping.
- Current action state queries.
- Just-pressed and just-released queries.
- Optional event subscription callbacks.
- Mouse position tracking.
- Mouse delta tracking.
- Mouse wheel support in the SDL 3 backend.
- CMake FetchContent support for SFML 3 and SDL 3.
- Example targets for both backends.

## Project Structure

Recommended layout:

```text
DimebagInputSystem/
├── CMakeLists.txt
├── README.md
├── include/
│   ├── InputSystemSFML3.h
│   ├── InputSystemSDL3.h
│   ├── MathVector.h
│   └── MathVector.cpp
├── documentation/
│   ├── InputSystem_SFML3.md
│   └── InputSystem_SDL3.md
└── examples/
    ├── sfml3_example.cpp
    └── sdl3_example.cpp
```

## Requirements

- CMake 3.28 or newer.
- C++23 compiler.
- Git, because CMake uses `FetchContent` to download SFML 3 and/or SDL 3.
- SFML 3, if building the SFML example.
- SDL 3, if building the SDL example.

The provided CMake setup can fetch SFML 3 and SDL 3 automatically.

## Build Instructions

This project uses CMake and can optionally fetch SFML 3 and/or SDL 3 using `FetchContent`.

### Build Both SFML 3 and SDL 3 Examples

```bash
cmake -B build -S . \
  -DDIMEBAG_FETCH_SFML3=ON \
  -DDIMEBAG_FETCH_SDL3=ON \
  -DDIMEBAG_BUILD_EXAMPLES=ON

cmake --build build
```

### Build Only the SFML 3 Example

```bash
cmake -B build -S . \
  -DDIMEBAG_FETCH_SFML3=ON \
  -DDIMEBAG_FETCH_SDL3=OFF \
  -DDIMEBAG_BUILD_EXAMPLES=ON

cmake --build build
```

### Build Only the SDL 3 Example

```bash
cmake -B build -S . \
  -DDIMEBAG_FETCH_SFML3=OFF \
  -DDIMEBAG_FETCH_SDL3=ON \
  -DDIMEBAG_BUILD_EXAMPLES=ON

cmake --build build
```

### Build Without Examples

```bash
cmake -B build -S . \
  -DDIMEBAG_BUILD_EXAMPLES=OFF

cmake --build build
```

## Important CMake Note

CMake options must be passed with two `D`s:

```bash
-DDIMEBAG_FETCH_SFML3=ON
-DDIMEBAG_FETCH_SDL3=ON
```

Do **not** write:

```bash
-DIMEBAG_FETCH_SFML3=ON
-DIMEBAG_FETCH_SDL3=ON
```

That creates the wrong variables:

```text
IMEBAG_FETCH_SFML3
IMEBAG_FETCH_SDL3
```

and CMake will warn that they were not used by the project.

## CLion Setup

Open the project folder in CLion.

Then go to:

```text
Settings → Build, Execution, Deployment → CMake
```

In the **CMake options** field, add one of the following configurations.

### CLion: Build Both Backends

```text
-DDIMEBAG_FETCH_SFML3=ON -DDIMEBAG_FETCH_SDL3=ON -DDIMEBAG_BUILD_EXAMPLES=ON
```

### CLion: Build Only SFML 3

```text
-DDIMEBAG_FETCH_SFML3=ON -DDIMEBAG_FETCH_SDL3=OFF -DDIMEBAG_BUILD_EXAMPLES=ON
```

### CLion: Build Only SDL 3

```text
-DDIMEBAG_FETCH_SFML3=OFF -DDIMEBAG_FETCH_SDL3=ON -DDIMEBAG_BUILD_EXAMPLES=ON
```

After changing the CMake options, reload the project:

```text
Right-click CMakeLists.txt → Reload CMake Project
```

or use:

```text
Tools → CMake → Reload CMake Project
```

If CLion still shows stale errors, delete the `build/` folder and reload CMake again.

## Basic SFML 3 Usage

```cpp
#include <SFML/Graphics.hpp>
#include "InputSystemSFML3.h"

enum class GameAction
{
    MoveLeft,
    MoveRight,
    Jump,
    Quit,

    COUNT
};

int main()
{
    sf::RenderWindow window(
        sf::VideoMode({800, 600}),
        "DimebagInputSystem - SFML3"
    );

    dimebag::InputSystem<GameAction> input;

    input.bindKey(sf::Keyboard::Key::A, GameAction::MoveLeft);
    input.bindKey(sf::Keyboard::Key::D, GameAction::MoveRight);
    input.bindKey(sf::Keyboard::Key::Space, GameAction::Jump);
    input.bindKey(sf::Keyboard::Key::Escape, GameAction::Quit);

    while (window.isOpen())
    {
        while (const std::optional event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
                window.close();
            }

            input.process_event(*event);
        }

        if (input.wasActionJustPressed(GameAction::Quit))
        {
            window.close();
        }

        if (input.isActionPressed(GameAction::MoveLeft))
        {
            // Move player left.
        }

        if (input.isActionPressed(GameAction::MoveRight))
        {
            // Move player right.
        }

        if (input.wasActionJustPressed(GameAction::Jump))
        {
            // Trigger jump.
        }

        window.clear();
        window.display();

        input.update();
    }
}
```

## Basic SDL 3 Usage

```cpp
#include <SDL3/SDL.h>
#include "InputSystemSDL3.h"

enum class GameAction
{
    MoveLeft,
    MoveRight,
    Jump,
    Quit,

    COUNT
};

int main()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("Failed to initialise SDL3: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "DimebagInputSystem - SDL3",
        800,
        600,
        0
    );

    if (window == nullptr)
    {
        SDL_Log("Failed to create SDL3 window: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    dimebag::InputSystem<GameAction> input;

    input.bindKey(SDL_SCANCODE_A, GameAction::MoveLeft);
    input.bindKey(SDL_SCANCODE_D, GameAction::MoveRight);
    input.bindKey(SDL_SCANCODE_SPACE, GameAction::Jump);
    input.bindKey(SDL_SCANCODE_ESCAPE, GameAction::Quit);

    bool running = true;

    while (running)
    {
        SDL_Event event;

        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT)
            {
                running = false;
            }

            input.process_event(event);
        }

        if (input.wasActionJustPressed(GameAction::Quit))
        {
            running = false;
        }

        if (input.isActionPressed(GameAction::MoveLeft))
        {
            // Move player left.
        }

        if (input.isActionPressed(GameAction::MoveRight))
        {
            // Move player right.
        }

        if (input.wasActionJustPressed(GameAction::Jump))
        {
            // Trigger jump.
        }

        input.update();
    }

    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
```

## Notes

### `update()` Must Be Called Once Per Frame

Call `input.update()` once per frame after your game logic has queried the input state.

This updates the previous-frame action states and resets per-frame mouse values such as delta and wheel movement.

### SFML 3 Key Binding

The SFML 3 backend currently binds actions using:

```cpp
sf::Keyboard::Key
```

Example:

```cpp
input.bindKey(sf::Keyboard::Key::Space, GameAction::Jump);
```

### SDL 3 Key Binding

The SDL 3 backend binds actions using:

```cpp
SDL_Scancode
```

Example:

```cpp
input.bindKey(SDL_SCANCODE_SPACE, GameAction::Jump);
```

This is useful for gameplay controls because scancodes represent physical keyboard positions.

### Event Subscriptions

You can subscribe to input changes using a callback:

```cpp
input.subscribe([](const dimebag::InputEvent<GameAction>& event)
{
    if (event.isPressed)
    {
        // Action was pressed.
    }
    else
    {
        // Action was released.
    }
});
```

This is optional. You can use polling queries only if you prefer.

## License

```text
Apache License 2.0
```
