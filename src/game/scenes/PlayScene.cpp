#include "PlayScene.h"
#include "game/data/JsonAsset.h"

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
constexpr unsigned int kDriveHudTextSize = 17;
constexpr float kDriveHudBottomMargin = 12.f;
constexpr int kDriveHudMaxLines = 5;

std::optional<sf::Font> LoadKoreanHudFont()
{
  sf::Font font;
#if defined(__APPLE__)
    const std::filesystem::path path("/System/Library/Fonts/AppleSDGothicNeo.ttc");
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

sf::String FromUtf8(const std::string& text)
{
  return sf::String::fromUtf8(text.begin(), text.end());
}

bool DebugAvailable()
{
#ifndef NDEBUG
  return true;
#else
  const char* enabled = std::getenv("PROJECT_SUN_DEBUG");
  return enabled && std::string_view(enabled) == "1";
#endif
}

Fortress::FuelMode GetFuelMode()
{
  const char* fixed_fuel = std::getenv("PROJECT_SUN_FIXED_FUEL");
  return fixed_fuel && std::string_view(fixed_fuel) == "1"
             ? Fortress::FuelMode::Fixed
             : Fortress::FuelMode::Consume;
}

FortressArt LoadFortressArt(framework::Resources& resources)
{
  FortressArt art{resources.GetTexture("atlas_hull.png"), resources.GetTexture("atlas_mod.png"), {}};
  const JsonAsset source(resources.Resolve("module_animation/index.json"), 1);
  const auto& clips = source.Object(source.Root(), "clips");
  for (auto clip_entry = clips.begin(); clip_entry != clips.end(); ++clip_entry)
  {
    const auto module_id = clip_entry.name();
    const auto& definition = *clip_entry;
    const auto sheet_file = source.String(definition, "sheet");
    if (sheet_file.empty() || std::filesystem::path(sheet_file).filename().string() != sheet_file ||
        std::filesystem::path(sheet_file).extension() != ".png")
      source.Fail("invalid sheet filename for " + module_id);

    const auto& size = source.Object(definition, "frame_size_px");
    const auto& foot = source.Object(definition, "footprint_px");
    ModuleAnimation clip{};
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
    const auto sheet = sf::Vector2i(clip.sheet->getSize());
    if (clip.columns > sheet.x / clip.frame_size.x ||
        (clip.frame_count - 1) / clip.columns >= sheet.y / clip.frame_size.y ||
        !art.animations.emplace(module_id, clip).second)
      source.Fail("invalid module animation sheet: " + module_id);
  }
  if (art.animations.empty()) source.Fail("clips is empty");
  for (const auto& module : ModuleCatalog())
    if (module.sprite.size.x == 0 && art.animations.count(module.id) == 0)
      source.Fail("missing animation for " + module.id);
  return art;
}

sf::Vector2f FortressStart(const WorldMap& world, sf::Vector2i size)
{
  return TileGrid::TileToWorld(world.Spawn().ground_cell + sf::Vector2i(1, -size.y));
}
}  // namespace

PlayScene::PlayScene(framework::Game& game, std::uint32_t seed, sf::Vector2f view_size)
    : game_(game), view_size_(view_size),
      seed_(seed), camera_(sf::FloatRect({0.f, 0.f}, view_size)),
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
  fortress_.EnableOperations();
  const auto& catalog = ModuleCatalog();
  selected_module_ = static_cast<std::size_t>(&ModuleById("dozer_plow") - catalog.data());
  spdlog::info(u8"A/D \uc774\ub3d9 | E \uc815\ubc15 | C \ubcf4\uae09 | F \ucd94\uc801 | G \uad6c\ub3d9 | V \uc131\uc7a5 | B \uac74\uc124 | H \uc120\uccb4 | N \ubc1c\ud310 | Tab \ubaa8\ub4c8 | T \uc138\uc728 | P \ubc30\uc804 | L \ubc30\uae09");
  if (DebugAvailable()) spdlog::info("F2 opens a separate diagnostics window");
  const auto& start = world_.Spawn();
  operations_hud_.setPosition({28.f, 26.f});
  UpdateDriveHud();
  FollowFortress();

  auto& input = game_.GetInput();
  using Key = sf::Keyboard::Scancode;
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

