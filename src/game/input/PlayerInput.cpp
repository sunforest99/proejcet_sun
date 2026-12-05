// 플레이 화면에서 키와 마우스를 읽고 씬의 조작 기능에 연결한다.
#include "PlayerInput.h"

#include <spdlog/spdlog.h>

#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <SFML/Window/Mouse.hpp>
#include <algorithm>
#include <cmath>
#include <memory>

#include "framework/Game.h"
#include "framework/Input.h"
#include "game/GameManager.h"
#include "game/JourneySave.h"
#include "game/scenes/MenuScene.h"
#include "game/scenes/PlayScene.h"

namespace game
{
void PlayerInput::Bind(framework::Input& input)
    const  // 프레임마다 읽을 입력은 물리 키와 행동 이름을 한 번 연결해 둔다.
{
  using Key = sf::Keyboard::Scancode;  // 키 배열과 독립적으로 물리 키 위치를
                                       // 나타내는 SFML 타입이다.
  input.Bind("map_left", Key::Left);   // 방향키로 카메라를 움직인다.
  input.Bind("map_right", Key::Right);
  input.Bind("map_up", Key::Up);
  input.Bind("map_down", Key::Down);
  input.Bind("map_faster",
             Key::Equal);  // Equal과 Hyphen 키로 카메라 이동 속도를 조절한다.
  input.Bind("map_slower", Key::Hyphen);
  input.Bind("drive_left", Key::A);  // A와 D로 성채를 움직인다.
  input.Bind("drive_right", Key::D);
  input.Bind("expedition_dodge", Key::Space);
  input.Bind("expedition_decoy", Key::Q);
  input.Bind("toggle_anchor",
             Key::E);  // E는 정박 전환, C는 보급 수집, F는 카메라 추적이다.
  input.Bind("collect_supplies", Key::C);
  input.Bind("follow_fortress", Key::F);
}

PlayerInput::Frame PlayerInput::ReadFrame(const framework::Input& input)
    const  // 키를 계속 누르는 이동과 처음 눌렀을 때 한 번 실행하는 행동을 모아
           // 반환한다.
{
  const float drive =
      static_cast<float>(input.Held(
          "drive_right")) -  // A와 D를 하나의 주행 값으로 넘긴다. 왼쪽은 -1,
                             // 오른쪽은 +1이고 두 키를 누르면 상쇄된다.
      static_cast<float>(input.Held("drive_left"));
  const sf::Vector2f camera_direction{
      // 방향키 네 개를 가로·세로 두 축으로 합쳐 카메라 이동에 넘긴다.
      static_cast<float>(input.Held("map_right")) -
          static_cast<float>(input.Held("map_left")),
      static_cast<float>(input.Held("map_down")) -
          static_cast<float>(input.Held("map_up"))};
  const int camera_speed_change =
      static_cast<int>(
          input.Pressed("map_faster")) -  // 속도 키를 누른 프레임에만 카메라
                                          // 속도를 한 단계 올리거나 내린다.
      static_cast<int>(input.Pressed("map_slower"));
  return {drive, camera_direction,
          camera_speed_change,  // 이동값과 함께 이번 프레임의 정박·보급·추적
                                // 명령을 씬에 전달한다.
          input.Pressed("toggle_anchor"), input.Pressed("collect_supplies"),
          input.Pressed("follow_fortress")};
}

std::optional<sf::Vector2i> PlayerInput::GetMouseButtonDownPosition(
    unsigned button) const  // 좌클릭은 0, 우클릭은 1이다. 지원 범위를
                            // 벗어나거나 클릭 기록이 없으면 빈 값을 반환한다.
{
  const auto click = std::find_if(build_clicks_.rbegin(), build_clicks_.rend(),
                                 [button](const BuildClick& entry) { return entry.button == button; });
  return click == build_clicks_.rend() ? std::nullopt : std::optional{click->pixel};
}

void PlayerInput::HandleEvent(
    PlayScene& scene,
    const sf::Event&
        event)  // 키 이벤트는 화면이나 편집 모드를 전환하고, 마우스 이벤트는
                // 좌표를 기록하거나 확대를 적용한다.
{
  const auto* key =
      event.getIf<sf::Event::KeyPressed>();  // 키 눌림 이벤트만 골라 여러
                                             // 단축키 처리에서 공유한다. 다른
                                             // 이벤트면 nullptr이다.
  if (key && key->scancode ==
                 sf::Keyboard::Scancode::Escape)  // Esc는 메뉴 씬으로 돌아가는
                                                  // 전환을 요청한다.
    scene.game_.ChangeScene(std::make_unique<MenuScene>(scene.game_));

  if (key && key->scancode ==
                 sf::Keyboard::Scancode::V)  // V는 성장 화면을 열거나 닫고,
                                             // 같은 키가 나머지 조작에 전달되지
                                             // 않도록 여기서 끝낸다.
  {
    scene.player_ui_.ToggleGrowth();
    return;
  }
  if (scene.player_ui_
          .ShowingGrowth())  // 성장 화면에서는 Enter로 상세 보기를 전환하고
                             // 좌우 방향키로 예시를 변경한다.
  {
    // 방향키로 첫 예시와 마지막 예시 사이를 순환할 때 전체 개수가 필요하다.
    if (key && key->scancode == sf::Keyboard::Scancode::Enter)
      scene.player_ui_.ToggleGrowthDetail();
    if (key && key->scancode == sf::Keyboard::Scancode::Right)
      scene.player_ui_.SelectGrowthExample(true);
    if (key && key->scancode == sf::Keyboard::Scancode::Left)
      scene.player_ui_.SelectGrowthExample(false);
    return;
  }
  if (event.is<sf::Event::MouseLeft>())
    pointer_pixel_.reset();  // 포인터가 창 밖으로 나가면 건설 미리보기에 쓸
                             // 좌표를 지운다.
  if (const auto* move = event.getIf<sf::Event::MouseMoved>())
    pointer_pixel_ = move->position;  // 마우스를 움직이면 건설 미리보기도 새
                                      // 포인터 위치를 따라간다.
  if (const auto* click = event.getIf<sf::Event::MouseButtonPressed>())
  {
    pointer_pixel_ = click->position;
    if (!scene.expedition_.Active() && scene.fortress_.Builder().Tools().building &&
        (click->button == sf::Mouse::Button::Left || click->button == sf::Mouse::Button::Right))
      if (const auto cell = scene.BuildCell(click->position))
        build_clicks_.push_back({click->position, *cell,
                                click->button == sf::Mouse::Button::Left ? 0u : 1u});
  }
  if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>())
    pointer_pixel_ = wheel->position;  // 휠 이벤트에도 포인터 좌표가 있으므로
                                       // 확대 직후 미리보기 위치에 반영한다.

