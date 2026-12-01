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

#include "game/world/WorldMap.h"

#include "FortressMove.h"

namespace game
{

namespace
{
constexpr float kDriveSpeed = 144.f;        // 주행 입력 속도.
constexpr float kAcceleration = 320.f;      // 가속도.
constexpr float kGravity = 540.f;           // 초당 속도를 아래쪽으로 늘리는 중력 가속도.
constexpr float kPixelsPerFuel = 64.f;      // 픽셀 수 당 연료.
constexpr float kAnchorSeconds = 0.6f;      // 정박 위치 두 번째 목록.
constexpr float kFuelEpsilon = 0.0001f;     // 연료 0에 가깝다고 판단하는 허용 오차.
constexpr float kTile = TileGrid::kTileSize;  // 타일.
constexpr float kContactTolerance = 0.01f;  // 접촉 허용 오차.

float HighestGround(const WorldMap& world, float left, float right)  // A linear surface can only reach its highest point at an end of a segment.
{
  const int first = TileGrid::WorldToTile({left, 0.f}).x;  // 첫 번째.
  const int last = static_cast<int>(std::ceil(right / kTile)) - 1;  // 마지막.
  float ground = world.GroundAt((left + right) / 2.f);  // 지면이며 호출 결과를 만드는 데 쓴다.
  for (int column = first; column <= last; ++column)  // 타일 열.
  {
    const auto surface = world.SurfaceAt(column);  // 지면의 좌우 높이.
    const float origin = column * kTile;    // 좌표 원점.
    ground = std::min({ground, surface.Height(std::max(0.f, left - origin)),
                       surface.Height(std::min(kTile, right - origin))});
  }
  return ground;
}

constexpr std::array<float, 4> kHipPositions{0.14f, 0.39f, 0.61f, 0.86f};  // 본체 너비에서 네 다리가 연결되는 위치의 비율.
constexpr float kWalkingLift = 32.f;        // 보행 구동 여부 위로 올리는 거리.
constexpr float kFootHalfWidth = 9.f;       // 발 좌표 절반 크기 너비.

float FootHeight(const WorldMap& world, float x)  // 발바닥이 딛는 범위의 지면 높이 계산.
{
  return HighestGround(world, x - kFootHalfWidth, x + kFootHalfWidth);
}

float TerrainOverlap(const WorldMap& world, sf::Vector2f left, sf::Vector2f right)  // A line and a terrain segment reach their largest overlap at an endpoint.
{
  const int first = TileGrid::WorldToTile(left).x;  // 첫 번째.
  const int last = static_cast<int>(std::ceil(right.x / kTile)) - 1;  // 마지막.
  const float slope = (right.y - left.y) / (right.x - left.x);  // 높이 변화율.
  float overlap = left.y - world.GroundAt(left.x);  // 겹치는 거리이며 호출 결과를 만드는 데 쓴다.
  for (int column = first; column <= last; ++column)  // 타일 열.
  {
    const float origin = column * kTile;    // 좌표 원점.
    const auto surface = world.SurfaceAt(column);  // 지면의 좌우 높이.
    for (float x : {std::max(left.x, origin), std::min(right.x, origin + kTile)})  // 가로 위치.
      overlap = std::max(overlap, left.y + (x - left.x) * slope - surface.Height(x - origin));
  }
  return overlap;
}
}  // namespace

void FortressMove::ToggleAnchor(bool building)  // 프레임 갱신이 정박 입력을 받았을 때 다음
                                   // 운행 상태로 전환한다.
{
  if (building) return;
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

void FortressMove::ToggleDrive(const Fortress& fortress)                // 입력 처리에서 G 키를 받으면 구동 방식을 전환한다.
{
  if (!CanRepair()) return;
  if (drive_ == Drive::Quadruped && !fortress.axles_installed_) return;
  drive_ = drive_ == Drive::Quadruped ? Drive::Wheels : Drive::Quadruped;
  tilt_ = pose_lift_ = 0.f;
  terrain_support_.reset();
  legs_initialized_ = false;
  swing_leg_ = -1;
}

void FortressMove::SetDriveCondition(float condition)  // 성채 이동 검사가 구동 상태를 낮춰 고장 시 정지 동작을 확인한다.
{
  drive_condition_ = std::clamp(condition, 0.f, 1.f);
}

void FortressMove::Update(Fortress& fortress, const WorldMap& world, float drive, float delta_seconds)  // 한 프레임에서 가감속, 지형 접촉과 이동, 연료 사용, 렌더링 자세, 정박 상태를 순서대로 갱신한다.
                                                                                // 프레임 갱신과 이동 검사가 호출하는 운행 함수다.
{
  const float step = std::clamp(delta_seconds, 0.f, 0.05f);  // 프레임이 길어져도 한 번에 물리를 진행하는 시간은 최대 0.05초다.
  if (step == 0.f) return;
  if (state_ == State::Anchored)
  {
    shake_ = 0.f;
    if (drive_ == Drive::Quadruped && !legs_initialized_)
      UpdateWalkingPose(fortress, world, step);
    return;
  }

  auto& fuel = fortress.systems_.supplyStock_.fuel;  // 이번 이동에서 읽고 차감할 성채의 연료 재고.
  const bool can_drive = fuel > 0.f && drive_condition_ > 0.f &&  // 연료, 구동부 상태, 엔진 및 차축 조건을 만족하는지 여부.
                         (!fortress.operations_ || fortress.engine_force_ > 0.f) &&
                         (drive_ != Drive::Wheels || fortress.axles_installed_);
  constexpr float kPixelsPerSecondPerKmh = 2.5f * kTile / 10.f;  // 2.5 tiles/km at 10 real seconds per game hour, with 32 pixels per tile.
  const bool walking = drive_ == Drive::Quadruped;  // 보행 구동 여부이며 다음 처리 조건을 판단할 때 읽는다.
  const float roughness = fortress.operations_ ? world.RoughnessAt(Position().x + fortress.Size().x / 2.f) : 1.f;  // 지면의 거친 정도.
  const float load = fortress.operations_ ? std::min(1.f, fortress.engine_force_ / std::max(1.f, fortress.Mass() * 2.f)) *  // 구동력과 질량에 따른 속도 비율.
                                    std::sqrt(240.9f / std::max(1.f, fortress.Mass())) : 1.f;
  const float drive_speed = fortress.operations_ || walking  // 구동 방식, 적재 무게, 지형 저항을 반영한 주행 속도.
      ? 6.52f * kPixelsPerSecondPerKmh * load / roughness : kDriveSpeed;
  const float target_speed =                // change는 현재 속도와 이 목표의 차이를 프레임 가속 한도 안에서 적용한다.
      state_ == State::Travel && can_drive
          ? std::clamp(drive, -1.f, 1.f) * drive_speed * drive_condition_
          : 0.f;
  const float change = std::clamp(target_speed - velocity_.x,  // 이번에 적용할 변화량.
                                  -kAcceleration * step, kAcceleration * step);
  const float available_speed = can_drive ? fuel * kPixelsPerFuel / step : 0.f;  // 남은 연료가 허용하는 이번 프레임의 최대 이동 속도.
  velocity_.x =
      std::clamp(velocity_.x + change, -available_speed, available_speed);

  const auto before = Position();           // 변경 전 상태.
  const float bottom = before.y + fortress.Size().y;  // 아래쪽 좌표이며 다음 처리 조건을 판단할 때 읽는다.
  const auto Ground = [&](float x)          // 현재 구동 방식에서 본체나 발이 닿을 바닥 계산.
  {
    if (walking)
    {
      float ground = HighestGround(world, x, x + fortress.Size().x) + kTile;  // 지면이며 호출 결과를 만드는 데 쓴다.
      for (float hip : kHipPositions)       // 다리의 본체 연결점.
        ground = std::min(ground, FootHeight(world, x + fortress.Size().x * hip));
      return ground;
    }
    return HighestGround(world, x, x + fortress.Size().x);
  };
  const float old_floor = Ground(before.x);  // 이전 바닥 높이.
  const bool on_ground = std::abs(bottom - old_floor) <= kContactTolerance;  // 접촉 중인 지면.
  const float horizontal_travel = velocity_.x * step;  // 가로 이동량.
  float next_x = before.x + horizontal_travel;  // 다음 가로 위치.
  float floor = Ground(next_x);             // 바닥 높이이며 다음 처리 조건을 판단할 때 읽는다.

  const float allowed_rise = std::abs(horizontal_travel);  // Continuous slopes follow horizontal travel. Four-legged units can also step up a short curb.
  const float rise = bottom - floor;        // 올라야 할 높이.
  const bool mounts_curb = (walking || fortress.blade_installed_) && horizontal_travel != 0.f && on_ground &&  // 올라탈 수 있는지 여부 지형 턱.
                           rise > allowed_rise + kContactTolerance &&
                           rise <= 2.f * kTile + kContactTolerance;
  rubble_blocked_ = drive_ == Drive::Wheels && !fortress.blade_installed_ &&
      ((horizontal_travel > 0.f && world.RubbleBetween(before.x + fortress.Size().x, next_x + fortress.Size().x)) ||
       (horizontal_travel < 0.f && world.RubbleBetween(next_x, before.x)));
  blocked_ = rubble_blocked_ || (horizontal_travel != 0.f && rise > allowed_rise + kContactTolerance && !mounts_curb);
  if (blocked_)
  {
    const float front = horizontal_travel > 0.f ? next_x + fortress.Size().x : next_x;  // 앞쪽.
    next_x = horizontal_travel > 0.f ? std::floor(front / kTile) * kTile - fortress.Size().x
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
  const bool follows_surface =              // 따라가는지 여부 지면의 좌우 높이.
      on_ground &&
      std::abs(floor - old_floor) <= std::abs(horizontal_travel) + kContactTolerance;
  const float next_bottom =                 // 접촉 여부와 본체 원점의 다음 Y 좌표를 계산할 때 사용한다.
      follows_surface || mounts_curb ? floor : std::min(floor, bottom + velocity_.y * step);
  grounded_ = next_bottom == floor;
  if (grounded_) velocity_.y = 0.f;
  transform_.setPosition({next_x, next_bottom - fortress.Size().y});

  if (fuel_mode_ == FuelMode::Consume)
  {
    fuel = std::max(0.f, fuel - std::abs(next_x - before.x) / kPixelsPerFuel);
    if (fuel < kFuelEpsilon) fuel = 0.f;
  }
  shake_ = std::abs(velocity_.x) / (7.9f * kPixelsPerSecondPerKmh) *
           roughness * (walking ? 45.f : 30.f) * (fortress.stabilizer_installed_ ? 0.5f : 1.f);
  if (walking)
    UpdateWalkingPose(fortress, world, step);
  else
    UpdateTerrainPose(fortress, world, step);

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

std::string_view FortressMove::Status(const Fortress& fortress) const   // PlayScene의 주행 HUD와 상태 전환 로그에 표시할 문구를 반환한다.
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
  if (fortress.operations_ && fortress.engine_force_ == 0.f)
    return fortress.map_.Has("diesel_engine") ? "Engine is unreachable" : "No engine installed";
  if (drive_ == Drive::Wheels && !fortress.axles_installed_) return "No axle installed";
  if (fortress.Fuel() == 0.f) return "Out of fuel";
  if (rubble_blocked_) return "Rubble: install Dozer plow";
  if (blocked_) return "Terrain blocks the way";
  if (!grounded_) return "Off the ground";
  return velocity_.x == 0.f ? "Ready" : "Driving";
}

void FortressMove::UpdateWalkingPose(const Fortress& fortress, const WorldMap& world, float step)  // 지면에 디딘 발은 월드 좌표에 유지하고, 발을 들어 옮기는 동안에만 보간한다.
                                                                     // 프레임 갱신에서 구동 방식이 Quadruped일 때 발의 위치와 본체 자세를 갱신한다.
{
  const auto position = Position();         // 위치.
  const auto size = fortress.Size();                 // 크기.
  const float bottom = position.y + size.y;  // 아래쪽 좌표이며 다음 처리 조건을 판단할 때 읽는다.
  const auto HipX = [&](int leg) { return position.x + size.x * kHipPositions[leg]; };  // 본체 너비에서 다리가 연결될 가로 위치 계산.
  const auto GroundFoot = [&](float x) { return sf::Vector2f{x, FootHeight(world, x)}; };  // 주어진 가로 위치에서 발이 닿는 좌표 계산.

  if (!legs_initialized_ || !grounded_)
  {
    for (int leg_index = 0; leg_index < static_cast<int>(legs_.size()); ++leg_index)  // 다리 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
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
    float farthest = 19.f;                  // 가장 먼 거리이며 다음 처리 조건을 판단할 때 읽는다.
    for (int leg_index = 0; leg_index < static_cast<int>(legs_.size()); ++leg_index)  // 다리 목록 인덱스.
    {
      const float error = std::abs(HipX(leg_index) - legs_[leg_index].foot.x);  // 실패 원인이며 다음 처리 조건을 판단할 때 읽는다.
      if (error <= farthest) continue;
      farthest = error;
      swing_leg_ = leg_index;
    }
    if (swing_leg_ >= 0)
    {
      auto& leg = legs_[swing_leg_];        // 다리.
      leg.start = leg.foot;
      leg.goal = GroundFoot(HipX(swing_leg_) + velocity_.x * 0.38f);
      swing_progress_ = 0.f;
    }
  }

  if (swing_leg_ >= 0)
  {
    auto& leg = legs_[swing_leg_];          // 다리.
    swing_progress_ = std::min(1.f, swing_progress_ + step / 0.16f);
    const float progress = swing_progress_;  // 진행률이며 다음 처리 조건을 판단할 때 읽는다.
    leg.foot = leg.start + (leg.goal - leg.start) * (progress * progress * (3.f - 2.f * progress));
    leg.foot.y = std::min(leg.foot.y - 22.f * 4.f * progress * (1.f - progress),
                          FootHeight(world, leg.foot.x));
    if (progress == 1.f) swing_leg_ = -1;
  }

  const float rear = (legs_[0].foot.y + legs_[1].foot.y) / 2.f;  // 뒤쪽.
  const float front = (legs_[2].foot.y + legs_[3].foot.y) / 2.f;  // 앞쪽.
  const float target_pitch = grounded_      // 대상 본체 기울기 각도.
      ? std::clamp(sf::radians(std::atan2(front - rear, size.x * 0.47f)).asDegrees(),
                   -18.f, 18.f)
      : 0.f;
  tilt_ += std::clamp(target_pitch - tilt_, -80.f * step, 80.f * step);
  const float target_body_y = bottom - kWalkingLift;  // 대상 본체 세로 위치.
  walking_body_y_ += std::clamp(target_body_y - walking_body_y_, -100.f * step, 100.f * step);
  pose_lift_ = bottom - walking_body_y_;
  const auto pose = RenderPose(fortress);           // 위치와 회전 변환.
  const auto left = pose.transformPoint({position.x, bottom - kTile});  // 왼쪽.
  const auto right = pose.transformPoint({position.x + size.x, bottom - kTile});  // 오른쪽.
  pose_lift_ += std::max(0.f, TerrainOverlap(world, left, right) + 4.f);
}

void FortressMove::DrawLegs(const Fortress& fortress, sf::RenderTarget& target) const  // 화면 그리기에서 Quadruped의 렌더링에만 호출한다.
{
  if (!legs_initialized_ && grounded_) return;
  const auto position = Position();         // 위치.
  const auto size = fortress.Size();                 // 크기.
  const auto pose = RenderPose(fortress);           // 위치와 회전 변환.
  const auto DrawSegment = [&](sf::Vector2f from, sf::Vector2f to, float width, sf::Color color)  // 두 관절 사이를 잇는 사각형 그리기.
  {
    const auto delta = to - from;           // 차이.
    sf::RectangleShape segment({delta.length(), width});  // 두 점을 잇는 도형.
    segment.setOrigin({0.f, width / 2.f});
    segment.setPosition(from);
    segment.setRotation(sf::radians(std::atan2(delta.y, delta.x)));
    segment.setFillColor(color);
    target.draw(segment);
  };

  for (std::size_t leg_index = 0; leg_index < legs_.size(); ++leg_index)  // 다리 목록 인덱스.
  {
    const auto hip = pose.transformPoint(   // 다리의 본체 연결점.
        position + sf::Vector2f(size.x * kHipPositions[leg_index], size.y - kTile - 4.f));
    const auto foot = legs_initialized_ || legs_[leg_index].foot != sf::Vector2f{}  // 발 좌표.
        ? legs_[leg_index].foot
        : position + sf::Vector2f(size.x * kHipPositions[leg_index], size.y);
    const auto ankle = foot - sf::Vector2f(0.f, 7.f);  // 발목 좌표.
    const auto reach = ankle - hip;         // 도달 거리.
    const float length = reach.length();    // 길이.
    constexpr float kLinkLength = 74.f;     // 관절을 잇는 부품 길이.
    const float bend = std::sqrt(std::max(0.f, kLinkLength * kLinkLength -  // 관절이 접히는 거리.
                                               length * length / 4.f));
    const auto perpendicular = length > 0.01f  // 수직 방향.
        ? sf::Vector2f(reach.y, -reach.x) / length : sf::Vector2f(1.f, 0.f);
    const auto knee = (hip + ankle) / 2.f + perpendicular * (leg_index < 2 ? -bend : bend);  // 무릎 좌표.
    DrawSegment(hip, knee, 16.f, sf::Color(85, 105, 117));
    DrawSegment(knee, ankle, 10.f, sf::Color(120, 143, 154));
    DrawSegment({foot.x - kFootHalfWidth, foot.y - 3.f},
                {foot.x + kFootHalfWidth, foot.y - 3.f}, 6.f, sf::Color(85, 105, 117));
  }
}

void FortressMove::UpdateTerrainPose(const Fortress& fortress, const WorldMap& world, float step)  // 프레임 갱신에서 보행 구동 이외의 본체 기울기와 지지대를 갱신한다.
{
  const auto position = Position();         // 위치.
  const float left_y = world.GroundAt(position.x + kContactTolerance);  // 왼쪽 세로 위치.
  const float right_y =                     // 오른쪽 세로 위치.
      world.GroundAt(position.x + fortress.Size().x - kContactTolerance);
  const float target =                      // 대상.
      grounded_ && state_ == State::Travel
          ? std::clamp(sf::radians(std::atan2(right_y - left_y, fortress.Size().x))
                           .asDegrees(),
                       -22.f, 22.f)
          : 0.f;
  const float max_change = 140.f * step;    // 이번 갱신에서 허용하는 최대 변화량.
  tilt_ += std::clamp(target - tilt_, -max_change, max_change);
  terrain_support_.reset();
  pose_lift_ = 0.f;
  if (!grounded_ || tilt_ == 0.f) return;

  const float bottom = position.y + fortress.Size().y;  // 아래쪽 좌표.
  const auto pose = RenderPose(fortress);           // 위치와 회전 변환.
  const auto left = pose.transformPoint({position.x, bottom});  // 왼쪽.
  const auto right = pose.transformPoint({position.x + fortress.Size().x, bottom});  // 오른쪽.
  pose_lift_ = std::max(0.f, TerrainOverlap(world, left, right));

  auto joint = tilt_ > 0.f ? right : left;  // 지지대의 본체 쪽 접점이며 다음 처리 조건을 판단할 때 읽는다.
  joint.y -= pose_lift_;
  const float floor = world.GroundAt(joint.x);  // 바닥 높이이며 다음 처리 조건을 판단할 때 읽는다.
  if (state_ == State::Travel && floor - joint.y > 1.f)
    terrain_support_ = TerrainSupport{joint, {joint.x, floor}};
}

sf::Transform FortressMove::RenderPose(const Fortress& fortress) const  // 성채 로컬 좌표를 월드 좌표로 옮기는 변환 계산과 지지대·다리 렌더링이 현재 본체의 기울기를 적용할 때 호출한다.
{
  sf::Transform pose;                       // 위치와 회전 변환이며 호출 결과를 만드는 데 쓴다.
  pose.translate({0.f, -pose_lift_});
  pose.rotate(sf::degrees(tilt_),
              Position() + sf::Vector2f(fortress.Size().x / 2.f, fortress.Size().y));
  return pose;
}

std::optional<sf::Vector2f> FortressMove::TerrainSupportFoot() const  // 성채 이동 검사에서 지지대 끝이 경사면에 닿는지 확인할 때 사용한다.
{
  if (!terrain_support_) return std::nullopt;
  return terrain_support_->foot;
}
sf::Transform FortressMove::LocalPose(const Fortress& fortress) const   // 화면 그리기는 성채 본체를 배치하고 클릭 좌표 변환은 클릭 위치를 로컬 좌표로 되돌린다.
{
  auto pose = RenderPose(fortress);                 // 위치와 회전 변환이며 호출 결과를 만드는 데 쓴다.
  pose.translate(Position());
  return pose;
}

}  // namespace game