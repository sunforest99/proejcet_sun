// 플레이 화면의 입력, 카메라, 성채 갱신, HUD와 디버그 창을 연결한다.
// 성채와 지형의 규칙은 각각 Fortress와 WorldMap에서 처리한다.

#include "PlayScene.h"
#include "game/data/JsonAsset.h"
#include "game/GameManager.h"

#include <spdlog/spdlog.h>

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <SFML/Window/Mouse.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <memory>

#include "MenuScene.h"
#include "framework/Game.h"
#include "framework/UICamera.h"
#include "game/ui/MiniMap.h"
#include "game/world/WorldGenerator.h"

namespace game
{
namespace
{
constexpr unsigned int kDriveHudTextSize = 17;  // 주행 입력 화면 안내 출력할 글자 크기.
constexpr float kDriveHudBottomMargin = 12.f;  // 주행 입력 화면 안내 아래쪽 좌표 여유 거리.
constexpr int kDriveHudMaxLines = 5;        // 주행 입력 화면 안내 최대 파일에서 읽은 한 줄 목록.

std::optional<sf::Font> LoadKoreanHudFont()  // 운영체제의 한국어 폰트를 열고 글자 지원 확인.
{
  sf::Font font;                            // 폰트이며 다음 처리 조건을 판단할 때 읽는다.
#if defined(__APPLE__)
    const std::filesystem::path path("/System/Library/Fonts/AppleSDGothicNeo.ttc");  // 파일 경로이며 다음 처리 조건을 판단할 때 읽는다.
#elif defined(_WIN32)
    const char* windows = std::getenv("WINDIR");
    const auto path = std::filesystem::path(windows ? windows : "C:/Windows") / "Fonts/malgun.ttf";
#else
    const std::filesystem::path path("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc");
#endif
  if (std::filesystem::exists(path) && font.openFromFile(path) && font.hasGlyph(U'\ud55c'))
    return font;
  return std::nullopt;
}

sf::String FromUtf8(const std::string& text)  // UTF-8을 화면에 표시할 유니코드 문자열로 변환.
{
  return sf::String::fromUtf8(text.begin(), text.end());
}

Fortress::FuelMode GetFuelMode()            // 환경 설정에서 연료 소비 방식 선택.
{
  const char* fixed_fuel = std::getenv("PROJECT_SUN_FIXED_FUEL");  // 고정 연료이며 호출 결과를 만드는 데 쓴다.
  return fixed_fuel && std::string_view(fixed_fuel) == "1"
             ? Fortress::FuelMode::Fixed
             : Fortress::FuelMode::Consume;
}

FortressArt LoadFortressArt(framework::Resources& resources)  // JSON의 프레임 크기와 발자국 영역을 검사한 뒤 리소스 캐시에서 시트를 가져온다.
{
  FortressArt art{resources.GetTexture("atlas_hull.png"), resources.GetTexture("atlas_mod.png"), {}};  // 그리기에 사용할 이미지 자료이며 다음 처리 조건을 판단할 때 읽는다.
  const JsonAsset source(resources.Resolve("module_animation/index.json"), 1);  // 입력 데이터이며 다음 처리 조건을 판단할 때 읽는다.
  const auto& clips = source.Object(source.Root(), "clips");  // 애니메이션 프레임 묶음 목록.
  for (auto clip_entry = clips.begin(); clip_entry != clips.end(); ++clip_entry)  // 애니메이션 프레임 묶음 항목.
  {
    const auto module_id = clip_entry.name();  // 모듈 식별자.
    const auto& definition = *clip_entry;   // 설정 데이터.
    const auto sheet_file = source.String(definition, "sheet");  // 프레임 이미지 모음 파일이며 다음 처리 조건을 판단할 때 읽는다.
    if (sheet_file.empty() || std::filesystem::path(sheet_file).filename().string() != sheet_file ||
        std::filesystem::path(sheet_file).extension() != ".png")
      source.Fail("invalid sheet filename for " + module_id);

    const auto& size = source.Object(definition, "frame_size_px");  // 크기.
    const auto& foot = source.Object(definition, "footprint_px");  // 발 좌표.
    ModuleAnimation clip{};                 // 애니메이션 프레임 묶음이며 다음 처리 조건을 판단할 때 읽는다.
    clip.frame_size = {source.Integer(size, "width"), source.Integer(size, "height")};
    clip.columns = source.Integer(definition, "columns");
    clip.frame_count = source.Integer(definition, "frame_count");
    clip.fps = source.Integer(definition, "fps");
    clip.footprint = {{source.Integer(foot, "x"), source.Integer(foot, "y")},
                      {source.Integer(foot, "width"), source.Integer(foot, "height")}};
    if (clip.frame_size.x <= 0 || clip.frame_size.y <= 0 || clip.columns <= 0 ||
        clip.frame_count <= 0 || clip.fps <= 0 || clip.footprint.size.x <= 0 ||
        clip.footprint.size.y <= 0 ||
        !sf::IntRect({}, clip.frame_size).contains(clip.footprint.position) ||
        !sf::IntRect({}, clip.frame_size).contains(clip.footprint.position + clip.footprint.size - sf::Vector2i(1, 1)))
      source.Fail("invalid module animation: " + module_id);
    clip.sheet = &resources.GetTexture("module_animation/" + sheet_file);
    const auto sheet = sf::Vector2i(clip.sheet->getSize());  // 프레임 이미지 모음이며 다음 처리 조건을 판단할 때 읽는다.
    if (clip.columns > sheet.x / clip.frame_size.x ||
        (clip.frame_count - 1) / clip.columns >= sheet.y / clip.frame_size.y ||
        !art.animations.emplace(module_id, clip).second)
      source.Fail("invalid module animation sheet: " + module_id);
  }
  if (art.animations.empty()) source.Fail("clips is empty");
  for (const auto& module : ModuleCatalog())  // 모듈이며 다음 처리 조건을 판단할 때 읽는다.
    if (module.sprite.size.x == 0 && art.animations.count(module.id) == 0)
      source.Fail("missing animation for " + module.id);
  return art;
}

sf::Vector2f FortressStart(const WorldMap& world, sf::Vector2i size)  // 배치 가능한 시작점에서 성채 원점 계산.
{
  return TileGrid::TileToWorld(world.Spawn().ground_cell + sf::Vector2i(1, -size.y));
}
}  // namespace

PlayScene::PlayScene(framework::Game& game, std::uint32_t seed, sf::Vector2f view_size)  // 시드로 월드와 시작 성채를 구성하고 조작 키와 화면을 준비한다.
    : game_(game), view_size_(view_size),
      camera_(sf::FloatRect({0.f, 0.f}, view_size)),
      fractional_zoom_for_tests_(view_size == sf::Vector2f(800.f, 600.f)),
      world_(seed, FortressMap::Haejin().Size()),
      minimap_font_(game.GetResources().GetFont("tuffy.ttf")),
      korean_font_(fractional_zoom_for_tests_ ? std::nullopt : LoadKoreanHudFont()),
      hud_font_(korean_font_ ? *korean_font_ : minimap_font_),
      korean_hud_(korean_font_.has_value()),
      fortress_art_(LoadFortressArt(game.GetResources())),
      terrain_atlas_(game.GetResources().GetTexture("atlas_terrain.png")),
      fortress_(FortressStart(world_, FortressMap::Haejin().Size()), 240.f, GetFuelMode(), FortressMap::Haejin(),
                Fortress::Drive::Quadruped),
      drive_hud_(hud_font_, "", kDriveHudTextSize),
      operations_hud_(hud_font_, "", 16)
{
  world_.EnableFirstGate();
  auto& clock = GameManager::getInsetance();
  clock.day = 1;
  clock.minute = 360;
  fortress_.EnableOperations();
  const auto& catalog = ModuleCatalog();    // 모듈 목록.
  selected_module_ = static_cast<std::size_t>(&ModuleById("dozer_plow") - catalog.data());
  spdlog::info(u8"A/D \uc774\ub3d9 | E \uc815\ubc15 | C \ubcf4\uae09 | F \ucd94\uc801 | G \uad6c\ub3d9 | V \uc131\uc7a5 | B \uac74\uc124 | H \uc120\uccb4 | N \ubc1c\ud310 | Tab \ubaa8\ub4c8 | T \uc138\uc728 | P \ubc30\uc804 | L \ubc30\uae09");
  const auto& start = world_.Spawn();       // 시작 위치.
  operations_hud_.setPosition({28.f, 26.f});
  UpdateDriveHud();
  FollowFortress();

  auto& input = game_.GetInput();           // 조작 입력.
  using Key = sf::Keyboard::Scancode;       // 키 배열과 독립적으로 물리 키 위치를 나타내는 SFML 타입이다.
  input.Bind("map_left", Key::Left);
  input.Bind("map_right", Key::Right);
  input.Bind("map_up", Key::Up);
  input.Bind("map_down", Key::Down);
  input.Bind("map_faster", Key::Equal);
  input.Bind("map_slower", Key::Hyphen);
  input.Bind("drive_left", Key::A);
  input.Bind("drive_right", Key::D);
  input.Bind("toggle_anchor", Key::E);
  input.Bind("collect_supplies", Key::C);
  input.Bind("follow_fortress", Key::F);

  spdlog::info("World seed {}, spawn ({}, {}), nearby scrap {}, fuel {}{}",
               seed, start.ground_cell.x, start.ground_cell.y, start.scrap,
               start.fuel, start.prepared ? " (prepared start area)" : "");
}

void PlayScene::OnEvent(const sf::Event& event)  // 게임 창의 이벤트·갱신·렌더링 루프 실행이 창 이벤트마다 호출한다. 건설 클릭, 성장 화면, 확대 키를 처리한다.
{
  const auto* key = event.getIf<sf::Event::KeyPressed>();  // 키이며 디버그 키 처리에 전달한다.
  if (key && key->scancode == sf::Keyboard::Scancode::Escape)
    game_.ChangeScene(std::make_unique<MenuScene>(game_));

  if (key && key->scancode == sf::Keyboard::Scancode::V)
  {
    showing_growth_ = !showing_growth_;
    return;
  }
  if (showing_growth_)
  {
    const auto count = FortressMap::Examples().size();  // 개수.
    if (key && key->scancode == sf::Keyboard::Scancode::Enter)
      growth_detail_ = !growth_detail_;
    if (key && key->scancode == sf::Keyboard::Scancode::Right)
      growth_index_ = (growth_index_ + 1) % count;
    if (key && key->scancode == sf::Keyboard::Scancode::Left)
      growth_index_ = (growth_index_ + count - 1) % count;
    return;
  }
  if (event.is<sf::Event::MouseLeft>()) pointer_pixel_.reset();
  if (const auto* move = event.getIf<sf::Event::MouseMoved>()) pointer_pixel_ = move->position;  // 이동 입력.
  if (const auto* click = event.getIf<sf::Event::MouseButtonPressed>()) pointer_pixel_ = click->position;  // 마우스 클릭.
  if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) pointer_pixel_ = wheel->position;  // 바퀴 구동.


