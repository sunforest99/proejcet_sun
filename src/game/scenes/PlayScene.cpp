// 플레이 화면의 입력, 카메라, 성채 갱신, HUD를 연결한다.
// 성채와 지형의 규칙은 각각 Fortress와 WorldMap에서 처리한다.

#include "PlayScene.h"

#include <spdlog/spdlog.h>

#include <SFML/Graphics/Color.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <memory>
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "framework/Game.h"
#include "framework/UICamera.h"
#include "game/GameManager.h"
#include "game/JourneySave.h"
#include "MenuScene.h"
#include "game/world/WorldGenerator.h"

namespace game
{
namespace
{
Fortress::FuelMode GetFuelMode()  // 환경 설정에서 연료 소비 방식 선택.
{
  const char* fixed_fuel = std::getenv(
      "PROJECT_SUN_FIXED_FUEL");  // 고정 연료이며 호출 결과를 만드는 데 쓴다.
  return fixed_fuel && std::string_view(fixed_fuel) == "1"
             ? Fortress::FuelMode::Fixed
             : Fortress::FuelMode::Consume;
}

}  // namespace

PlayScene::PlayScene(
    framework::Game& game, std::uint32_t seed,
    sf::Vector2f view_size)  // 시드로 월드와 시작 성채를 구성하고 조작 키와
                             // 화면을 준비한다.
    : game_(game),
      view_size_(view_size),
      camera_(sf::FloatRect({0.f, 0.f}, view_size)),
      fractional_zoom_for_tests_(view_size == sf::Vector2f(800.f, 600.f)),
      world_(seed, FortressMap::Haejin().Size()),
      fortress_animation_(game.GetResources()),
      terrain_atlas_(game.GetResources().GetTexture("atlas_terrain.png")),
      fortress_(world_.FortressStart(), 240.f, GetFuelMode(),
                FortressMap::Haejin(), Fortress::Drive::Quadruped),
      journey_(world_.FortressStart().x),
      patrol_raid_(seed),
      seed_(seed),
      player_ui_(game.GetResources(), !fractional_zoom_for_tests_)
{
  world_.EnableFirstGate();
  auto& clock = GameManager::getInsetance();
  clock.day = 1;
  clock.minute = 360;
  fortress_.EnableOperations();
  starting_hull_ = fortress_.HullBlockCount();
  spdlog::info(
      u8"A/D \uc774\ub3d9 | E \uc815\ubc15 | C \ubcf4\uae09 | F \ucd94\uc801 | "
      u8"G \uad6c\ub3d9 | V \uc131\uc7a5 | B \uac74\uc124 | H \uc120\uccb4 | N "
      u8"\ubc1c\ud310 | Tab \ubaa8\ub4c8 | T \uc138\uc728 | P \ubc30\uc804 | L "
      u8"\ubc30\uae09");
  const auto& start = world_.Spawn();  // 시작 위치.
  player_ui_.UpdateDriveHud(*this);
  FollowFortress();

  player_input_.Bind(game_.GetInput());

  spdlog::info("World seed {}, spawn ({}, {}), nearby scrap {}, fuel {}{}",
               seed, start.ground_cell.x, start.ground_cell.y, start.scrap,
               start.fuel, start.prepared ? " (prepared start area)" : "");
}

void PlayScene::OnEvent(const sf::Event& event)
{
  if (journey_run_.Result())
  {
    if (const auto* key = event.getIf<sf::Event::KeyPressed>())
    {
      if (key->scancode == sf::Keyboard::Scancode::Escape)
        game_.ChangeScene(std::make_unique<MenuScene>(game_));
      if (key->scancode == sf::Keyboard::Scancode::Enter &&
          journey_run_.Result()->outcome == JourneyOutcome::ReachedBoundary)
      {
        (void)journey_run_.Continue();
        leg_net_ = 0.f;
        leg_start_hull_hits_ = patrol_raid_.HullHits();
        leg_start_module_damage_ = patrol_raid_.ModuleDamage();
        LogJourneyEvent("leg_started");
      }
    }
    return;
  }
  player_input_.HandleEvent(*this, event);
}

std::optional<sf::Vector2i> PlayScene::BuildCell(sf::Vector2i pixel)
    const  // 클릭을 창 픽셀, UI, 월드, 성채 로컬 좌표 순서로 변환한다.
           // 성채 자세의 역변환을 적용해 기울어진 상태에서도 화면에 보이는
           // 위치를 선택한다. 입력 처리의 클릭과 프레임 갱신의 미리보기가 같은
           // 좌표 변환을 사용한다.
{
  const auto ui = framework::UICamera::MapPixel(
      game_.Window(), view_size_, pixel,
      !fractional_zoom_for_tests_);  // 화면 표시 좌표이며 다음 처리 조건을
                                     // 판단할 때 읽는다.
  if (!ui || player_ui_.Contains(*this, *ui)) return std::nullopt;
  const auto world = camera_center_ +
                     (*ui - view_size_ / 2.f) /
                         camera_zoom_;  // 창 클릭을 UI 좌표로 변환한 뒤 이 월드
                                        // 좌표를 성채 자세의 역변환에 넘긴다.
  return TileGrid::WorldToTile(
      fortress_.LocalPose().getInverse().transformPoint(world));
}

void PlayScene::Update(
    float delta_seconds)  // 성채 이동과 운영을 갱신한 뒤 카메라를 이동하고
                          // 변경된 좌표로 건설 미리보기를 구한다. 게임 창의
                          // 이벤트·갱신·렌더링 루프 실행이 이벤트를 전달한 뒤
                          // 매 프레임 호출한다.
{
  if (journey_run_.Result()) return;
  const int previous_day = GameManager::getInsetance().day;
  const auto previous_mode = fortress_.Mode();
  const auto previous_raid = patrol_raid_.CurrentPhase();
  fortress_animation_.Update(delta_seconds);
  player_input_.Update(*this, delta_seconds);
  UpdateJourney(previous_day, previous_mode, previous_raid);
}

void PlayScene::LogJourneyEvent(std::string_view event, const Json::Value& details)
{
  if (fractional_zoom_for_tests_) return;
  auto path = JourneySave::DefaultPath();
  path.replace_extension(".events.jsonl");
  const auto& clock = GameManager::getInsetance();
  if (!AppendJourneyEvent(path, seed_, clock.day, clock.minute, event, details))
    spdlog::warn("Could not append journey event: {}", event);
}

void PlayScene::UpdateJourney(int previous_day, Fortress::State previous_mode,
                              PatrolRaid::Phase previous_raid)
{
  const auto& clock = GameManager::getInsetance();
  const auto& systems = fortress_.Systems();
  if (fortress_.Mode() != previous_mode)
  {
    if (fortress_.Mode() == Fortress::State::Anchored) LogJourneyEvent("anchored");
    if (fortress_.Mode() == Fortress::State::Travel) LogJourneyEvent("departed");
  }
  if (previous_raid != patrol_raid_.CurrentPhase())
  {
    if (patrol_raid_.CurrentPhase() == PatrolRaid::Phase::Warning)
    {
      LogJourneyEvent("raid_warning");
      if (!fractional_zoom_for_tests_)
      {
        if (!raid_alert_) raid_alert_.emplace(game_.GetResources().GetSoundBuffer("checkpoint.wav"));
        raid_alert_->play();
      }
    }
    else if (patrol_raid_.CurrentPhase() == PatrolRaid::Phase::Attack)
      LogJourneyEvent("raid_started");
    else
    {
      Json::Value details;
      details["repelled"] = patrol_raid_.LastResult() == PatrolRaid::Result::Repelled;
      details["hull_hits"] = patrol_raid_.HullHits();
      details["module_damage"] = patrol_raid_.ModuleDamage();
      LogJourneyEvent("raid_ended", details);
    }
  }
  if (clock.day > previous_day)
  {
    const auto& daily = systems.operations;
    leg_net_ += daily.last_balance;
    insolvent_days_ = systems.supplyStock_.money < -10.f * daily.last_upkeep ? insolvent_days_ + 1 : 0;
    stranded_days_ = fortress_.Fuel() <= 0.f ? stranded_days_ + 1 : 0;
    unrest_days_ = daily.satisfaction < 15 ? unrest_days_ + 1 : 0;

    const JourneySample sample{journey_.LegProgressKm(), systems.Residents(), leg_net_,
                                patrol_raid_.HullHits() - leg_start_hull_hits_, systems.supplyStock_,
                              patrol_raid_.ModuleDamage() - leg_start_module_damage_};
    Json::Value details = JourneyResultData(
        JourneyResult{JourneyOutcome::ReachedBoundary, journey_run_.SaveState().leg, 0, sample});
    details["satisfaction"] = daily.satisfaction;
    details["daily_net"] = daily.last_balance;
    LogJourneyEvent("daily_settlement", details);
  }

  std::optional<JourneyOutcome> failure;
  if (fortress_.HullBlockCount() * 10 < starting_hull_ * 3) failure = JourneyOutcome::HullLost;
  else if (systems.Residents() == 0) failure = JourneyOutcome::PopulationLost;
  else if (insolvent_days_ >= 3) failure = JourneyOutcome::Bankruptcy;
  else if (stranded_days_ >= 3) failure = JourneyOutcome::Stranded;
  else if (unrest_days_ >= 3) failure = JourneyOutcome::Rebellion;

  const int leg = journey_run_.SaveState().leg;
  const bool reached = journey_.CurrentLeg() > leg;
  const JourneySample sample{reached ? static_cast<float>(JourneyProgress::kLegKm) : journey_.LegProgressKm(),
                              systems.Residents(), leg_net_,
                              patrol_raid_.HullHits() - leg_start_hull_hits_, systems.supplyStock_,
                              patrol_raid_.ModuleDamage() - leg_start_module_damage_};
  if (journey_run_.Observe(clock.day, clock.minute, reached, sample, failure))
    LogJourneyEvent("leg_result", JourneyResultData(*journey_run_.Result()));
}

void PlayScene::FollowFortress()
{
  SetCameraCenter(fortress_.Position() + fortress_.Size() / 2.f);
}

void PlayScene::SetCameraCenter(sf::Vector2f center)
{
  const auto view_size = view_size_ / camera_zoom_;
  const float half_height = view_size.y / 2.f;
  const float world_height = WorldGenerator::kWorldRows * TileGrid::kTileSize;
  center.y = std::clamp(center.y, half_height, std::max(half_height, world_height - half_height));
  camera_center_ = center;
  world_.UpdateVisible(camera_center_, view_size);
  camera_.Follow(camera_center_);
}

void PlayScene::Draw(sf::RenderTarget& target)
    const  // 게임 창의 이벤트·갱신·렌더링 루프 실행의 프레임 출력과 내장 검사의
           // 렌더 텍스처 검사에서 호출한다.
{
  if (journey_run_.Result())
  {
    player_ui_.DrawJourneyResult(*this, target);
    return;
  }
  if (player_ui_.ShowingGrowth())
  {
    player_ui_.DrawGrowth(*this, target);
    return;
  }
  camera_.Apply(target);
  if (!fractional_zoom_for_tests_)
  {
    auto view = target.getView();  // 카메라가 보는 영역.
    view.setViewport(framework::FitPixelViewport(view_size_, target.getSize()));
    target.setView(view);
  }
  world_.Draw(target, terrain_atlas_);
  fortress_.Draw(target, fortress_animation_.Art());
  if (player_ui_.ShowingInterior())
    fortress_.DrawInteriorMotion(target, fortress_animation_.Art().animation_time);
  if (expedition_.Active())
  {
    sf::RectangleShape explorer({9.f, 18.f});
    explorer.setOrigin({4.5f, 18.f});
    explorer.setPosition(expedition_.Position());
    explorer.setFillColor(sf::Color(247, 202, 118));
    target.draw(explorer);
    if (const auto& position = expedition_.PatrolPosition())
    {
      sf::RectangleShape scout({22.f, 9.f});
      scout.setOrigin({11.f, 4.5f});
      scout.setPosition(*position);
      scout.setFillColor(sf::Color(220, 90, 88));
      target.draw(scout);
    }
  }
  if (patrol_raid_.CurrentPhase() == PatrolRaid::Phase::Attack)
  {
    const auto origin = fortress_.Position() + sf::Vector2f(fortress_.Size().x, 0.f);
    sf::RectangleShape patrol({22.f, 9.f});
    sf::RectangleShape health;
    health.setFillColor(sf::Color(239, 185, 132));
    patrol.setFillColor(sf::Color(220, 90, 88));
    for (int index = 0; index < patrol_raid_.PatrolsLeft(); ++index)
    {
      const auto& enemy = patrol_raid_.Enemies()[index];
      const bool flying = enemy.kind == PatrolRaid::Kind::Drone;
      const float x = origin.x + 88.f + index * 47.f;
      patrol.setSize(flying ? sf::Vector2f(22.f, 9.f) : sf::Vector2f(15.f, 19.f));
      patrol.setPosition({x, flying ? origin.y - 38.f - (index % 2) * 23.f : world_.GroundAt(x) - 19.f});
      target.draw(patrol);
      health.setPosition(patrol.getPosition() - sf::Vector2f(0.f, 5.f));
      health.setSize({patrol.getSize().x * enemy.hp / enemy.max_hp, 2.f});
      target.draw(health);
    }
  }
  const auto& tools = fortress_.Builder().Tools();
  const auto& build_cell = fortress_.Builder().PreviewCell();
  if (!expedition_.Active() && tools.building && build_cell)
  {
    const auto& spec = ModuleCatalog()[tools.selected_module];  // 모듈 정의.
    auto origin = *build_cell;                                  // 좌표 원점.
    auto ghost_size = tools.editing_hull || tools.placing_platform
                          ? sf::Vector2i(1, 1)
                          : spec.size;  // 건설 미리보기 도형 크기.
    std::string_view issue;
    if (!tools.editing_hull)
      issue = fortress_.Builder().BuildIssue(fortress_, spec, *build_cell);
    else if (!fortress_.ModuleStatusAt(*build_cell).empty())
      issue = fortress_.ModuleRepairIssue(*build_cell);
    else
      issue = fortress_.Builder().HullEditIssue(fortress_, *build_cell, true);
    if (tools.placing_platform)
    {
      issue = {};
      if (tools.platform_start)
      {
        origin = {std::min(tools.platform_start->x, build_cell->x),
                  tools.platform_start->y};
        ghost_size.x = std::abs(tools.platform_start->x - build_cell->x) + 1;
        issue = fortress_.Builder().PlatformIssue(
            fortress_, *tools.platform_start, *build_cell);
      }
    }
    sf::RectangleShape ghost(
        TileGrid::TileToWorld(ghost_size));  // 건설 미리보기 도형.
    ghost.setPosition(TileGrid::TileToWorld(origin));
    ghost.setFillColor(issue.empty() ? sf::Color(90, 220, 155, 128)
                                     : sf::Color(225, 85, 75, 128));
    target.draw(ghost, sf::RenderStates(fortress_.LocalPose()));
  }

  player_ui_.Draw(*this, target);
}
}  // namespace game
