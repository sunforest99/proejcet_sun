#include "MiniMap.h"

#include <SFML/Graphics/CircleShape.hpp>
#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/Text.hpp>
#include <SFML/Graphics/VertexArray.hpp>

#include <algorithm>
#include <string>

#include "game/world/WorldGenerator.h"
#include "game/world/WorldMap.h"
#include "framework/UICamera.h"

namespace game
{
namespace
{
constexpr sf::Vector2i kMapTiles{64, 36};
constexpr float kTilePixels = 3.f;
constexpr float kMargin = 16.f;
constexpr sf::Color kFrameColor(144, 164, 190);
constexpr float kCoordinateGap = 4.f;
constexpr float kCoordinateHeight = 25.f;

sf::FloatRect MapPanel(sf::Vector2f ui_size)
{
  const auto size = sf::Vector2f(kMapTiles) * kTilePixels;
  return {{ui_size.x - size.x - kMargin, kMargin}, size};
}

sf::Color MapColor(Tile tile)
{
  switch (tile)
  {
    case Tile::Soil: return sf::Color(106, 78, 65);
    case Tile::Rock: return sf::Color(73, 80, 96);
    case Tile::Scrap: return sf::Color(229, 164, 65);
    case Tile::Fuel: return sf::Color(53, 185, 166);
    default: return sf::Color::Transparent;
  }
}

void AppendTile(sf::VertexArray& vertices, sf::Vector2f start, sf::Color color)
{
  const auto top_right = start + sf::Vector2f(kTilePixels, 0.f);
  const auto bottom_left = start + sf::Vector2f(0.f, kTilePixels);
  const auto bottom_right = start + sf::Vector2f(kTilePixels, kTilePixels);
  vertices.append({start, color});
  vertices.append({top_right, color});
  vertices.append({bottom_right, color});
  vertices.append({start, color});
  vertices.append({bottom_right, color});
  vertices.append({bottom_left, color});
}

void DrawMarker(sf::RenderTarget& target, sf::FloatRect panel, sf::Vector2f position,
                sf::Color color)
{
  constexpr float kRadius = 3.f;
  if (!panel.contains(position - sf::Vector2f(kRadius, kRadius)) ||
      !panel.contains(position + sf::Vector2f(kRadius, kRadius)))
    return;

  sf::CircleShape marker(kRadius);
  marker.setOrigin({kRadius, kRadius});
  marker.setPosition(position);
  marker.setFillColor(color);
  target.draw(marker);
}
}  // namespace

bool MiniMapContains(sf::Vector2f ui_size, sf::Vector2f point)
{
  const auto panel = MapPanel(ui_size);
  const sf::FloatRect coordinates(
      panel.position + sf::Vector2f(0.f, panel.size.y + kCoordinateGap),
      {panel.size.x, kCoordinateHeight});
  return panel.contains(point) || coordinates.contains(point);
}

void DrawMiniMap(sf::RenderTarget& target, const WorldMap& world, const sf::View& camera,
                 sf::Vector2f ui_size, const sf::Font& font, sf::Vector2f fortress, bool integer_scale)
{
  const auto panel = MapPanel(ui_size);
  const auto camera_tile = TileGrid::WorldToTile(camera.getCenter());
  auto first = camera_tile - kMapTiles / 2;
  first.y = std::clamp(first.y, 0, WorldGenerator::kWorldRows - kMapTiles.y);
  const auto world_start = TileGrid::TileToWorld(first);
  const float scale = kTilePixels / TileGrid::kTileSize;
  const auto ToMiniMap = [&](sf::Vector2f position)
  {
    return panel.position + (position - world_start) * scale;
  };

  framework::UICamera::Apply(target, ui_size, integer_scale);

  sf::RectangleShape frame(panel.size);
  frame.setPosition(panel.position);
  frame.setFillColor(sf::Color(24, 33, 49));
  target.draw(frame);

  sf::VertexArray terrain(sf::PrimitiveType::Triangles);
  for (int y = 0; y < kMapTiles.y; ++y)
    for (int x = 0; x < kMapTiles.x; ++x)
    {
      const auto tile = world.LoadedTile(first + sf::Vector2i(x, y));
      if (!tile || *tile == Tile::Empty) continue;

      const auto top_left = panel.position + sf::Vector2f(x * kTilePixels, y * kTilePixels);
      AppendTile(terrain, top_left, MapColor(*tile));
    }
  target.draw(terrain);

  const sf::FloatRect camera_box(ToMiniMap(camera.getCenter() - camera.getSize() / 2.f),
                                camera.getSize() * scale);
  if (const auto clipped = panel.findIntersection(camera_box))
  {
    sf::RectangleShape visible(clipped->size);
    visible.setPosition(clipped->position);
    visible.setFillColor(sf::Color::Transparent);
    visible.setOutlineColor(sf::Color(214, 233, 247));
    visible.setOutlineThickness(-1.f);
    target.draw(visible);
  }

  DrawMarker(target, panel, ToMiniMap(fortress), sf::Color(248, 161, 91));

  frame.setFillColor(sf::Color::Transparent);
  frame.setOutlineColor(kFrameColor);
  frame.setOutlineThickness(-1.f);
  target.draw(frame);

  sf::RectangleShape coordinate_bar({panel.size.x, kCoordinateHeight});
  coordinate_bar.setPosition(panel.position + sf::Vector2f(0.f, panel.size.y + kCoordinateGap));
  coordinate_bar.setFillColor(sf::Color(24, 33, 49));
  target.draw(coordinate_bar);

  sf::Text coordinates(font, "X: " + std::to_string(camera_tile.x) +
                             "   Y: " + std::to_string(-camera_tile.y), 15);
  const auto text_bounds = coordinates.getLocalBounds();
  coordinates.setOrigin(text_bounds.position + text_bounds.size / 2.f);
  coordinates.setPosition(coordinate_bar.getPosition() + coordinate_bar.getSize() / 2.f);
  coordinates.setFillColor(sf::Color(214, 233, 247));
  target.draw(coordinates);
  target.setView(camera);
}
}  // namespace game
