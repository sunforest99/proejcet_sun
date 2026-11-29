#include "WorldMap.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/VertexArray.hpp>

#include <algorithm>
#include <optional>
#include <stdexcept>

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

std::optional<WorldMap::Start> CheckStart(const TileGrid& grid, int x, sf::Vector2i fortress_size)
{
  int ground = 0;
  while (ground < grid.Size().y && grid.Get({x, ground}) == Tile::Empty)
    ++ground;

  if (!HasLevelGround(grid, x, ground, kPlayerHeight)) return std::nullopt;
  for (int offset = 1; offset <= fortress_size.x; ++offset)
    if (!HasLevelGround(grid, x + offset, ground, fortress_size.y))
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

void PrepareStart(TileGrid& grid, int x, sf::Vector2i fortress_size)
{
  constexpr int kGround = 13;
  for (int column = x - kResourceRange; column <= x + fortress_size.x; ++column)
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

constexpr float kTilePixels = TileGrid::kTileSize;

float TerrainAtlasX(Tile tile)
{
  switch (tile)
  {
    case Tile::Soil: return 0.f;
    case Tile::Rock: return kTilePixels;
    case Tile::Scrap: return 2.f * kTilePixels;
    case Tile::Fuel: return 3.f * kTilePixels;
    default: throw std::logic_error("Tile has no terrain artwork");
  }
}

void AppendTerrainQuad(sf::VertexArray& mesh, float left, float right,
                       float left_top, float right_top, float bottom, float atlas_x)
{
  const float top = std::min(left_top, right_top);
  const float texture_scale = kTilePixels / (bottom - top);
  const sf::Vertex top_left{{left, left_top}, sf::Color::White,
                           {atlas_x, (left_top - top) * texture_scale}};
  const sf::Vertex top_right{{right, right_top}, sf::Color::White,
                            {atlas_x + kTilePixels, (right_top - top) * texture_scale}};
  const sf::Vertex bottom_left{{left, bottom}, sf::Color::White, {atlas_x, kTilePixels}};
  const sf::Vertex bottom_right{{right, bottom}, sf::Color::White,
                               {atlas_x + kTilePixels, kTilePixels}};
  for (auto vertex : {top_left, top_right, bottom_right, top_left, bottom_right, bottom_left})
    mesh.append(vertex);
}
}  // namespace

WorldMap::WorldMap(std::uint32_t seed, sf::Vector2i fortress_size)
    : seed_(seed), fortress_size_(fortress_size), grid_(WorldGenerator::Generate(seed, 0))
{
  const int center = grid_.Size().x / 2;
  auto start = CheckStart(grid_, center, fortress_size_);
  for (int offset = 1; !start && offset <= kSearchRadius; ++offset)
  {
    start = CheckStart(grid_, center - offset, fortress_size_);
    if (!start) start = CheckStart(grid_, center + offset, fortress_size_);
  }

  if (!start)
  {
    PrepareStart(grid_, center, fortress_size_);
    start = CheckStart(grid_, center, fortress_size_);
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

  for (auto chunk_entry = nearby_.begin(); chunk_entry != nearby_.end();)
  {
    const auto [chunk_column, chunk_row] = chunk_entry->first;
    if (chunk_column < first.x || chunk_column > last.x || chunk_row < first.y || chunk_row > last.y)
      chunk_entry = nearby_.erase(chunk_entry);
    else
      ++chunk_entry;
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
  return ApplyMining(cell, grid->Get(local));
}

Tile WorldMap::ApplyMining(sf::Vector2i cell, Tile tile) const
{
  if (gate_column_ && cell.x >= start_.ground_cell.x + fortress_size_.x + 1 &&
      cell.x <= *gate_column_ + fortress_size_.x + 2)
  {
    if (cell.y < start_.ground_cell.y) return Tile::Empty;
    if (tile == Tile::Empty) tile = Tile::Soil;
  }
  if (tile != Tile::Empty && mined_cells_.count({cell.x, cell.y}))
    return Tile::Empty;
  return tile;
}

std::optional<Tile> WorldMap::MineTile(sf::Vector2i cell)
{
  const auto tile = LoadedTile(cell);
  if (!tile || *tile == Tile::Empty || *tile == Tile::Hull) return std::nullopt;
  mined_cells_.emplace(cell.x, cell.y);
  return tile;
}

int WorldMap::SurfaceRow(int column) const
{
  if (gate_column_ && column >= start_.ground_cell.x + fortress_size_.x + 1 &&
      column <= *gate_column_ + fortress_size_.x + 2)
    return start_.ground_cell.y;
  if (start_.prepared && column >= start_.ground_cell.x - kResourceRange &&
      column <= start_.ground_cell.x + fortress_size_.x)
    return start_.ground_cell.y;
  return WorldGenerator::SurfaceRow(seed_, column);
}

void WorldMap::EnableFirstGate()
{
  gate_column_ = start_.ground_cell.x + fortress_size_.x + 3;
}

bool WorldMap::AtWater(float left, float right) const
{
  if (!gate_column_) return false;
  const float spring = (start_.ground_cell.x - 4) * TileGrid::kTileSize;
  const float reach = 8.f * TileGrid::kTileSize;
  return spring >= left - reach && spring <= right + reach;
}

bool WorldMap::RubbleBetween(float left, float right) const
{
  if (!gate_column_) return false;
  const float start = *gate_column_ * TileGrid::kTileSize;
  return right > start && left < start + TileGrid::kTileSize;
}

float WorldMap::RoughnessAt(float x) const
{
  if (RubbleBetween(x, x + 1.f)) return 1.7f;
  const auto surface = SurfaceAt(TileGrid::WorldToTile({x, 0.f}).x);
  return surface.left_y == surface.right_y ? 1.f : 1.35f;
}

WorldMap::Surface WorldMap::SurfaceAt(int column) const
{
  constexpr float kTile = TileGrid::kTileSize;
  const int low_row = SurfaceRow(column);
  int remaining_row = low_row;
  while (mined_cells_.count({column, remaining_row})) ++remaining_row;
  const float base = remaining_row * kTile;
  if (gate_column_ == column) return {base - kTile, base - kTile, base};
  if (remaining_row != low_row) return {base, base, base};

  if (!mined_cells_.empty())
  {
    const auto IsShallowCut = [&](int neighbor)
    {
      return SurfaceRow(neighbor) == low_row &&
             mined_cells_.count({neighbor, low_row}) &&
             !mined_cells_.count({neighbor, low_row + 1});
    };
    const bool cut_left = IsShallowCut(column - 1);
    const bool cut_right = IsShallowCut(column + 1);
    if (cut_left != cut_right)
      return {base + (cut_left ? kTile : 0.f), base + (cut_right ? kTile : 0.f), base};
  }

  const int protected_left = start_.ground_cell.x - (start_.prepared ? kResourceRange : 0);
  const int protected_right = start_.ground_cell.x + fortress_size_.x;
  for (const int side : {-1, 1})
  {
    for (int distance = 1; distance <= kMaxRampTiles; ++distance)
    {
      const int high_column = column + side * distance;
      const int rise = low_row - SurfaceRow(high_column);
      if (rise == 0) continue;
      if (rise < distance || rise > kMaxRampTiles) break;

      const int last_low = high_column - side * rise;
      if (SurfaceRow(last_low) != low_row ||
          mined_cells_.count({high_column, low_row - rise}) ||
          mined_cells_.count({high_column - side, low_row}) ||
          mined_cells_.count({last_low, low_row}))
        break;
      const int first_low = high_column - side;
      if (std::min(first_low, last_low) <= protected_right &&
          std::max(first_low, last_low) >= protected_left)
        break;

      const float high = base - (rise - distance + 1) * kTile;
      return side < 0 ? Surface{high, high + kTile, base}
                      : Surface{high + kTile, high, base};
    }
  }
  return {base, base, base};
}

float WorldMap::GroundAt(float x) const
{
  const int column = TileGrid::WorldToTile({x, 0.f}).x;
  return SurfaceAt(column).Height(x - column * TileGrid::kTileSize);
}

void WorldMap::Draw(sf::RenderTarget& target, const sf::Texture& terrain_atlas) const
{
  sf::VertexArray terrain(sf::PrimitiveType::Triangles);
  const auto& view = target.getView();
  const auto half_size = view.getSize() / 2.f;
  const auto first = TileGrid::WorldToTile(view.getCenter() - half_size);
  const auto last = TileGrid::WorldToTile(view.getCenter() + half_size);
  if (first.y <= WorldGenerator::kSurfaceRows)
  {
    for (int x = first.x; x <= last.x; ++x)
    {
      const auto surface = SurfaceAt(x);
      if (std::min(surface.left_y, surface.right_y) >= surface.base_y) continue;
      const float left = x * kTilePixels;
      const float right = left + kTilePixels;
      if (gate_column_ == x)
      {
        constexpr float kRubbleAtlasX = 4.f * kTilePixels;
        AppendTerrainQuad(terrain, left, right, surface.left_y, surface.right_y,
                          surface.base_y, kRubbleAtlasX);
      }
      else
        AppendTerrainQuad(terrain, left, right, surface.left_y, surface.right_y,
                          surface.base_y, TerrainAtlasX(Tile::Soil));
    }
  }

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
      for (int x = left; x <= right; ++x)
      {
        const auto surface = SurfaceAt(x);
        for (int y = top; y <= bottom; ++y)
        {
          const sf::Vector2i cell{x, y};
          const auto tile = ApplyMining(cell, grid->Get(cell - origin));
          if (tile == Tile::Empty) continue;

          const auto position = TileGrid::TileToWorld(cell);
          const float bottom = position.y + kTilePixels;
          const bool cut_surface = position.y == surface.base_y &&
              std::max(surface.left_y, surface.right_y) > surface.base_y;
          AppendTerrainQuad(terrain, position.x, position.x + kTilePixels,
                            cut_surface ? surface.left_y : position.y,
                            cut_surface ? surface.right_y : position.y,
                            bottom, TerrainAtlasX(tile));
        }
      }
    }
  target.draw(terrain, sf::RenderStates(&terrain_atlas));

  const int spring_column = start_.ground_cell.x - 4;
  if (gate_column_ && spring_column >= first.x && spring_column <= last.x)
  {
    const float size = TileGrid::kTileSize;
    sf::RectangleShape water({size, size / 4.f});
    water.setPosition({spring_column * size, SurfaceAt(spring_column).left_y - size / 4.f});
    water.setFillColor(sf::Color(73, 163, 218));
    target.draw(water);
  }
}
}  // namespace game
