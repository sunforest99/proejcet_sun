// WorldGenerator는 시드와 월드 타일 좌표로 지형 구역을 생성한다.
#ifndef GAME_WORLD_GENERATOR_H_
#define GAME_WORLD_GENERATOR_H_

#include <cstdint>

#include "TileGrid.h"

namespace game
{
class WorldGenerator                        // 시드와 전역 좌표만으로 생성 결과를 결정한다. 저장 상태 없이 같은 청크를 다시 만들 수 있다.
{
 public:
  static constexpr sf::Vector2i kChunkSize{48, 24};  // 청크의 너비와 높이, 지표와 지하 범위는 모두 타일 개수 단위다.

  static constexpr int kSurfaceRows = 16;   // 지면의 좌우 높이 타일 행 목록.
  static constexpr int kUndergroundDepth = 2048;  // 지하 깊이.
  static constexpr int kWorldRows = kSurfaceRows + kUndergroundDepth;  // 게임 지형 타일 행 목록.

  [[nodiscard]] static int SurfaceRow(std::uint32_t seed, int column);  // 해당 열에 생성되는 기본 지표 행 계산.
  [[nodiscard]] static Tile TileAt(std::uint32_t seed, sf::Vector2i cell);  // 시드와 좌표로 원래 타일 종류 계산.
  [[nodiscard]] static TileGrid Generate(std::uint32_t seed, int first_column, int first_row = 0);  // 시드와 좌표에서 한 청크의 타일 생성.
};
}  // namespace game

#endif
