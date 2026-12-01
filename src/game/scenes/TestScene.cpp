// 프레임워크 동작을 확인하는 데모와 --check에서 실행하는 회귀 검사를 담는다.
// 검사는 실제 입력 이벤트와 렌더 대상에 게임 코드를 연결해 동작을 확인한다.

#include "TestScene.h"
#include "game/GameManager.h"

#include <spdlog/spdlog.h>

#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTexture.hpp>
#include <SFML/System/Angle.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Mouse.hpp>
#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>

#include "game/world/Fortress/Fortress.h"
#include "game/world/Fortress/FortressMap.h"
#include "MenuScene.h"
#include "PlayScene.h"
#include "game/world/WorldGenerator.h"
#include "game/world/WorldMap.h"
#include "framework/Collision.h"
#include "framework/Game.h"
#include "framework/UICamera.h"

namespace game
{
namespace
{
const sf::Vector2f kLogicalSize{800.f, 480.f};  // 테스트 씬을 그리고 마우스 좌표를 변환할 기준 크기.
constexpr float kTileSize = 32.f;           // 타일 크기.
constexpr float kShakeDuration = 3.f;       // 흔들림 크기 전체 재생 시간.
constexpr sf::Vector2f kFurnitureStart{220.f, 386.f};  // 가구 시작 위치.
constexpr sf::Vector2f kLampAnchor{160.f, 95.f};  // 램프 정박 위치.
constexpr framework::TriggerTracker::Id kPlayerId = 0;  // 플레이어 식별자.
constexpr sf::Color kCheckpointColor(80, 194, 219);  // 통과 지점 색.
constexpr sf::Color kReachedColor(106, 211, 139);  // 도달한 색.
using Key = framework::Input::Key;          // 키 배열과 독립적으로 물리 키 위치를 나타내는 SFML 타입이다.

void Require(bool condition, const char* message)  // 검사 조건이 실패하면 원인을 예외로 보고.
{
  if (!condition) throw std::runtime_error(message);
}

void CheckFortressDriving(const sf::Texture& terrain_atlas)  // 실제 지형에서 이동, 정박, 연료 소비와 구동 상태를 확인한다.
{
  const WorldMap world(42);                 // 게임 지형이며 프레임 갱신에 전달한다.
  const auto start = TileGrid::TileToWorld(world.Spawn().ground_cell +  // 시작 위치.
                                           sf::Vector2i(1, -FortressMap::kSize.y));
  Fortress fortress(start);                 // 성채.
  constexpr float kStep = 1.f / 60.f;       // 이번 물리 갱신에 적용할 시간이며 프레임 갱신에 전달한다.
  for (int frame = 0; frame < 12; ++frame) fortress.Update(world, -1.f, kStep);  // 프레임.
  Require(fortress.Position().x < start.x && fortress.IsGrounded(), "fortress drives on flat ground");
  Require(fortress.Fuel() < 20.f, "driving consumes fuel");

  Fortress fixed_fuel(start, 0.f, Fortress::FuelMode::Fixed);  // 고정 연료.
  Require(fixed_fuel.Fuel() == 100.f, "fixed fuel starts full");
  for (int frame = 0; frame < 12; ++frame) fixed_fuel.Update(world, -1.f, kStep);  // 프레임.
  Require(fixed_fuel.Position().x < start.x && fixed_fuel.Fuel() == 100.f,
          "fixed fuel allows driving without consuming fuel");

  fortress.ToggleAnchor();
  const auto braking_position = fortress.Position();  // 제동 중 위치.
  fortress.Update(world, 1.f, kStep);
  Require(fortress.Position().x < braking_position.x && !fortress.CanRepair(),
          "anchoring brakes before deploying supports");
  for (int frame = 0; frame < 90; ++frame) fortress.Update(world, 1.f, kStep);  // 프레임.
  Require(fortress.Mode() == Fortress::State::Anchored && fortress.CanRepair(), "grounded fortress anchors");
  const auto anchored = fortress.Position();  // 정박 상태.
  const auto anchored_fuel = fortress.Fuel();  // 정박 상태 연료.
  fortress.Update(world, -1.f, kStep);
  Require(fortress.Position() == anchored && fortress.Fuel() == anchored_fuel,
          "anchored fortress cannot move or consume drive fuel");

  fortress.ToggleAnchor();
  fortress.Update(world, 1.f, kStep);
  Require(fortress.Mode() == Fortress::State::Retracting &&
              fortress.Position() == anchored && !fortress.CanRepair(),
          "fortress waits for supports to retract");
  for (int frame = 0; frame < 45; ++frame) fortress.Update(world, 1.f, kStep);  // 프레임.
  Require(fortress.Mode() == Fortress::State::Travel && fortress.Position().x > anchored.x,
          "fortress can leave after retracting its supports");

  const auto& haejin = FortressMap::Haejin();  // 시작 성채 해진.
  WorldMap supply_world(42, haejin.Size());  // 보급 자원 게임 지형이며 프레임 갱신에 전달한다.
  const auto supply_start = TileGrid::TileToWorld(  // 보급 자원 시작 위치.
      supply_world.Spawn().ground_cell + sf::Vector2i(1, -haejin.Size().y));
  Fortress supply_ship(supply_start, 120.f, Fortress::FuelMode::Consume, haejin);  // 보급 자원 성채.
  supply_ship.CollectSupplies(supply_world);
  Require(supply_ship.Scrap() == 0 && supply_ship.Fuel() == 120.f,
          "supplies cannot be collected while travelling");
  supply_ship.ToggleAnchor();
  for (int frame = 0; frame < 60; ++frame) supply_ship.Update(supply_world, 0.f, kStep);  // 프레임.
  for (int attempt = 0; attempt < 20; ++attempt) supply_ship.CollectSupplies(supply_world);  // 검사 시도.
  Require(supply_ship.Mode() == Fortress::State::Anchored &&
              supply_ship.Scrap() > 0 && supply_ship.Fuel() > 120.f,
          "anchored starter can replenish scrap and drive fuel");

  Fortress low_fuel(start, 0.03f);          // 낮은 쪽 연료.
  for (int frame = 0; frame < 90; ++frame) low_fuel.Update(world, -1.f, kStep);  // 프레임.
  Require(low_fuel.Fuel() == 0.f && low_fuel.Status() == "Out of fuel" &&
              start.x - low_fuel.Position().x <= 1.93f,
          "fortress runs out of fuel without exceeding its travel budget");
  Fortress damaged(start);                  // 파손된.
  damaged.SetDriveCondition(0.f);
  damaged.Update(world, 1.f, kStep);
  Require(damaged.Position() == start && damaged.Status() == "Drive broken",
          "broken drive blocks horizontal movement");

  const auto FindSurface = [](int column)   // 검사 조건과 맞는 지표 위치 찾기이며 다음 처리 조건을 판단할 때 읽는다.
  {
    return WorldGenerator::SurfaceRow(42, column);
  };
  int wall_column = 96;                     // 벽 타일 열이며 다음 처리 조건을 판단할 때 읽는다.
  while (wall_column < 2400 &&
         FindSurface(wall_column - 1) - FindSurface(wall_column) <= WorldMap::kMaxRampTiles)
    wall_column += 12;
  Require(wall_column < 2400, "test seed has a cliff beyond the camera cache");
  const int floor = FindSurface(wall_column - 1);  // 바닥 높이.
  const auto against_wall = TileGrid::TileToWorld({wall_column - FortressMap::kSize.x,  // 맞닿은 벽.
                                                   floor - FortressMap::kSize.y});
  Require(!world.LoadedTile({wall_column, floor - 1}), "terrain is outside the camera cache");
  Fortress blocked(against_wall);           // 진행을 막는 장애물 여부.
  blocked.Update(world, 1.f, kStep);
  Require(blocked.Position() == against_wall && blocked.IsGrounded() &&
              blocked.Status() == "Terrain blocks the way" && blocked.Fuel() == 20.f,
          "unloaded terrain stops the fortress without consuming fuel");

  const auto FindStep = [&](int direction, int height)  // 바닥 높이가 바뀌는 주변 타일 찾기.
  {
    for (int column = 96; column < 2400; column += 12)  // 타일 열이며 다음 처리 조건을 판단할 때 읽는다.
    {
      const int rise = (FindSurface(column - 1) - FindSurface(column)) * direction;  // 올라야 할 높이이며 다음 처리 조건을 판단할 때 읽는다.
      if (rise == height) return column;
    }
    throw std::runtime_error("test seed has no traversable step");
  };

  const auto PoseSlope = [](const Fortress& house)  // 렌더링 변환에서 본체 양끝의 기울기 계산.
  {
    const auto pose = house.RenderPose();   // 위치와 회전 변환이며 호출 결과를 만드는 데 쓴다.
    return pose.transformPoint({100.f, 0.f}).y - pose.transformPoint({0.f, 0.f}).y;
  };

  const auto ReachesFloor = [](const Fortress& house, sf::Vector2f joint, float floor_y)  // 발이나 지지대 위치가 지면에 닿았는지 확인.
  {
    if (std::abs(joint.y - floor_y) < 0.1f) return true;
    const auto foot = house.TerrainSupportFoot();  // 발 좌표이며 호출 결과를 만드는 데 쓴다.
    return foot && joint.y < foot->y &&
           std::abs(foot->x - joint.x) < 0.1f && std::abs(foot->y - floor_y) < 0.1f;
  };

  constexpr float kTile = TileGrid::kTileSize;  // 타일.
  const auto hull = TileGrid::TileToWorld(FortressMap::kSize);  // 선체.
  sf::RenderTexture ramp_preview({128, 128});  // 경사 검사용 미리보기이며 화면 그리기에 전달한다.
  for (int height = 1; height <= WorldMap::kMaxRampTiles; ++height)  // 높이.
  {
    for (const int uphill : {-1, 1})        // 오르막.
    {
      const int edge = FindStep(uphill, height);  // 경계.
      const float high_y = std::min(FindSurface(edge - 1), FindSurface(edge)) * kTile;  // 높은 쪽 세로 위치.
      const float low_y = high_y + height * kTile;  // 낮은 쪽 세로 위치.
      const float high_x = edge * kTile;    // 높은 쪽 가로 위치.
      const float low_x = high_x - uphill * height * kTile;  // 낮은 쪽 가로 위치.
      const float center = (high_x + low_x) / 2.f;  // 중심 좌표.
      Require(std::abs(world.GroundAt(center) - (high_y + low_y) / 2.f) < 0.01f &&
                  std::abs(world.GroundAt(center + 4.f) - world.GroundAt(center - 4.f) +
                           uphill * 8.f) < 0.01f,
              "small steps have a continuous sloping surface");

      const auto walker_size = TileGrid::TileToWorld(haejin.Size());  // 보행형 성채 크기.
      const float walker_start_x = uphill > 0 ? low_x - walker_size.x - 4.f : low_x + 4.f;  // 보행형 성채 시작 위치 가로 위치.
      Fortress walker({walker_start_x, low_y - walker_size.y},  // 보행형 성채.
                      120.f, Fortress::FuelMode::Consume, haejin,
                      Fortress::Drive::Quadruped);
      walker.Update(world, 0.f, kStep);
      bool walker_climbed = false;          // 보행형 성채 턱을 올라섰는지 여부.
      for (int frame = 0; frame < 500 && !walker_climbed; ++frame)  // 프레임.
      {
        walker.Update(world, static_cast<float>(uphill), kStep);
        walker_climbed = std::abs(walker.Position().y + walker_size.y - high_y) < 0.1f;
      }
      Require(walker_climbed && walker.IsGrounded(),
              "quadruped reaches the top of a continuous ramp in either direction");

      WorldMap visible(42);                 // 화면에 보이는.
      const sf::Vector2f middle{center, world.GroundAt(center)};  // 가운데 위치.
      visible.UpdateVisible(middle, {128.f, 128.f});
      ramp_preview.setView(sf::View(middle, {128.f, 128.f}));
      ramp_preview.clear(sf::Color::Transparent);
      visible.Draw(ramp_preview, terrain_atlas);
      ramp_preview.display();
      const auto image = ramp_preview.getTexture().copyToImage();  // 픽셀 비교용 그림.
      Require(image.getPixel({64, 56}).a == 0 && image.getPixel({64, 72}).a != 0,
              "rendered ramp and driving surface agree");

      for (const int drive : {-uphill, uphill})  // 주행 입력.
      {
        const bool climbing = drive == uphill;  // 턱을 오르는 성채.
        const float from = climbing ? low_x : high_x;  // 선분의 시작점.
        const float to = climbing ? high_x : low_x;  // 선분의 끝점.
        const float start_y = climbing ? low_y : high_y;  // 시작 위치 세로 위치.
        const float end_y = climbing ? high_y : low_y;  // 끝 위치 세로 위치.
        const float start_x = drive > 0 ? from - hull.x - 8.f : from + 8.f;  // 시작 위치 가로 위치.
        const float end_x = drive > 0 ? to : to - hull.x;  // 끝 위치 가로 위치.
        Fortress crossing({start_x, start_y - hull.y});  // 통과중인 성채.
        bool saw_intermediate_height = false;  // 발생 여부 중간 단계 높이.
        bool leaned = false;                // 기울어진 성채.
        for (int frame = 0; frame < 180 && (crossing.Position().x - end_x) * drive < 0.f; ++frame)  // 프레임.
        {
          const float previous_y = crossing.Position().y;  // 직전 세로 위치.
          crossing.Update(world, static_cast<float>(drive), kStep);
          const float y = crossing.Position().y;  // 세로 위치.
          const float slope = PoseSlope(crossing);  // 높이 변화율.
          saw_intermediate_height |= y + hull.y > high_y + 1.f && y + hull.y < low_y - 1.f;
          leaned |= slope * uphill < -1.f;
          Require(crossing.IsGrounded() && std::abs(y - previous_y) < 3.f,
                  "fortress follows the ramp without jumping or dropping");
          Require(std::abs(slope) <= 38.f, "fortress pitch remains bounded");
        }
        Require((crossing.Position().x - end_x) * drive >= 0.f &&
                    std::abs(crossing.Position().y + hull.y - end_y) < 0.1f &&
                    saw_intermediate_height && leaned,
                "fortress climbs and descends the ramp in both directions");
      }
    }
  }

  for (const int direction : {-1, 1})       // 이동 방향이며 다음 처리 조건을 판단할 때 읽는다.
  {
    constexpr int kDrop = 4;                // 아래로 떨어진 높이.
    int edge = 96;                          // 경계이며 다음 처리 조건을 판단할 때 읽는다.
    while (edge < 2400 && (FindSurface(edge) - FindSurface(edge - 1)) * direction != kDrop)
      edge += 12;
    Require(edge < 2400, "test seed has the requested cliff");
    const int high_row = std::min(FindSurface(edge - 1), FindSurface(edge));  // 높은 쪽 타일 행.
    const auto edge_top = TileGrid::TileToWorld({edge, high_row});  // 경계 위쪽 좌표.
    const float x = direction > 0 ? edge_top.x - 24.f : edge_top.x + 24.f - hull.x;  // 가로 위치.
    Fortress overhang({x, edge_top.y - hull.y});  // 돌출된 부분.
    for (int frame = 0; frame < 60; ++frame) overhang.Update(world, 0.f, kStep);  // 프레임.
    const auto nose = sf::Vector2f(x + (direction > 0 ? hull.x : 0.f), edge_top.y);  // 성채 앞끝.
    Require(overhang.IsGrounded() && overhang.Position().x == x &&
                overhang.Position().y == edge_top.y - hull.y &&
                std::abs(PoseSlope(overhang)) <= 38.f,
            "parked overhang stays grounded with a bounded pitch");
    Require(ReachesFloor(overhang, overhang.RenderPose().transformPoint(nose),
                         edge_top.y + kDrop * kTile),
            "parked overhang keeps its support on the lower ground");
  }

  int seam = WorldGenerator::kChunkSize.x * 2;  // 청크 경계이며 다음 처리 조건을 판단할 때 읽는다.
  while (seam < 2400 && FindSurface(seam) != FindSurface(seam - 1))
    seam += WorldGenerator::kChunkSize.x;
  Require(seam < 2400, "test seed has a flat seam");
  const auto at_seam = TileGrid::TileToWorld({seam - FortressMap::kSize.x,  // 청크 경계.
                                              FindSurface(seam) - FortressMap::kSize.y});
  Fortress crossing(at_seam);               // 통과중인 성채.
  crossing.Update(world, 1.f, kStep);
  Require(crossing.Position().x > at_seam.x && crossing.Position().y == at_seam.y,
          "fortress drives across an unloaded flat chunk boundary");

  Fortress airborne(start - sf::Vector2f(0.f, 64.f));  // 공중에 뜬 성채.
  airborne.ToggleAnchor();
  airborne.Update(world, 0.f, kStep);
  Require(!airborne.IsGrounded() && !airborne.CanRepair(), "supports cannot deploy in midair");
}

void CheckFortressMvp()                     // 일반 플레이의 이동·건설·운영 흐름 검사.
{
  constexpr float kStep = 1.f / 60.f;       // 이번 물리 갱신에 적용할 시간이며 프레임 갱신에 전달한다.
  const auto& preset = FortressMap::Haejin();  // 예시 설정.
  WorldMap world(42, preset.Size());        // 게임 지형이며 프레임 갱신에 전달한다.
  world.EnableFirstGate();
  const auto start = TileGrid::TileToWorld(  // 시작 위치.
      world.Spawn().ground_cell + sf::Vector2i(1, -preset.Size().y));
  Fortress fortress(start, 120.f, Fortress::FuelMode::Consume, preset, Fortress::Drive::Quadruped);  // 성채.
  fortress.EnableOperations();
  Require(preset.Specs().size() == 19 && std::abs(fortress.Mass() - 240.9f) < 0.01f &&
              fortress.Fuel() == 240.f && preset.Residents() == 16,
          "native Haejin matches the published b01 preset");
  const int widths[]{14, 15, 20, 18, 34, 28, 42, 40};  // 너비 목록.
  const int decks[]{2, 3, 2, 4, 4, 4, 6, 6};  // 성채 층 목록.
  const std::size_t counts[]{19, 50, 44, 52, 72, 77, 175, 120};  // 개수 목록.
  const auto& examples = FortressMap::Examples();  // 예시 배치 목록.
  for (std::size_t i = 0; i < std::size(widths); ++i)  // 반복 인덱스.
    Require(examples[i].CabinWidth() == widths[i] && examples[i].DeckCount() == decks[i] &&
                examples[i].Specs().size() == counts[i], "published growth layout is preserved");

  Require(examples.size() == std::size(widths) + 1 &&
              examples.back().Has("tbm_cutterhead") && examples.back().Has("spoil_conveyor"),
          "excavation preview loads the documented new module ids");
  FortressSystems fabrication;              // 제작 모듈.
  const auto& passage = ModuleById("bellows_gangway");  // 층 사이 연결 경로.
  Require(passage.cost.fiber == 14 && !fabrication.CanAfford(passage),
          "excavation modules require all documented construction supplies");
  fabrication.supplyStock_.fiber = 14.f;
  Require(fabrication.CanAfford(passage), "stocked fiber enables construction");
  fabrication.Pay(passage);
  Require(fabrication.supplyStock_.fiber == 0.f, "construction spends fiber");
  fabrication.Refund(passage);
  Require(fabrication.supplyStock_.fiber == 14.f, "failed construction refunds fiber");

  const auto& blade = ModuleById("dozer_plow");  // 장애물 제거용 삽날이며 모듈 건설에 전달한다.
  const auto install_cell = sf::Vector2i(preset.Size().x, 3);  // 설치 타일 칸이며 모듈 건설에 전달한다.
  Require(fortress.Builder().BuildIssue(fortress, blade, install_cell) == "Anchor before building",
          "construction requires anchoring");
  const auto Anchor = [&]                   // 속도가 줄고 정박이 완료될 때까지 이동 상태 진행.
  {
    fortress.ToggleAnchor();
    for (int frame = 0; frame < 60; ++frame) fortress.Update(world, 0.f, kStep);  // 프레임.
    Require(fortress.CanRepair(), "fortress is anchored");
  };
  const auto Depart = [&]                   // 정박을 해제한 뒤 다시 이동할 때까지 갱신.
  {
    fortress.ToggleAnchor();
    for (int frame = 0; frame < 45; ++frame) fortress.Update(world, 0.f, kStep);  // 프레임.
    Require(fortress.Mode() == Fortress::State::Travel, "fortress has retracted the anchor");
  };

  Anchor();
  const auto& substation = ModuleById("substation_core");  // 변전 모듈.
  Require(!substation.buildable &&
              fortress.Builder().BuildIssue(fortress, substation, install_cell) == "Module must be acquired",
          "acquisition-only modules remain in the catalog but cannot be built");
  fortress.ToggleDrive();
  Require(fortress.DriveMode() == Fortress::Drive::Wheels, "wheels can be selected while anchored");
  Depart();
  for (int frame = 0; frame < 1400 && fortress.Status() != "Rubble: install Dozer plow"; ++frame)  // 프레임.
    fortress.Update(world, 1.f, kStep);
  Require(fortress.Status() == "Rubble: install Dozer plow", "wheels stop at the rubble gate");
  const auto blocked = fortress.Position();  // 진행을 막는 장애물 여부.

  Anchor();
  Require(fortress.Builder().BuildIssue(fortress, blade, install_cell) == "Overlaps a module" &&
              fortress.Builder().RemoveModule(fortress, {preset.Size().x, 5}) == "Module removed",
          "front attachments are checked against the original cargo nets");
  Require(fortress.Builder().Build(fortress, blade, install_cell) == "Construction started",
          "the original plow mounts on the exposed front");
  fortress.AdvanceOperations(18.f);
  Require(fortress.Systems().supplyStock_.metal == 0.f,
          "the plow uses the catalog's metal cost");
  Depart();
  for (int frame = 0; frame < 480; ++frame) fortress.Update(world, 1.f, kStep);  // 프레임.
  Require(fortress.Position().x - blocked.x > 100.f, "blade lets wheels cross the same gate");

  GameManager low_tax_clock;
  FortressSystems low_tax;                  // 낮은 쪽 세율.
  GameManager high_tax_clock;
  FortressSystems high_tax;                 // 높은 쪽 세율.
  low_tax.tax = 0;
  high_tax.tax = 2;
  high_tax.EnactRationing();
  const auto modules = preset.Specs();      // 모듈 목록.
  low_tax.Advance(low_tax_clock, 240.f, modules, 0.f);
  high_tax.Advance(high_tax_clock, 240.f, modules, 0.f);
  Require(low_tax_clock.day == 2 && low_tax_clock.minute == 360 &&
              high_tax_clock.day == 2 && low_tax.operations.last_tax != high_tax.operations.last_tax &&
              high_tax.supplyStock_.food > low_tax.supplyStock_.food,
          "06:00 settlement reflects tax and rationing rules");

  auto overloaded = modules;                // 과적 상태의 성채.
  overloaded.push_back(&ModuleById("water_purifier"));
  for (int copy_index = 0; copy_index < 3; ++copy_index) overloaded.push_back(&ModuleById("stabilizer"));  // 복사본 목록 인덱스.
  GameManager services_clock;
  FortressSystems services;                 // 필수 운영 모듈.
  GameManager other_clock;
  FortressSystems other;                    // 비교할 상대.
  other.TogglePriority();
  services.Advance(services_clock, 1.f, overloaded, 0.f, true, true);
  other.Advance(other_clock, 1.f, overloaded, 0.f, true, true);
  Require(services.supplyStock_.food > other.supplyStock_.food &&
              services.operations.inactive_power > 0 && other.operations.inactive_power > 0,
          "changing power priority changes which modules run");

  GameManager solar_clock;
  FortressSystems solar;                    // 태양광 발전.
  const std::vector<const ModuleSpec*> panels{&ModuleById("solar_panel")};  // 화면 패널 목록.
  solar_clock.minute = 17 * 60 + 54;
  solar.Advance(solar_clock, 1.f, panels, 0.f);
  Require(solar.operations.power_supply == 3, "solar generates before sunset");
  solar.Advance(solar_clock, 1.f, panels, 0.f);
  Require(solar.operations.power_supply == 0 && solar.Activity(0) == ModuleActivity::NoSunlight,
          "solar stops generating at sunset");
  solar.InvalidateActivity();
  Require(solar.Activity(0) == ModuleActivity::Pending, "a changed layout invalidates module activities");
  solar_clock.minute = 6 * 60;
  solar.Advance(solar_clock, 1.f, panels, 0.f);
  Require(solar.operations.power_supply == 3 && solar.Activity(0) == ModuleActivity::Running,
          "solar resumes at sunrise");

  GameManager farming_clock;
  FortressSystems farming;                  // 식량 생산 시나리오.
  const auto& farm = ModuleById("smart_farm");  // 식량 생산 모듈.
  farming.Advance(farming_clock, 240.f, {&ModuleById("diesel_generator"), &farm, &farm}, 0.f);
  Require(std::abs(farming.supplyStock_.food - 40.f) < 0.001f && farming.operations.last_food == 1.f,
          "two continuously powered farms replace one day of normal rations");

  const auto& cargo_hold = ModuleById("cargo_hold");  // 적재물 적재 공간.
  const auto& cargo_net = ModuleById("hull_cargo_net");  // 적재물 순수익.
  const auto capacity = farming.Capacity({});  // 보관 한도.
  Require(farming.Capacity({&cargo_hold}) == capacity + 200.f &&
              farming.Capacity({&cargo_net, &cargo_net}) == capacity + 120.f,
          "cargo hold and external nets add their catalog storage capacities");
}

void CheckFortressExpansion()               // 층을 추가한 뒤에도 사다리 경로가 유지되는지 검사.
{
  constexpr float kStep = 1.f / 60.f;       // 이번 물리 갱신에 적용할 시간이며 프레임 갱신에 전달한다.
  const auto& preset = FortressMap::Haejin();  // 예시 설정.
  WorldMap world(42, preset.Size());        // 게임 지형이며 프레임 갱신에 전달한다.
  world.EnableFirstGate();
  const auto start = TileGrid::TileToWorld(  // 시작 위치.
      world.Spawn().ground_cell + sf::Vector2i(1, -preset.Size().y));
  Fortress ship(start, 240.f, Fortress::FuelMode::Consume, preset, Fortress::Drive::Quadruped);  // 성채이며 다음 처리 조건을 판단할 때 읽는다.
  ship.EnableOperations();
  Require(ship.ReachableDecks() == 2 && ship.Builder().AddDeck(ship) == "Anchor before expanding",
          "existing ladder connects both decks and expansion requires anchoring");
  ship.ToggleAnchor();
  for (int frame = 0; frame < 60; ++frame) ship.Update(world, 0.f, kStep);  // 프레임.
  const auto bottom = ship.Position().y + ship.Size().y;  // 아래쪽 좌표.
  Require(ship.Builder().AddDeck(ship) == "Deck added. Install a ladder below it" &&
              ship.Decks() == 3 && ship.ReachableDecks() == 2 &&
              ship.Position().y + ship.Size().y == bottom && ship.Scrap() == 40,
          "expansion preserves the ground line, spends scrap, and requires a new ladder");

  const auto& purifier = ModuleById("water_purifier");  // 정수 모듈이며 모듈 건설에 전달한다.
  Require(ship.Builder().BuildIssue(ship, purifier, {3, 2}) == "Deck is unreachable",
          "an isolated deck cannot accept service modules");
  const auto& ladder = ModuleById("ladder_stairs");  // 층을 잇는 사다리이며 다음 처리 조건을 판단할 때 읽는다.
  sf::Vector2i ladder_cell{1, 5};           // 층을 잇는 사다리 타일 칸이며 다음 처리 조건을 판단할 때 읽는다.
  while (ladder_cell.x < 14 && !ship.Builder().BuildIssue(ship, ladder, ladder_cell).empty()) ++ladder_cell.x;
  Require(ladder_cell.x < 14 &&
              ship.Builder().Build(ship, ladder, ladder_cell) == "Construction started",
          "a ladder can be fitted from the existing upper deck");
  ship.AdvanceOperations(9.f, &world);
  Require(ship.ReachableDecks() == 3, "new ladder makes the third deck accessible");
  Require(ship.Builder().Build(ship, purifier, {3, 2}) == "Construction started",
          "the connected third deck accepts a purifier");
  ship.AdvanceOperations(6.f, &world);
  Require(ship.Builder().RemoveModule(ship, ladder_cell) == "Removal would cut access or detach modules",
          "removal cannot strand a populated upper deck");

  const int partition_x = (3 + ladder_cell.x) / 2;  // 경계 위치 가로 위치.
  Require(partition_x > 3 && partition_x < ladder_cell.x, "corridor fixture lies between the ladder and purifier");
  Require(ship.Builder().EditHull(ship, {partition_x, 1}, true) == "Hull block placed" &&
              ship.Builder().EditHull(ship, {partition_x, 2}, true) == "Hull block placed" &&
              ship.Builder().HullEditIssue(ship, {partition_x, 3}, true) ==
                  "Would block access to an installed module",
          "a partial partition leaves a passage and a full partition would strand the purifier");
  Require(ship.Builder().EditHull(ship, {partition_x, 2}, false) == "Hull block removed" &&
              ship.Builder().EditHull(ship, {partition_x, 1}, false) == "Hull block removed",
          "connected unoccupied blocks can be dismantled");

  const sf::Vector2i landing = ladder_cell - sf::Vector2i(0, 1);  // 사다리가 닿는 층 입구.
  Require(ship.Builder().HullEditIssue(ship, landing, false) == "Supports an installed module",
          "manual dismantling cannot remove a ladder connection");
  Require(ship.DamageHull(landing) && ship.ReachableDecks() == 2,
          "damage can sever access to the upper deck");
  const auto cutoff_water = ship.Systems().supplyStock_.water;  // 공급이 차단된 물.
  ship.AdvanceOperations(5.f, &world);
  Require(ship.Systems().supplyStock_.water == cutoff_water,
          "an inaccessible purifier stops producing until the deck is repaired");
  const auto scrap = ship.Scrap();          // 고철.
  Require(ship.Builder().EditHull(ship, landing, true) == "Breach repaired" &&
              ship.ReachableDecks() == 3 && ship.Scrap() == scrap - 1,
          "repair restores access and debits shared scrap");

  const auto before_water = ship.Systems().supplyStock_.water;  // 변경 전 상태 물.
  ship.AdvanceOperations(10.f, &world);
  Require(ship.Systems().supplyStock_.water > before_water,
          "powered purifier draws water near the spring while anchored");
  ship.ToggleAnchor();
  for (int frame = 0; frame < 45; ++frame) ship.Update(world, 0.f, kStep);  // 프레임.
  const auto departing_water = ship.Systems().supplyStock_.water;  // 정박을 풀고 출발하는 물.
  const auto fuel = ship.Fuel();            // 연료.
  for (int frame = 0; frame < 60; ++frame)  // 프레임.
  {
    ship.Update(world, 1.f, kStep);
    ship.AdvanceOperations(kStep, &world);
  }
  Require(ship.Position().x > start.x && ship.Fuel() < fuel &&
              ship.Systems().supplyStock_.water == departing_water,
          "expanded fortress walks and consumes fuel while the purifier is stopped");
}

void CheckFreeConstruction()                // 선체 자유 편집과 모듈 배치 검사.
{
  auto layout = FortressMap::Haejin();      // 배치.
  const auto& panel = ModuleById("armor_plate");  // 화면 패널.
  const auto width = layout.Size().x;       // 너비.
  Require(layout.PlacementIssue(panel, {-1, 4}).empty() &&
              layout.PlacementIssue(panel, {5, layout.Size().y - 1}).empty(),
          "modules can attach to the left wall and the underside");
  const sf::Vector2i side{width, 2};        // 방향 부호.
  const sf::Vector2i overhang{width + 1, 2};  // 돌출된 부분.
  Require(layout.PlacementIssue(panel, side).empty(), "a module can attach to the side of the hull");
  layout.Install(panel, side);
  Require(layout.PlacementIssue(panel, overhang).empty(), "a module can attach to another module's face");
  layout.Install(panel, overhang);
  Require(!layout.Remove(side), "a supporting module cannot be removed while its overhang is attached");
  Require(layout.Remove(overhang) && layout.Remove(side), "remove built modules from the outside in");

  Require(layout.HullEditIssue({1, -1}, true).empty(), "a block can extend outside the preset roof");
  layout.EditHull({1, -1}, true);
  Require(layout.HullEditIssue({1, -2}, true).empty(), "a second block can attach above the first");
  layout.EditHull({1, -2}, true);
  Require(layout.PlacementIssue(panel, {2, -2}).empty(), "a module can hang from a custom block");
  layout.Install(panel, {2, -2});
  Require(layout.PlacementIssue(panel, {3, -3}) == "Needs face contact with the fortress",
          "diagonal contact is insufficient");
  Require(layout.PlacementIssue(panel, {2, -2}) == "Overlaps a module", "overlap is rejected");
  Require(layout.HullEditIssue({1, -1}, false) == "Would detach built structures" &&
              layout.VisualBounds().position.y == -2.f * TileGrid::kTileSize,
          "custom blocks extend the visible footprint and cannot be detached accidentally");

  const auto& farm = ModuleById("smart_farm");  // 식량 생산 모듈.
  Require(layout.PlacementIssue(farm, {5, -farm.size.y}) ==
              "Interior module must fit inside the hull",
          "an interior module cannot attach outside a deck");
  const auto& solar_panel = ModuleById("solar_panel");  // 태양광 발전 화면 패널.
  Require(layout.PlacementIssue(solar_panel, {5, -1}).empty(),
          "a roof module can attach above the hull");

  const sf::Vector2i covered_breach{5, 0};  // 가려진 파손 구멍.
  const sf::Vector2i open_breach{6, 0};     // 열린 파손 구멍.
  Require(layout.DamageHull(covered_breach) && layout.DamageHull(open_breach),
          "roof fixtures can be damaged");
  layout.Install(panel, covered_breach);
  Require(layout.RestoreBreaches() == 1 && !layout.IsBreach(open_breach) &&
              layout.IsBreach(covered_breach),
          "bulk repair preserves a breach occupied by a module");
  Require(layout.Remove(covered_breach) && layout.RestoreBreaches() == 1 &&
              !layout.IsBreach(covered_breach),
          "the retained breach can be repaired after module removal");
}

void CheckCustomPlatforms()                 // 발판의 설치·해체 규칙 검사.
{
  const auto& preset = FortressMap::Haejin();  // 예시 설정.
  const WorldMap world(42, preset.Size());  // 게임 지형이며 프레임 갱신에 전달한다.
  const auto ground = world.Spawn().ground_cell;  // 지면.
  const auto start = TileGrid::TileToWorld(ground + sf::Vector2i(1, -preset.Size().y));  // 시작 위치.
  Fortress ship(start, 240.f, Fortress::FuelMode::Consume, preset);  // 성채.
  ship.EnableOperations();
  ship.ToggleAnchor();
  for (int frame = 0; frame < 60; ++frame) ship.Update(world, 0.f, 1.f / 60.f);  // 프레임.
  Require(ship.CanRepair(), "platform test starts anchored");
  const auto scrap = ship.Scrap();          // 고철.
  const int decks = ship.Decks();           // 성채 층 목록.
  Require(ship.Builder().BuildPlatform(ship, {-6, -2}, {-3, -2}) == "Platform needs face contact" &&
              ship.Scrap() == scrap, "a disconnected platform leaves inventory intact");
  Require(ship.Builder().BuildPlatform(ship, {0, -1}, {-3, -1}) == "Platform built" &&
              ship.Scrap() == scrap - 4 && ship.Decks() == decks && ship.Position() == start,
          "a player-selected roof platform extends left without creating or moving a deck");
  const int side = preset.Size().x;         // 방향 부호.
  Require(ship.Builder().BuildPlatform(ship, {side, 2}, {side + 3, 2}) == "Platform built" &&
              ship.Scrap() == scrap - 8, "a platform can extend at a different level");
  Require(ship.Builder().BuildPlatform(ship, {side + 2, 2}, {side + 5, 2}) ==
              "Platform overlaps existing construction" &&
              ship.Scrap() == scrap - 8 &&
              ship.Builder().HullEditIssue(ship, {side + 4, 2}, true).empty() &&
              ship.Builder().HullEditIssue(ship, {side + 5, 2}, true) == "Needs face contact with the fortress",
          "an overlapping run applies no partial changes");
}

void CheckWorldStart()                      // 시드를 바꿔 시작 지형 조건과 청크를 떠났다가 돌아올 때의 일관성을 확인한다.
{
  const auto left = WorldGenerator::Generate(42, -12);  // 왼쪽.
  const auto right = WorldGenerator::Generate(42, 0);  // 오른쪽이며 다음 처리 조건을 판단할 때 읽는다.
  for (int y = 0; y < right.Size().y; ++y)  // 세로 위치.
    for (int x = 0; x < left.Size().x - 12; ++x)  // 가로 위치.
      Require(left.Get({x + 12, y}) == right.Get({x, y}), "world generation follows world coordinates");
  Require(TileGrid::WorldToTile({-1.f, -33.f}) == sf::Vector2i(-1, -2), "negative tile coordinates");

  bool underground_scrap = false;           // 지하 고철.
  bool underground_fuel = false;            // 지하 연료.
  for (int x = 0; x < right.Size().x; ++x)  // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
  {
    int surface = 0;                        // 지면의 좌우 높이이며 다음 처리 조건을 판단할 때 읽는다.
    while (right.Get({x, surface}) == Tile::Empty) ++surface;
    for (int y = surface + 3; y < right.Size().y; ++y)  // 세로 위치.
    {
      underground_scrap |= right.Get({x, y}) == Tile::Scrap;
      underground_fuel |= right.Get({x, y}) == Tile::Fuel;
    }
  }
  Require(underground_scrap && underground_fuel, "both resource types are present below ground");

  bool natural = false;                     // 생성된 원래 지형.
  bool prepared = false;                    // 보정한 시작 지형 여부.
  for (std::uint32_t seed = 0; seed < 512; ++seed)  // 지형 시드.
  {
    const WorldMap world(seed);             // 게임 지형.
    const auto& grid = world.Grid();        // 타일 격자이며 다음 처리 조건을 판단할 때 읽는다.
    const auto& start = world.Spawn();      // 시작 위치.
    natural |= !start.prepared;
    prepared |= start.prepared;
    const auto ground = start.ground_cell;  // 지면이며 다음 처리 조건을 판단할 때 읽는다.
    for (int x = ground.x; x <= ground.x + FortressMap::kSize.x; ++x)  // 가로 위치.
    {
      const int height = x == ground.x ? 2 : FortressMap::kSize.y;  // 높이.
      Require(grid.Contains({x, ground.y}) && grid.Get({x, ground.y}) != Tile::Empty,
              "start and fortress have a floor");
      const auto surface = world.SurfaceAt(x);  // 지면의 좌우 높이.
      Require(surface.left_y == ground.y * TileGrid::kTileSize &&
                  surface.right_y == surface.left_y,
              "ramps leave the spawn and fortress footprint level");
      for (int y = ground.y - height; y < ground.y; ++y)  // 세로 위치.
        Require(grid.Get({x, y}) == Tile::Empty, "start and fortress have clearance");
    }

    int scrap = 0;                          // 고철.
    int fuel = 0;                           // 연료.
    for (int x = ground.x - 1; x >= ground.x - 8; --x)  // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    {
      const auto floor = grid.Get({x, ground.y});  // 바닥 높이이며 다음 처리 조건을 판단할 때 읽는다.
      if (floor == Tile::Empty || grid.Get({x, ground.y - 1}) != Tile::Empty ||
          grid.Get({x, ground.y - 2}) != Tile::Empty)
        break;
      scrap += floor == Tile::Scrap;
      fuel += floor == Tile::Fuel;
    }
    Require(scrap >= WorldMap::kMinScrap && fuel >= WorldMap::kMinFuel, "reachable starter resources");
    Require(scrap == start.scrap && fuel == start.fuel, "count only reachable resources");
    const WorldMap repeated(seed);          // 반복한.
    Require(repeated.Spawn().ground_cell == ground && repeated.Spawn().prepared == start.prepared,
            "same seed has the same spawn");
    for (int y = 0; y < grid.Size().y; ++y)  // 세로 위치.
      for (int x = 0; x < grid.Size().x; ++x)  // 가로 위치.
        Require(repeated.Grid().Get({x, y}) == grid.Get({x, y}), "same seed reproduces every tile");
  }
  Require(natural && prepared, "both natural and prepared starts exercised");

