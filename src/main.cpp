#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <SFML/Network.hpp>
#include <SFML/System.hpp>
#include <SFML/Window.hpp>

int main()
{
    sf::RenderWindow window(sf::VideoMode({800, 600}), "project_sun");
    window.setVerticalSyncEnabled(true);

    sf::CircleShape sun(75.f, 64);
    sun.setFillColor(sf::Color(255, 195, 74));
    sun.setPosition({325.f, 225.f});

    while (window.isOpen())
    {
        while (const auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                window.close();
        }

        if (window.isOpen())
        {
            window.clear(sf::Color(24, 32, 50));
            window.draw(sun);
            window.display();
        }
    }
}