  if (key)
  {
    using Key = sf::Keyboard::Scancode;     // 키 배열과 독립적으로 물리 키 위치를 나타내는 SFML 타입이다.
    switch (key->scancode)
    {
      case Key::B:
        building_ = !building_;
        platform_start_.reset();
        build_message_ = {};
        break;
      case Key::H:
        if (building_)
        {
          editing_hull_ = !editing_hull_;
          placing_platform_ = false;
          platform_start_.reset();
          build_message_ = {};
        }
        break;
      case Key::N:
        if (building_)
        {
          placing_platform_ = !placing_platform_;
          platform_start_.reset();
          build_message_ = {};
        }
        break;
      case Key::Tab:
      {
        const auto& catalog = ModuleCatalog();  // 모듈 목록.
        const auto current = selected_module_;  // 현재.
        do
        {
          selected_module_ = (selected_module_ + 1) % catalog.size();
        } while (selected_module_ != current && !catalog[selected_module_].buildable);
        break;
      }
      case Key::G: fortress_.ToggleDrive(); break;
      case Key::O: showing_operations_ = !showing_operations_; UpdateOperationsHud(); break;
      case Key::T: fortress_.Systems().CycleTax(); break;
      case Key::P: fortress_.Systems().TogglePriority(); break;
      case Key::L: fortress_.Systems().EnactRationing(); break;
      default: break;
    }
  }