  WorldMap streamed(42);                    // 청크를 동적으로 읽는 월드이며 다음 처리 조건을 판단할 때 읽는다.
  constexpr int width = WorldGenerator::kChunkSize.x;  // 너비.
  streamed.UpdateVisible(TileGrid::TileToWorld({-width - 1, 0}), {800.f, 600.f});
  const auto expected_left = WorldGenerator::Generate(42, -2 * width);  // 검사에 사용할 예상 왼쪽.
  const auto expected_right = WorldGenerator::Generate(42, 3 * width);  // 검사에 사용할 예상 오른쪽.
  Require(streamed.LoadedTile({-width - 1, 16}) == expected_left.Get({width - 1, 16}),
          "negative world column maps to the preceding chunk");
  Require(streamed.LoadedTile({-width, 16}) ==
              WorldGenerator::Generate(42, -width).Get({0, 16}),
          "negative chunk seam is loaded");
  streamed.UpdateVisible(TileGrid::TileToWorld({3 * width, 0}), {800.f, 600.f});
  Require(!streamed.LoadedTile({-width - 1, 16}), "distant chunks leave the cache");
  Require(streamed.LoadedTile({3 * width, 15}) == expected_right.Get({0, 15}),
          "right chunk uses the same world seed");
  streamed.UpdateVisible(TileGrid::TileToWorld({-width - 1, 0}), {800.f, 600.f});
  Require(streamed.LoadedTile({-width - 1, 16}) == expected_left.Get({width - 1, 16}),
          "returning to an unloaded chunk restores its terrain");

