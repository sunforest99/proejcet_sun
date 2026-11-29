// Fortress는 성채의 이동, 연료, 구동부와 정박 상태를 관리한다.
#ifndef GAME_FORTRESS_H_
#define GAME_FORTRESS_H_

#include <SFML/Graphics/Transform.hpp>
#include <SFML/System/Vector2.hpp>
#include <array>
#include <optional>
#include <string_view>

#include "FortressMap.h"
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
  enum class State
  {
    Travel,
    Anchoring,
    Anchored,
    Retracting
  };
  enum class FuelMode
  {
    Consume,
    Fixed
  };

  enum class Drive { Default, Quadruped };

  explicit Fortress(sf::Vector2f position, float fuel = 20.f,
                    FuelMode fuel_mode = FuelMode::Consume, FortressMap map = {},
                    Drive drive = Drive::Default);

  void Update(const WorldMap& world, float drive, float delta_seconds);
  void ToggleAnchor();
  void SetDriveCondition(float condition);
  void Draw(sf::RenderTarget& target) const;

  [[nodiscard]] sf::Transform RenderPose() const;
  [[nodiscard]] sf::Vector2f Position() const
  {
    return transform_.getPosition();
  }
  [[nodiscard]] sf::Vector2f Size() const { return TileGrid::TileToWorld(map_.Size()); }
  void CollectSupplies(WorldMap& world);
  [[nodiscard]] int Scrap() const { return scrap_; }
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

  struct Leg
  {
    sf::Vector2f foot;
    sf::Vector2f start;
    sf::Vector2f goal;
  };

  void UpdateWalkingPose(const WorldMap& world, float step);
  void DrawLegs(sf::RenderTarget& target) const;
  void UpdateTerrainPose(const WorldMap& world, float step);

  FortressMap map_;
  Drive drive_;
  std::array<Leg, 4> legs_{};
  bool legs_initialized_ = false;
  int swing_leg_ = -1;
  float swing_progress_ = 0.f;
  float walking_body_y_ = 0.f;
  framework::Transform transform_;
  sf::Vector2f velocity_{};
  State state_ = State::Travel;
  float anchor_progress_ = 0.f;
  float drive_condition_ = 1.f;
  FuelMode fuel_mode_;
  float fuel_;
  int scrap_ = 0;
  float tilt_ = 0.f;
  float pose_lift_ = 0.f;
  std::optional<TerrainSupport> terrain_support_;
  bool grounded_ = false;
  bool blocked_ = false;
};
}  // namespace game

#endif
