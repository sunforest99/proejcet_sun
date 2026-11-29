#include "PlayScene.h"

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


Fortress::FuelMode GetFuelMode()
{
  const char* fixed_fuel = std::getenv("PROJECT_SUN_FIXED_FUEL");
  return fixed_fuel && std::string_view(fixed_fuel) == "1"
             ? Fortress::FuelMode::Fixed
             : Fortress::FuelMode::Consume;
}

sf::Vector2f FortressStart(const WorldMap& world, sf::Vector2i size)
{
  return TileGrid::TileToWorld(world.Spawn().ground_cell + sf::Vector2i(1, -size.y));
}
}  // namespace

PlayScene::PlayScene(framework::Game& game, std::uint32_t seed)
    : game_(game),
      world_(seed, FortressMap::Haejin().Size()),
      minimap_font_(game.GetResources().GetFont("tuffy.ttf")),
      fortress_(FortressStart(world_, FortressMap::Haejin().Size()), 120.f, GetFuelMode(), FortressMap::Haejin(),
                Fortress::Drive::Quadruped),
      drive_hud_(minimap_font_, "", 17)
{
  const auto& start = world_.Spawn();
  drive_hud_.setPosition({16.f, 12.f});
  UpdateDriveHud();
  SetCameraCenter(fortress_.Position() + fortress_.Size() / 2.f);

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

  const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>();
  if (wheel && wheel->wheel == sf::Mouse::Wheel::Vertical)
  {
    // At minimum zoom the visible area still fits inside the minimap.
    camera_zoom_ =
        std::clamp(camera_zoom_ * std::pow(1.2f, wheel->delta), 0.625f, 2.5f);
    camera_.SetSize(kViewSize / camera_zoom_);
    SetCameraCenter(camera_center_);
  }
}

void PlayScene::Update(float delta_seconds)
{
  const auto& input = game_.GetInput();
  const auto previous_mode = fortress_.Mode();
  const float drive = static_cast<float>(input.Held("drive_right")) -
                      static_cast<float>(input.Held("drive_left"));
  if (input.Pressed("toggle_anchor")) fortress_.ToggleAnchor();
  const auto previous_position = fortress_.Position();
  fortress_.Update(world_, drive, delta_seconds);
  if (input.Pressed("collect_supplies")) fortress_.CollectSupplies(world_);
  UpdateDriveHud();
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
    SetCameraCenter(fortress_.Position() + fortress_.Size() / 2.f);
  }
  else if (follow_fortress_ && fortress_.Position() != previous_position)
  {
    SetCameraCenter(fortress_.Position() + fortress_.Size() / 2.f);
  }
}

void PlayScene::SetCameraCenter(sf::Vector2f center)
{
  constexpr float kWorldHeight =
      WorldGenerator::kWorldRows * TileGrid::kTileSize;
  const auto view_size = kViewSize / camera_zoom_;
  const auto half_view = view_size / 2.f;
  camera_center_ = {
      center.x, std::clamp(center.y, half_view.y, kWorldHeight - half_view.y)};
  world_.UpdateVisible(camera_center_, view_size);
  camera_.Follow(camera_center_);
}

void PlayScene::UpdateDriveHud()
{
  const auto fuel_tenths =
      static_cast<int>(std::lround(fortress_.Fuel() * 10.f));
  const auto status = fortress_.Status();
  if (fuel_tenths == displayed_fuel_tenths_ && status == displayed_status_ &&
      fortress_.Scrap() == displayed_scrap_)
    return;

  displayed_fuel_tenths_ = fuel_tenths;
  displayed_status_ = status;
  displayed_scrap_ = fortress_.Scrap();
  drive_hud_.setString(spdlog::fmt_lib::format(
      "A/D Drive    E Anchor / Retract    F Follow    C Collect (anchored)\nFuel: {:.1f}    Scrap: {}    |    {}",
      fuel_tenths / 10.0, displayed_scrap_, status));
}

void PlayScene::Draw(sf::RenderTarget& target) const
{
  camera_.Apply(target);
  world_.Draw(target);
  fortress_.Draw(target);

  const auto world_view = target.getView();
  DrawMiniMap(
      target, world_, world_view, kViewSize, minimap_font_,
      fortress_.Position() + fortress_.Size() / 2.f);
  framework::UICamera::Apply(target, kViewSize);
  target.draw(drive_hud_);
  target.setView(world_view);
}
}  // namespace game