  const int ore_column = -width - 1;        // 광석 타일 열이며 다음 처리 조건을 판단할 때 읽는다.
  int ore_row = WorldGenerator::SurfaceRow(42, ore_column);  // 광석 타일 행이며 다음 처리 조건을 판단할 때 읽는다.
  const auto surface_tile = streamed.LoadedTile({ore_column, ore_row});  // 지면의 좌우 높이 타일.
  const bool surface_ore = surface_tile == Tile::Scrap || surface_tile == Tile::Fuel;  // 지면의 좌우 높이 광석이며 다음 처리 조건을 판단할 때 읽는다.
  while (streamed.LoadedTile({ore_column, ore_row}) != Tile::Scrap &&
         streamed.LoadedTile({ore_column, ore_row}) != Tile::Fuel &&
         ore_row < WorldGenerator::kWorldRows)
    ++ore_row;
  const sf::Vector2i ore_cell{ore_column, ore_row};  // 광석 타일 칸.
  const auto ore = streamed.LoadedTile(ore_cell);  // 광석.
  Require(ore == Tile::Scrap || ore == Tile::Fuel, "streamed column has a resource fixture");
  Require(streamed.MineTile(ore_cell) == ore && streamed.LoadedTile(ore_cell) == Tile::Empty &&
              !streamed.MineTile(ore_cell),
          "mined ore becomes empty and only yields once");
  if (surface_ore)
  {
    const auto surface = streamed.SurfaceAt(ore_column);  // 지면의 좌우 높이.
    Require(surface.left_y == (ore_row + 1) * TileGrid::kTileSize &&
                surface.right_y == surface.left_y,
            "removing surface ore also lowers the ground");
  }
  streamed.UpdateVisible(TileGrid::TileToWorld({10 * width, 0}), {800.f, 600.f});
  Require(!streamed.LoadedTile(ore_cell), "mining fixture leaves the loaded chunks");
  streamed.UpdateVisible(TileGrid::TileToWorld(ore_cell), {800.f, 600.f});
  Require(streamed.LoadedTile(ore_cell) == Tile::Empty,
          "mined ore stays empty when the chunk loads again");