  auto& tools = scene.fortress_.Builder().Tools();
  if (key)  // 플레이 화면에서 즉시 반응하는 단축키를 처리한다.
  {
    using Key = sf::Keyboard::Scancode;  // 키 배열과 독립적으로 물리 키 위치를
                                         // 나타내는 SFML 타입이다.
    // 도구가 바뀌기 전에 이미 들어온 클릭을 기존 도구로 처리한다.
    if (key->scancode == Key::B || key->scancode == Key::H ||
        key->scancode == Key::N || key->scancode == Key::Tab)
      ProcessMouseInput(scene);

    if (key->scancode == Key::X)
    {
      ProcessMouseInput(scene);
      const bool was_active = scene.expedition_.Active();
      scene.player_ui_.SetExpeditionMessage(scene.expedition_.Toggle(scene.fortress_, scene.world_));
      if (was_active != scene.expedition_.Active())
      {
        if (scene.expedition_.Active())
          scene.SetCameraCenter(scene.expedition_.Position());
        else
          scene.FollowFortress();
      }
      scene.player_ui_.UpdateDriveHud(scene);
      return;
    }
    if (key->scancode == Key::F6)
    {
      ProcessMouseInput(scene);
      scene.player_ui_.SetOperationsMessage(JourneySave::Write(scene, JourneySave::DefaultPath()));
      scene.player_ui_.ShowOperations(scene);
      return;
    }
    if (scene.expedition_.Active()) return;

    switch (key->scancode)
    {
      case Key::B:  // 건설 모드를 전환하면서 이전 발판 시작점과 안내 문구를
                    // 지운다.
        tools.building = !tools.building;
        tools.platform_start.reset();
        scene.player_ui_.SetBuildMessage({});
        break;
      case Key::H:  // 건설 중에만 선체 편집을 전환하고, 발판 모드와 이전 선택을
                    // 정리한다.
        if (tools.building)
        {
          tools.editing_hull = !tools.editing_hull;
          tools.placing_platform = false;
          tools.platform_start.reset();
          scene.player_ui_.SetBuildMessage({});
        }
        break;
      case Key::N:  // 건설 중에만 발판 모드를 전환하고 첫 클릭부터 다시 받는다.
        if (tools.building)
        {
          tools.placing_platform = !tools.placing_platform;
          tools.platform_start.reset();
          scene.player_ui_.SetBuildMessage({});
        }
        break;
      case Key::Tab:  // 현재 선택 다음부터 설치 가능한 모듈을 순서대로 찾는다.
      {
        const auto& catalog =
            ModuleCatalog();  // 모듈 목록을 복사하지 않고 설치 가능한 다음
                              // 항목을 찾는다.
        const auto current =
            tools.selected_module;  // 한 바퀴 돌아 원래 선택으로 돌아오면
                                    // 탐색을 끝낸다.
        do
        {
          tools.selected_module = (tools.selected_module + 1) % catalog.size();
        } while (tools.selected_module != current &&
                 !catalog[tools.selected_module].buildable);
        break;
      }
      case Key::PageUp:
        if (tools.building)
        {
          ProcessMouseInput(scene);
          const auto message = scene.fortress_.Builder().AddDeck(scene.fortress_);
          scene.player_ui_.SetBuildMessage(message);
          Json::Value details;
          details["result"] = std::string(message);
          scene.LogJourneyEvent("add_deck", details);
          scene.player_ui_.UpdateDriveHud(scene);
        }
        break;
      case Key::G:
        scene.fortress_.ToggleDrive();
        break;  // G는 성채 구동 방식을 전환한다.
      case Key::O:
        scene.player_ui_.ToggleOperations(scene);
        break;  // O는 운영 패널을 전환하고 표시 내용을 즉시 갱신한다.
      case Key::T:
        scene.fortress_.Systems().CycleTax();
        break;  // T는 세율, P는 모듈 가동 우선순위, L은 배급 정책을 변경한다.
      case Key::P:
        scene.fortress_.Systems().TogglePriority();
        break;
      case Key::I:
        scene.player_ui_.ToggleInterior();
        break;
      case Key::U:
        scene.player_ui_.SetOperationsMessage(scene.fortress_.EnactShiftLaw());
        scene.player_ui_.ShowOperations(scene);
        break;
      case Key::M:
        scene.player_ui_.SetOperationsMessage(scene.fortress_.BuyRouteFuel(scene.world_));
        scene.player_ui_.ShowOperations(scene);
        break;
      case Key::J:
      case Key::K:
        scene.player_ui_.SetOperationsMessage(
            scene.fortress_.Trade(scene.world_, key->scancode == Key::J));
        scene.player_ui_.ShowOperations(scene);
        break;
      case Key::L:
        scene.fortress_.Systems().EnactRationing();
        break;
      default:
        break;
    }
  }