void PlayScene::OnEvent(const sf::Event& event)
{
  const auto* key = event.getIf<sf::Event::KeyPressed>();
  if (key && key->scancode == sf::Keyboard::Scancode::Escape)
    game_.ChangeScene(std::make_unique<MenuScene>(game_));

  if (key && key->scancode == sf::Keyboard::Scancode::V)
  {
    showing_growth_ = !showing_growth_;
    return;
  }
  if (showing_growth_)
  {
    const auto count = FortressMap::Examples().size();
    if (key && key->scancode == sf::Keyboard::Scancode::Enter)
      growth_detail_ = !growth_detail_;
    if (key && key->scancode == sf::Keyboard::Scancode::Right)
      growth_index_ = (growth_index_ + 1) % count;
    if (key && key->scancode == sf::Keyboard::Scancode::Left)
      growth_index_ = (growth_index_ + count - 1) % count;
    return;
  }
  if (event.is<sf::Event::MouseLeft>()) pointer_pixel_.reset();
  if (const auto* move = event.getIf<sf::Event::MouseMoved>()) pointer_pixel_ = move->position;
  if (const auto* click = event.getIf<sf::Event::MouseButtonPressed>()) pointer_pixel_ = click->position;
  if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) pointer_pixel_ = wheel->position;

  if (key && HandleDebugKey(key->scancode)) return;
  if (debug_window_)
    if (const auto* move = event.getIf<sf::Event::MouseMoved>())
      debug_cell_ = move->position;

  if (key)
  {
    using Key = sf::Keyboard::Scancode;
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
        const auto& catalog = ModuleCatalog();
        const auto current = selected_module_;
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
    if (const auto* click = event.getIf<sf::Event::MouseButtonPressed>())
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
            build_message_ = fortress_.BuildPlatform(*platform_start_, *build_cell_);
            if (build_message_ == "Platform built") platform_start_.reset();
          }
        }
        return;
      }
      if (click->button == sf::Mouse::Button::Left)
        build_message_ = editing_hull_ ? fortress_.EditHull(*build_cell_, true)
                                       : fortress_.Build(ModuleCatalog()[selected_module_], *build_cell_);
      if (click->button == sf::Mouse::Button::Right)
        build_message_ = editing_hull_ ? fortress_.EditHull(*build_cell_, false)
                                       : fortress_.RemoveModule(*build_cell_);
    }
  }
  const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>();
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

bool PlayScene::HandleDebugKey(sf::Keyboard::Scancode key)
{
  if (!DebugAvailable()) return false;
  using Key = sf::Keyboard::Scancode;
  if (key == Key::F2)
  {
    if (debug_window_)
      CloseDebugWindow();
    else
    {
      debug_cell_ = sf::Mouse::getPosition(game_.Window());
      constexpr sf::Vector2u panel_size{680, 385};
      debug_window_ = std::make_unique<sf::RenderWindow>(
          sf::VideoMode(panel_size), FromUtf8(u8"project_sun 디버그"),
          sf::Style::Titlebar | sf::Style::Close);
      debug_window_->setKeyRepeatEnabled(false);
      const auto desktop = sf::VideoMode::getDesktopMode().size;
      const auto game_position = game_.Window().getPosition();
      const int beside = game_position.x + static_cast<int>(game_.Window().getSize().x) + 12;
      const int right = std::max(0, static_cast<int>(desktop.x) - static_cast<int>(panel_size.x) - 24);
      debug_window_->setPosition({std::clamp(beside, 0, right), std::max(40, game_position.y)});
    }
    return true;
  }
  if (!debug_window_) return false;
  std::string message;
  switch (key)
  {
    case Key::Num1:
      fortress_.DebugRefill();
      message = "Supplies refilled";
      break;
    case Key::Num2:
      message = fortress_.DebugToggleFixedFuel() ? "Fuel locked at 100" : "Fuel consumption enabled";
      break;
    case Key::Num3:
      message = fortress_.DebugFinishBuild() ? "Construction finished" : "No valid pending build";
      break;
    case Key::Num4:
    {
      const auto cell = debug_cell_ ? BuildCell(*debug_cell_) : std::nullopt;
      message = cell && fortress_.DamageHull(*cell)
          ? spdlog::fmt_lib::format("Hull breached at {}, {}", cell->x, cell->y)
          : "Point at a hull block";
      break;
    }
    case Key::Num5:
      message = spdlog::fmt_lib::format("Repaired {} damaged blocks", fortress_.DebugRepairAll());
      break;
    case Key::Num6:
    {
      const int elapsed = (fortress_.Systems().minute + 1440 - 360) % 1440;
      fortress_.AdvanceOperations((1440 - elapsed) / 6.f, &world_);
      message = "06:00 settlement applied";
      break;
    }
    case Key::Num7:
      debug_frozen_ = !debug_frozen_;
      message = debug_frozen_ ? "Operations paused" : "Operations resumed";
      break;
    case Key::Num8:
      fortress_.AdvanceOperations(1.f, &world_);
      message = "Advanced by six game minutes";
      break;
    case Key::Num9:
      game_.ChangeScene(std::make_unique<PlayScene>(game_, seed_, view_size_));
      return true;
    default: return false;
  }
  debug_message_ = std::move(message);
  return true;
}

