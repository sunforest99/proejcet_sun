// 메뉴 입력을 받아 플레이 씬 전환을 예약하고 시작 표시를 그린다.

#include "MenuScene.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <cstdint>
#include <exception>
#include <memory>
#include <random>
#include <spdlog/spdlog.h>

#include "PlayScene.h"
#include "game/JourneySave.h"
#include "framework/Game.h"

namespace game
{
MenuScene::MenuScene(framework::Game& game)
    : game_(game), controls_(game.GetResources().GetFont("tuffy.ttf"), "Enter: New journey   R: Continue", 20)
{
  start_marker_.setFillColor(sf::Color(90, 175, 235));
  start_marker_.setPosition({310.f, 275.f});
  controls_.setPosition({310.f, 344.f});
}

void MenuScene::OnEvent(const sf::Event& event)  // 입력이 들어오면 Game에 씬 교체를 요청한다. 실제 교체는 프레임 갱신 뒤에 일어난다.
{
  const auto* key = event.getIf<sf::Event::KeyPressed>();  // 키.
  if (key && (key->scancode == sf::Keyboard::Scancode::Enter ||
              key->scancode == sf::Keyboard::Scancode::R))
  {
    try
    {
      if (key->scancode == sf::Keyboard::Scancode::R)
        game_.ChangeScene(JourneySave::Read(game_, JourneySave::DefaultPath()));
      else
        game_.ChangeScene(std::make_unique<PlayScene>(game_, static_cast<std::uint32_t>(std::random_device{}())));
    }
    catch (const std::exception& error)
    {
      spdlog::error("Cannot start play: {}", error.what());
      controls_.setString(std::string("Enter: New journey   R: Continue\n\n") +
                          "Cannot start play: " + error.what());
    }
  }
}

void MenuScene::Draw(sf::RenderTarget& target) const  // 메뉴에 시작 표시를 그린다.
{
  target.setView(target.getDefaultView());
  target.draw(start_marker_);
  target.draw(controls_);
}
}  // namespace game
