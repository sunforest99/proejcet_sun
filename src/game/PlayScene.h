#ifndef GAME_PLAY_SCENE_H_
#define GAME_PLAY_SCENE_H_

#include <SFML/Graphics/CircleShape.hpp>
#include <SFML/Graphics/Rect.hpp>

#include "framework/Camera.h"
#include "framework/Scene.h"

namespace framework
{
class Game;
}

namespace game
{
class PlayScene final : public framework::Scene
{
 public:
  explicit PlayScene(framework::Game& game);

  void OnEvent(const sf::Event& event) override;
  void Update(float) override {}
  void Draw(sf::RenderTarget& target) const override;

 private:
  framework::Game& game_;
  framework::Camera camera_{sf::FloatRect({0.f, 0.f}, {800.f, 600.f})};
  sf::CircleShape sun_{75.f, 64};
};
}  // namespace game

#endif
