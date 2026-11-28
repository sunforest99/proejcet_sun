#include "PlayScene.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <SFML/Window/Mouse.hpp>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <cmath>
#include <memory>

#include "MenuScene.h"
#include "game/ui/MiniMap.h"
#include "game/world/WorldGenerator.h"
#include "framework/Game.h"

namespace game
{
PlayScene::PlayScene(framework::Game& game, std::uint32_t seed)
    : game_(game), world_(seed), minimap_font_(game.GetResources().GetFont("tuffy.ttf"))
{
  const auto& start = world_.Spawn();
  const auto ground = TileGrid::TileToWorld(start.ground_cell);
  fortress_.SetPosition(TileGrid::TileToWorld(
      start.ground_cell + sf::Vector2i(1, -FortressMap::kSize.y)));
  player_.setFillColor(sf::Color(255, 228, 162));
  player_.setPosition({ground.x + (TileGrid::kTileSize - player_.getSize().x) / 2.f,
                       ground.y - player_.getSize().y});
  SetCameraCenter(ground - sf::Vector2f(0.f, 75.f));

  auto& input = game_.GetInput();
  using Key = sf::Keyboard::Scancode;
  input.Bind("map_left", Key::Left);
  input.Bind("map_right", Key::Right);
  input.Bind("map_up", Key::Up);
  input.Bind("map_down", Key::Down);
  input.Bind("map_faster", Key::Equal);
  input.Bind("map_slower", Key::Hyphen);

  spdlog::info("World seed {}, spawn ({}, {}), nearby scrap {}, fuel {}{}",
               seed, start.ground_cell.x, start.ground_cell.y, start.scrap, start.fuel,
               start.prepared ? " (prepared start area)" : "");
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
    camera_zoom_ = std::clamp(camera_zoom_ * std::pow(1.2f, wheel->delta), 0.625f, 2.5f);
    camera_.SetSize(kViewSize / camera_zoom_);
    SetCameraCenter(camera_center_);
  }
}

void PlayScene::Update(float delta_seconds)
{
  const auto& input = game_.GetInput();
  const int speed_change = static_cast<int>(input.Pressed("map_faster")) -
                           static_cast<int>(input.Pressed("map_slower"));
  if (speed_change != 0)
  {
    camera_speed_ = std::clamp(camera_speed_ + speed_change * 80.f, 80.f, 1920.f);
    spdlog::info("Map camera speed: {} px/s", camera_speed_);
  }

  sf::Vector2f direction{
      static_cast<float>(input.Held("map_right")) - static_cast<float>(input.Held("map_left")),
      static_cast<float>(input.Held("map_down")) - static_cast<float>(input.Held("map_up"))};
  if (direction != sf::Vector2f())
    SetCameraCenter(camera_center_ + direction.normalized() * camera_speed_ * delta_seconds);
}

void PlayScene::SetCameraCenter(sf::Vector2f center)
{
  constexpr float kWorldHeight = WorldGenerator::kWorldRows * TileGrid::kTileSize;
  const auto view_size = kViewSize / camera_zoom_;
  const auto half_view = view_size / 2.f;
  camera_center_ = {center.x, std::clamp(center.y, half_view.y, kWorldHeight - half_view.y)};
  world_.UpdateVisible(camera_center_, view_size);
  camera_.Follow(camera_center_);
}

void PlayScene::Draw(sf::RenderTarget& target) const
{
  camera_.Apply(target);
  world_.Draw(target);
  fortress_.Draw(target);
  target.draw(player_);

  const auto world_view = target.getView();
  DrawMiniMap(target, world_, world_view, kViewSize, minimap_font_,
              player_.getPosition() + player_.getSize() / 2.f,
              fortress_.Position() + TileGrid::TileToWorld(FortressMap::kSize) / 2.f);
}
}  // namespace game
