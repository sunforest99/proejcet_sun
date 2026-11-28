#include "PlayScene.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>

#include <memory>

#include "MenuScene.h"
#include "framework/Game.h"

namespace game
{
PlayScene::PlayScene(framework::Game& game) : game_(game)
{
  sun_.setFillColor(sf::Color(255, 195, 74));
  sun_.setPosition({325.f, 225.f});
}

void PlayScene::OnEvent(const sf::Event& event)
{
  const auto* key = event.getIf<sf::Event::KeyPressed>();
  if (key && key->scancode == sf::Keyboard::Scancode::Escape)
    game_.ChangeScene(std::make_unique<MenuScene>(game_));
}

void PlayScene::Draw(sf::RenderTarget& target) const
{
  camera_.Apply(target);
  target.draw(sun_);
}
}  // namespace game
