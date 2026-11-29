#include "FortressMap.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderTarget.hpp>

#include <utility>

namespace game
{
FortressMap::FortressMap()
{
  for (int x = 0; x < kSize.x; ++x)
  {
    grid_.Set({x, 0}, Tile::Hull);
    grid_.Set({x, kSize.y - 1}, Tile::Hull);
  }
  for (int y = 1; y < kSize.y - 1; ++y) grid_.Set({kSize.x - 1, y}, Tile::Hull);

  // Leave the lower two cells of the left end open as an entrance.
  grid_.Set({0, 1}, Tile::Hull);
}

const FortressMap& FortressMap::Haejin()
{
  static const FortressMap preset({14, 12}, {
      {{1, 5}, {3, 2}}, {{4, 5}, {2, 2}}, {{7, 5}, {3, 2}},
      {{10, 5}, {1, 2}}, {{6, 3}, {1, 4}}, {{1, 2}, {2, 1}},
      {{3, 2}, {2, 1}}, {{7, 1}, {3, 2}}, {{10, 0}, {2, 1}}
  });
  return preset;
}

FortressMap::FortressMap(const std::vector<int>& deck_widths,
                         std::vector<Module> modules)
    : grid_({deck_widths.front(), 2 + 4 * static_cast<int>(deck_widths.size())}),
      modules_(std::move(modules))
{
  for (auto& module : modules_) ++module.cell.y;
  const int height = grid_.Size().y;
  for (int deck = 0; deck < static_cast<int>(deck_widths.size()); ++deck)
  {
    const int bottom = height - 2 - deck * 4;
    const int width = deck_widths[deck];
    for (int x = 0; x < width; ++x)
    {
      grid_.Set({x, bottom}, Tile::Hull);
      grid_.Set({x, bottom - 4}, Tile::Hull);
    }
    for (int y = bottom - 3; y < bottom; ++y)
    {
      grid_.Set({0, y}, Tile::Hull);
      grid_.Set({width - 1, y}, Tile::Hull);
    }
  }
}

void FortressMap::Draw(sf::RenderTarget& target, sf::RenderStates states) const
{
  sf::RectangleShape module;
  module.setFillColor(sf::Color(83, 104, 115));
  for (const auto& part : modules_)
  {
    module.setPosition(TileGrid::TileToWorld(part.cell) + sf::Vector2f(2.f, 2.f));
    module.setSize(TileGrid::TileToWorld(part.size) - sf::Vector2f(4.f, 4.f));
    target.draw(module, states);
  }

  sf::RectangleShape block(
      sf::Vector2f(TileGrid::kTileSize, TileGrid::kTileSize));
  block.setFillColor(sf::Color(165, 113, 65));
  block.setOutlineColor(sf::Color(91, 68, 53));
  block.setOutlineThickness(-1.f);

  for (int y = 0; y < Size().y; ++y)
    for (int x = 0; x < Size().x; ++x)
      if (grid_.Get({x, y}) == Tile::Hull)
      {
        block.setPosition(TileGrid::TileToWorld({x, y}));
        target.draw(block, states);
      }
}
}  // namespace game
