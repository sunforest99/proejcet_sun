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

  enum class Drive
  {
    Default,
    Quadruped,
    Wheels
  };

  explicit Fortress(sf::Vector2f position, float fuel = 20.f,
                    FuelMode fuel_mode = FuelMode::Consume,
                    FortressMap map = {}, Drive drive = Drive::Default);

  void Update(const WorldMap& world, float drive, float delta_seconds);
  void ToggleAnchor();
  void SetDriveCondition(float condition);
  void Draw(sf::RenderTarget& target, const FortressArt& art) const;

  [[nodiscard]] sf::Transform RenderPose() const;
  [[nodiscard]] sf::Vector2f Position() const
  {
    return transform_.getPosition();
  }
  [[nodiscard]] sf::Vector2f Size() const
  {
    return TileGrid::TileToWorld(map_.Size());
  }
  void CollectSupplies(WorldMap& world);
  [[nodiscard]] int Scrap() const
  {
    return static_cast<int>(systems_.Stock(Supply::Scrap));
  }
  [[nodiscard]] std::optional<sf::Vector2f> TerrainSupportFoot() const;
  [[nodiscard]] State Mode() const { return state_; }
  [[nodiscard]] bool IsGrounded() const { return grounded_; }
  [[nodiscard]] bool CanRepair() const { return state_ == State::Anchored; }
  [[nodiscard]] float Fuel() const { return systems_.Stock(Supply::Fuel); }
  [[nodiscard]] std::string_view Status() const;
  void EnableOperations();
  void AdvanceOperations(float seconds, WorldMap* world = nullptr);
  void ToggleDrive();
  [[nodiscard]] Drive DriveMode() const { return drive_; }
  [[nodiscard]] const FortressSystems& Systems() const { return systems_; }
  FortressSystems& Systems() { return systems_; }
  [[nodiscard]] float Mass() const { return dry_mass_ + systems_.CargoMass(); }
  [[nodiscard]] float SupplyCapacity(Supply type) const
  {
    return systems_.Capacity(type, installed_specs_);
  }
  [[nodiscard]] float Shake() const { return shake_; }
  [[nodiscard]] float BuildSeconds() const { return build_job_.remaining; }
  [[nodiscard]] sf::Transform LocalPose() const;
  [[nodiscard]] std::string_view BuildIssue(const ModuleSpec& spec,
                                            sf::Vector2i cell) const;
  std::string_view Build(const ModuleSpec& spec, sf::Vector2i cell);
  std::string_view RemoveModule(sf::Vector2i cell);
  std::string_view AddDeck();
  [[nodiscard]] std::string_view PlatformIssue(sf::Vector2i first,
                                               sf::Vector2i last) const;
  std::string_view BuildPlatform(sf::Vector2i first, sf::Vector2i last);
  [[nodiscard]] std::string_view HullEditIssue(sf::Vector2i cell,
                                               bool place) const;
  std::string_view EditHull(sf::Vector2i cell, bool place);
  bool DamageHull(sf::Vector2i cell);
  void DebugRefill();
  bool DebugToggleFixedFuel();
  bool DebugFinishBuild();
  int DebugRepairAll();
  [[nodiscard]] int Decks() const { return map_.DeckCount(); }
  [[nodiscard]] int ReachableDecks() const { return map_.ReachableDecks(); }
  [[nodiscard]] std::string ModuleStatusAt(sf::Vector2i cell) const;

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
  struct BuildJob
  {
    const ModuleSpec* spec = nullptr;
    sf::Vector2i cell;
    float remaining = 0.f;
  };

  BuildJob build_job_{};
  FortressSystems systems_;
  std::vector<const ModuleSpec*> installed_specs_;
  std::vector<bool> accessible_modules_;
  float dry_mass_ = 0.f;
  float engine_force_ = 0.f;
  bool blade_installed_ = false;
  bool stabilizer_installed_ = false;
  bool operations_ = false;
  bool rubble_blocked_ = false;
  float shake_ = 0.f;
  float recycler_seconds_ = 0.f;
  void CollectNearby(WorldMap& world, bool scrap_only);
  bool axles_installed_ = false;
  void RefreshModules();
  std::string_view PlanPlatform(FortressMap& plan, sf::Vector2i first,
                                sf::Vector2i last) const;
  bool FinishBuild();
  float tilt_ = 0.f;
  float pose_lift_ = 0.f;
  std::optional<TerrainSupport> terrain_support_;
  bool grounded_ = false;
  bool blocked_ = false;
};
}  // namespace game

#endif