  auto rock_cell = ore_cell;                // 암석 타일 칸이며 다음 처리 조건을 판단할 때 읽는다.
  while (rock_cell.y < WorldGenerator::kWorldRows &&
         streamed.LoadedTile(rock_cell) != Tile::Rock)
    ++rock_cell.y;
  Require(streamed.MineTile(rock_cell) == Tile::Rock &&
              streamed.LoadedTile(rock_cell) == Tile::Empty,
          "mining breaks rock beneath the surface");

  constexpr int last_row = WorldGenerator::kWorldRows - 1;  // 마지막 타일 행.
  constexpr int height = WorldGenerator::kChunkSize.y;  // 높이.
  constexpr int bottom_origin = last_row / height * height;  // 아래쪽 좌표 좌표 원점.
  const auto bottom = WorldGenerator::Generate(42, -width, bottom_origin);  // 아래쪽 좌표.
  const sf::Vector2i deep{-1, last_row};    // 깊은 지층.
  streamed.UpdateVisible(TileGrid::TileToWorld(deep), {800.f, 600.f});
  const auto lowest = streamed.LoadedTile(deep);  // 가장 깊은.
  Require(lowest == bottom.Get({width - 1, last_row - bottom_origin}) && lowest != Tile::Empty,
          "last underground row is generated");
  Require(!streamed.LoadedTile({deep.x, last_row + 1}), "map ends after 2048 underground rows");
  Require(!streamed.LoadedTile({-width - 1, 16}), "distant surface chunks are released");
  streamed.UpdateVisible({0.f, 0.f}, {800.f, 600.f});
  Require(!streamed.LoadedTile(deep), "distant underground chunks are released");
  streamed.UpdateVisible(TileGrid::TileToWorld(deep), {800.f, 600.f});
  Require(streamed.LoadedTile(deep) == lowest, "returning to depth restores the same tiles");
  FortressMap fortress;                     // 성채.
  Require(fortress.Grid().Get({0, 0}) == Tile::Hull &&
              FortressMap::Haejin().Size() == sf::Vector2i(16, 11),
          "starting layouts derive their dimensions from their decks");

}

void BindControls(framework::Input& input)  // 테스트 씬의 조작 키 등록.
{
  input.Bind("left", Key::Left);
  input.Bind("left", Key::A);
  input.Bind("right", Key::Right);
  input.Bind("right", Key::D);
  input.Bind("jump", Key::Space);
  input.Bind("start", Key::Enter);
  input.Bind("reset", Key::R);
  input.Bind("shake", Key::Q);
}

template <typename EventType>
sf::Event MakeKeyEvent(Key key)             // 자동 검사에 넘길 키 이벤트 만들기.
{
  EventType event{};                        // 이벤트이며 호출 결과를 만드는 데 쓴다.
  event.scancode = key;
  return event;
}

void CheckComponents(framework::Game& game)  // 입력, 충돌, UI 등 프레임워크 기능을 작은 시나리오로 검사한다.
{
  using namespace framework;
  Input input;                              // 조작 입력.
  input.Bind("move", Key::A);
  input.Bind("move", Key::Left);
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::A));
  Require(input.Pressed("move") && input.Held("move"), "first press");
  input.BeginFrame();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::A));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Left));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::A));
  Require(
      input.Held("move") && !input.Pressed("move") && !input.Released("move"),
      "multi-key hold");
  input.HandleEvent(sf::Event::FocusLost{});
  Require(input.Released("move") && !input.Held("move"),
          "focus loss releases actions");

  auto& resources = game.GetResources();    // 보급 자원 목록.
  const auto& texture = resources.GetTexture("player.png");  // 텍스처.
  Require(&texture == &resources.GetTexture("./player.png"),
          "texture should be shared");
  Require(&resources.GetFont("tuffy.ttf") == &resources.GetFont("tuffy.ttf"),
          "font should be shared");
  Require(&resources.GetSoundBuffer("checkpoint.wav") ==
              &resources.GetSoundBuffer("checkpoint.wav"),
          "sound buffer should be shared");

  Sprite sprite(texture);                   // 화면에 그릴 이미지.
  SpriteAnimation animation;                // 애니메이션.
  animation.Play({{{{0, 0}, {8, 8}}, {{8, 0}, {16, 8}}}, 0.1f, false});
  animation.Update(0.25f);
  animation.Apply(sprite);
  Require(animation.IsFinished() && sprite.GetLocalBounds().size.x == 16.f,
          "one-shot animation");
  animation.Play({{{{0, 0}, {8, 8}}, {{8, 0}, {16, 8}}}, 0.1f, true});
  animation.Update(0.65f);
  animation.Apply(sprite);
  Require(!animation.IsFinished() && sprite.GetLocalBounds().size.x == 8.f,
          "looped animation");

  const sf::FloatRect bounds{{0.f, 0.f}, {10.f, 10.f}};  // 영역 경계.
  const Collider solid(bounds);             // 통과할 수 없는 충돌 사각형.
  const Collider trigger(bounds, Collider::Mode::Trigger);  // 통과하면서 반응하는 충돌 영역.
  Transform moving;                         // 이동 중인 물체.
  Transform zone;                           // 검사 영역.
  Physics physics;                          // 속도와 가속도 상태.
  physics.velocity_.y = 1000.f;
  const std::vector<sf::FloatRect> platforms{{{0.f, 50.f}, {40.f, 2.f}}};  // 발판 목록.
  auto result = MoveAndSlide(moving, physics, solid, platforms, 0.2f);  // 계산 결과.
  Require(result.grounded && moving.getPosition().y == 40.f &&
              physics.velocity_.y == 0.f,
          "thin platform");
  physics.velocity_.x = 1000.f;
  result = MoveAndSlide(moving, physics, solid, platforms, 0.1f);
  Require(!result.grounded, "walk off platform");
  moving.setPosition({0.f, 0.f});
  physics.velocity_ = {1000.f, 0.f};
  result =
      MoveAndSlide(moving, physics, solid, {{{50.f, 0.f}, {2.f, 30.f}}}, 0.2f);
  Require(result.hit_wall && moving.getPosition().x == 40.f &&
              physics.velocity_.x == 0.f,
          "thin wall");
  physics.velocity_ = {0.f, -1000.f};
  result = MoveAndSlide(moving, physics, solid, {{{30.f, -22.f}, {40.f, 2.f}}},
                        0.2f);
  Require(result.hit_ceiling && moving.getPosition().y == -20.f, "ceiling");

  TriggerTracker tracker;                   // 트리거 겹침 추적기.
  moving.setPosition({0.f, 0.f});
  auto CheckPhase = [&](TriggerTracker::Phase expected)  // 트리거 이벤트가 예상한 단계인지 검사.
  {
    const auto events = tracker.FinishStep();  // 이벤트 목록.
    Require(events.size() == 1 && events.front().phase == expected,
            "trigger phase");
  };
  tracker.Observe(1, solid, moving, 2, trigger, zone);
  tracker.Observe(2, trigger, zone, 1, solid, moving);
  CheckPhase(TriggerTracker::Phase::Enter);
  tracker.Observe(1, solid, moving, 2, trigger, zone);
  CheckPhase(TriggerTracker::Phase::Stay);
  CheckPhase(TriggerTracker::Phase::Exit);
  Require(tracker.FinishStep().empty(), "exit must fire only once");

  sf::RenderTexture target({800, 800});     // 대상.
  const auto& font = resources.GetFont("tuffy.ttf");  // 폰트.
  Button button({{0.f, 0.f}, {100.f, 100.f}}, font, "Start");  // 버튼.
  Require(!UICamera::MapPixel(target, kLogicalSize, {20, 20}),
          "letterbox must reject clicks");
  Require(!button.OnEvent(
              sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, {20, 20}},
              target, kLogicalSize),
          "letterbox press");
  Require(
      !button.OnEvent(
          sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, {20, 180}},
          target, kLogicalSize),
      "click must begin inside button");
  Require(!button.OnEvent(
              sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, {20, 180}},
              target, kLogicalSize),
          "click fires on release");
  Require(button.OnEvent(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left,
                                                        {20, 180}},
                         target, kLogicalSize),
          "button click");
}

}  // namespace

