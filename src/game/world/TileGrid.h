// TileGrid는 지형과 성채가 공유하는 32px 타일 저장소다.
#ifndef GAME_TILE_GRID_H_
#define GAME_TILE_GRID_H_

#include <SFML/System/Vector2.hpp>
#include <cmath>
#include <cstddef>
#include <vector>

namespace game
{
enum class Tile                             // 한 칸의 지형 또는 선체 재료다.
{
  Empty,                                    // 비어 있는 타일.
  Soil,                                     // 흙 타일.
  Rock,                                     // 암석 타일.
  Scrap,                                    // 고철 타일.
  Fuel,                                     // 연료 타일.
  Hull                                      // 선체 블록 타일.
};

class TileGrid                              // 정해진 크기의 직사각형 타일 집합이다. 좌표에 저장한 타일 조회는 범위를 벗어난 좌표를 빈 타일로 처리하고 범위 안의 타일 값 변경은 성공하고, 범위 밖 변경은 false를 반환한다.
{
 public:
  static constexpr int kTileSize = 32;      // 타일 크기.

  explicit TileGrid(sf::Vector2i size)      // 요청한 크기의 타일 저장 공간을 빈 칸으로 초기화한다.
      : size_(size),
        tiles_(static_cast<std::size_t>(size.x) * size.y, Tile::Empty)
  {
  }

  [[nodiscard]] sf::Vector2i Size() const { return size_; }  // 현재 객체의 크기 조회.
  [[nodiscard]] bool Contains(sf::Vector2i cell) const  // 좌표가 영역 안에 있는지 확인.
  {
    return cell.x >= 0 && cell.y >= 0 && cell.x < size_.x && cell.y < size_.y;
  }

  [[nodiscard]] Tile Get(sf::Vector2i cell) const  // 좌표에 저장한 타일 조회.
  {
    return Contains(cell) ? tiles_[Index(cell)] : Tile::Empty;
  }

  bool Set(sf::Vector2i cell, Tile tile)    // 범위 안의 타일 값 변경.
  {
    if (!Contains(cell)) return false;
    tiles_[Index(cell)] = tile;
    return true;
  }

  [[nodiscard]] static sf::Vector2f TileToWorld(sf::Vector2i cell)  // 타일 좌표를 월드 픽셀 좌표로 변환.
  {
    return sf::Vector2f(cell) * static_cast<float>(kTileSize);
  }

  [[nodiscard]] static sf::Vector2i WorldToTile(sf::Vector2f position)  // 음수 픽셀에서도 한 타일의 시작점이 낮은 쪽에 오도록 내림을 적용한다.
  {
    return {static_cast<int>(std::floor(position.x / kTileSize)),
            static_cast<int>(std::floor(position.y / kTileSize))};
  }

 private:
  [[nodiscard]] std::size_t Index(sf::Vector2i cell) const  // 2차원 좌표를 타일 배열 인덱스로 변환.
  {
    return static_cast<std::size_t>(cell.y) * size_.x + cell.x;
  }

  sf::Vector2i size_;                       // 너비와 높이는 타일 개수이며 tiles_는 각 행을 왼쪽부터 연속 저장한다.
                                            // 좌표가 영역 안에 있는지 확인에서 경계를 검사하고 2차원 좌표를 타일 배열 인덱스로 변환에서 행 시작 위치를 구한다.
  std::vector<Tile> tiles_;                 // 좌표에 저장한 타일 조회와 범위 안의 타일 값 변경이 2차원 좌표를 타일 배열 인덱스로 변환로 구한 슬롯을 읽고 쓴다.
};
}  // namespace game

#endif