  if (building_)
  {
    if (event.is<sf::Event::MouseMoved>()) build_message_ = {};
    if (const auto* click = event.getIf<sf::Event::MouseButtonPressed>())  // 마우스 클릭이며 클릭 좌표 변환에 전달한다.
    {
      build_cell_ = BuildCell(click->position);
      if (!build_cell_) return;
      if (placing_platform_)
      {
        if (click->button == sf::Mouse::Button::Right)
        {
          platform_start_.reset();
          build_message_ = {};
        }
        if (click->button == sf::Mouse::Button::Left)
        {
          if (!platform_start_)
            platform_start_ = build_cell_;
          else
          {
            build_message_ = fortress_.Builder().BuildPlatform(fortress_, *platform_start_, *build_cell_);
            if (build_message_ == "Platform built") platform_start_.reset();
          }
        }
        return;
      }
      if (click->button == sf::Mouse::Button::Left)
        build_message_ = editing_hull_ ? fortress_.Builder().EditHull(fortress_, *build_cell_, true)
                                       : fortress_.Builder().Build(fortress_, ModuleCatalog()[selected_module_], *build_cell_);
      if (click->button == sf::Mouse::Button::Right)
        build_message_ = editing_hull_ ? fortress_.Builder().EditHull(fortress_, *build_cell_, false)
                                       : fortress_.Builder().RemoveModule(fortress_, *build_cell_);
    }
  }
  const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>();  // 바퀴 구동이며 다음 처리 조건을 판단할 때 읽는다.
  if (wheel && wheel->wheel == sf::Mouse::Wheel::Vertical)
  {
    if (fractional_zoom_for_tests_)
      camera_zoom_ = std::clamp(camera_zoom_ * std::pow(1.2f, wheel->delta), 0.625f, 2.5f);
    else if (wheel->delta != 0.f)
      camera_zoom_ = std::clamp(camera_zoom_ * (wheel->delta > 0.f ? 2.f : 0.5f), 0.5f, 2.f);
    camera_.SetSize(view_size_ / camera_zoom_);
    SetCameraCenter(camera_center_);
  }
}

