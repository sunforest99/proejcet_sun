// Fortress는 성채의 이동, 연료, 구동부와 정박 상태를 관리한다.
#ifndef GAME_FORTRESS_H_
#define GAME_FORTRESS_H_

#include <SFML/Graphics/Transform.hpp>
#include <SFML/System/Vector2.hpp>

#include <optional>
#include <string_view>

#include "FortressMap.h"
#include "framework/Collider.h"
#include "framework/Physics.h"
#include "framework/Transform.h"

namespace sf
{
class RenderTarget;
}

namespace game
{
class WorldMap;

class Fortress
{
 public:
  enum class State { Travel, Anchoring, Anchored, Retracting };
  enum class FuelMode { Consume, Fixed };
  static constexpr int kMaxStepTiles = 2;

  explicit Fortress(sf::Vector2f position, float fuel = 20.f,
                    FuelMode fuel_mode = FuelMode::Consume);

  void Update(const WorldMap& world, float drive, float delta_seconds);
  void ToggleAnchor();
  void SetDriveCondition(float condition);
  void Draw(sf::RenderTarget& target) const;

  [[nodiscard]] sf::Transform RenderPose() const;
  [[nodiscard]] sf::Vector2f Position() const { return transform_.getPosition(); }
  [[nodiscard]] sf::Vector2f CrewSpawn(sf::Vector2f size) const { return Position() + map_.PlayerSpawn(size); }
  [[nodiscard]] std::optional<sf::Vector2f> TerrainSupportFoot() const;
  [[nodiscard]] State Mode() const { return state_; }
  [[nodiscard]] bool IsGrounded() const { return grounded_; }
  [[nodiscard]] bool CanRepair() const { return state_ == State::Anchored; }
  [[nodiscard]] float Fuel() const { return fuel_; }
  [[nodiscard]] std::string_view Status() const;

 private:
  struct TerrainSupport
  {
    sf::Vector2f joint;
    sf::Vector2f foot;
  };

  void UpdateTilt(sf::Vector2f movement, float downhill_angle, float delta_seconds);

  FortressMap map_;
  framework::Transform transform_;
  framework::Physics physics_;
  framework::Collider hull_{{{0.f, 0.f}, TileGrid::TileToWorld(FortressMap::kSize)}};
  State state_ = State::Travel;
  float anchor_progress_ = 0.f;
  float drive_condition_ = 1.f;
  FuelMode fuel_mode_;
  float fuel_;
  float tilt_ = 0.f;
  float target_tilt_ = 0.f;
  float tilt_time_ = 0.f;
  float tilt_pivot_ = 0.5f;
  std::optional<TerrainSupport> terrain_support_;
  bool grounded_ = false;
  bool blocked_ = false;
};
}  // namespace game

#endif