std::optional<sf::Vector2i> PlayScene::BuildCell(sf::Vector2i pixel) const
{
  const auto ui = framework::UICamera::MapPixel(game_.Window(), view_size_, pixel, !fractional_zoom_for_tests_);
  if (!ui || MiniMapContains(view_size_, *ui))
    return std::nullopt;
  const float drive_hud_height =
      hud_font_.getLineSpacing(kDriveHudTextSize) * kDriveHudMaxLines + kDriveHudBottomMargin;
  const sf::FloatRect drive_hud_area({0.f, view_size_.y - drive_hud_height},
                                   {view_size_.x, drive_hud_height});
  if (drive_hud_area.contains(*ui)) return std::nullopt;
  if (showing_operations_ && OperationsPanelBounds().contains(*ui)) return std::nullopt;
  const auto world = camera_center_ + (*ui - view_size_ / 2.f) / camera_zoom_;
  return TileGrid::WorldToTile(fortress_.LocalPose().getInverse().transformPoint(world));
}

void PlayScene::Update(float delta_seconds)
{
  fortress_art_.animation_time = std::fmod(fortress_art_.animation_time + std::max(0.f, delta_seconds), 60.f);
  if (showing_growth_) { UpdateDebugWindow(); return; }
  const auto& input = game_.GetInput();
  const auto previous_mode = fortress_.Mode();
  const float drive = static_cast<float>(input.Held("drive_right")) -
                      static_cast<float>(input.Held("drive_left"));
  if (input.Pressed("toggle_anchor")) fortress_.ToggleAnchor();
  const auto previous_position = fortress_.Position();
  fortress_.Update(world_, drive, delta_seconds);
  if (!debug_frozen_) fortress_.AdvanceOperations(delta_seconds, &world_);
  if (input.Pressed("collect_supplies")) fortress_.CollectSupplies(world_);
  if (fortress_.Mode() != previous_mode)
    spdlog::info("Fortress: {}", fortress_.Status());

  const int speed_change = static_cast<int>(input.Pressed("map_faster")) -
                           static_cast<int>(input.Pressed("map_slower"));
  if (speed_change != 0)
  {
    camera_speed_ =
        std::clamp(camera_speed_ + speed_change * 80.f, 80.f, 1920.f);
    spdlog::info("Map camera speed: {} px/s", camera_speed_);
  }

  sf::Vector2f direction{static_cast<float>(input.Held("map_right")) -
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
  UpdateDebugWindow();
}

void PlayScene::FollowFortress()
{
  constexpr float kLookUp = 3.5f * TileGrid::kTileSize;
  const float offset = fractional_zoom_for_tests_ ? 0.f : kLookUp;
  SetCameraCenter(fortress_.Position() + fortress_.Size() / 2.f - sf::Vector2f(0.f, offset));
}

void PlayScene::SetCameraCenter(sf::Vector2f center)
{
  constexpr float kWorldHeight =
      WorldGenerator::kWorldRows * TileGrid::kTileSize;
  const auto view_size = view_size_ / camera_zoom_;
  const auto half_view = view_size / 2.f;
  const float fortress_bottom = fortress_.Position().y + fortress_.Size().y;
  constexpr float kRoofConstructionMargin = 2.f * TileGrid::kTileSize;
  const float roof_construction_top = fortress_bottom - fortress_.Size().y - kRoofConstructionMargin;
  const float top_limit = fractional_zoom_for_tests_ ? half_view.y
      : std::min(fortress_bottom - half_view.y, roof_construction_top + half_view.y);
  const float bottom_limit = kWorldHeight - half_view.y;
  camera_center_ = {
      center.x, std::clamp(center.y, std::min(top_limit, bottom_limit), bottom_limit)};
  world_.UpdateVisible(camera_center_, view_size);
  camera_.Follow(camera_center_);
}

void PlayScene::CloseDebugWindow()
{
  debug_window_.reset();
  debug_frozen_ = false;
}

void PlayScene::UpdateDebugWindow()
{
  if (!debug_window_) return;
  while (const auto event = debug_window_->pollEvent())
  {
    if (event->is<sf::Event::Closed>())
    {
      CloseDebugWindow();
      return;
    }
    if (const auto* key = event->getIf<sf::Event::KeyPressed>())
    {
      HandleDebugKey(key->scancode);
      if (!debug_window_) return;
    }
  }

  debug_window_->clear(sf::Color(20, 27, 37));
  sf::Text panel(hud_font_, FromUtf8(DiagnosticsText()), 16);
  panel.setPosition({16.f, 12.f});
  panel.setFillColor(sf::Color(230, 235, 241));
  debug_window_->draw(panel);
  debug_window_->display();
}

std::string PlayScene::DiagnosticsText() const
{
  const auto& systems = fortress_.Systems();
  std::string text = korean_hud_
      ? u8"F2 창 닫기  |  1 재고  2 연료 고정  3 건설 완료  4 파손  5 수리\n"
        u8"6 다음 정산  7 운영 정지/재개  8 6분 진행  9 재시작\n\n"
      : "F2 Close  |  1 Refill  2 Fuel lock  3 Finish build  4 Damage  5 Repair\n"
        "6 Settlement  7 Pause/resume  8 Step  9 Restart\n\n";
  text += spdlog::fmt_lib::format(
      "Day {} {:02}:{:02} | {} | {}\n"
      "{:.1f} t | Shake {:.0f} | Power {}/{} | Crew {}/{} | Deck access {}/{}\n"
      "Fuel {:.1f} | Food {:.1f} | Water {:.1f} | Scrap {} | Metal {:.0f} | Parts {:.0f}\n"
      "Shells {:.0f} | Cash {:.1f} | Offline power {} / crew {}\n",
      systems.day, systems.minute / 60, systems.minute % 60, fortress_.Status(),
      debug_frozen_ ? "PAUSED" : "RUNNING", fortress_.Mass(), fortress_.Shake(),
      systems.power_supply, systems.power_demand, systems.crew_demand, FortressSystems::kWorkers, fortress_.ReachableDecks(), fortress_.Decks(),
      fortress_.Fuel(), systems.Stock(Supply::Food), systems.Stock(Supply::Water), fortress_.Scrap(),
      systems.Stock(Supply::Metal), systems.Stock(Supply::Parts), systems.Stock(Supply::Shells), systems.Stock(Supply::Money),
      systems.inactive_power, systems.inactive_crew);
  if (systems.day > 1)
    text += spdlog::fmt_lib::format(
        "06:00 | Food {:.0f}% | Water {:.0f}% | Mood {} | Tax {:.1f} | Upkeep {:.1f} | Net {:+.1f}\n",
        systems.last_food * 100.f, systems.last_water * 100.f, systems.satisfaction, systems.last_tax, systems.last_upkeep, systems.last_balance);
  if (building_)
  {
    const auto& spec = ModuleCatalog()[selected_module_];
    text += spdlog::fmt_lib::format("\nBuild: {} {}x{} | {:.1f} t | Power {:+} | Crew {} | HP {}\n",
                                  spec.name, spec.size.x, spec.size.y, spec.mass, spec.power, spec.crew, spec.hp);
    text += spdlog::fmt_lib::format("Cost {} scrap, {} metal, {} parts\n",
                                  spec.cost.scrap, spec.cost.metal, spec.cost.parts);
    if (fortress_.BuildSeconds() > 0.f)
      text += spdlog::fmt_lib::format("Build {:.1f}s remaining\n", fortress_.BuildSeconds());
    if (build_cell_)
    {
      const auto installed = fortress_.ModuleStatusAt(*build_cell_);
      if (!installed.empty()) text += installed + '\n';
    }
  }
  if (!debug_message_.empty()) text += "\n" + debug_message_;
  return text;
}

void PlayScene::UpdateDriveHud()
{
  std::string text;
  if (building_ && placing_platform_)
  {
    const auto issue = platform_start_ && build_cell_
        ? fortress_.PlatformIssue(*platform_start_, *build_cell_) : std::string_view{};
    text = platform_start_
        ? u8"발판: 같은 줄의 끝점 클릭 / 우클릭 취소"
        : u8"발판: 원하는 시작점 클릭";
    const auto message = build_message_.empty() ? issue : build_message_;
    if (!message.empty()) text += " | " + std::string(message);
  }
  else if (building_)
  {
    const auto& spec = ModuleCatalog()[selected_module_];
    const auto issue = build_cell_ ? (editing_hull_ ? fortress_.HullEditIssue(*build_cell_, true)
                                                     : fortress_.BuildIssue(spec, *build_cell_))
                                   : std::string_view{};
    auto message = !build_message_.empty() ? build_message_ : issue;
    if (message == "Not enough construction resources" && korean_hud_)
      message = u8"건설 자원 부족";
    if (message == "Anchor before building" || message == "Anchor before editing hull")
      message = korean_hud_ ? u8"E\ub85c \uc815\ubc15\ud55c \ub4a4 \uc124\uce58" : "Press E to anchor before building";
    else if (message == "Overlaps a module")
      message = korean_hud_ ? u8"\uae30\uc874 \ubaa8\ub4c8\uacfc \uacb9\uce68" : message;
    const auto name = editing_hull_ ? (korean_hud_ ? u8"\uc120\uccb4" : "Hull") : (korean_hud_ ? spec.display_name : spec.name);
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
        const auto installed = fortress_.ModuleStatusAt(*build_cell_);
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
  if (fortress_.BuildSeconds() > 0.f)
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"\n건설 {:.1f}초 남음" : "\nConstruction: {:.1f}s remaining",
        fortress_.BuildSeconds());
  const auto label = FromUtf8(text);
  if (drive_hud_.getString() != label)
  {
    drive_hud_.setString(label);
    const auto bounds = drive_hud_.getLocalBounds();
    drive_hud_.setPosition({16.f, view_size_.y - kDriveHudBottomMargin - bounds.position.y - bounds.size.y});
  }
}

sf::FloatRect PlayScene::OperationsPanelBounds() const
{
  const auto bounds = operations_hud_.getGlobalBounds();
  const sf::Vector2f padding{12.f, 10.f};
  return {bounds.position - padding, bounds.size + padding * 2.f};
}

void PlayScene::UpdateOperationsHud()
{
  if (!showing_operations_) return;

  const auto& systems = fortress_.Systems();
  std::string text = spdlog::fmt_lib::format(
      korean_hud_ ? u8"성채 운영  ·  O 닫기\n{}일 {:02}:{:02}  |  시민 {}명  |  총중량 {:.1f}t\n"
                  : "Fortress operations  ·  O Close\nDay {} {:02}:{:02}  |  {} residents  |  {:.1f}t\n",
      systems.day, systems.minute / 60, systems.minute % 60,
      FortressSystems::kResidents, fortress_.Mass());
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"전력 {}/{}  |  인력 {}/{}\n정지  전력 부족 {}  ·  인력 부족 {}\n\n"
                  : "Power {}/{}  |  Crew {}/{}\nOffline  power {}  ·  crew {}\n\n",
      systems.power_supply, systems.power_demand, systems.crew_demand, FortressSystems::kWorkers,
      systems.inactive_power, systems.inactive_crew);
  struct StockLabel { Supply type; const char* korean; const char* english; };
  constexpr StockLabel kStockLabels[]{
      {Supply::Fuel, u8"연료", "Fuel"}, {Supply::Food, u8"식량", "Food"},
      {Supply::Water, u8"물", "Water"}, {Supply::Scrap, u8"고철", "Scrap"},
      {Supply::Metal, u8"금속", "Metal"}, {Supply::Parts, u8"부품", "Parts"},
      {Supply::Shells, u8"포탄", "Shells"}, {Supply::Wood, u8"목재", "Wood"},
      {Supply::Medicine, u8"약품", "Medicine"}, {Supply::Fiber, u8"섬유", "Fiber"},
      {Supply::Glass, u8"유리", "Glass"}};
  for (const auto& stock : kStockLabels)
    text += spdlog::fmt_lib::format("{}  {:.1f}/{:.0f}\n",
        korean_hud_ ? stock.korean : stock.english, systems.Stock(stock.type),
        fortress_.SupplyCapacity(stock.type));

  constexpr const char* kKoreanTax[]{u8"낮음", u8"보통", u8"높음"};
  constexpr const char* kEnglishTax[]{"Low", "Normal", "High"};
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"화폐  {:.1f}\n\nT 세율 {}  |  P 배전 {}  |  L 배급 {}\n\n"
                  : "Cash  {:.1f}\n\nT Tax {}  |  P Priority {}  |  L Rations {}\n\n",
      systems.Stock(Supply::Money), korean_hud_ ? kKoreanTax[systems.tax] : kEnglishTax[systems.tax],
      systems.food_first ? (korean_hud_ ? u8"생활 우선" : "Services") : (korean_hud_ ? u8"기타 우선" : "Other"),
      systems.rationing ? (korean_hud_ ? u8"절약" : "Reduced") : (korean_hud_ ? u8"일반" : "Normal"));
  if (systems.day > 1)
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"최근 06:00 정산  |  만족도 {}\n식량 {:.0f}%  ·  물 {:.0f}%\n세금 {:.1f}  ·  유지비 {:.1f}  ·  순수익 {:+.1f}"
                    : "Last 06:00 settlement  |  Satisfaction {}\nFood {:.0f}%  ·  Water {:.0f}%\nTax {:.1f}  ·  Upkeep {:.1f}  ·  Net {:+.1f}",
        systems.satisfaction, systems.last_food * 100.f, systems.last_water * 100.f,
        systems.last_tax, systems.last_upkeep, systems.last_balance);
  else
    text += korean_hud_ ? u8"다음 정산  ·  2일차 06:00" : "Next settlement  ·  Day 2 at 06:00";
  const auto label = FromUtf8(text);
  if (operations_hud_.getString() != label) operations_hud_.setString(label);
}

