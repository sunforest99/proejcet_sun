// TileGrid는 지형과 성채가 공유하는 32px 타일 저장소다.
#ifndef GAME_TILE_GRID_H_
#define GAME_TILE_GRID_H_

#include <SFML/System/Vector2.hpp>
#include <cmath>
#include <cstddef>
#include <vector>

namespace game
{
enum class Tile
{
  Empty,
  Soil,
  Rock,
  Scrap,
  Fuel,
  Hull
};

class TileGrid
{
 public:
  static constexpr int kTileSize = 32;

  explicit TileGrid(sf::Vector2i size)
      : size_(size),
        tiles_(static_cast<std::size_t>(size.x) * size.y, Tile::Empty)
  {
  }

  [[nodiscard]] sf::Vector2i Size() const { return size_; }
  [[nodiscard]] bool Contains(sf::Vector2i cell) const
  {
    return cell.x >= 0 && cell.y >= 0 && cell.x < size_.x && cell.y < size_.y;
  }

  [[nodiscard]] Tile Get(sf::Vector2i cell) const
  {
    return Contains(cell) ? tiles_[Index(cell)] : Tile::Empty;
  }

  bool Set(sf::Vector2i cell, Tile tile)
  {
    if (!Contains(cell)) return false;
    tiles_[Index(cell)] = tile;
    return true;
  }

  [[nodiscard]] static sf::Vector2f TileToWorld(sf::Vector2i cell)
  {
    return sf::Vector2f(cell) * static_cast<float>(kTileSize);
  }

  [[nodiscard]] static sf::Vector2i WorldToTile(sf::Vector2f position)
  {
    return {static_cast<int>(std::floor(position.x / kTileSize)),
            static_cast<int>(std::floor(position.y / kTileSize))};
  }

 private:
  [[nodiscard]] std::size_t Index(sf::Vector2i cell) const
  {
    return static_cast<std::size_t>(cell.y) * size_.x + cell.x;
  }

  sf::Vector2i size_;
  std::vector<Tile> tiles_;
};
}  // namespace game

#endif