std::optional<sf::Vector2i> PlayScene::BuildCell(sf::Vector2i pixel) const  // 클릭을 창 픽셀, UI, 월드, 성채 로컬 좌표 순서로 변환한다.
                                                                            // 성채 자세의 역변환을 적용해 기울어진 상태에서도 화면에 보이는 위치를 선택한다.
                                                                            // 입력 처리의 클릭과 프레임 갱신의 미리보기가 같은 좌표 변환을 사용한다.
{
  const auto ui = framework::UICamera::MapPixel(game_.Window(), view_size_, pixel, !fractional_zoom_for_tests_);  // 화면 표시 좌표이며 다음 처리 조건을 판단할 때 읽는다.
  if (!ui || MiniMapContains(view_size_, *ui))
    return std::nullopt;
  const float drive_hud_height =            // 주행 입력 화면 안내 높이.
      hud_font_.getLineSpacing(kDriveHudTextSize) * kDriveHudMaxLines + kDriveHudBottomMargin;
  const sf::FloatRect drive_hud_area({0.f, view_size_.y - drive_hud_height},  // 주행 입력 화면 안내 판정 영역이며 다음 처리 조건을 판단할 때 읽는다.
                                   {view_size_.x, drive_hud_height});
  if (drive_hud_area.contains(*ui)) return std::nullopt;
  if (showing_operations_ && OperationsPanelBounds().contains(*ui)) return std::nullopt;
  const auto world = camera_center_ + (*ui - view_size_ / 2.f) / camera_zoom_;  // 창 클릭을 UI 좌표로 변환한 뒤 이 월드 좌표를 성채 자세의 역변환에 넘긴다.
  return TileGrid::WorldToTile(fortress_.LocalPose().getInverse().transformPoint(world));
}

void PlayScene::Update(float delta_seconds)  // 성채 이동과 운영을 갱신한 뒤 카메라를 이동하고 변경된 좌표로 건설 미리보기를 구한다.
                                             // 게임 창의 이벤트·갱신·렌더링 루프 실행이 이벤트를 전달한 뒤 매 프레임 호출한다.
{
  fortress_art_.animation_time = std::fmod(fortress_art_.animation_time + std::max(0.f, delta_seconds), 60.f);
  if (showing_growth_) return;
  const auto& input = game_.GetInput();     // 조작 입력이며 다음 처리 조건을 판단할 때 읽는다.
  const auto previous_mode = fortress_.Mode();  // 직전 현재 모드이며 다음 처리 조건을 판단할 때 읽는다.
  const float drive = static_cast<float>(input.Held("drive_right")) -  // 왼쪽과 오른쪽 입력을 합친 값으로 프레임 갱신에 진행 방향을 넘긴다.
                      static_cast<float>(input.Held("drive_left"));
  if (input.Pressed("toggle_anchor")) fortress_.ToggleAnchor();
  const auto previous_position = fortress_.Position();  // 직전 위치이며 다음 처리 조건을 판단할 때 읽는다.
  fortress_.Update(world_, drive, delta_seconds);
  fortress_.AdvanceOperations(delta_seconds, &world_);
  if (input.Pressed("collect_supplies")) fortress_.CollectSupplies(world_);
  if (fortress_.Mode() != previous_mode)
    spdlog::info("Fortress: {}", fortress_.Status());

  const int speed_change = static_cast<int>(input.Pressed("map_faster")) -  // 프레임 갱신에서 반대 방향의 속도 변경 입력을 합쳐 camera_speed_의 변화량을 구한다.
                           static_cast<int>(input.Pressed("map_slower"));
  if (speed_change != 0)
  {
    camera_speed_ =
        std::clamp(camera_speed_ + speed_change * 80.f, 80.f, 1920.f);
    spdlog::info("Map camera speed: {} px/s", camera_speed_);
  }

  sf::Vector2f direction{static_cast<float>(input.Held("map_right")) -  // 네 방향 키를 합친 가로·세로 카메라 이동 입력.
                             static_cast<float>(input.Held("map_left")),
                         static_cast<float>(input.Held("map_down")) -
                             static_cast<float>(input.Held("map_up"))};
  if (direction != sf::Vector2f())
  {
    follow_fortress_ = false;
    SetCameraCenter(camera_center_ +
                    direction.normalized() * camera_speed_ * delta_seconds);
  }
  else if (input.Pressed("follow_fortress"))
  {
    follow_fortress_ = true;
    FollowFortress();
  }
  else if (follow_fortress_ && fortress_.Position() != previous_position)
  {
    FollowFortress();
  }

  UpdateOperationsHud();
  build_cell_ = building_ && pointer_pixel_ ? BuildCell(*pointer_pixel_) : std::nullopt;
  UpdateDriveHud();
}

