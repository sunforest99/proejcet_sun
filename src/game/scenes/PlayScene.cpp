// 플레이 화면의 입력, 카메라, 성채 갱신, HUD를 연결한다.
// 성채와 지형의 규칙은 각각 Fortress와 WorldMap에서 처리한다.

#include "PlayScene.h"

#include <spdlog/spdlog.h>

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "framework/Game.h"
#include "framework/UICamera.h"
#include "game/GameManager.h"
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
      player_ui_(game.GetResources(), !fractional_zoom_for_tests_)
{
  world_.EnableFirstGate();
  auto& clock = GameManager::getInsetance();
  clock.day = 1;
  clock.minute = 360;
  fortress_.EnableOperations();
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
  fortress_animation_.Update(delta_seconds);
  player_input_.Update(*this, delta_seconds);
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
  const auto& tools = fortress_.Builder().Tools();
  const auto& build_cell = fortress_.Builder().PreviewCell();
  if (tools.building && build_cell)
  {
    const auto& spec = ModuleCatalog()[tools.selected_module];  // 모듈 정의.
    auto origin = *build_cell;                                  // 좌표 원점.
    auto ghost_size = tools.editing_hull || tools.placing_platform
                          ? sf::Vector2i(1, 1)
                          : spec.size;  // 건설 미리보기 도형 크기.
    auto issue =
        tools.editing_hull
            ? fortress_.Builder().HullEditIssue(fortress_, *build_cell,
                                                true)  // 작업을 막는 이유.
            : fortress_.Builder().BuildIssue(fortress_, spec, *build_cell);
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
