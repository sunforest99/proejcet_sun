#include "Game.h"

#include <spdlog/spdlog.h>

#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Clock.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/VideoMode.hpp>
#include <utility>

#include "Scene.h"

namespace framework
{
Game::Game(std::filesystem::path asset_root)
    : window_(sf::VideoMode({800, 600}), "project_sun"),
      resources_(std::move(asset_root))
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
  spdlog::info("Game loop started");

  while (window_.isOpen() && scene_)
  {
    input_.BeginFrame();
    while (const auto event = window_.pollEvent())
    {
      if (event->is<sf::Event::Closed>())
      {
        window_.close();
        spdlog::info("Game window closed");
        return;
      }
      input_.HandleEvent(*event);
      scene_->OnEvent(*event);
    }

    scene_->Update(frameClock.restart().asSeconds());

    // Let the current scene finish its callbacks before destroying it.
    if (next_scene_)
    {
      scene_ = std::move(next_scene_);
      spdlog::debug("Scene changed");
    }

    window_.clear(sf::Color(24, 32, 50));
    scene_->Draw(window_);
    window_.display();
  }
}
}  // namespace framework
