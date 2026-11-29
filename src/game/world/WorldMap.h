// WorldMap은 시작 구역을 검증하고 카메라 주변의 지형을 시드로 생성한다.
#ifndef GAME_WORLD_MAP_H_
#define GAME_WORLD_MAP_H_

#include <SFML/System/Vector2.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include "TileGrid.h"

namespace sf
{
class RenderTarget;
class Texture;
}

namespace game
{
class WorldMap
{
 public:
  struct Start
  {
    sf::Vector2i ground_cell;
    int scrap;
    int fuel;
    bool prepared;
  };

  struct Surface
  {
    float left_y;
    float right_y;
    float base_y;

    [[nodiscard]] float Height(float offset) const
    {
      return left_y + (right_y - left_y) * (offset / TileGrid::kTileSize);
    }
  };

  static constexpr int kMaxRampTiles = 2;
  static constexpr int kMinScrap = 2;
  static constexpr int kMinFuel = 2;

  explicit WorldMap(std::uint32_t seed, sf::Vector2i fortress_size = {6, 5});
  // Grid() returns the permanent starting chunk.
  [[nodiscard]] const TileGrid& Grid() const { return grid_; }
  [[nodiscard]] const Start& Spawn() const { return start_; }
  void UpdateVisible(sf::Vector2f center, sf::Vector2f view_size);
  [[nodiscard]] std::optional<Tile> LoadedTile(sf::Vector2i cell) const;
  [[nodiscard]] std::optional<Tile> MineTile(sf::Vector2i cell);
  [[nodiscard]] Surface SurfaceAt(int column) const;
  [[nodiscard]] float GroundAt(float x) const;
  void EnableFirstGate();
  [[nodiscard]] bool AtWater(float left, float right) const;
  [[nodiscard]] bool RubbleBetween(float left, float right) const;
  [[nodiscard]] float RoughnessAt(float x) const;
  void Draw(sf::RenderTarget& target, const sf::Texture& terrain_atlas) const;

 private:
  using Chunk = std::pair<int, int>;

  [[nodiscard]] int SurfaceRow(int column) const;
  [[nodiscard]] Tile ApplyMining(sf::Vector2i cell, Tile tile) const;
  [[nodiscard]] const TileGrid* FindChunk(Chunk chunk) const;

  std::uint32_t seed_;
  sf::Vector2i fortress_size_;
  TileGrid grid_;
  std::map<Chunk, TileGrid> nearby_;
  std::set<std::pair<int, int>> mined_cells_;
  Start start_{};
  std::optional<int> gate_column_;
};
}  // namespace game

#endif
