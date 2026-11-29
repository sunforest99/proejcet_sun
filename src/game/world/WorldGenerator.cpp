#include "WorldGenerator.h"

#include <cstdlib>

namespace game
{
namespace
{
constexpr int kPlateauWidth = 12;

std::uint32_t Hash(std::uint32_t seed, int coordinate)
{
  auto value = seed ^ (static_cast<std::uint32_t>(coordinate) * 0x9e3779b9u);
  value ^= value >> 16;
  value *= 0x7feb352du;
  value ^= value >> 15;
  value *= 0x846ca68bu;
  return value ^ (value >> 16);
}

int FloorDivide(int value, int divisor)
{
  return value / divisor - (value % divisor < 0 ? 1 : 0);
}

Tile SurfaceTile(std::uint32_t seed, int column)
{
  const auto roll = Hash(seed ^ 0x68bc21ebu, column) % 10;
  if (roll < 3) return Tile::Scrap;
  if (roll < 6) return Tile::Fuel;
  return Tile::Soil;
}

Tile UndergroundTile(std::uint32_t seed, int column, int row)
{
  constexpr int kVeinWidth = 7;
  constexpr int kVeinHeight = 5;
  const int region_x = FloorDivide(column, kVeinWidth);
  const int region_y = row / kVeinHeight;
  const auto vein = Hash(Hash(seed ^ 0x4eff7383u, region_x), region_y);
  if (vein % 10 >= 6) return Tile::Rock;

  const int local_x = column - region_x * kVeinWidth;
  const int local_y = row % kVeinHeight;
  const int center_x = 2 + static_cast<int>((vein >> 8) % 3);
  const int center_y = 1 + static_cast<int>((vein >> 12) % 3);
  const int radius = 1 + static_cast<int>((vein >> 16) & 1u);
  if (std::abs(local_x - center_x) + std::abs(local_y - center_y) > radius)
    return Tile::Rock;

  return (vein >> 20) & 1u ? Tile::Scrap : Tile::Fuel;
}

Tile ColumnTile(std::uint32_t seed, sf::Vector2i cell, int surface)
{
  if (cell.y < surface || cell.y >= WorldGenerator::kWorldRows) return Tile::Empty;

  const int depth = cell.y - surface;
  if (depth == 0) return SurfaceTile(seed, cell.x);
  return depth <= 2 ? Tile::Soil : UndergroundTile(seed, cell.x, cell.y);
}
}  // namespace

int WorldGenerator::SurfaceRow(std::uint32_t seed, int column)
{
  constexpr int kMinSurfaceRow = 11;
  return kMinSurfaceRow +
      static_cast<int>(Hash(seed, FloorDivide(column, kPlateauWidth)) %
                       (WorldGenerator::kSurfaceRows - kMinSurfaceRow));
}

Tile WorldGenerator::TileAt(std::uint32_t seed, sf::Vector2i cell)
{
  return ColumnTile(seed, cell, SurfaceRow(seed, cell.x));
}

TileGrid WorldGenerator::Generate(std::uint32_t seed, int first_column, int first_row)
{
  TileGrid grid(kChunkSize);
  for (int x = 0; x < grid.Size().x; ++x)
  {
    const int world_x = first_column + x;
    const int surface = SurfaceRow(seed, world_x);

    for (int y = 0; y < grid.Size().y; ++y)
    {
      const int world_y = first_row + y;
      const auto tile = ColumnTile(seed, {world_x, world_y}, surface);
      if (tile != Tile::Empty) grid.Set({x, y}, tile);
    }
  }
  return grid;
}
}  // namespace game