void PlayScene::DrawGrowth(sf::RenderTarget& target) const
{
  framework::UICamera::Apply(target, view_size_, !fractional_zoom_for_tests_);
  sf::RectangleShape background(view_size_);
  background.setFillColor(sf::Color(24, 27, 35));
  target.draw(background);

  const auto& examples = FortressMap::Examples();
  if (!growth_detail_)
  {
    constexpr std::size_t kExamplesPerPage = 8;
    const std::size_t first = growth_index_ / kExamplesPerPage * kExamplesPerPage;
    const std::size_t last = std::min(first + kExamplesPerPage, examples.size());
    float total = 0.f;
    float tallest = 0.f;
    for (std::size_t index = first; index < last; ++index)
    {
      const auto size = examples[index].VisualBounds().size;
      total += size.x;
      tallest = std::max(tallest, size.y);
    }
    const float gap = 8.f;
    const float horizontal_scale = (view_size_.x - 48.f - gap * (last - first - 1)) / total;
    float column = 24.f;
    const float baseline = view_size_.y * 0.72f;
    const float scale = std::min(horizontal_scale, (baseline - 105.f) / tallest);
    for (std::size_t index = first; index < last; ++index)
    {
      const auto& example = examples[index];
      const auto bounds = example.VisualBounds();
      sf::Transform pose;
      pose.translate({column, baseline});
      pose.scale({scale, scale});
      pose.translate({-bounds.position.x, -bounds.position.y - bounds.size.y});
      example.Draw(target, sf::RenderStates(pose), fortress_art_, true);
      sf::Text label(minimap_font_, example.Name().substr(0, 3), 16);
      label.setPosition({column, baseline + 10.f});
      label.setFillColor(index == growth_index_ ? sf::Color(250, 193, 106) : sf::Color::White);
      target.draw(label);
      column += bounds.size.x * scale + gap;
    }
    const auto& selected = examples[growth_index_];
    sf::Text title(minimap_font_, "Fortress growth", 27);
    title.setPosition({24.f, 24.f});
    target.draw(title);
    sf::Text selected_text(minimap_font_, spdlog::fmt_lib::format(
        "{}  |  {} decks  |  {} cells  |  {:.1f} t", selected.Name(), selected.DeckCount(),
        selected.CabinWidth(), selected.ReferenceMass()), 18);
    selected_text.setPosition({24.f, 66.f});
    target.draw(selected_text);
    sf::Text controls(minimap_font_, "Left / Right: select   Enter: detail   V: return", 17);
    controls.setPosition({24.f, view_size_.y - 50.f});
    target.draw(controls);
    return;
  }

  const auto& map = FortressMap::Examples()[growth_index_];
  const auto bounds = map.VisualBounds();
  const float scale = std::min({1.f, (view_size_.x - 96.f) / bounds.size.x,
                              (view_size_.y - 175.f) / bounds.size.y});
  sf::Transform pose;
  pose.translate({view_size_.x / 2.f, view_size_.y - 85.f});
  pose.scale({scale, scale});
  pose.translate({-bounds.position.x - bounds.size.x / 2.f,
                  -bounds.position.y - bounds.size.y});
  map.Draw(target, sf::RenderStates(pose), fortress_art_, true);

  sf::Text title(minimap_font_, map.Name(), 27);
  title.setPosition({32.f, 24.f});
  target.draw(title);
  sf::Text details(minimap_font_, spdlog::fmt_lib::format(
      "{} decks   {} cells wide   {} modules   {} residents   {:.1f} t",
      map.DeckCount(), map.CabinWidth(), map.Specs().size(), map.Residents(), map.ReferenceMass()), 18);
  details.setPosition({32.f, 63.f});
  target.draw(details);
  sf::Text controls(minimap_font_, "Left / Right: example   Enter: overview   V: return", 17);
  controls.setPosition({32.f, view_size_.y - 50.f});
  target.draw(controls);
}