  if (tools.building && event.is<sf::Event::MouseMoved>())
    scene.player_ui_.SetBuildMessage({});  // 포인터가 이동하면 이전 타일에서 발생한 건설 결과 문구를 지운다.
  const auto* wheel =
      event.getIf<sf::Event::MouseWheelScrolled>();  // 세로 휠의 방향과
                                                     // 이동량을 읽어 카메라
                                                     // 확대 배율을 정한다.
  if (wheel && wheel->wheel == sf::Mouse::Wheel::Vertical)
  {
    if (scene.fractional_zoom_for_tests_)  // 테스트에서는 휠 이동량에 비례해
                                           // 확대한다. 일반 플레이는 두 배 또는
                                           // 절반씩 전환한다.
      scene.camera_zoom_ = std::clamp(
          scene.camera_zoom_ * std::pow(1.2f, wheel->delta), 0.625f, 2.5f);
    else if (wheel->delta != 0.f)
      scene.camera_zoom_ = std::clamp(
          scene.camera_zoom_ * (wheel->delta > 0.f ? 2.f : 0.5f), 0.5f, 2.f);
    scene.camera_.SetSize(
        scene.view_size_ /
        scene.camera_zoom_);  // 현재 카메라 중심을 기준으로 새 확대 배율과 뷰
                              // 크기를 적용한다.
    scene.SetCameraCenter(scene.camera_center_);
  }
}

