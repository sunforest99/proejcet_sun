// 성채의 운행, 정박, 건설 작업 및 운영 갱신을 연결한다.
// 이동에 쓰는 월드 좌표와 기울기나 다리에 쓰는 렌더링 좌표를 구분한다.

#include "Fortress.h"
#include "game/GameManager.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/System/Angle.hpp>
#include <algorithm>
#include <utility>

#include "game/world/WorldMap.h"

namespace game
{
Fortress::Fortress(sf::Vector2f position, float fuel, FuelMode fuel_mode, FortressMap map, Drive drive)  // 선체 배치와 시작 위치, 연료 상태를 설정한다.
    : fortressMove_(fuel_mode, drive), map_(std::move(map))
{
  fortressMove_.transform_.setPosition(position);
  systems_.supplyStock_.fuel = fortressMove_.GetFuelMode() == FuelMode::Fixed ? 100.f : std::max(0.f, fuel);
  systems_.supplyStock_.scrap = 0.f;
  RefreshModules();
}

void Fortress::RefreshModules()             // 배치와 접근성이 변한 직후 운영 상태를 무효화하고 질량과 구동 능력을 다시 계산한다.
                                            // 생성자와 건설·철거·수리 함수가 선체 배치가 바뀐 뒤 파생 상태를 갱신할 때 호출한다.
{
  installed_specs_ = map_.Specs();
  accessible_modules_ = map_.ModuleAccessibility();
  systems_.InvalidateActivity();
  dry_mass_ = map_.DryMass();
  blade_installed_ = map_.Has("dozer_plow");
  axles_installed_ = map_.Has("wheel_axle");
  stabilizer_installed_ = map_.Has("stabilizer");
  engine_force_ = 0.f;
  for (std::size_t module_index = 0; module_index < installed_specs_.size(); ++module_index)  // 모듈 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
    if (accessible_modules_[module_index] && installed_specs_[module_index]->id == "diesel_engine")
      engine_force_ += 400.f;
}

void Fortress::EnableOperations()           // PlayScene 생성자가 성채를 만든 뒤 운영 시뮬레이션을 초기화한다.
{
  operations_ = true;
  systems_ = FortressSystems{};
  if (fortressMove_.GetFuelMode() == FuelMode::Fixed) systems_.supplyStock_.fuel = 100.f;
  AdvanceOperations(0.f);
}

void Fortress::AdvanceOperations(float seconds, WorldMap* world)  // 프레임 갱신이 매 프레임 호출한다.
{
  if (!operations_) return;
  if (fortressMove_.GetFuelMode() == FuelMode::Fixed) systems_.supplyStock_.fuel = 100.f;
  fortressBuild_.Advance(*this, seconds);
  const bool at_water = world && world->AtWater(Position().x, Position().x + Size().x);  // 물.
  systems_.Advance(GameManager::getInsetance(), seconds, installed_specs_, fortressMove_.shake_, fortressMove_.CanRepair(), at_water, accessible_modules_);
  bool recycler_running = false;            // 고철 재활용기 가동 여부.
  if (world && fortressMove_.CanRepair())
    for (std::size_t module_index = 0; module_index < installed_specs_.size(); ++module_index)  // 모듈 목록 인덱스.
      recycler_running |= installed_specs_[module_index]->id == "scrap_recycler" &&
                          systems_.Activity(module_index) == ModuleActivity::Running;

  recycler_seconds_ = recycler_running ? recycler_seconds_ + seconds : 0.f;
  while (world && recycler_seconds_ >= 10.f)
  {
    recycler_seconds_ -= 10.f;
    CollectNearby(*world, true);
  }
  if (fortressMove_.GetFuelMode() == FuelMode::Fixed) systems_.supplyStock_.fuel = 100.f;
}

void Fortress::Update(const WorldMap& world, float drive, float delta_seconds)
{
  fortressMove_.Update(*this, world, drive, delta_seconds);
}

void Fortress::ToggleDrive() { fortressMove_.ToggleDrive(*this); }
void Fortress::SetDriveCondition(float condition) { fortressMove_.SetDriveCondition(condition); }
bool Fortress::DamageHull(sf::Vector2i cell)
{
  if (!map_.DamageHull(cell)) return false;
  RefreshModules();
  return true;
}

void Fortress::CollectSupplies(WorldMap& world)
{
  if (CanRepair()) CollectNearby(world, false);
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
    const bool fuel = tile == Tile::Fuel;
    if (fuel && fortressMove_.GetFuelMode() == FuelMode::Fixed) continue;
    auto& amount = fuel ? systems_.supplyStock_.fuel : systems_.supplyStock_.scrap;
    const float capacity = SupplyCapacity(fuel);
    if (operations_ && amount >= capacity) continue;
    if (!world.MineTile(cell)) continue;
    amount = operations_ ? std::min(capacity, amount + 1.f) : amount + 1.f;
    return;
  }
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

std::string_view Fortress::Status() const { return fortressMove_.Status(*this); }
sf::Transform Fortress::RenderPose() const { return fortressMove_.RenderPose(*this); }
std::optional<sf::Vector2f> Fortress::TerrainSupportFoot() const
{
  return fortressMove_.TerrainSupportFoot();
}

void Fortress::Draw(sf::RenderTarget& target, const FortressArt& art) const  // 화면 그리기가 이동 중인 성채의 최종 모습과 지지대를 표시할 때 호출한다.
{
  if (fortressMove_.terrain_support_)
  {
    const auto [joint, foot] = *fortressMove_.terrain_support_;
    sf::RectangleShape support({6.f, foot.y - joint.y});  // 지지대.
    support.setFillColor(sf::Color(153, 165, 180));
    support.setPosition({joint.x - 3.f, joint.y});
    target.draw(support);
    support.setSize({12.f, 3.f});
    support.setPosition({foot.x - 6.f, foot.y - 3.f});
    target.draw(support);
  }

  const sf::RenderStates states(RenderPose());  // 상태 목록.
  sf::RenderStates map_states(LocalPose());  // 지도 또는 타일 배치 상태 목록이며 화면 그리기에 전달한다.
  const bool walking = fortressMove_.drive_ == Drive::Quadruped;  // 보행 구동 여부이며 다음 처리 조건을 판단할 때 읽는다.
  if (walking) fortressMove_.DrawLegs(*this, target);
  map_.Draw(target, map_states, art, fortressMove_.drive_ == Drive::Wheels);
  if (fortressMove_.anchor_progress_ <= 0.f) return;

  const auto size = Size();                 // 크기.
  const float height = 26.f * fortressMove_.anchor_progress_;  // 높이.
  sf::RectangleShape support({9.f, height});  // 지지대.
  support.setFillColor(sf::Color(217, 194, 123));
  for (const float x : {12.f, size.x - 21.f})  // 가로 위치.
  {
    support.setPosition(Position() + sf::Vector2f(x, size.y - height));
    target.draw(support, states);
  }
}
}  // namespace game
