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
Game::Game(std::filesystem::path asset_root, sf::Vector2u window_size)  // 창을 열고 자산 경로를 설정한다.
    : window_(sf::VideoMode(window_size), "project_sun"),
      resources_(std::move(asset_root))
{
  window_.setVerticalSyncEnabled(true);
}

Game::~Game() { Close(); }                  // 객체가 종료될 때 소유한 상태와 리소스를 정리한다.

void Game::Close()                          // 씬과 리소스 정리 후 게임 창 종료.
{
  next_scene_.reset();                      // Scenes can own secondary windows and keep references to cached textures.
  scene_.reset();
  resources_.Clear();
  if (window_.isOpen()) window_.close();
}

void Game::ChangeScene(std::unique_ptr<Scene> next_scene)  // 현재 프레임이 끝난 뒤 화면을 교체하도록 예약.
{
  next_scene_ = std::move(next_scene);
}

void Game::Run(std::unique_ptr<Scene> initial_scene)  // 게임 창의 이벤트·갱신·렌더링 루프 실행.
{
  scene_ = std::move(initial_scene);
  next_scene_.reset();
  sf::Clock frameClock;                     // 프레임 경과 시간을 재는 시계.
  spdlog::info("Game loop started");

  while (window_.isOpen() && scene_)
  {
    input_.BeginFrame();
    while (const auto event = window_.pollEvent())  // 이벤트이며 다음 처리 조건을 판단할 때 읽는다.
    {
      if (event->is<sf::Event::Closed>())
      {
        Close();
        spdlog::info("Game window closed");
        return;
      }
      input_.HandleEvent(*event);
      scene_->OnEvent(*event);
    }

    float deltaSec = frameClock.restart().asSeconds();
    scene_->Update(deltaSec);

    if (next_scene_)                        // Let the current scene finish its callbacks before destroying it.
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
