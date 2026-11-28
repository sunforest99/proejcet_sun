#include "Fortress.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/System/Angle.hpp>
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "WorldMap.h"
#include "framework/Collision.h"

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
constexpr float kMinStepHeight = TileGrid::kTileSize;
constexpr float kMaxStep = Fortress::kMaxStepTiles * TileGrid::kTileSize;

sf::FloatRect SweptArea(sf::FloatRect bounds, sf::Vector2f movement)
{
  const sf::Vector2f start{std::min(0.f, movement.x),
                           std::min(0.f, movement.y)};
  const sf::Vector2f end{std::max(0.f, movement.x),
                         std::max(0.f, movement.y) + 1.f};
  return {bounds.position + start, bounds.size + end - start};
}

framework::MoveResult Sweep(framework::Transform& transform,
                            const framework::Collider& hull,
                            const std::vector<sf::FloatRect>& solids,
                            sf::Vector2f distance)
{
  framework::Physics probe;
  probe.velocity_ = distance;
  return framework::MoveAndSlide(transform, probe, hull, solids, 1.f);
}

std::optional<sf::Vector2f> ClimbStep(sf::Vector2f from, float horizontal,
                                      const framework::Collider& hull,
                                      const std::vector<sf::FloatRect>& solids)
{
  for (int tiles = 1; tiles <= Fortress::kMaxStepTiles; ++tiles)
  {
    const float rise = tiles * TileGrid::kTileSize;
    framework::Transform candidate;
    candidate.setPosition(from);
    const auto upward = Sweep(candidate, hull, solids, {0.f, -rise});
    if (upward.hit_ceiling && candidate.getPosition().y > from.y - rise)
      continue;

    const auto side = Sweep(candidate, hull, solids, {horizontal, 0.f});
    if (side.hit_wall && std::abs(candidate.getPosition().x - from.x) <
                             std::abs(horizontal) - 0.01f)
      continue;

    const auto down = Sweep(candidate, hull, solids, {0.f, rise});
    if (down.grounded && candidate.getPosition().y < from.y)
      return candidate.getPosition();
  }
  return std::nullopt;
}

constexpr float kTerrainProbeDepth = 4.f * TileGrid::kTileSize;

struct DownhillPose
{
  float angle;
  float pivot;
};

std::optional<DownhillPose> PreviewDownhill(sf::FloatRect body,
                                            const WorldMap& world)
{
  constexpr float kContactTolerance = 0.1f;
  const float left = body.position.x;
  const float right = left + body.size.x;
  const float feet = body.position.y + body.size.y;
  const auto tiles = world.SolidsIn(
      {{left, feet - kContactTolerance},
       {body.size.x, kTerrainProbeDepth + 2.f * kContactTolerance}});

  float support_left = right;
  float support_right = left;
  for (const auto& tile : tiles)
  {
    if (std::abs(tile.position.y - feet) > kContactTolerance) continue;

    const float start = std::max(left, tile.position.x);
    const float end = std::min(right, tile.position.x + tile.size.x);
    if (end <= start) continue;
    support_left = std::min(support_left, start);
    support_right = std::max(support_right, end);
  }
  if (support_right <= support_left) return std::nullopt;

  const bool slopes_right = right - support_right >= support_left - left;
  const float edge = slopes_right ? right : left;
  const float support = slopes_right ? support_right : support_left;
  const float overhang = std::abs(edge - support);
  if (overhang <= 1.f) return std::nullopt;

  const float probe_x = edge + (slopes_right ? -1.f : 1.f);
  for (const auto& tile : tiles)
  {
    if (probe_x < tile.position.x || probe_x >= tile.position.x + tile.size.x ||
        tile.position.y < feet - kContactTolerance)
      continue;

    const float drop = tile.position.y - feet;
    if (drop < kMinStepHeight - kContactTolerance) return std::nullopt;

    // A short overhang is a poor measure of the chassis pitch.
    const float contact_angle =
        sf::radians(std::asin(std::min(1.f, drop / overhang))).asDegrees();
    const float chassis_angle =
        sf::radians(std::atan2(drop, body.size.x * 0.75f)).asDegrees();
    const float amount = std::min(1.f, overhang / (1.5f * TileGrid::kTileSize));
    const float angle = std::min({22.f, contact_angle, chassis_angle}) * amount;
    return DownhillPose{slopes_right ? angle : -angle,
                        (support - left) / body.size.x};
  }
  return std::nullopt;
}
}  // namespace

Fortress::Fortress(sf::Vector2f position, float fuel, FuelMode fuel_mode)
    : fuel_mode_(fuel_mode),
      fuel_(fuel_mode == FuelMode::Fixed ? 100.f : std::max(0.f, fuel))
{
  transform_.setPosition(position);
  physics_.acceleration_.y = kGravity;
}

