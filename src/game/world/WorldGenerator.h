// WorldGenerator는 시드와 월드 타일 좌표로 지형 구역을 생성한다.
#ifndef GAME_WORLD_GENERATOR_H_
#define GAME_WORLD_GENERATOR_H_

#include <cstdint>

#include "TileGrid.h"

namespace game
{
class WorldGenerator
{
 public:
  static constexpr sf::Vector2i kChunkSize{48, 24};

  static constexpr int kSurfaceRows = 16;
  static constexpr int kUndergroundDepth = 2048;
  static constexpr int kWorldRows = kSurfaceRows + kUndergroundDepth;

  [[nodiscard]] static int SurfaceRow(std::uint32_t seed, int column);
  [[nodiscard]] static Tile TileAt(std::uint32_t seed, sf::Vector2i cell);
  [[nodiscard]] static TileGrid Generate(std::uint32_t seed, int first_column, int first_row = 0);
};
}  // namespace game

#endif
