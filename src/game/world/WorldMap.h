// WorldMap은 시작 구역을 검증하고 카메라 주변의 지형을 시드로 생성한다.
#ifndef GAME_WORLD_MAP_H_
#define GAME_WORLD_MAP_H_

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "TileGrid.h"

namespace sf
{
class RenderTarget;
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

  static constexpr int kMinScrap = 2;
  static constexpr int kMinFuel = 2;

  explicit WorldMap(std::uint32_t seed);
  // Grid() returns the permanent starting chunk.
  [[nodiscard]] const TileGrid& Grid() const { return grid_; }
  [[nodiscard]] const Start& Spawn() const { return start_; }
  void UpdateVisible(sf::Vector2f center, sf::Vector2f view_size);
  [[nodiscard]] std::optional<Tile> LoadedTile(sf::Vector2i cell) const;
  [[nodiscard]] std::vector<sf::FloatRect> SolidsIn(sf::FloatRect bounds) const;
  void Draw(sf::RenderTarget& target) const;

 private:
  using Chunk = std::pair<int, int>;

  [[nodiscard]] const TileGrid* FindChunk(Chunk chunk) const;

  std::uint32_t seed_;
  TileGrid grid_;
  std::map<Chunk, TileGrid> nearby_;
  Start start_{};
};
}  // namespace game

#endif