void PlayScene::DrawDebugCursor(sf::RenderTarget& target) const
{
  const auto cell = debug_cell_ ? BuildCell(*debug_cell_) : std::nullopt;
  if (cell)
  {
    const auto point = fortress_.LocalPose().transformPoint(
        TileGrid::TileToWorld(*cell) + sf::Vector2f(16.f, 16.f));
    const auto view_point = view_size_ / 2.f + (point - camera_center_) * camera_zoom_;
    sf::RectangleShape cursor({32.f * camera_zoom_, 32.f * camera_zoom_});
    cursor.setOrigin(cursor.getSize() / 2.f);
    cursor.setPosition(view_point);
    cursor.setFillColor(sf::Color::Transparent);
    cursor.setOutlineThickness(1.f);
    cursor.setOutlineColor(sf::Color(255, 184, 92));
    target.draw(cursor);
  }
}

void PlayScene::Draw(sf::RenderTarget& target) const
{
  if (showing_growth_)
  {
    DrawGrowth(target);
    return;
  }
  camera_.Apply(target);
  if (!fractional_zoom_for_tests_)
  {
    auto view = target.getView();
    view.setViewport(framework::FitPixelViewport(view_size_, target.getSize()));
    target.setView(view);
  }
  world_.Draw(target, terrain_atlas_);
  fortress_.Draw(target, fortress_art_);
  if (building_ && build_cell_)
  {
    const auto& spec = ModuleCatalog()[selected_module_];
    auto origin = *build_cell_;
    auto ghost_size = editing_hull_ || placing_platform_ ? sf::Vector2i(1, 1) : spec.size;
    auto issue = editing_hull_ ? fortress_.HullEditIssue(*build_cell_, true)
                               : fortress_.BuildIssue(spec, *build_cell_);
    if (placing_platform_)
    {
      issue = {};
      if (platform_start_)
      {
        origin = {std::min(platform_start_->x, build_cell_->x), platform_start_->y};
        ghost_size.x = std::abs(platform_start_->x - build_cell_->x) + 1;
        issue = fortress_.PlatformIssue(*platform_start_, *build_cell_);
      }
    }
    sf::RectangleShape ghost(TileGrid::TileToWorld(ghost_size));
    ghost.setPosition(TileGrid::TileToWorld(origin));
    ghost.setFillColor(issue.empty()
                           ? sf::Color(90, 220, 155, 128) : sf::Color(225, 85, 75, 128));
    target.draw(ghost, sf::RenderStates(fortress_.LocalPose()));
  }

  const auto world_view = target.getView();
  DrawMiniMap(
      target, world_, world_view, view_size_, minimap_font_,
      fortress_.Position() + fortress_.Size() / 2.f, !fractional_zoom_for_tests_);
  framework::UICamera::Apply(target, view_size_, !fractional_zoom_for_tests_);
  if (showing_operations_)
  {
    const auto bounds = OperationsPanelBounds();
    sf::RectangleShape panel(bounds.size);
    panel.setPosition(bounds.position);
    panel.setFillColor(sf::Color(18, 25, 39, 235));
    target.draw(panel);
    target.draw(operations_hud_);
  }
  target.draw(drive_hud_);
  if (debug_window_) DrawDebugCursor(target);
  target.setView(world_view);
}
}  // namespace game