void PlayScene::FollowFortress()            // 생성자에서 처음 카메라를 배치하고 프레임 갱신에서 추적이 필요할 때 호출한다.
{
  constexpr float kLookUp = 3.5f * TileGrid::kTileSize;  // 성채 지붕 위를 더 보여주기 위해 추적 중심을 올리는 높이.
  const float offset = fractional_zoom_for_tests_ ? 0.f : kLookUp;  // 기준점에서 떨어진 거리.
  SetCameraCenter(fortress_.Position() + fortress_.Size() / 2.f - sf::Vector2f(0.f, offset));
}

void PlayScene::SetCameraCenter(sf::Vector2f center)  // 현재 확대율로 보이는 영역을 계산해 카메라 높이를 제한하고 주변 청크를 갱신한다.
                                                      // 카메라를 성채에 맞춰 이동, 수동 카메라 이동, 휠 확대가 공통으로 호출한다.
{
  constexpr float kWorldHeight =            // 게임 지형 높이.
      WorldGenerator::kWorldRows * TileGrid::kTileSize;
  const auto view_size = view_size_ / camera_zoom_;  // 카메라가 보는 영역 크기.
  const auto half_view = view_size / 2.f;   // 절반 크기 카메라가 보는 영역.
  const float fortress_bottom = fortress_.Position().y + fortress_.Size().y;  // 성채 아래쪽 좌표.
  constexpr float kRoofConstructionMargin = 2.f * TileGrid::kTileSize;  // 지붕 건설 여유 거리.
  const float roof_construction_top = fortress_bottom - fortress_.Size().y - kRoofConstructionMargin;  // 지붕 건설 위쪽 좌표.
  const float top_limit = fractional_zoom_for_tests_ ? half_view.y  // 위쪽 좌표 한계.
      : std::min(fortress_bottom - half_view.y, roof_construction_top + half_view.y);
  const float bottom_limit = kWorldHeight - half_view.y;  // 아래쪽 좌표 한계.
  camera_center_ = {
      center.x, std::clamp(center.y, std::min(top_limit, bottom_limit), bottom_limit)};
  world_.UpdateVisible(camera_center_, view_size);
  camera_.Follow(camera_center_);
}

void PlayScene::UpdateDriveHud()            // 생성자와 프레임 갱신이 주행·건설 안내를 화면 아래에 맞춰 배치할 때 호출한다.
{
  std::string text;                         // 출력할 글자이며 다음 처리 조건을 판단할 때 읽는다.
  if (building_ && placing_platform_)
  {
    const auto issue = platform_start_ && build_cell_  // 작업을 막는 이유.
        ? fortress_.Builder().PlatformIssue(fortress_, *platform_start_, *build_cell_) : std::string_view{};
    text = platform_start_
        ? u8"발판: 같은 줄의 끝점 클릭 / 우클릭 취소"
        : u8"발판: 원하는 시작점 클릭";
    const auto message = build_message_.empty() ? issue : build_message_;  // 표시할 안내 내용이며 다음 처리 조건을 판단할 때 읽는다.
    if (!message.empty()) text += " | " + std::string(message);
  }
  else if (building_)
  {
    const auto& spec = ModuleCatalog()[selected_module_];  // 모듈 정의이며 다음 처리 조건을 판단할 때 읽는다.
    const auto issue = build_cell_ ? (editing_hull_ ? fortress_.Builder().HullEditIssue(fortress_, *build_cell_, true)  // 작업을 막는 이유.
                                                     : fortress_.Builder().BuildIssue(fortress_, spec, *build_cell_))
                                   : std::string_view{};
    auto message = !build_message_.empty() ? build_message_ : issue;  // 표시할 안내 내용이며 다음 처리 조건을 판단할 때 읽는다.
    if (message == "Not enough construction resources" && korean_hud_)
      message = u8"건설 자원 부족";
    if (message == "Anchor before building" || message == "Anchor before editing hull")
      message = korean_hud_ ? u8"E\ub85c \uc815\ubc15\ud55c \ub4a4 \uc124\uce58" : "Press E to anchor before building";
    else if (message == "Overlaps a module")
      message = korean_hud_ ? u8"\uae30\uc874 \ubaa8\ub4c8\uacfc \uacb9\uce68" : message;
    const auto name = editing_hull_ ? (korean_hud_ ? u8"\uc120\uccb4" : "Hull") : (korean_hud_ ? spec.display_name : spec.name);  // 이름.
    text = spdlog::fmt_lib::format(u8"{} | H \u00b7 N \u00b7 Tab{}{}", name,
                                  message.empty() ? "" : " | ", message);
    if (!editing_hull_)
    {
      text += spdlog::fmt_lib::format(
          korean_hud_ ? u8"\n비용  고철 {}  금속 {}  부품 {}  |  모듈 {:.1f}t  |  좌클릭 설치 · 우클릭 해체"
                      : "\nCost  scrap {}  metal {}  parts {}  |  Module {:.1f}t  |  Left: build · Right: remove",
          spec.cost.scrap, spec.cost.metal, spec.cost.parts, spec.mass);
      if (spec.cost.wood > 0 || spec.cost.fiber > 0 || spec.cost.glass > 0)
        text += spdlog::fmt_lib::format(
            korean_hud_ ? u8"\n추가 비용  목재 {}  섬유 {}  유리 {}" : "\nExtra cost  wood {}  fiber {}  glass {}",
            spec.cost.wood, spec.cost.fiber, spec.cost.glass);
      if (build_cell_)
      {
        const auto installed = fortress_.ModuleStatusAt(*build_cell_);  // 설치된이며 다음 처리 조건을 판단할 때 읽는다.
        if (!installed.empty()) text += "\n" + installed;
      }
    }
  }
  else
  {
    text = spdlog::fmt_lib::format(
        korean_hud_ ? u8"연료 {:.1f}  |  고철 {}  |  {}  |  B 건설 · O 운영" : "Fuel {:.1f}  |  Scrap {}  |  {}  |  B Build · O Operations",
        fortress_.Fuel(), fortress_.Scrap(), fortress_.Status());
  }
  if (fortress_.Builder().BuildSeconds() > 0.f)
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"\n건설 {:.1f}초 남음" : "\nConstruction: {:.1f}s remaining",
        fortress_.Builder().BuildSeconds());
  const auto label = FromUtf8(text);        // 화면 문구이며 다음 처리 조건을 판단할 때 읽는다.
  if (drive_hud_.getString() != label)
  {
    drive_hud_.setString(label);
    const auto bounds = drive_hud_.getLocalBounds();  // 영역 경계.
    drive_hud_.setPosition({16.f, view_size_.y - kDriveHudBottomMargin - bounds.position.y - bounds.size.y});
  }
}

