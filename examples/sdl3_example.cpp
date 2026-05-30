//Filipe Martins 01.05.2025
#include <SDL3/SDL.h>

#include <iostream>
#include <string_view>

#include "InputSystemSDL3.h"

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

constexpr std::string_view actionName(const GameAction action)
{
    switch (action)
    {
        case GameAction::MoveUp: return "MoveUp";
        case GameAction::MoveDown: return "MoveDown";
        case GameAction::MoveLeft: return "MoveLeft";
        case GameAction::MoveRight: return "MoveRight";
        case GameAction::Jump: return "Jump";
        case GameAction::Shoot: return "Shoot";
        case GameAction::Quit: return "Quit";
        case GameAction::COUNT: return "COUNT";
    }

    return "Unknown";
}

int main()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("Failed to initialise SDL3: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "DimebagInputSystem - SDL3 Example", 800, 600, 0);

    if (window == nullptr)
    {
        SDL_Log("Failed to create SDL3 window: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    dimebag::InputSystem<GameAction> input;

    input.bindKey(SDL_SCANCODE_W, GameAction::MoveUp);
    input.bindKey(SDL_SCANCODE_S, GameAction::MoveDown);
    input.bindKey(SDL_SCANCODE_A, GameAction::MoveLeft);
    input.bindKey(SDL_SCANCODE_D, GameAction::MoveRight);
    input.bindKey(SDL_SCANCODE_SPACE, GameAction::Jump);
    input.bindKey(SDL_SCANCODE_ESCAPE, GameAction::Quit);

    input.bindMouseButton(SDL_BUTTON_LEFT, GameAction::Shoot);

    input.subscribe([](const dimebag::InputEvent<GameAction>& event)
    {
        std::cout << "SDL3 event: " << actionName(event.action) << (event.isPressed ? " pressed" : " released") << '\n';
    });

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

        if (input.isActionPressed(GameAction::MoveUp))
        {
            std::cout << "SDL3: moving up\n";
        }

        if (input.isActionPressed(GameAction::MoveDown))
        {
            std::cout << "SDL3: moving down\n";
        }

        if (input.isActionPressed(GameAction::MoveLeft))
        {
            std::cout << "SDL3: moving left\n";
        }

        if (input.isActionPressed(GameAction::MoveRight))
        {
            std::cout << "SDL3: moving right\n";
        }

        if (input.wasActionJustPressed(GameAction::Jump))
        {
            std::cout << "SDL3: Jump just pressed\n";
        }

        if (input.wasActionJustPressed(GameAction::Shoot))
        {
            const auto& mouse = input.mouse();

            std::cout << "SDL3: Shoot at mouse position: " << mouse.position.x << ", " << mouse.position.y << '\n';
        }

        const auto& mouse = input.mouse();

        if (mouse.delta.x != 0.f || mouse.delta.y != 0.f)
        {
            std::cout << "SDL3 mouse delta: " << mouse.delta.x << ", " << mouse.delta.y << '\n';
        }

        if (mouse.wheel.x != 0.f || mouse.wheel.y != 0.f)
        {
            std::cout << "SDL3 mouse wheel: " << mouse.wheel.x << ", " << mouse.wheel.y << '\n';
        }

        input.update();
    }

    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