TestScene::TestScene(framework::Game& game)  // 데모 맵, 플레이어, 버튼, 체크포인트를 준비한다.
    : game_(game),
      map_(framework::TileMap::Load(game.GetResources().Resolve("level.txt"),
                                    kTileSize)),
      camera_({{0.f, 0.f}, kLogicalSize}),
      player_(game.GetResources().GetTexture("player.png")),
      checkpoint_sound_(game.GetResources().GetSoundBuffer("checkpoint.wav")),
      status_(game.GetResources().GetFont("tuffy.ttf"), "", 22),
      start_({{285.f, 205.f}, {230.f, 63.f}},
             game.GetResources().GetFont("tuffy.ttf"), "Start test")
{
  BindControls(game.GetInput());
  status_.setPosition({46.f, 25.f});
  flap_.Play({{{{0, 0}, {32, 24}},
               {{32, 0}, {32, 24}},
               {{64, 0}, {32, 24}},
               {{32, 0}, {32, 24}}},
              0.085f,
              true});
  checkpoint_sound_.setVolume(30.f);
  furniture_.setFillColor(sf::Color(207, 143, 91));
  furniture_.setOutlineThickness(-2.f);
  furniture_.setOutlineColor(sf::Color(99, 64, 49));
  lamp_cord_.setPosition({-2.f, 0.f});
  lamp_cord_.setFillColor(sf::Color(168, 179, 200));
  lamp_shade_.setPosition({-22.f, 65.f});
  lamp_shade_.setFillColor(sf::Color(249, 218, 124));
  for (const auto position : map_.Checkpoints())  // 위치.
  {
    auto& marker = checkpoints_.emplace_back(sf::Vector2f(20.f, 30.f));  // 표식.
    marker.setPosition(position + sf::Vector2f(6.f, 2.f));
  }
  Reset();
}

