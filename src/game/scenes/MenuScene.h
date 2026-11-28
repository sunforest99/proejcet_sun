#ifndef GAME_MENU_SCENE_H_
#define GAME_MENU_SCENE_H_

#include <SFML/Graphics/RectangleShape.hpp>

#include "framework/Scene.h"

namespace framework
{
class Game;
}

namespace game
{
class MenuScene final : public framework::Scene
{
 public:
  explicit MenuScene(framework::Game& game);

  void OnEvent(const sf::Event& event) override;
  void Update(float) override {}
  void Draw(sf::RenderTarget& target) const override;

 private:
  framework::Game& game_;
  sf::RectangleShape start_marker_{{180.f, 50.f}};
};
}  // namespace game

#endif
