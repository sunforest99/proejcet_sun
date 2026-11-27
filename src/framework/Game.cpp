#include "Game.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Clock.hpp>
#include <SFML/Window/Event.hpp>

#include "Scene.h"

namespace framework
{
Game::Game() : window_(sf::VideoMode({800, 600}), "project_sun")
{
  window_.setVerticalSyncEnabled(true);
}

void Game::run(Scene& scene)
{
  sf::Clock frameClock;

  while (window_.isOpen())
  {
    while (const auto event = window_.pollEvent())
    {
      if (event->is<sf::Event::Closed>())
      {
        window_.close();
        return;
      }
    }

    scene.update(frameClock.restart().asSeconds());

    window_.clear(sf::Color(24, 32, 50));
    scene.draw(window_);
    window_.display();
  }
}
}  // namespace framework
