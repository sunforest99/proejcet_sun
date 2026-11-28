#include "Game.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Clock.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/VideoMode.hpp>

#include <utility>

#include "Scene.h"

namespace framework
{
Game::Game() : window_(sf::VideoMode({800, 600}), "project_sun")
{
  window_.setVerticalSyncEnabled(true);
}

Game::~Game() = default;

void Game::ChangeScene(std::unique_ptr<Scene> next_scene)
{
  next_scene_ = std::move(next_scene);
}

void Game::Run(std::unique_ptr<Scene> initial_scene)
{
  scene_ = std::move(initial_scene);
  next_scene_.reset();
  sf::Clock frameClock;

  while (window_.isOpen() && scene_)
  {
    while (const auto event = window_.pollEvent())
    {
      if (event->is<sf::Event::Closed>())
      {
        window_.close();
        return;
      }
      scene_->OnEvent(*event);
    }

    scene_->Update(frameClock.restart().asSeconds());

    // Let the current scene finish its callbacks before destroying it.
    if (next_scene_)
      scene_ = std::move(next_scene_);

    window_.clear(sf::Color(24, 32, 50));
    scene_->Draw(window_);
    window_.display();
  }
}
}  // namespace framework