void TestScene::OnEvent(const sf::Event& event)  // 게임 창의 이벤트·갱신·렌더링 루프 실행에서 넘어온 창 이벤트로 메뉴 복귀와 데모 시작 버튼을 처리한다.
{
  const auto* key = event.getIf<sf::Event::KeyPressed>();  // 키.
  if (key && key->scancode == Key::Escape)
  {
    game_.ChangeScene(std::make_unique<MenuScene>(game_));
    return;
  }
  if (!started_ && start_.OnEvent(event, game_.Window(), kLogicalSize))
    started_ = true;
}

void TestScene::Update(float delta_seconds)  // 게임 창의 이벤트·갱신·렌더링 루프 실행과 내장 검사가 호출하며 물리, 애니메이션, 체크포인트를 순서대로 갱신한다.
{
  const auto& input = game_.GetInput();     // 조작 입력이며 다음 처리 조건을 판단할 때 읽는다.
  if (input.Pressed("start")) started_ = true;
  if (!started_) return;
  if (input.Pressed("reset")) Reset();
  if (input.Pressed("shake"))
  {
    shake_remaining_ = kShakeDuration;
    spdlog::info("Test scene shake started");
  }

  const float step = std::clamp(delta_seconds, 0.f, 0.05f);  // 데모 물리를 한 번 갱신할 시간(초).
  UpdateShake(step);

  const float move = static_cast<float>(input.Held("right")) -  // 이동 입력.
                     static_cast<float>(input.Held("left"));
  body_.velocity_.x = move * 245.f + (grounded_ ? shake_ * 90.f : 0.f);
  if (grounded_ && input.Pressed("jump")) body_.velocity_.y = -420.f;

  const auto motion = framework::MoveAndSlide(player_, body_, player_collider_,  // motion의 grounded를 다음 갱신의 점프 조건으로 보관한다.
                                              map_.Solids(), step);
  grounded_ = motion.grounded;
  flap_.Update(step);
  flap_.Apply(player_);

  for (std::size_t checkpoint_index = 0; checkpoint_index < checkpoints_.size(); ++checkpoint_index)  // 통과 지점 목록 인덱스.
    triggers_.Observe(kPlayerId, player_collider_, player_, checkpoint_index + 1,
                      checkpoint_collider_, checkpoints_[checkpoint_index]);

  for (const auto& event : triggers_.FinishStep())  // 이벤트이며 다음 처리 조건을 판단할 때 읽는다.
  {
    if (event.phase != framework::TriggerTracker::Phase::Enter) continue;
    auto& marker = checkpoints_[event.second - 1];  // 표식이며 다음 처리 조건을 판단할 때 읽는다.
    if (marker.getFillColor() == kReachedColor) continue;
    marker.setFillColor(kReachedColor);
    SetCheckpointCount(checkpoint_count_ + 1);
    spdlog::info("Checkpoint {} reached ({} of {})", event.second,
                 checkpoint_count_, checkpoints_.size());
    checkpoint_sound_.play();
  }
}