sf::FloatRect PlayScene::OperationsPanelBounds() const  // 화면 그리기는 패널 배경을 배치하고 클릭 좌표 변환은 같은 영역의 클릭을 거른다.
{
  const auto bounds = operations_hud_.getGlobalBounds();  // 영역 경계이며 호출 결과를 만드는 데 쓴다.
  const sf::Vector2f padding{12.f, 10.f};   // 여백이며 호출 결과를 만드는 데 쓴다.
  return {bounds.position - padding, bounds.size + padding * 2.f};
}

void PlayScene::UpdateOperationsHud()       // 프레임 갱신과 O 키 처리에서 운영 패널의 현재 수치를 갱신한다.
{
  if (!showing_operations_) return;

  const auto& clock = GameManager::getInsetance();

  const auto& systems = fortress_.Systems();  // 성채 운영 정보이며 다음 처리 조건을 판단할 때 읽는다.
  std::string text = spdlog::fmt_lib::format(  // 출력할 글자.
      korean_hud_ ? u8"성채 운영  ·  O 닫기\n{}일 {:02}:{:02}  |  시민 {}명  |  총중량 {:.1f}t\n"
                  : "Fortress operations  ·  O Close\nDay {} {:02}:{:02}  |  {} residents  |  {:.1f}t\n",
      clock.day, clock.minute / 60, clock.minute % 60,
      FortressSystems::kResidents, fortress_.Mass());
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"전력 {}/{}  |  인력 {}/{}\n정지  전력 부족 {}  ·  인력 부족 {}\n\n"
                  : "Power {}/{}  |  Crew {}/{}\nOffline  power {}  ·  crew {}\n\n",
      systems.operations.power_supply, systems.operations.power_demand, systems.operations.crew_demand, FortressSystems::kWorkers,
      systems.operations.inactive_power, systems.operations.inactive_crew);
  const auto append_stock = [&](const char* korean, const char* english,
                                float amount, float capacity) {
    text += spdlog::fmt_lib::format("{}  {:.1f}/{:.0f}\n",
        korean_hud_ ? korean : english, amount, capacity);
  };
  const float fuel_capacity = fortress_.SupplyCapacity(true);
  const float cargo_capacity = fortress_.SupplyCapacity();
  append_stock(u8"연료", "Fuel", systems.supplyStock_.fuel, fuel_capacity);
  append_stock(u8"식량", "Food", systems.supplyStock_.food, cargo_capacity);
  append_stock(u8"물", "Water", systems.supplyStock_.water, cargo_capacity);
  append_stock(u8"고철", "Scrap", systems.supplyStock_.scrap, cargo_capacity);
  append_stock(u8"금속", "Metal", systems.supplyStock_.metal, cargo_capacity);
  append_stock(u8"부품", "Parts", systems.supplyStock_.parts, cargo_capacity);
  append_stock(u8"포탄", "Shells", systems.supplyStock_.shells, cargo_capacity);
  append_stock(u8"목재", "Wood", systems.supplyStock_.wood, cargo_capacity);
  append_stock(u8"약품", "Medicine", systems.supplyStock_.medicine, cargo_capacity);
  append_stock(u8"섬유", "Fiber", systems.supplyStock_.fiber, cargo_capacity);
  append_stock(u8"유리", "Glass", systems.supplyStock_.glass, cargo_capacity);

  constexpr const char* kKoreanTax[]{u8"낮음", u8"보통", u8"높음"};  // 한국어 문구 세율.
  constexpr const char* kEnglishTax[]{"Low", "Normal", "High"};  // 영어 문구 세율.
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"화폐  {:.1f}\n\nT 세율 {}  |  P 배전 {}  |  L 배급 {}\n\n"
                  : "Cash  {:.1f}\n\nT Tax {}  |  P Priority {}  |  L Rations {}\n\n",
      systems.supplyStock_.money, korean_hud_ ? kKoreanTax[systems.tax] : kEnglishTax[systems.tax],
      systems.food_first ? (korean_hud_ ? u8"생활 우선" : "Services") : (korean_hud_ ? u8"기타 우선" : "Other"),
      systems.rationing ? (korean_hud_ ? u8"절약" : "Reduced") : (korean_hud_ ? u8"일반" : "Normal"));
  if (clock.day > 1)
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"최근 06:00 정산  |  만족도 {}\n식량 {:.0f}%  ·  물 {:.0f}%\n세금 {:.1f}  ·  유지비 {:.1f}  ·  순수익 {:+.1f}"
                    : "Last 06:00 settlement  |  Satisfaction {}\nFood {:.0f}%  ·  Water {:.0f}%\nTax {:.1f}  ·  Upkeep {:.1f}  ·  Net {:+.1f}",
        systems.operations.satisfaction, systems.operations.last_food * 100.f, systems.operations.last_water * 100.f,
        systems.operations.last_tax, systems.operations.last_upkeep, systems.operations.last_balance);
  else
    text += korean_hud_ ? u8"다음 정산  ·  2일차 06:00" : "Next settlement  ·  Day 2 at 06:00";
  const auto label = FromUtf8(text);        // 화면 문구이며 다음 처리 조건을 판단할 때 읽는다.
  if (operations_hud_.getString() != label) operations_hud_.setString(label);
}

