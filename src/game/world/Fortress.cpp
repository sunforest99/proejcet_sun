#include "Fortress.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/System/Angle.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "WorldMap.h"

namespace game
{
namespace
{
constexpr float kDriveSpeed = 144.f;
constexpr float kAcceleration = 320.f;
constexpr float kGravity = 540.f;
constexpr float kPixelsPerFuel = 64.f;
constexpr float kAnchorSeconds = 0.6f;
constexpr float kFuelEpsilon = 0.0001f;
constexpr float kTile = TileGrid::kTileSize;
constexpr float kContactTolerance = 0.01f;

// A linear surface can only reach its highest point at an end of a segment.
float HighestGround(const WorldMap& world, float left, float right)
{
  const int first = TileGrid::WorldToTile({left, 0.f}).x;
  const int last = static_cast<int>(std::ceil(right / kTile)) - 1;
  float ground = world.GroundAt((left + right) / 2.f);
  for (int column = first; column <= last; ++column)
  {
    const auto surface = world.SurfaceAt(column);
    const float origin = column * kTile;
    ground = std::min({ground, surface.Height(std::max(0.f, left - origin)),
                       surface.Height(std::min(kTile, right - origin))});
  }
  return ground;
}

constexpr std::array<float, 4> kHipPositions{0.14f, 0.39f, 0.61f, 0.86f};
constexpr float kWalkingLift = 32.f;
constexpr float kFootHalfWidth = 9.f;

float FootHeight(const WorldMap& world, float x)
{
  return HighestGround(world, x - kFootHalfWidth, x + kFootHalfWidth);
}

// A line and a terrain segment reach their largest overlap at an endpoint.
float TerrainOverlap(const WorldMap& world, sf::Vector2f left, sf::Vector2f right)
{
  const int first = TileGrid::WorldToTile(left).x;
  const int last = static_cast<int>(std::ceil(right.x / kTile)) - 1;
  const float slope = (right.y - left.y) / (right.x - left.x);
  float overlap = left.y - world.GroundAt(left.x);
  for (int column = first; column <= last; ++column)
  {
    const float origin = column * kTile;
    const auto surface = world.SurfaceAt(column);
    for (float x : {std::max(left.x, origin), std::min(right.x, origin + kTile)})
      overlap = std::max(overlap, left.y + (x - left.x) * slope - surface.Height(x - origin));
  }
  return overlap;
}
}  // namespace

Fortress::Fortress(sf::Vector2f position, float fuel, FuelMode fuel_mode, FortressMap map, Drive drive)
    : map_(std::move(map)), drive_(drive), fuel_mode_(fuel_mode)
{
  transform_.setPosition(position);
  systems_.Stock(Supply::Fuel) = fuel_mode == FuelMode::Fixed ? 100.f : std::max(0.f, fuel);
  systems_.Stock(Supply::Scrap) = 0.f;
  RefreshModules();
}

void Fortress::RefreshModules()
{
  installed_specs_ = map_.Specs();
  accessible_modules_ = map_.ModuleAccessibility();
  systems_.InvalidateActivity();
  dry_mass_ = map_.DryMass();
  blade_installed_ = map_.Has("dozer_plow");
  axles_installed_ = map_.Has("wheel_axle");
  stabilizer_installed_ = map_.Has("stabilizer");
  engine_force_ = 0.f;
  for (std::size_t module_index = 0; module_index < installed_specs_.size(); ++module_index)
    if (accessible_modules_[module_index] && installed_specs_[module_index]->id == "diesel_engine")
      engine_force_ += 400.f;
}

void Fortress::EnableOperations()
{
  operations_ = true;
  systems_ = FortressSystems{};
  if (fuel_mode_ == FuelMode::Fixed) systems_.Stock(Supply::Fuel) = 100.f;
  AdvanceOperations(0.f);
}

void Fortress::AdvanceOperations(float seconds, WorldMap* world)
{
  if (!operations_) return;
  if (fuel_mode_ == FuelMode::Fixed) systems_.Stock(Supply::Fuel) = 100.f;
  if (build_job_.spec && CanRepair())
  {
    build_job_.remaining = std::max(0.f, build_job_.remaining - seconds);
    if (build_job_.remaining == 0.f) FinishBuild();
  }
  const bool at_water = world && world->AtWater(Position().x, Position().x + Size().x);
  systems_.Advance(seconds, installed_specs_, shake_, CanRepair(), at_water, accessible_modules_);
  bool recycler_running = false;
  if (world && CanRepair())
    for (std::size_t module_index = 0; module_index < installed_specs_.size(); ++module_index)
      recycler_running |= installed_specs_[module_index]->id == "scrap_recycler" &&
                          systems_.Activity(module_index) == ModuleActivity::Running;

  recycler_seconds_ = recycler_running ? recycler_seconds_ + seconds : 0.f;
  while (world && recycler_seconds_ >= 10.f)
  {
    recycler_seconds_ -= 10.f;
    CollectNearby(*world, true);
  }
  if (fuel_mode_ == FuelMode::Fixed) systems_.Stock(Supply::Fuel) = 100.f;
}

bool Fortress::FinishBuild()
{
  if (!build_job_.spec) return false;
  const auto& spec = *build_job_.spec;
  const bool valid = map_.PlacementIssue(spec, build_job_.cell).empty();
  if (valid)
    map_.Install(spec, build_job_.cell);
  else
  {
    systems_.Stock(Supply::Scrap) += spec.cost.scrap;
    systems_.Stock(Supply::Metal) += spec.cost.metal;
    systems_.Stock(Supply::Parts) += spec.cost.parts;
  }
  build_job_ = {};
  RefreshModules();
  return valid;
}

void Fortress::DebugRefill()
{
  for (std::size_t supply_index = 0; supply_index < static_cast<std::size_t>(Supply::Count); ++supply_index)
  {
    const auto supply = static_cast<Supply>(supply_index);
    systems_.Stock(supply) = std::max(systems_.Stock(supply), 500.f);
  }
  if (fuel_mode_ == FuelMode::Fixed) systems_.Stock(Supply::Fuel) = 100.f;
}

bool Fortress::DebugToggleFixedFuel()
{
  fuel_mode_ = fuel_mode_ == FuelMode::Fixed ? FuelMode::Consume : FuelMode::Fixed;
  if (fuel_mode_ == FuelMode::Fixed) systems_.Stock(Supply::Fuel) = 100.f;
  return fuel_mode_ == FuelMode::Fixed;
}

bool Fortress::DebugFinishBuild()
{
  return FinishBuild();
}

int Fortress::DebugRepairAll()
{
  const int count = map_.RestoreBreaches();
  if (count != 0) RefreshModules();
  return count;
}

void Fortress::ToggleDrive()
{
  if (!CanRepair()) return;
  if (drive_ == Drive::Quadruped && !axles_installed_) return;
  drive_ = drive_ == Drive::Quadruped ? Drive::Wheels : Drive::Quadruped;
  tilt_ = pose_lift_ = 0.f;
  terrain_support_.reset();
  legs_initialized_ = false;
  swing_leg_ = -1;
}

sf::Transform Fortress::LocalPose() const
{
  auto pose = RenderPose();
  pose.translate(Position());
  return pose;
}

std::string_view Fortress::BuildIssue(const ModuleSpec& spec, sf::Vector2i cell) const
{
  if (!spec.buildable) return "Module must be acquired";
  if (!CanRepair()) return "Anchor before building";
  if (build_job_.spec) return "Construction already in progress";
  if (const auto issue = map_.PlacementIssue(spec, cell); !issue.empty()) return issue;
  if (!systems_.CanAfford(spec)) return "Not enough scrap, metal or parts";
  return {};
}

std::string_view Fortress::Build(const ModuleSpec& spec, sf::Vector2i cell)
{
  if (const auto issue = BuildIssue(spec, cell); !issue.empty()) return issue;
  systems_.Pay(spec);
  build_job_ = {&spec, cell, 3.f * spec.size.x * spec.size.y};
  return "Construction started";
}

std::string_view Fortress::RemoveModule(sf::Vector2i cell)
{
  if (!CanRepair()) return "Anchor before removing";
  if (build_job_.spec) return "Construction already in progress";
  if (!map_.ModuleIndexAt(cell)) return "No removable module";
  if (!map_.Remove(cell)) return "Removal would cut access or detach modules";
  RefreshModules();
  return "Module removed";
}

std::string_view Fortress::AddDeck()
{
  if (!CanRepair()) return "Anchor before expanding";
  if (build_job_.spec) return "Construction already in progress";
  if (const auto issue = map_.DeckAdditionIssue(); !issue.empty()) return issue;
  auto& scrap = systems_.Stock(Supply::Scrap);
  constexpr float kDeckCost = 20.f;
  if (scrap < kDeckCost) return "Deck needs 20 scrap";

  const float previous_height = Size().y;
  map_.AddDeck();
  transform_.setPosition(Position() - sf::Vector2f(0.f, Size().y - previous_height));
  scrap -= kDeckCost;
  RefreshModules();
  return "Deck added. Install a ladder below it";
}

std::string_view Fortress::PlanPlatform(FortressMap& plan, sf::Vector2i first, sf::Vector2i last) const
{
  if (!CanRepair()) return "Press E to anchor before building";
  if (build_job_.spec) return "Construction already in progress";
  if (first.y != last.y) return "Platform ends must be on the same row";
  const int length = std::abs(last.x - first.x) + 1;
  if (systems_.Stock(Supply::Scrap) < length) return "Platform needs one scrap per tile";
  return plan.PlacePlatform(first, last);
}

std::string_view Fortress::PlatformIssue(sf::Vector2i first, sf::Vector2i last) const
{
  auto plan = map_;
  return PlanPlatform(plan, first, last);
}

std::string_view Fortress::BuildPlatform(sf::Vector2i first, sf::Vector2i last)
{
  auto plan = map_;
  if (const auto issue = PlanPlatform(plan, first, last); !issue.empty()) return issue;
  map_ = std::move(plan);
  systems_.Stock(Supply::Scrap) -= std::abs(last.x - first.x) + 1;
  RefreshModules();
  return "Platform built";
}

std::string_view Fortress::HullEditIssue(sf::Vector2i cell, bool place) const
{
  if (!CanRepair()) return "Anchor before editing hull";
  if (build_job_.spec) return "Construction already in progress";
  if (const auto issue = map_.HullEditIssue(cell, place); !issue.empty()) return issue;
  if (place && systems_.Stock(Supply::Scrap) < 1.f) return "Hull block needs 1 scrap";
  return {};
}

std::string_view Fortress::EditHull(sf::Vector2i cell, bool place)
{
  if (const auto issue = HullEditIssue(cell, place); !issue.empty()) return issue;
  const bool repair = map_.IsBreach(cell);
  map_.EditHull(cell, place);
  if (place) systems_.Stock(Supply::Scrap) -= 1.f;
  RefreshModules();
  return repair ? "Breach repaired" : place ? "Hull block placed" : "Hull block removed";
}

bool Fortress::DamageHull(sf::Vector2i cell)
{
  if (!map_.DamageHull(cell)) return false;
  RefreshModules();
  return true;
}

std::string Fortress::ModuleStatusAt(sf::Vector2i cell) const
{
  const auto index = map_.ModuleIndexAt(cell);
  if (!index || *index >= installed_specs_.size()) return {};
  const auto activity = accessible_modules_[*index]
      ? systems_.Activity(*index) : ModuleActivity::NoAccess;
  const char* status = "Running";
  switch (activity)
  {
    case ModuleActivity::Running: break;
    case ModuleActivity::Pending: status = "Awaiting operation tick"; break;
    case ModuleActivity::NoSunlight: status = "Requires daylight"; break;
    case ModuleActivity::NoPower: status = "No power"; break;
    case ModuleActivity::NoCrew: status = "No crew"; break;
    case ModuleActivity::NoFuel: status = "No fuel"; break;
    case ModuleActivity::NeedsWater: status = "Requires a nearby spring"; break;
    case ModuleActivity::NeedsAnchor: status = "Requires anchoring"; break;
    case ModuleActivity::NoAccess: status = "Deck is unreachable"; break;
  }
  return installed_specs_[*index]->name + ": " + status;
}

void Fortress::ToggleAnchor()
{
  if (build_job_.spec) return;
  switch (state_)
  {
    case State::Travel:
      state_ = State::Anchoring;
      break;
    case State::Anchored:
      state_ = State::Retracting;
      break;
    case State::Anchoring:
      state_ = State::Retracting;
      break;
    case State::Retracting:
      state_ = State::Anchoring;
      break;
  }
}

void Fortress::SetDriveCondition(float condition)
{
  drive_condition_ = std::clamp(condition, 0.f, 1.f);
}

void Fortress::Update(const WorldMap& world, float drive, float delta_seconds)
{
  const float step = std::clamp(delta_seconds, 0.f, 0.05f);
  if (step == 0.f) return;
  if (state_ == State::Anchored) { shake_ = 0.f; return; }

  auto& fuel = systems_.Stock(Supply::Fuel);
  const bool can_drive = fuel > 0.f && drive_condition_ > 0.f &&
                         (!operations_ || engine_force_ > 0.f) &&
                         (drive_ != Drive::Wheels || axles_installed_);
  // 2.5 tiles/km at 10 real seconds per game hour, with 32 pixels per tile.
  constexpr float kPixelsPerSecondPerKmh = 2.5f * kTile / 10.f;
  const bool walking = drive_ == Drive::Quadruped;
  const float roughness = operations_ ? world.RoughnessAt(Position().x + Size().x / 2.f) : 1.f;
  const float load = operations_ ? std::min(1.f, engine_force_ / std::max(1.f, Mass() * 2.f)) *
                                    std::sqrt(240.9f / std::max(1.f, Mass())) : 1.f;
  const float drive_speed = operations_ || walking
      ? 6.52f * kPixelsPerSecondPerKmh * load / roughness : kDriveSpeed;
  const float target_speed =
      state_ == State::Travel && can_drive
          ? std::clamp(drive, -1.f, 1.f) * drive_speed * drive_condition_
          : 0.f;
  const float change = std::clamp(target_speed - velocity_.x,
                                  -kAcceleration * step, kAcceleration * step);
  const float available_speed = can_drive ? fuel * kPixelsPerFuel / step : 0.f;
  velocity_.x =
      std::clamp(velocity_.x + change, -available_speed, available_speed);

  const auto before = Position();
  const float bottom = before.y + Size().y;
  const auto Ground = [&](float x)
  {
    if (walking)
    {
      float ground = HighestGround(world, x, x + Size().x) + kTile;
      for (float hip : kHipPositions)
        ground = std::min(ground, FootHeight(world, x + Size().x * hip));
      return ground;
    }
    return HighestGround(world, x, x + Size().x);
  };
  const float old_floor = Ground(before.x);
  const bool on_ground = std::abs(bottom - old_floor) <= kContactTolerance;
  const float horizontal_travel = velocity_.x * step;
  float next_x = before.x + horizontal_travel;
  float floor = Ground(next_x);

  // Continuous slopes follow horizontal travel. Four-legged units can also step up a short curb.
  const float allowed_rise = std::abs(horizontal_travel);
  const float rise = bottom - floor;
  const bool mounts_curb = (walking || blade_installed_) && horizontal_travel != 0.f && on_ground &&
                           rise > allowed_rise + kContactTolerance &&
                           rise <= 2.f * kTile + kContactTolerance;
  rubble_blocked_ = drive_ == Drive::Wheels && !blade_installed_ &&
      ((horizontal_travel > 0.f && world.RubbleBetween(before.x + Size().x, next_x + Size().x)) ||
       (horizontal_travel < 0.f && world.RubbleBetween(next_x, before.x)));
  blocked_ = rubble_blocked_ || (horizontal_travel != 0.f && rise > allowed_rise + kContactTolerance && !mounts_curb);
  if (blocked_)
  {
    const float front = horizontal_travel > 0.f ? next_x + Size().x : next_x;
    next_x = horizontal_travel > 0.f ? std::floor(front / kTile) * kTile - Size().x
                 : std::ceil(front / kTile) * kTile;
    next_x = std::clamp(next_x, std::min(before.x, before.x + horizontal_travel),
                   std::max(before.x, before.x + horizontal_travel));
    floor = Ground(next_x);
    if (rubble_blocked_ || bottom - floor > allowed_rise + kContactTolerance)
    {
      next_x = before.x;
      floor = old_floor;
    }
    velocity_.x = 0.f;
  }

  velocity_.y += kGravity * step;
  const bool follows_surface =
      on_ground &&
      std::abs(floor - old_floor) <= std::abs(horizontal_travel) + kContactTolerance;
  const float next_bottom =
      follows_surface || mounts_curb ? floor : std::min(floor, bottom + velocity_.y * step);
  grounded_ = next_bottom == floor;
  if (grounded_) velocity_.y = 0.f;
  transform_.setPosition({next_x, next_bottom - Size().y});

  if (fuel_mode_ == FuelMode::Consume)
  {
    fuel = std::max(0.f, fuel - std::abs(next_x - before.x) / kPixelsPerFuel);
    if (fuel < kFuelEpsilon) fuel = 0.f;
  }
  shake_ = std::abs(velocity_.x) / (7.9f * kPixelsPerSecondPerKmh) *
           roughness * (walking ? 45.f : 30.f) * (stabilizer_installed_ ? 0.5f : 1.f);
  if (walking)
    UpdateWalkingPose(world, step);
  else
    UpdateTerrainPose(world, step);

  if (state_ == State::Anchoring && grounded_ && velocity_.x == 0.f)
  {
    anchor_progress_ = std::min(1.f, anchor_progress_ + step / kAnchorSeconds);
    if (anchor_progress_ == 1.f) state_ = State::Anchored;
  }
  else if (state_ == State::Retracting)
  {
    anchor_progress_ = std::max(0.f, anchor_progress_ - step / kAnchorSeconds);
    if (anchor_progress_ == 0.f) state_ = State::Travel;
  }
}

void Fortress::CollectSupplies(WorldMap& world)
{
  if (state_ == State::Anchored) CollectNearby(world, false);
}

void Fortress::CollectNearby(WorldMap& world, bool scrap_only)
{
  constexpr int kReach = 8;
  const auto rear = TileGrid::WorldToTile(Position()).x;
  const auto front = TileGrid::WorldToTile(Position() + Size()).x;
  for (int column = rear - kReach; column <= front + kReach; ++column)
  {
    if (column >= rear && column <= front) continue;
    const auto row = static_cast<int>(world.SurfaceAt(column).base_y) / TileGrid::kTileSize;
    const sf::Vector2i cell{column, row};
    const auto tile = world.LoadedTile(cell);
    if (tile != Tile::Scrap && (tile != Tile::Fuel || scrap_only)) continue;
    const auto supply = tile == Tile::Scrap ? Supply::Scrap : Supply::Fuel;
    if (supply == Supply::Fuel && fuel_mode_ == FuelMode::Fixed) continue;
    auto& amount = systems_.Stock(supply);
    const float capacity = systems_.Capacity(supply, installed_specs_);
    if (operations_ && amount >= capacity) continue;
    if (!world.MineTile(cell)) continue;
    amount = operations_ ? std::min(capacity, amount + 1.f) : amount + 1.f;
    return;
  }
}

std::string_view Fortress::Status() const
{
  switch (state_)
  {
    case State::Anchoring:
      if (velocity_.x != 0.f) return "Braking to anchor";
      return grounded_ ? "Deploying supports" : "Waiting for ground";
    case State::Anchored:
      return "Anchored";
    case State::Retracting:
      return "Retracting supports";
    case State::Travel:
      break;
  }

  if (drive_condition_ == 0.f) return "Drive broken";
  if (operations_ && engine_force_ == 0.f)
    return map_.Has("diesel_engine") ? "Engine is unreachable" : "No engine installed";
  if (drive_ == Drive::Wheels && !axles_installed_) return "No axle installed";
  if (Fuel() == 0.f) return "Out of fuel";
  if (rubble_blocked_) return "Rubble: install Dozer plow";
  if (blocked_) return "Terrain blocks the way";
  if (!grounded_) return "Off the ground";
  return velocity_.x == 0.f ? "Ready" : "Driving";
}

void Fortress::UpdateWalkingPose(const WorldMap& world, float step)
{
  const auto position = Position();
  const auto size = Size();
  const float bottom = position.y + size.y;
  const auto HipX = [&](int leg) { return position.x + size.x * kHipPositions[leg]; };
  const auto GroundFoot = [&](float x) { return sf::Vector2f{x, FootHeight(world, x)}; };

  if (!legs_initialized_ || !grounded_)
  {
    for (int leg_index = 0; leg_index < static_cast<int>(legs_.size()); ++leg_index)
    {
      legs_[leg_index].foot = GroundFoot(HipX(leg_index));
      if (!grounded_) legs_[leg_index].foot.y = std::min(legs_[leg_index].foot.y, bottom);
    }
    walking_body_y_ = bottom - kWalkingLift;
    legs_initialized_ = grounded_;
    swing_leg_ = -1;
  }

  if (grounded_ && swing_leg_ < 0)
  {
    float farthest = 19.f;
    for (int leg_index = 0; leg_index < static_cast<int>(legs_.size()); ++leg_index)
    {
      const float error = std::abs(HipX(leg_index) - legs_[leg_index].foot.x);
      if (error <= farthest) continue;
      farthest = error;
      swing_leg_ = leg_index;
    }
    if (swing_leg_ >= 0)
    {
      auto& leg = legs_[swing_leg_];
      leg.start = leg.foot;
      leg.goal = GroundFoot(HipX(swing_leg_) + velocity_.x * 0.38f);
      swing_progress_ = 0.f;
    }
  }

  if (swing_leg_ >= 0)
  {
    auto& leg = legs_[swing_leg_];
    swing_progress_ = std::min(1.f, swing_progress_ + step / 0.16f);
    const float progress = swing_progress_;
    leg.foot = leg.start + (leg.goal - leg.start) * (progress * progress * (3.f - 2.f * progress));
    leg.foot.y = std::min(leg.foot.y - 22.f * 4.f * progress * (1.f - progress),
                          FootHeight(world, leg.foot.x));
    if (progress == 1.f) swing_leg_ = -1;
  }

  const float rear = (legs_[0].foot.y + legs_[1].foot.y) / 2.f;
  const float front = (legs_[2].foot.y + legs_[3].foot.y) / 2.f;
  const float target_pitch = grounded_
      ? std::clamp(sf::radians(std::atan2(front - rear, size.x * 0.47f)).asDegrees(),
                   -18.f, 18.f)
      : 0.f;
  tilt_ += std::clamp(target_pitch - tilt_, -80.f * step, 80.f * step);
  const float target_body_y = bottom - kWalkingLift;
  walking_body_y_ += std::clamp(target_body_y - walking_body_y_, -100.f * step, 100.f * step);
  pose_lift_ = bottom - walking_body_y_;
  const auto pose = RenderPose();
  const auto left = pose.transformPoint({position.x, bottom - kTile});
  const auto right = pose.transformPoint({position.x + size.x, bottom - kTile});
  pose_lift_ += std::max(0.f, TerrainOverlap(world, left, right) + 4.f);
}

void Fortress::DrawLegs(sf::RenderTarget& target) const
{
  if (!legs_initialized_ && grounded_) return;
  const auto position = Position();
  const auto size = Size();
  const auto pose = RenderPose();
  const auto DrawSegment = [&](sf::Vector2f from, sf::Vector2f to, float width, sf::Color color)
  {
    const auto delta = to - from;
    sf::RectangleShape segment({delta.length(), width});
    segment.setOrigin({0.f, width / 2.f});
    segment.setPosition(from);
    segment.setRotation(sf::radians(std::atan2(delta.y, delta.x)));
    segment.setFillColor(color);
    target.draw(segment);
  };

  for (std::size_t leg_index = 0; leg_index < legs_.size(); ++leg_index)
  {
    const auto hip = pose.transformPoint(
        position + sf::Vector2f(size.x * kHipPositions[leg_index], size.y - kTile - 4.f));
    const auto foot = legs_initialized_ || legs_[leg_index].foot != sf::Vector2f{}
        ? legs_[leg_index].foot
        : position + sf::Vector2f(size.x * kHipPositions[leg_index], size.y);
    const auto ankle = foot - sf::Vector2f(0.f, 7.f);
    const auto reach = ankle - hip;
    const float length = reach.length();
    constexpr float kLinkLength = 74.f;
    const float bend = std::sqrt(std::max(0.f, kLinkLength * kLinkLength -
                                               length * length / 4.f));
    const auto perpendicular = length > 0.01f
        ? sf::Vector2f(reach.y, -reach.x) / length : sf::Vector2f(1.f, 0.f);
    const auto knee = (hip + ankle) / 2.f + perpendicular * (leg_index < 2 ? -bend : bend);
    DrawSegment(hip, knee, 16.f, sf::Color(85, 105, 117));
    DrawSegment(knee, ankle, 10.f, sf::Color(120, 143, 154));
    DrawSegment({foot.x - kFootHalfWidth, foot.y - 3.f},
                {foot.x + kFootHalfWidth, foot.y - 3.f}, 6.f, sf::Color(85, 105, 117));
  }
}

void Fortress::UpdateTerrainPose(const WorldMap& world, float step)
{
  const auto position = Position();
  const float left_y = world.GroundAt(position.x + kContactTolerance);
  const float right_y =
      world.GroundAt(position.x + Size().x - kContactTolerance);
  const float target =
      grounded_ && state_ == State::Travel
          ? std::clamp(sf::radians(std::atan2(right_y - left_y, Size().x))
                           .asDegrees(),
                       -22.f, 22.f)
          : 0.f;
  const float max_change = 140.f * step;
  tilt_ += std::clamp(target - tilt_, -max_change, max_change);
  terrain_support_.reset();
  pose_lift_ = 0.f;
  if (!grounded_ || tilt_ == 0.f) return;

  const float bottom = position.y + Size().y;
  const auto pose = RenderPose();
  const auto left = pose.transformPoint({position.x, bottom});
  const auto right = pose.transformPoint({position.x + Size().x, bottom});
  pose_lift_ = std::max(0.f, TerrainOverlap(world, left, right));

  auto joint = tilt_ > 0.f ? right : left;
  joint.y -= pose_lift_;
  const float floor = world.GroundAt(joint.x);
  if (state_ == State::Travel && floor - joint.y > 1.f)
    terrain_support_ = TerrainSupport{joint, {joint.x, floor}};
}

sf::Transform Fortress::RenderPose() const
{
  sf::Transform pose;
  pose.translate({0.f, -pose_lift_});
  pose.rotate(sf::degrees(tilt_),
              Position() + sf::Vector2f(Size().x / 2.f, Size().y));
  return pose;
}

std::optional<sf::Vector2f> Fortress::TerrainSupportFoot() const
{
  if (!terrain_support_) return std::nullopt;
  return terrain_support_->foot;
}

void Fortress::Draw(sf::RenderTarget& target, const FortressArt& art) const
{
  if (terrain_support_)
  {
    const auto [joint, foot] = *terrain_support_;
    sf::RectangleShape support({6.f, foot.y - joint.y});
    support.setFillColor(sf::Color(153, 165, 180));
    support.setPosition({joint.x - 3.f, joint.y});
    target.draw(support);
    support.setSize({12.f, 3.f});
    support.setPosition({foot.x - 6.f, foot.y - 3.f});
    target.draw(support);
  }

  const sf::RenderStates states(RenderPose());
  sf::RenderStates map_states(LocalPose());
  const bool walking = drive_ == Drive::Quadruped;
  if (walking) DrawLegs(target);
  map_.Draw(target, map_states, art, drive_ == Drive::Wheels);
  if (anchor_progress_ <= 0.f) return;

  const auto size = Size();
  const float height = 26.f * anchor_progress_;
  sf::RectangleShape support({9.f, height});
  support.setFillColor(sf::Color(217, 194, 123));
  for (const float x : {12.f, size.x - 21.f})
  {
    support.setPosition(Position() + sf::Vector2f(x, size.y - height));
    target.draw(support, states);
  }
}
}  // namespace game