void TestScene::Draw(sf::RenderTarget& target) const  // 게임 창의 이벤트·갱신·렌더링 루프 실행과 내장 검사가 호출하며 월드 뷰 다음에 UI 뷰를 적용한다.
{
  if (started_)
  {
    camera_.Apply(target);
    map_.Draw(target);
    for (const auto& marker : checkpoints_) target.draw(marker);  // 표식.
    DrawShakeObjects(target);
    sf::RenderStates player_pose;           // 플레이어 위치와 회전 변환.
    player_pose.transform.rotate(
        sf::degrees(shake_ * 18.f),
        player_.getPosition() + sf::Vector2f(16.f, 22.f));
    target.draw(player_, player_pose);
  }
  framework::UICamera::Apply(target, kLogicalSize);
  if (started_)
    target.draw(status_);
  else
    start_.Draw(target);
}
void TestScene::UpdateShake(float step)     // 프레임 갱신이 플레이어 속도를 계산하기 전에 호출한다.
{
  const float elapsed = kShakeDuration - shake_remaining_;  // 경과 시간.
  const float strength = shake_remaining_ / kShakeDuration;  // 남은 흔들림 세기.
  shake_ = std::sin(elapsed * 13.f) * strength;
  shake_remaining_ = std::max(0.f, shake_remaining_ - step);

  furniture_body_.acceleration_ = {         // Oppose sliding velocity so the furniture settles after the shaking stops.
      shake_ * 950.f - furniture_body_.velocity_.x * 6.f, 900.f};
  const auto motion = framework::MoveAndSlide(  // 충돌을 반영한 이동 결과이며 다음 처리 조건을 판단할 때 읽는다.
      furniture_, furniture_body_, furniture_collider_, map_.Solids(), step);
  if (motion.grounded && shake_remaining_ == 0.f &&
      std::abs(furniture_body_.velocity_.x) < 0.5f)
    furniture_body_.velocity_.x = 0.f;
}

void TestScene::DrawShakeObjects(sf::RenderTarget& target) const  // 화면 그리기의 월드 렌더링 단계에서 가구와 램프를 그린다.
{
  target.draw(furniture_);
  sf::RenderStates lamp_pose;               // 램프 위치와 회전 변환.
  lamp_pose.transform.translate(kLampAnchor);
  lamp_pose.transform.rotate(sf::degrees(shake_ * 32.f));
  target.draw(lamp_cord_, lamp_pose);
  target.draw(lamp_shade_, lamp_pose);
}

void TestScene::Reset()                     // 생성자와 프레임 갱신의 리셋 입력, 내장 검사의 시나리오 초기화에서 호출한다.
{
  shake_remaining_ = 0.f;
  shake_ = 0.f;
  furniture_.setPosition(kFurnitureStart);
  furniture_body_.velocity_ = {};
  player_.setPosition(map_.Spawn());
  body_.velocity_ = {};
  body_.acceleration_ = {0.f, 900.f};
  triggers_ = {};
  grounded_ = false;
  SetCheckpointCount(0);
  flap_.Apply(player_);
  for (auto& marker : checkpoints_) marker.setFillColor(kCheckpointColor);  // 표식.
}

void TestScene::SetCheckpointCount(std::size_t count)  // 프레임 갱신에서 새 지점을 통과할 때와 테스트 씬의 위치·물리·체크포인트 초기화에서 초기화할 때 호출한다.
{
  checkpoint_count_ = count;
  status_.setString(
      "Checkpoints: " + std::to_string(count) +
      "   |   Move: arrows / A D   Jump: Space   Shake: Q   Reset: R");
}

