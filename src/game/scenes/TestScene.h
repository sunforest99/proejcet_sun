#ifndef GAME_TEST_SCENE_H_
#define GAME_TEST_SCENE_H_

#include <SFML/Audio/Sound.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/Text.hpp>
#include <cstddef>
#include <vector>

#include "framework/Button.h"
#include "framework/Camera.h"
#include "framework/Collider.h"
#include "framework/Physics.h"
#include "framework/Scene.h"
#include "framework/Sprite.h"
#include "framework/SpriteAnimation.h"
#include "framework/TileMap.h"
#include "framework/TriggerTracker.h"

namespace framework
{
class Game;
}

namespace game
{
class TestScene final : public framework::Scene
{
 public:
  explicit TestScene(framework::Game& game);

  void OnEvent(const sf::Event& event) override;
  void Update(float delta_seconds) override;
  void Draw(sf::RenderTarget& target) const override;
  static void RunChecks(framework::Game& game); 

 private:
  void Reset();
  void UpdateShake(float step);
  void DrawShakeObjects(sf::RenderTarget& target) const;
  void SetCheckpointCount(std::size_t count);

  framework::Game& game_;
  framework::TileMap map_;
  framework::Camera camera_;
  framework::Sprite player_;
  framework::SpriteAnimation flap_;
  framework::Physics body_;
  framework::Collider player_collider_{{{5.f, 0.f}, {22.f, 24.f}}};
  framework::Collider checkpoint_collider_{{{0.f, 0.f}, {20.f, 30.f}},
                                           framework::Collider::Mode::Trigger};
  framework::TriggerTracker triggers_;
  std::vector<sf::RectangleShape> checkpoints_;
  sf::RectangleShape furniture_{{52.f, 30.f}};
  framework::Physics furniture_body_;
  framework::Collider furniture_collider_{{{0.f, 0.f}, {52.f, 30.f}}};
  sf::RectangleShape lamp_cord_{{4.f, 70.f}};
  sf::RectangleShape lamp_shade_{{44.f, 15.f}};
  float shake_remaining_ = 0.f;
  float shake_ = 0.f;
  sf::Sound checkpoint_sound_;
  sf::Text status_;
  framework::Button start_;
  std::size_t checkpoint_count_ = 0;
  bool started_ = false;
  bool grounded_ = false;
};
}  // namespace game

#endif
