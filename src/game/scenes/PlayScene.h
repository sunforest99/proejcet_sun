#ifndef GAME_PLAY_SCENE_H_
#define GAME_PLAY_SCENE_H_

#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/Text.hpp>

#include <cstdint>
#include <string_view>

#include "game/world/Fortress.h"
#include "game/world/WorldMap.h"
#include "framework/Camera.h"
#include "framework/Scene.h"

namespace sf
{
class Font;
}

namespace framework
{
class Game;
}

namespace game
{
class PlayScene final : public framework::Scene
{
 public:
  PlayScene(framework::Game& game, std::uint32_t seed);

  void OnEvent(const sf::Event& event) override;
  void Update(float delta_seconds) override;
  void Draw(sf::RenderTarget& target) const override;

 private:
  static constexpr sf::Vector2f kViewSize{800.f, 600.f};

  void SetCameraCenter(sf::Vector2f center);
  void UpdateDriveHud();

  framework::Game& game_;
  framework::Camera camera_{sf::FloatRect({0.f, 0.f}, kViewSize)};
  sf::Vector2f camera_center_{};
  float camera_speed_ = 960.f;
  float camera_zoom_ = 1.f;
  WorldMap world_;
  const sf::Font& minimap_font_;
  Fortress fortress_;
  sf::Text drive_hud_;
  int displayed_fuel_tenths_ = -1;
  std::string_view displayed_status_;
  bool follow_fortress_ = true;
  sf::RectangleShape player_{{24.f, 54.f}};
};
}  // namespace game

#endif