void PlayerInput::Update(PlayScene& scene,
                         float delta_seconds)  // 클릭부터 건설 미리보기까지
                                               // 프레임 순서대로 처리한다.
{
  ProcessMouseInput(scene);
  if (scene.player_ui_.ShowingGrowth()) return;
  const auto input = ReadFrame(scene.game_.GetInput());
  if (scene.expedition_.Active())
  {
    auto& expedition = scene.expedition_;
    const auto& controls = scene.game_.GetInput();
    if (controls.Pressed("expedition_dodge")) expedition.Dodge(input.drive);
    if (controls.Pressed("expedition_decoy"))
      scene.player_ui_.SetExpeditionMessage(expedition.UseDecoy());
    expedition.Move(scene.world_, input.drive, delta_seconds);
    scene.SetCameraCenter(expedition.Position());
    bool made_noise = false;
    if (input.collect_supplies)
    {
      const int supplies = expedition.Scrap() + expedition.Fuel();
      scene.player_ui_.SetExpeditionMessage(expedition.Collect(scene.fortress_, scene.world_));
      made_noise = expedition.Scrap() + expedition.Fuel() > supplies;
    }
    scene.fortress_.AdvanceOperations(delta_seconds, &scene.world_);
    const int minute = GameManager::getInsetance().minute;
    const auto patrol_message = expedition.UpdatePatrol(scene.world_, minute, delta_seconds, made_noise);
    if (!patrol_message.empty()) scene.player_ui_.SetExpeditionMessage(patrol_message);
    if (!expedition.Active()) scene.FollowFortress();
    scene.patrol_raid_.Update(scene.fortress_, minute, delta_seconds, false, expedition.Active());
    scene.player_ui_.UpdateDriveHud(scene);
    scene.player_ui_.UpdateOperationsHud(scene);
    return;
  }
  const auto previous_mode =
      scene.fortress_
          .Mode();  // 직전 현재 모드이며 다음 처리 조건을 판단할 때 읽는다.
  if (input.toggle_anchor) scene.fortress_.ToggleAnchor();
  const auto previous_position =
      scene.fortress_
          .Position();  // 직전 위치이며 다음 처리 조건을 판단할 때 읽는다.
  scene.fortress_.Update(scene.world_, input.drive, delta_seconds);
  scene.fortress_.AdvanceOperations(delta_seconds, &scene.world_);
  scene.patrol_raid_.Update(scene.fortress_, GameManager::getInsetance().minute,
                            delta_seconds, scene.fortress_.Position().x != previous_position.x, false);
  if (input.collect_supplies) scene.fortress_.CollectSupplies(scene.world_);
  if (scene.fortress_.Mode() != previous_mode)
    spdlog::info("Fortress: {}", scene.fortress_.Status());

  if (input.camera_speed_change != 0)
  {
    scene.camera_speed_ = std::clamp(
        scene.camera_speed_ + input.camera_speed_change * 80.f, 80.f, 1920.f);
    spdlog::info("Map camera speed: {} px/s", scene.camera_speed_);
  }

  if (input.camera_direction != sf::Vector2f{})
  {
    scene.follow_fortress_ = false;
    scene.SetCameraCenter(scene.camera_center_ +
                          input.camera_direction.normalized() * scene.camera_speed_ * delta_seconds);
  }
  else if (input.follow_fortress)
  {
    scene.follow_fortress_ = true;
    scene.FollowFortress();
  }
  else if (scene.follow_fortress_ && scene.fortress_.Position() != previous_position)
    scene.FollowFortress();

  if (scene.journey_.Update(scene.fortress_.Position().x) > 0)
  {
    const auto& systems = scene.fortress_.Systems();
    scene.last_leg_ = PlayScene::LegReport{
        scene.journey_.CurrentLeg() - 1, systems.operations.last_balance,
        systems.supplyStock_.fuel, systems.supplyStock_.food, systems.supplyStock_.water};
    spdlog::info("Journey leg {} started", scene.journey_.CurrentLeg());
  }

  scene.player_ui_.UpdateOperationsHud(scene);
  scene.fortress_.Builder().SetPreviewCell(
      scene.fortress_.Builder().Tools().building && pointer_pixel_
          ? scene.BuildCell(*pointer_pixel_)
          : std::nullopt);
  scene.player_ui_.UpdateDriveHud(scene);
}

