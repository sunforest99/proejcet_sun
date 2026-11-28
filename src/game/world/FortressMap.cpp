#include "FortressMap.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderTarget.hpp>

namespace game
{
FortressMap::FortressMap()
{
  for (int x = 0; x < kSize.x; ++x)
  {
    grid_.Set({x, 0}, Tile::Hull);
    grid_.Set({x, kSize.y - 1}, Tile::Hull);
  }
  for (int y = 1; y < kSize.y - 1; ++y)
    grid_.Set({kSize.x - 1, y}, Tile::Hull);

  // Leave the lower two cells of the left end open as an entrance.
  grid_.Set({0, 1}, Tile::Hull);
}

sf::Vector2f FortressMap::PlayerSpawn(sf::Vector2f player_size) const
{
  return {(TileGrid::kTileSize - player_size.x) / 2.f,
          (kSize.y - 1) * TileGrid::kTileSize - player_size.y};
}

void FortressMap::Draw(sf::RenderTarget& target, sf::RenderStates states) const
{
  const auto DrawInterior = [&](sf::Vector2f offset, sf::Vector2f size, sf::Color color)
  {
    sf::RectangleShape part(size);
    part.setPosition(offset);
    part.setFillColor(color);
    target.draw(part, states);
  };
  DrawInterior({32.f, 32.f}, {128.f, 96.f}, sf::Color(45, 50, 59));
  DrawInterior({45.f, 108.f}, {24.f, 20.f}, sf::Color(111, 81, 58));   // Cargo
  DrawInterior({85.f, 101.f}, {28.f, 27.f}, sf::Color(73, 122, 117));  // Generator
  DrawInterior({124.f, 96.f}, {34.f, 32.f}, sf::Color(92, 103, 124));  // Engine

  sf::RectangleShape block(sf::Vector2f(TileGrid::kTileSize, TileGrid::kTileSize));
  block.setFillColor(sf::Color(165, 113, 65));
  block.setOutlineColor(sf::Color(91, 68, 53));
  block.setOutlineThickness(-1.f);

  for (int y = 0; y < kSize.y; ++y)
    for (int x = 0; x < kSize.x; ++x)
      if (grid_.Get({x, y}) == Tile::Hull)
      {
        block.setPosition(TileGrid::TileToWorld({x, y}));
        target.draw(block, states);
      }
}
}  // namespace game