void Fortress::ToggleAnchor()
{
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
  terrain_support_.reset();
  if (state_ == State::Anchored)
  {
    UpdateTilt({}, 0.f, step);
    return;
  }

  const bool can_drive = fuel_ > 0.f && drive_condition_ > 0.f;
  const float target_speed =
      state_ == State::Travel && can_drive
          ? std::clamp(drive, -1.f, 1.f) * kDriveSpeed * drive_condition_
          : 0.f;
  const float change = std::clamp(target_speed - physics_.velocity_.x,
                                  -kAcceleration * step, kAcceleration * step);
  const float available_speed = can_drive ? fuel_ * kPixelsPerFuel / step : 0.f;
  physics_.velocity_.x = std::clamp(physics_.velocity_.x + change,
                                    -available_speed, available_speed);

  const auto before = Position();
  const auto movement =
      (physics_.velocity_ + physics_.acceleration_ * step) * step;
  const bool follows_terrain = state_ == State::Travel && movement.x != 0.f;
  auto area = SweptArea(hull_.GetWorldBounds(transform_), movement);
  if (follows_terrain)
  {
    area.position.y -= kMaxStep;
    area.size.y += 2.f * kMaxStep;
  }

  const auto solids = world.SolidsIn(area);
  const bool was_grounded = grounded_;
  const auto motion =
      framework::MoveAndSlide(transform_, physics_, hull_, solids, step);
  grounded_ = motion.grounded;
  blocked_ = motion.hit_wall;
  if (follows_terrain && blocked_ && (was_grounded || grounded_))
  {
    if (const auto climbed = ClimbStep(before, movement.x, hull_, solids))
    {
      transform_.setPosition(*climbed);
      physics_.velocity_ = {movement.x / step, 0.f};
      grounded_ = true;
      blocked_ = false;
    }
  }
  if (follows_terrain && was_grounded && !grounded_ && Position().x != before.x)
  {
    auto candidate = transform_;
    const auto down = Sweep(candidate, hull_, solids, {0.f, kMaxStep});
    if (down.grounded)
    {
      transform_ = candidate;
      physics_.velocity_.y = 0.f;
      grounded_ = true;
    }
  }
  const auto travelled_vector = Position() - before;
  if (fuel_mode_ == FuelMode::Consume)
  {
    fuel_ =
        std::max(0.f, fuel_ - std::abs(travelled_vector.x) / kPixelsPerFuel);
    if (fuel_ < kFuelEpsilon) fuel_ = 0.f;
  }
  const auto preview =
      grounded_ && state_ == State::Travel
          ? PreviewDownhill(hull_.GetWorldBounds(transform_), world)
          : std::nullopt;
  const bool landed_after_step = follows_terrain && grounded_ && !preview &&
                                 travelled_vector.y >= kMinStepHeight - 0.1f;
  if (preview)
  {
    tilt_pivot_ = preview->pivot;
    // A step up moves the collision box instantly. Keep the trailing end on
    // the old level during that same frame by applying the contact pose now.
    if (travelled_vector.y <= -kMinStepHeight + 0.1f) tilt_ = preview->angle;
  }
  if (landed_after_step)
  {
    // Keep the front on the lower floor and let the raised rear settle.
    tilt_pivot_ = travelled_vector.x > 0.f ? 1.f : 0.f;
    tilt_ = std::copysign(std::abs(tilt_), travelled_vector.x);
    tilt_time_ = 0.f;
  }
  else
  {
    UpdateTilt(follows_terrain && grounded_ ? travelled_vector : sf::Vector2f{},
               preview ? preview->angle : 0.f, step);
  }

  if (preview)
  {
    const auto size = TileGrid::TileToWorld(FortressMap::kSize);
    const auto joint = RenderPose().transformPoint(
        Position() + sf::Vector2f(preview->angle > 0.f ? size.x : 0.f, size.y));
    const auto ground = world.SolidsIn({joint, {0.f, kTerrainProbeDepth}});
    if (!ground.empty() && ground.front().position.y - joint.y > 1.f)
      terrain_support_ =
          TerrainSupport{joint, {joint.x, ground.front().position.y}};
  }

  if (state_ == State::Anchoring && grounded_ && physics_.velocity_.x == 0.f)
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

std::string_view Fortress::Status() const
{
  switch (state_)
  {
    case State::Anchoring:
      if (physics_.velocity_.x != 0.f) return "Braking to anchor";
      return grounded_ ? "Deploying supports" : "Waiting for ground";
    case State::Anchored:
      return "Anchored";
    case State::Retracting:
      return "Retracting supports";
    case State::Travel:
      break;
  }

  if (drive_condition_ == 0.f) return "Drive broken";
  if (fuel_ == 0.f) return "Out of fuel";
  if (blocked_) return "Terrain blocks the way";
  if (!grounded_) return "Off the ground";
  return physics_.velocity_.x == 0.f ? "Ready" : "Driving";
}

void Fortress::UpdateTilt(sf::Vector2f movement, float downhill_angle,
                          float delta_seconds)
{
  if (downhill_angle != 0.f)
  {
    target_tilt_ = downhill_angle;
    tilt_time_ = 0.2f;
  }
  else if (std::abs(movement.y) > 1.f && movement.x != 0.f)
  {
    const float magnitude = std::min(13.f, std::abs(movement.y) * 0.2f);
    target_tilt_ =
        (movement.x < 0.f) == (movement.y < 0.f) ? magnitude : -magnitude;
    if (movement.y < 0.f) tilt_pivot_ = 0.5f;
    tilt_time_ = 0.2f;
  }

  const float target = tilt_time_ > 0.f ? target_tilt_ : 0.f;
  tilt_time_ = std::max(0.f, tilt_time_ - delta_seconds);
  const float max_change = 140.f * delta_seconds;
  tilt_ += std::clamp(target - tilt_, -max_change, max_change);
}

sf::Transform Fortress::RenderPose() const
{
  const auto size = TileGrid::TileToWorld(FortressMap::kSize);
  sf::Transform pose;
  pose.rotate(sf::degrees(tilt_),
              Position() + sf::Vector2f(size.x * tilt_pivot_, size.y));
  return pose;
}

std::optional<sf::Vector2f> Fortress::TerrainSupportFoot() const
{
  if (!terrain_support_) return std::nullopt;
  return terrain_support_->foot;
}

void Fortress::Draw(sf::RenderTarget& target) const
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
  auto map_states = states;
  map_states.transform.translate(Position());
  map_.Draw(target, map_states);
  if (anchor_progress_ <= 0.f) return;

  const auto size = TileGrid::TileToWorld(FortressMap::kSize);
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