void PlayScene::DrawGrowth(sf::RenderTarget& target) const  // 선택한 예시가 속한 묶음을 한 기준선에 그리거나, 선택한 예시만 확대한다.
                                                            // 화면 그리기는 성장 화면 모드에서 이 함수를 호출한다.
{
  framework::UICamera::Apply(target, view_size_, !fractional_zoom_for_tests_);
  sf::RectangleShape background(view_size_);  // 배경.
  background.setFillColor(sf::Color(24, 27, 35));
  target.draw(background);

  const auto& examples = FortressMap::Examples();  // 예시 배치 목록.
  if (!growth_detail_)
  {
    constexpr std::size_t kExamplesPerPage = 8;  // 예시 배치 목록 당 한 페이지.
    const std::size_t first = growth_index_ / kExamplesPerPage * kExamplesPerPage;  // 첫 번째.
    const std::size_t last = std::min(first + kExamplesPerPage, examples.size());  // 마지막.
    float total = 0.f;                      // 합계.
    float tallest = 0.f;                    // 가장 높은 배치의 높이.
    for (std::size_t index = first; index < last; ++index)  // 목록 인덱스.
    {
      const auto size = examples[index].VisualBounds().size;  // 크기.
      total += size.x;
      tallest = std::max(tallest, size.y);
    }
    const float gap = 8.f;                  // 간격.
    const float horizontal_scale = (view_size_.x - 48.f - gap * (last - first - 1)) / total;  // 가로 크기 배율.
    float column = 24.f;                    // 타일 열.
    const float baseline = view_size_.y * 0.72f;  // 기준 상태.
    const float scale = std::min(horizontal_scale, (baseline - 105.f) / tallest);  // 크기 배율.
    for (std::size_t index = first; index < last; ++index)  // 목록 인덱스.
    {
      const auto& example = examples[index];  // 예시 배치.
      const auto bounds = example.VisualBounds();  // 영역 경계.
      sf::Transform pose;                   // 위치와 회전 변환.
      pose.translate({column, baseline});
      pose.scale({scale, scale});
      pose.translate({-bounds.position.x, -bounds.position.y - bounds.size.y});
      example.Draw(target, sf::RenderStates(pose), fortress_art_, true);
      sf::Text label(minimap_font_, example.Name().substr(0, 3), 16);  // 화면 문구.
      label.setPosition({column, baseline + 10.f});
      label.setFillColor(index == growth_index_ ? sf::Color(250, 193, 106) : sf::Color::White);
      target.draw(label);
      column += bounds.size.x * scale + gap;
    }
    const auto& selected = examples[growth_index_];  // 선택된.
    sf::Text title(minimap_font_, "Fortress growth", 27);  // 제목.
    title.setPosition({24.f, 24.f});
    target.draw(title);
    sf::Text selected_text(minimap_font_, spdlog::fmt_lib::format(  // 선택된 출력할 글자.
        "{}  |  {} decks  |  {} cells  |  {:.1f} t", selected.Name(), selected.DeckCount(),
        selected.CabinWidth(), selected.ReferenceMass()), 18);
    selected_text.setPosition({24.f, 66.f});
    target.draw(selected_text);
    sf::Text controls(minimap_font_, "Left / Right: select   Enter: detail   V: return", 17);  // 조작 키.
    controls.setPosition({24.f, view_size_.y - 50.f});
    target.draw(controls);
    return;
  }

  const auto& map = FortressMap::Examples()[growth_index_];  // 지도 또는 타일 배치.
  const auto bounds = map.VisualBounds();   // 영역 경계.
  const float scale = std::min({1.f, (view_size_.x - 96.f) / bounds.size.x,  // 크기 배율.
                              (view_size_.y - 175.f) / bounds.size.y});
  sf::Transform pose;                       // 위치와 회전 변환.
  pose.translate({view_size_.x / 2.f, view_size_.y - 85.f});
  pose.scale({scale, scale});
  pose.translate({-bounds.position.x - bounds.size.x / 2.f,
                  -bounds.position.y - bounds.size.y});
  map.Draw(target, sf::RenderStates(pose), fortress_art_, true);

  sf::Text title(minimap_font_, map.Name(), 27);  // 제목.
  title.setPosition({32.f, 24.f});
  target.draw(title);
  sf::Text details(minimap_font_, spdlog::fmt_lib::format(  // 상세 표시 목록.
      "{} decks   {} cells wide   {} modules   {} residents   {:.1f} t",
      map.DeckCount(), map.CabinWidth(), map.Specs().size(), map.Residents(), map.ReferenceMass()), 18);
  details.setPosition({32.f, 63.f});
  target.draw(details);
  sf::Text controls(minimap_font_, "Left / Right: example   Enter: overview   V: return", 17);  // 조작 키.
  controls.setPosition({32.f, view_size_.y - 50.f});
  target.draw(controls);
}