void TestScene::RunChecks(framework::Game& game)  // 월드 규칙을 검사한 뒤 렌더 텍스처와 입력 이벤트로 실제 씬 동작을 확인한다.
                                                  // 게임 창을 열고 메뉴 또는 내장 검사 시작이 --check 옵션에서 호출한다.
{
  CheckComponents(game);
  CheckWorldStart();
  CheckFortressDriving(game.GetResources().GetTexture("atlas_terrain.png"));
  CheckFortressMvp();
  CheckFortressExpansion();
  CheckFreeConstruction();
  CheckCustomPlatforms();
  sf::RenderTexture world_preview({800, 600});  // 게임 지형 검사용 미리보기이며 화면 그리기에 전달한다.
  PlayScene play_preview(game, 42, {800.f, 600.f});  // 플레이 검사용 미리보기.
  world_preview.clear();
  play_preview.Draw(world_preview);
  world_preview.display();
  const auto image = world_preview.getTexture().copyToImage();  // 픽셀 비교용 그림.
  play_preview.OnEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::O));
  world_preview.clear();
  play_preview.Draw(world_preview);
  world_preview.display();
  Require(image.getPixel({20, 24}) != world_preview.getTexture().copyToImage().getPixel({20, 24}),
          "operations panel appears in ordinary play");
  play_preview.OnEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::O));
  Require(image.getPixel({592, 18}) == sf::Color(144, 164, 190), "minimap frame at top right");
  const auto starter = FortressMap::Haejin();  // 시작 성채.
  const auto ground_cell = WorldMap(42, starter.Size()).Spawn().ground_cell;  // 지면 타일 칸.
  const auto ground = TileGrid::TileToWorld(ground_cell);  // 지면.
  const auto fortress_position = TileGrid::TileToWorld(  // 성채 위치.
      ground_cell + sf::Vector2i(1, -starter.Size().y));
  const auto fortress_center = fortress_position + TileGrid::TileToWorld(starter.Size()) / 2.f;  // 성채 중심 좌표.
  const auto view_center_tile = TileGrid::WorldToTile(world_preview.getView().getCenter());  // 카메라가 보는 영역 중심 좌표 타일.
  const auto mini_start = TileGrid::TileToWorld({view_center_tile.x - 32, 0});  // 미니맵 시작 위치.
  const auto MiniPixel = [&](sf::Vector2f position)  // 월드 위치를 미니맵 픽셀에 맞춰 변환.
  {
    return sf::Vector2u(sf::Vector2f(592.f, 16.f) + (position - mini_start) * (3.f / TileGrid::kTileSize));
  };
  Require(image.getPixel(MiniPixel(fortress_center)) == sf::Color(248, 161, 91),
          "minimap highlights the starter fortress");
  const auto hull_pixel = world_preview.mapCoordsToPixel(fortress_position + sf::Vector2f(16.f, 16.f));  // 선체 화면 픽셀.
  Require(image.getPixel(sf::Vector2u(hull_pixel)) != sf::Color::Black,
          "PlayScene spawns a prebuilt fortress");
  const auto border = world_preview.mapCoordsToPixel(ground + sf::Vector2f(0.f, 16.f));  // 테두리.
  const auto interior = world_preview.mapCoordsToPixel(ground + sf::Vector2f(16.f, 16.f));  // 선체 내부.
  Require(image.getPixel(sf::Vector2u(border)) != image.getPixel(sf::Vector2u(interior)),
          "terrain tile outline is visible");

  auto& input = game.GetInput();            // 조작 입력.
  const auto before_pan = world_preview.getView().getCenter();  // 변경 전 상태 카메라 이동.
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  play_preview.Update(0.25f);
  play_preview.Draw(world_preview);
  const auto after_pan = world_preview.getView().getCenter();  // 변경 후 상태 카메라 이동.
  Require(after_pan.x - before_pan.x == 240.f, "arrow key pans the world camera");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Equal));
  play_preview.Update(0.25f);
  play_preview.Draw(world_preview);
  Require(world_preview.getView().getCenter().x - after_pan.x == 260.f, "camera speed increases");
  const auto after_acceleration = world_preview.getView().getCenter();  // 변경 후 상태 가속도.
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Equal));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Right));
  input.BeginFrame();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Left));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Hyphen));
  play_preview.Update(0.25f);
  play_preview.Draw(world_preview);
  Require(after_acceleration.x - world_preview.getView().getCenter().x == 240.f,
          "camera speed decreases");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Hyphen));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Left));
  input.BeginFrame();

  auto CheckPan = [&](Key key, int frames, bool left)  // 카메라가 지정된 방향으로 움직이는지 검사.
  {
    input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(key));
    for (int frame = 0; frame < frames; ++frame) play_preview.Update(0.25f);  // 프레임.
    input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(key));
    input.BeginFrame();
    world_preview.clear(sf::Color::Transparent);
    play_preview.Draw(world_preview);
    world_preview.display();
    const float camera_x = world_preview.getView().getCenter().x;  // 카메라 가로 위치.
    Require(left ? camera_x < 0.f
                 : camera_x > TileGrid::TileToWorld({WorldGenerator::kChunkSize.x, 0}).x,
            "camera passes the starter chunk boundary");
    Require(world_preview.getTexture().copyToImage().getPixel({400, 550}).a == 255,
            "terrain renders beyond the starter chunk");
  };
  CheckPan(Key::Right, 18, false);
  CheckPan(Key::Left, 44, true);

  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Down));
  play_preview.Update(250.f);
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Down));
  input.BeginFrame();
  world_preview.clear(sf::Color::Transparent);
  play_preview.Draw(world_preview);
  world_preview.display();
  constexpr float bottom_center = WorldGenerator::kWorldRows * TileGrid::kTileSize - 300.f;  // 아래쪽 좌표 중심 좌표.
  Require(world_preview.getView().getCenter().y == bottom_center, "camera stops at the world floor");
  const auto deep_image = world_preview.getTexture().copyToImage();  // 깊은 지층 픽셀 비교용 그림.
  Require(deep_image.getPixel({400, 599}).a == 255,
          "deep terrain renders down to the bottom of the view");
  Require(deep_image.getPixel({592, 18}) == sf::Color(144, 164, 190),
          "minimap stays fixed while panning underground");
  Require(deep_image.getPixel({600, 25}) != image.getPixel({600, 25}),
          "minimap terrain updates with camera position");
  Require(deep_image.getPixel({780, 140}) == sf::Color(24, 33, 49),
          "coordinate bar appears under the minimap");
  bool label_changed = false;               // 화면 문구 변경 여부.
  for (unsigned y = 132; y < 150; ++y)      // 세로 위치.
    for (unsigned x = 604; x < 772; ++x)    // 가로 위치.
      label_changed |= image.getPixel({x, y}) != deep_image.getPixel({x, y});
  Require(label_changed, "camera tile coordinates update when the camera moves");

  for (int step = 0; step < 13; ++step)     // 데모 물리를 한 번 갱신할 시간(초).
  {
    input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Equal));
    play_preview.Update(0.f);
    input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Equal));
    input.BeginFrame();
  }
  const float before_fast_pan = world_preview.getView().getCenter().x;  // 변경 전 상태 빠른 카메라 이동.
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  play_preview.Update(0.25f);
  play_preview.Draw(world_preview);
  Require(world_preview.getView().getCenter().x - before_fast_pan == 480.f,
          "camera speed caps at 1920 pixels per second");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Right));
  input.BeginFrame();

  const auto initial_view = world_preview.getView();  // 초기 카메라가 보는 영역.
  play_preview.OnEvent(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, 1.f, {}});
  play_preview.Draw(world_preview);
  Require(world_preview.getView().getSize().x < initial_view.getSize().x &&
              world_preview.getView().getCenter() == initial_view.getCenter(),
          "wheel up zooms in around the camera center");
  play_preview.OnEvent(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, 100.f, {}});
  play_preview.Draw(world_preview);
  Require(world_preview.getView().getSize().x == 320.f, "camera zoom-in limit");
  play_preview.OnEvent(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, -100.f, {}});
  world_preview.clear(sf::Color::Transparent);
  play_preview.Draw(world_preview);
  world_preview.display();
  const auto& zoomed_view = world_preview.getView();  // 확대한 카메라가 보는 영역.
  Require(zoomed_view.getSize() == sf::Vector2f(1280.f, 960.f), "camera zoom-out limit");
  Require(zoomed_view.getCenter().y + zoomed_view.getSize().y / 2.f ==
              WorldGenerator::kWorldRows * TileGrid::kTileSize,
          "zoom out respects the underground boundary");
  Require(world_preview.getTexture().copyToImage().getPixel({400, 599}).a == 255,
          "zoom out loads the enlarged underground view");

  PlayScene growth_preview(game, 42);       // 성채 성장 화면 검사용 미리보기.
  sf::RenderTexture growth_target({1344, 768});  // 성채 성장 화면 대상이며 화면 그리기에 전달한다.
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Up));
  growth_preview.Update(1.f);
  growth_preview.Draw(growth_target);
  const auto& sky_view = growth_target.getView();  // 하늘 카메라가 보는 영역.
  Require(sky_view.getCenter().y + sky_view.getSize().y / 2.f == ground.y,
          "upward pan aligns the bottom of the view with the fortress ground line");
  growth_preview.OnEvent(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, 1.f, {}});
  growth_preview.Update(1.f);
  growth_preview.Draw(growth_target);
  const auto& zoomed_sky_view = growth_target.getView();  // 확대한 하늘 카메라가 보는 영역.
  const float roof_row = ground.y - TileGrid::TileToWorld(starter.Size()).y -  // 지붕 타일 행.
                         2.f * TileGrid::kTileSize;
  const float view_top = zoomed_sky_view.getCenter().y - zoomed_sky_view.getSize().y / 2.f;  // 카메라가 보는 영역 위쪽 좌표.
  Require(view_top <= roof_row &&
              view_top + zoomed_sky_view.getSize().y >= roof_row + TileGrid::kTileSize,
          "maximum zoom keeps the entire second row above the fortress roof in view");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Up));
  input.BeginFrame();
  growth_preview.OnEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::V));
  growth_preview.Draw(growth_target);
  growth_target.display();
  const auto overview = growth_target.getTexture().copyToImage();  // 전체 보기.
  std::size_t visible_columns = 0;          // 화면에 보이는 타일 열 목록.
  for (unsigned int x = 24; x < 1320; ++x)  // 가로 위치.
    visible_columns += overview.getPixel({x, 546}) != sf::Color(24, 27, 35);
  Require(visible_columns > 400, "growth overview draws multiple builds on one baseline");
  growth_preview.OnEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Left));
  growth_preview.Draw(growth_target);
  growth_target.display();
  const auto excavation_preview = growth_target.getTexture().copyToImage();  // 굴착 장비 검사용 미리보기.
  int visible_excavation_pixels = 0;        // 화면에 보이는 굴착 장비 픽셀 수.
  for (unsigned int row = 180; row < 550; row += 4)  // 타일 행.
    for (unsigned int column = 24; column < 1320; column += 4)  // 타일 열.
      visible_excavation_pixels += excavation_preview.getPixel({column, row}) != sf::Color(24, 27, 35);
  Require(visible_excavation_pixels > 1000,
          "the excavation equipment preview renders on its own growth page");
  growth_preview.OnEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  growth_preview.OnEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  growth_preview.OnEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Enter));
  growth_preview.Draw(growth_target);
  growth_target.display();
  Require(growth_target.getTexture().copyToImage().getPixel({672, 540}) != sf::Color(24, 27, 35),
          "the selected example can be inspected at a larger scale");

  PlayScene animation_preview(game, 42);    // 애니메이션 검사용 미리보기.
  animation_preview.OnEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::V));
  animation_preview.OnEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Enter));
  animation_preview.Draw(growth_target);
  growth_target.display();
  const auto first_animation_frame = growth_target.getTexture().copyToImage();  // 첫 번째 애니메이션 프레임.
  animation_preview.Update(0.7f);
  animation_preview.Draw(growth_target);
  growth_target.display();
  const auto later_animation_frame = growth_target.getTexture().copyToImage();  // 이후의 애니메이션 프레임.
  bool module_pixels_changed = false;       // 모듈 픽셀 수 변경 여부.
  for (unsigned int y = 300; y < 650 && !module_pixels_changed; ++y)  // 세로 위치.
    for (unsigned int x = 350; x < 1000 && !module_pixels_changed; ++x)  // 가로 위치.
      module_pixels_changed = first_animation_frame.getPixel({x, y}) !=
                              later_animation_frame.getPixel({x, y});
  Require(module_pixels_changed, "Haejin module animations advance in the fixed-camera preview");

  PlayScene drive_preview(game, 42, {800.f, 600.f});  // 주행 입력 검사용 미리보기.
  drive_preview.Draw(world_preview);
  const float before_driving = world_preview.getView().getCenter().x;  // 변경 전 상태 주행 중.
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::A));
  drive_preview.Update(0.05f);
  drive_preview.Draw(world_preview);
  const float during_driving = world_preview.getView().getCenter().x;  // 동작 중 주행 중.
  Require(during_driving < before_driving, "A drives the fortress and the camera follows");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::A));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  input.BeginFrame();
  drive_preview.Update(0.1f);
  drive_preview.Draw(world_preview);
  const float detached = world_preview.getView().getCenter().x;  // 성채 추적을 끈 뒤의 카메라 위치.
  Require(detached > before_driving, "arrow keys detach the camera");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Right));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::F));
  drive_preview.Update(0.f);
  drive_preview.Draw(world_preview);
  Require(world_preview.getView().getCenter().x <= during_driving, "F brings the camera back to the fortress");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::F));
  input.BeginFrame();

  TestScene demo(game);                     // 테스트 씬.
  constexpr float kStep = 1.f / 120.f;      // 이번 물리 갱신에 적용할 시간이며 프레임 갱신에 전달한다.
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Enter));
  for (int frame = 0; frame < 30; ++frame)  // 프레임.
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  Require(demo.grounded_, "demo player lands");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  for (int frame = 0; frame < 130; ++frame)  // 프레임.
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  const auto before_jump = demo.player_.getPosition();  // 변경 전 상태 점프.
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Space));
  demo.Update(kStep);
  Require(demo.player_.getPosition().y < before_jump.y, "demo player jumps");
  input.BeginFrame();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Space));
  for (int frame = 0; frame < 200 && demo.player_.getPosition().x < 641.f;  // 프레임.
       ++frame)
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  Require(demo.player_.getPosition().x >= 641.f,
          "demo player crosses obstacle");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Right));
  for (int frame = 0; frame < 90; ++frame)  // 프레임.
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  Require(demo.checkpoint_count_ == 1, "demo checkpoint updates HUD");

  demo.Reset();
  for (int frame = 0; frame < 30; ++frame) demo.Update(kStep);  // 프레임.
  const auto before_shake = demo.player_.getPosition();  // 변경 전 상태 흔들림 크기.
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Q));
  for (int frame = 0; frame < 23; ++frame)  // 프레임.
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Q));
  Require(std::abs(demo.shake_) > 0.4f, "shake drives the lamp");
  Require(demo.furniture_.getPosition().x > kFurnitureStart.x + 2.f,
          "furniture slides");
  Require(demo.player_.getPosition().x > before_shake.x + 2.f,
          "player staggers");
  for (int frame = 0; frame < 600; ++frame) demo.Update(kStep);  // 프레임.
  Require(demo.shake_ == 0.f && demo.furniture_body_.velocity_.x == 0.f,
          "shake ends and furniture settles");
  demo.Reset();
  Require(demo.furniture_.getPosition() == kFurnitureStart,
          "reset restores furniture");

  sf::RenderTexture target({800, 600});     // 대상이며 화면 그리기에 전달한다.
  target.clear();
  demo.Draw(target);
  target.display();
  spdlog::info("Framework and test scene checks passed");
}
}  // namespace game
