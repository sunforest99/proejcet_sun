#include "MenuScene.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <memory>

#include "PlayScene.h"
#include "TestScene.h"
#include "framework/Game.h"

namespace game
{
MenuScene::MenuScene(framework::Game& game) : game_(game)
{
  start_marker_.setFillColor(sf::Color(90, 175, 235));
  start_marker_.setPosition({310.f, 275.f});
}

void MenuScene::OnEvent(const sf::Event& event)
{
  const auto* key = event.getIf<sf::Event::KeyPressed>();
  if (key && key->scancode == sf::Keyboard::Scancode::Enter)
    game_.ChangeScene(std::make_unique<PlayScene>(game_));
  else if (key && key->scancode == sf::Keyboard::Scancode::F2)
    game_.ChangeScene(std::make_unique<TestScene>(game_));
}

void MenuScene::Draw(sf::RenderTarget& target) const
{
  target.setView(target.getDefaultView());
  target.draw(start_marker_);
}
}  // namespace game