void PlayerInput::ProcessMouseInput(
    PlayScene&
        scene)  // 프레임 갱신에서 기록된 좌우 클릭을 건설 명령으로 처리한다.
{
  if (!scene.player_ui_.ShowingGrowth() &&
      scene.fortress_.Builder().Tools().building)
  {
    for (const auto& click : build_clicks_)
      HandleBuildClick(scene, click.cell, click.button == 0);
  }
  build_clicks_.clear();
}

void PlayerInput::HandleBuildClick(PlayScene& scene, sf::Vector2i cell, bool place)
{
  auto& tools = scene.fortress_.Builder().Tools();
  scene.fortress_.Builder().SetPreviewCell(cell);

  if (tools.placing_platform)  // 발판은 좌클릭 두 번으로 범위를 정하고,
                               // 우클릭으로 지정 중인 범위를 취소한다.
  {
    if (!place)
    {
      tools.platform_start.reset();
      scene.player_ui_.SetBuildMessage({});
    }
    else if (!tools.platform_start)
      tools.platform_start = cell;
    else
    {
      const auto result = scene.fortress_.Builder().BuildPlatform(
          scene.fortress_, *tools.platform_start, cell);
      scene.player_ui_.SetBuildMessage(result);
      Json::Value details;
      details["result"] = std::string(result);
      details["x"] = cell.x;
      details["y"] = cell.y;
      scene.LogJourneyEvent("platform", details);
      if (result == "Platform built")
        tools.platform_start
            .reset();  // 설치에 성공하면 시작점을 지운다. 실패하면 같은
                       // 시작점에서 다시 시도할 수 있다.
    }
    return;
  }

  auto& fortress = scene.fortress_;
  std::string_view result;
  const auto& selected = ModuleCatalog()[tools.selected_module];
  const bool repair_module = tools.editing_hull && place && !fortress.ModuleStatusAt(cell).empty();
  if (repair_module)
    result = fortress.RepairModule(cell);
  else if (tools.editing_hull)
    result = fortress.Builder().EditHull(fortress, cell, place);
  else if (place)
    result = fortress.Builder().Build(fortress, selected, cell);
  else
    result = fortress.Builder().RemoveModule(fortress, cell);
  scene.player_ui_.SetBuildMessage(result);

  Json::Value details;
  details["x"] = cell.x;
  details["y"] = cell.y;
  details["result"] = std::string(result);
  if (!tools.editing_hull && place) details["module"] = selected.id;
  const char* action = repair_module ? "repair_module" :
      (tools.editing_hull ? (place ? "place_hull" : "remove_hull") :
                           (place ? "build_module" : "remove_module"));
  scene.LogJourneyEvent(action, details);
}

}  // namespace game
