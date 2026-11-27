#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Window/Event.hpp>

#include "framework/Camera.h"
#include "framework/Game.h"
#include "framework/Scene.h"

namespace
{
class PlayScene final : public framework::Scene
{
 public:
  explicit PlayScene(framework::Game& game) : game_(game)
  {
    sun_.setFillColor(sf::Color(255, 195, 74));
    sun_.setPosition({325.f, 225.f});
  }

  void OnEvent(const sf::Event& event) override;

  void Update(float) override {}

  void Draw(sf::RenderTarget& target) const override
  {
    camera_.Apply(target);
    target.draw(sun_);
  }

 private:
  framework::Game& game_;
  framework::Camera camera_{sf::FloatRect({0.f, 0.f}, {800.f, 600.f})};
  sf::CircleShape sun_{75.f, 64};
};
class MenuScene final : public framework::Scene
{
 public:
  explicit MenuScene(framework::Game& game) : game_(game)
  {
    start_marker_.setFillColor(sf::Color(90, 175, 235));
    start_marker_.setPosition({310.f, 275.f});
  }

  void OnEvent(const sf::Event& event) override
  {
    const auto* key = event.getIf<sf::Event::KeyPressed>();
    if (key && key->scancode == sf::Keyboard::Scancode::Enter)
      game_.ChangeScene(std::make_unique<PlayScene>(game_));
  }

  void Update(float) override {}

  void Draw(sf::RenderTarget& target) const override
  {
    target.setView(target.getDefaultView());
    target.draw(start_marker_);
  }

 private:
  framework::Game& game_;
  sf::RectangleShape start_marker_{{180.f, 50.f}};
};

void PlayScene::OnEvent(const sf::Event& event)
{
  const auto* key = event.getIf<sf::Event::KeyPressed>();
  if (key && key->scancode == sf::Keyboard::Scancode::Escape)
    game_.ChangeScene(std::make_unique<MenuScene>(game_));
}
}  // namespace

int main()
{
  framework::Game game;
  game.Run(std::make_unique<MenuScene>(game));
}
