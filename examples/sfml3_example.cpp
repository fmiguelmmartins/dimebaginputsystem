//Filipe Martins 01.05.2025
#include <SFML/Graphics.hpp>

#include <iostream>
#include <optional>
#include <string_view>

#include "InputSystemSFML3.h"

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
    sf::RenderWindow window(sf::VideoMode({800, 600}), "DimebagInputSystem - SFML3 Example");

    dimebag::InputSystem<GameAction> input;

    input.bindKey(sf::Keyboard::Key::W, GameAction::MoveUp);
    input.bindKey(sf::Keyboard::Key::S, GameAction::MoveDown);
    input.bindKey(sf::Keyboard::Key::A, GameAction::MoveLeft);
    input.bindKey(sf::Keyboard::Key::D, GameAction::MoveRight);
    input.bindKey(sf::Keyboard::Key::Space, GameAction::Jump);
    input.bindKey(sf::Keyboard::Key::Escape, GameAction::Quit);

    input.bindMouseButton(sf::Mouse::Button::Left, GameAction::Shoot);

    input.subscribe([](const dimebag::InputEvent<GameAction>& event)
    {
        std::cout << "SFML3 event: " << actionName(event.action) << (event.isPressed ? " pressed" : " released") << '\n';
    });

    sf::CircleShape player(25.f);
    player.setFillColor(sf::Color::Green);
    player.setPosition({375.f, 275.f});

    sf::Clock clock;

    while (window.isOpen())
    {
        const float dt = clock.restart().asSeconds();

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

        constexpr float speed = 250.f;

        sf::Vector2f velocity{0.f, 0.f};

        if (input.isActionPressed(GameAction::MoveUp))
            velocity.y -= speed;

        if (input.isActionPressed(GameAction::MoveDown))
            velocity.y += speed;

        if (input.isActionPressed(GameAction::MoveLeft))
            velocity.x -= speed;

        if (input.isActionPressed(GameAction::MoveRight))
            velocity.x += speed;

        player.move(velocity * dt);

        if (input.wasActionJustPressed(GameAction::Jump))
        {
            std::cout << "SFML3: Jump just pressed\n";
        }

        if (input.wasActionJustPressed(GameAction::Shoot))
        {
            const auto& mouse = input.mouse();

            std::cout << "SFML3: Shoot at mouse position: " << mouse.position.x << ", " << mouse.position.y << '\n';
        }

        const auto& mouse = input.mouse();

        if (mouse.delta.x != 0 || mouse.delta.y != 0)
        {
            std::cout << "SFML3 raw mouse delta: " << mouse.delta.x << ", " << mouse.delta.y << '\n';
        }

        window.clear(sf::Color::Black);
        window.draw(player);
        window.display();

        input.update();
    }

    return 0;
}
