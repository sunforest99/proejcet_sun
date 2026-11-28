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
  grid_.Set({kSize.x - 1, 1}, Tile::Hull);
}

void FortressMap::Draw(sf::RenderTarget& target) const
{
  sf::RectangleShape block(sf::Vector2f(TileGrid::kTileSize, TileGrid::kTileSize));
  block.setFillColor(sf::Color(165, 113, 65));
  block.setOutlineColor(sf::Color(91, 68, 53));
  block.setOutlineThickness(-1.f);

  for (int y = 0; y < kSize.y; ++y)
    for (int x = 0; x < kSize.x; ++x)
      if (grid_.Get({x, y}) == Tile::Hull)
      {
        block.setPosition(position_ + TileGrid::TileToWorld({x, y}));
        target.draw(block);
      }
}
}  // namespace game