void PlayScene::Draw(sf::RenderTarget& target) const  // 게임 창의 이벤트·갱신·렌더링 루프 실행의 프레임 출력과 내장 검사의 렌더 텍스처 검사에서 호출한다.
{
  if (showing_growth_)
  {
    DrawGrowth(target);
    return;
  }
  camera_.Apply(target);
  if (!fractional_zoom_for_tests_)
  {
    auto view = target.getView();           // 카메라가 보는 영역.
    view.setViewport(framework::FitPixelViewport(view_size_, target.getSize()));
    target.setView(view);
  }
  world_.Draw(target, terrain_atlas_);
  fortress_.Draw(target, fortress_art_);
  if (building_ && build_cell_)
  {
    const auto& spec = ModuleCatalog()[selected_module_];  // 모듈 정의.
    auto origin = *build_cell_;             // 좌표 원점.
    auto ghost_size = editing_hull_ || placing_platform_ ? sf::Vector2i(1, 1) : spec.size;  // 건설 미리보기 도형 크기.
    auto issue = editing_hull_ ? fortress_.Builder().HullEditIssue(fortress_, *build_cell_, true)  // 작업을 막는 이유.
                               : fortress_.Builder().BuildIssue(fortress_, spec, *build_cell_);
    if (placing_platform_)
    {
      issue = {};
      if (platform_start_)
      {
        origin = {std::min(platform_start_->x, build_cell_->x), platform_start_->y};
        ghost_size.x = std::abs(platform_start_->x - build_cell_->x) + 1;
        issue = fortress_.Builder().PlatformIssue(fortress_, *platform_start_, *build_cell_);
      }
    }
    sf::RectangleShape ghost(TileGrid::TileToWorld(ghost_size));  // 건설 미리보기 도형.
    ghost.setPosition(TileGrid::TileToWorld(origin));
    ghost.setFillColor(issue.empty()
                           ? sf::Color(90, 220, 155, 128) : sf::Color(225, 85, 75, 128));
    target.draw(ghost, sf::RenderStates(fortress_.LocalPose()));
  }

  const auto world_view = target.getView();  // 게임 지형 카메라가 보는 영역.
  DrawMiniMap(
      target, world_, world_view, view_size_, minimap_font_,
      fortress_.Position() + fortress_.Size() / 2.f, !fractional_zoom_for_tests_);
  framework::UICamera::Apply(target, view_size_, !fractional_zoom_for_tests_);
  if (showing_operations_)
  {
    const auto bounds = OperationsPanelBounds();  // 영역 경계.
    sf::RectangleShape panel(bounds.size);  // 화면 패널.
    panel.setPosition(bounds.position);
    panel.setFillColor(sf::Color(18, 25, 39, 235));
    target.draw(panel);
    target.draw(operations_hud_);
  }
  target.draw(drive_hud_);
  target.setView(world_view);
}
}  // namespace game
