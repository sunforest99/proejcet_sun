#include "WorldMap.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderTarget.hpp>

#include <algorithm>
#include <optional>
#include <stdexcept>

#include "FortressMap.h"
#include "WorldGenerator.h"

namespace game
{
namespace
{
constexpr int kSearchRadius = 17;
constexpr int kResourceRange = 8;
constexpr int kPlayerHeight = 2;
constexpr auto kChunkSize = WorldGenerator::kChunkSize;
constexpr int kLastChunkRow = (WorldGenerator::kWorldRows - 1) / kChunkSize.y;

int ChunkIndex(int tile, int extent)
{
  return tile / extent - (tile % extent < 0 ? 1 : 0);
}

sf::Vector2i ChunkFor(sf::Vector2i cell)
{
  return {ChunkIndex(cell.x, kChunkSize.x), ChunkIndex(cell.y, kChunkSize.y)};
}

bool HasLevelGround(const TileGrid& grid, int x, int ground, int clearance)
{
  if (!grid.Contains({x, ground - clearance}) || grid.Get({x, ground}) == Tile::Empty)
    return false;
  for (int y = ground - clearance; y < ground; ++y)
    if (grid.Get({x, y}) != Tile::Empty) return false;
  return true;
}

std::optional<WorldMap::Start> CheckStart(const TileGrid& grid, int x)
{
  int ground = 0;
  while (ground < grid.Size().y && grid.Get({x, ground}) == Tile::Empty)
    ++ground;

  if (!HasLevelGround(grid, x, ground, kPlayerHeight)) return std::nullopt;
  for (int offset = 1; offset <= FortressMap::kSize.x; ++offset)
    if (!HasLevelGround(grid, x + offset, ground, FortressMap::kSize.y))
      return std::nullopt;

  // This starter path stays to the left of the fortress and requires no jumping or mining.
  WorldMap::Start start{{x, ground}, 0, 0, false};
  for (int offset = 1; offset <= kResourceRange; ++offset)
  {
    const int resource_x = x - offset;
    if (!HasLevelGround(grid, resource_x, ground, kPlayerHeight)) break;

    const auto tile = grid.Get({resource_x, ground});
    start.scrap += tile == Tile::Scrap;
    start.fuel += tile == Tile::Fuel;
  }
  if (start.scrap < WorldMap::kMinScrap || start.fuel < WorldMap::kMinFuel)
    return std::nullopt;
  return start;
}

void PrepareStart(TileGrid& grid, int x)
{
  constexpr int kGround = 13;
  for (int column = x - kResourceRange; column <= x + FortressMap::kSize.x; ++column)
    for (int y = 0; y < grid.Size().y; ++y)
    {
      if (y <= kGround + 2)
        grid.Set({column, y}, y < kGround ? Tile::Empty : Tile::Soil);
      else
      {
        const auto tile = grid.Get({column, y});
        if (tile != Tile::Scrap && tile != Tile::Fuel) grid.Set({column, y}, Tile::Rock);
      }
    }

  grid.Set({x - 2, kGround}, Tile::Scrap);
  grid.Set({x - 3, kGround}, Tile::Scrap);
  grid.Set({x - 5, kGround}, Tile::Fuel);
  grid.Set({x - 6, kGround}, Tile::Fuel);
}

sf::Color TileColor(Tile tile)
{
  switch (tile)
  {
    case Tile::Soil: return sf::Color(114, 81, 61);
    case Tile::Rock: return sf::Color(58, 63, 76);
    case Tile::Scrap: return sf::Color(229, 164, 65);
    case Tile::Fuel: return sf::Color(53, 185, 166);
    default: return sf::Color::Transparent;
  }
}
}  // namespace

WorldMap::WorldMap(std::uint32_t seed)
    : seed_(seed), grid_(WorldGenerator::Generate(seed, 0))
{
  const int center = grid_.Size().x / 2;
  auto start = CheckStart(grid_, center);
  for (int offset = 1; !start && offset <= kSearchRadius; ++offset)
  {
    start = CheckStart(grid_, center - offset);
    if (!start) start = CheckStart(grid_, center + offset);
  }

  if (!start)
  {
    PrepareStart(grid_, center);
    start = CheckStart(grid_, center);
    if (!start) throw std::logic_error("Prepared starting area failed validation");
    start->prepared = true;
  }
  start_ = *start;
}

void WorldMap::UpdateVisible(sf::Vector2f center, sf::Vector2f view_size)
{
  const auto half = view_size / 2.f;
  auto first = ChunkFor(TileGrid::WorldToTile(center - half)) - sf::Vector2i(1, 1);
  auto last = ChunkFor(TileGrid::WorldToTile(center + half)) + sf::Vector2i(1, 1);
  first.y = std::max(0, first.y);
  last.y = std::min(kLastChunkRow, last.y);

  for (auto it = nearby_.begin(); it != nearby_.end();)
  {
    const auto [x, y] = it->first;
    if (x < first.x || x > last.x || y < first.y || y > last.y)
      it = nearby_.erase(it);
    else
      ++it;
  }

  for (int y = first.y; y <= last.y; ++y)
    for (int x = first.x; x <= last.x; ++x)
    {
      const Chunk chunk{x, y};
      if (chunk == Chunk{0, 0} || nearby_.find(chunk) != nearby_.end()) continue;
      nearby_.emplace(chunk, WorldGenerator::Generate(seed_, x * kChunkSize.x, y * kChunkSize.y));
    }
}

const TileGrid* WorldMap::FindChunk(Chunk chunk) const
{
  if (chunk == Chunk{0, 0}) return &grid_;
  const auto found = nearby_.find(chunk);
  return found == nearby_.end() ? nullptr : &found->second;
}

std::optional<Tile> WorldMap::LoadedTile(sf::Vector2i cell) const
{
  if (cell.y < 0 || cell.y >= WorldGenerator::kWorldRows) return std::nullopt;
  const auto chunk = ChunkFor(cell);
  const auto* grid = FindChunk({chunk.x, chunk.y});
  const sf::Vector2i local{cell.x - chunk.x * kChunkSize.x, cell.y - chunk.y * kChunkSize.y};
  if (!grid || !grid->Contains(local)) return std::nullopt;
  return grid->Get(local);
}

std::vector<sf::FloatRect> WorldMap::SolidsIn(sf::FloatRect bounds) const
{
  const auto first = TileGrid::WorldToTile(bounds.position);
  const auto last = TileGrid::WorldToTile(bounds.position + bounds.size);
  constexpr sf::Vector2f kTileSize(TileGrid::kTileSize, TileGrid::kTileSize);
  std::vector<sf::FloatRect> solids;

  for (int y = std::max(0, first.y); y <= std::min(last.y, WorldGenerator::kWorldRows - 1); ++y)
    for (int x = first.x; x <= last.x; ++x)
    {
      const sf::Vector2i cell{x, y};
      const auto loaded = LoadedTile(cell);
      const auto tile = loaded ? *loaded : WorldGenerator::TileAt(seed_, cell);
      if (tile != Tile::Empty)
        solids.emplace_back(TileGrid::TileToWorld(cell), kTileSize);
    }
  return solids;
}

void WorldMap::Draw(sf::RenderTarget& target) const
{
  sf::RectangleShape block(sf::Vector2f(TileGrid::kTileSize, TileGrid::kTileSize));
  block.setOutlineColor(sf::Color(18, 21, 29, 140));
  block.setOutlineThickness(-1.f);

  const auto& view = target.getView();
  const auto half_size = view.getSize() / 2.f;
  const auto first = TileGrid::WorldToTile(view.getCenter() - half_size);
  const auto last = TileGrid::WorldToTile(view.getCenter() + half_size);
  const auto first_chunk = ChunkFor(first);
  const auto last_chunk = ChunkFor(last);
  for (int chunk_y = std::max(0, first_chunk.y);
       chunk_y <= std::min(kLastChunkRow, last_chunk.y); ++chunk_y)
    for (int chunk_x = first_chunk.x; chunk_x <= last_chunk.x; ++chunk_x)
    {
      const auto* grid = FindChunk({chunk_x, chunk_y});
      if (!grid) continue;

      const sf::Vector2i origin{chunk_x * kChunkSize.x, chunk_y * kChunkSize.y};
      const int left = std::max(first.x, origin.x);
      const int right = std::min(last.x, origin.x + grid->Size().x - 1);
      const int top = std::max(first.y, origin.y);
      const int bottom = std::min({last.y, origin.y + grid->Size().y - 1,
                                   WorldGenerator::kWorldRows - 1});
      for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x)
        {
          const auto tile = grid->Get(sf::Vector2i(x, y) - origin);
          if (tile == Tile::Empty) continue;

          block.setFillColor(TileColor(tile));
          block.setPosition(TileGrid::TileToWorld({x, y}));
          target.draw(block);
        }
    }
}
}  // namespace game
