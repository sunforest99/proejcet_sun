// 시드와 타일 좌표에서 지형 높이와 자원을 결정해 필요한 청크를 만든다.

#include "WorldGenerator.h"

#include <cstdlib>

namespace game
{
namespace
{
constexpr int kPlateauWidth = 12;           // 평평한 지표 구역 너비.

std::uint32_t Hash(std::uint32_t seed, int coordinate)  // 시드와 좌표로 반복 가능한 의사 난수 생성.
{
  auto value = seed ^ (static_cast<std::uint32_t>(coordinate) * 0x9e3779b9u);  // 읽은 값이며 호출 결과를 만드는 데 쓴다.
  value ^= value >> 16;
  value *= 0x7feb352du;
  value ^= value >> 15;
  value *= 0x846ca68bu;
  return value ^ (value >> 16);
}

int FloorDivide(int value, int divisor)     // 음수도 낮은 쪽 정수로 나눔.
{
  return value / divisor - (value % divisor < 0 ? 1 : 0);
}

Tile SurfaceTile(std::uint32_t seed, int column)  // 지표 칸의 재료 결정.
{
  const auto roll = Hash(seed ^ 0x68bc21ebu, column) % 10;  // 타일의 지형 또는 자원을 선택하는 데 쓰는 좌표 기반 의사 난수.
  if (roll < 3) return Tile::Scrap;
  if (roll < 6) return Tile::Fuel;
  return Tile::Soil;
}

Tile UndergroundTile(std::uint32_t seed, int column, int row)  // 깊이와 광맥 위치로 지하 타일 종류 결정.
{
  constexpr int kVeinWidth = 7;             // 광맥 너비.
  constexpr int kVeinHeight = 5;            // 광맥 높이.
  const int region_x = FloorDivide(column, kVeinWidth);  // 생성 구역 가로 위치.
  const int region_y = row / kVeinHeight;   // 생성 구역 세로 위치.
  const auto vein = Hash(Hash(seed ^ 0x4eff7383u, region_x), region_y);  // 광맥이며 다음 처리 조건을 판단할 때 읽는다.
  if (vein % 10 >= 6) return Tile::Rock;

  const int local_x = column - region_x * kVeinWidth;  // 청크 또는 성채 내부 좌표 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
  const int local_y = row % kVeinHeight;    // 청크 또는 성채 내부 좌표 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
  const int center_x = 2 + static_cast<int>((vein >> 8) % 3);  // 중심 좌표 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
  const int center_y = 1 + static_cast<int>((vein >> 12) % 3);  // 중심 좌표 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
  const int radius = 1 + static_cast<int>((vein >> 16) & 1u);  // 반경이며 다음 처리 조건을 판단할 때 읽는다.
  if (std::abs(local_x - center_x) + std::abs(local_y - center_y) > radius)
    return Tile::Rock;

  return (vein >> 20) & 1u ? Tile::Scrap : Tile::Fuel;
}

Tile ColumnTile(std::uint32_t seed, sf::Vector2i cell, int surface)  // 지표 높이를 기준으로 한 칸의 지형 종류 결정.
{
  if (cell.y < surface || cell.y >= WorldGenerator::kWorldRows)
    return Tile::Empty;

  const int depth = cell.y - surface;       // 깊이이며 다음 처리 조건을 판단할 때 읽는다.
  if (depth == 0) return SurfaceTile(seed, cell.x);
  return depth <= 2 ? Tile::Soil : UndergroundTile(seed, cell.x, cell.y);
}
}  // namespace

int WorldGenerator::SurfaceRow(std::uint32_t seed, int column)  // 해당 열에 생성되는 기본 지표 행 계산.
{
  constexpr int kMinSurfaceRow = 11;        // 최소 지면의 좌우 높이 타일 행이며 호출 결과를 만드는 데 쓴다.
  return kMinSurfaceRow +
         static_cast<int>(Hash(seed, FloorDivide(column, kPlateauWidth)) %
                          (WorldGenerator::kSurfaceRows - kMinSurfaceRow));
}

Tile WorldGenerator::TileAt(std::uint32_t seed, sf::Vector2i cell)  // 시드와 좌표로 원래 타일 종류 계산.
{
  return ColumnTile(seed, cell, SurfaceRow(seed, cell.x));
}

TileGrid WorldGenerator::Generate(std::uint32_t seed, int first_column,  // 청크의 로컬 열과 행을 first_column, first_row 기준 전역 타일 좌표로 바꿔 생성한다.
                                                                         // WorldMap 생성자와 카메라 근처 청크만 메모리에 유지가 시작 청크와 추가 청크를 만들 때 호출한다.
                                  int first_row)  // 첫 번째 타일 행.
{
  TileGrid grid(kChunkSize);                // 타일 격자이며 다음 처리 조건을 판단할 때 읽는다.
  for (int x = 0; x < grid.Size().x; ++x)   // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
  {
    const int world_x = first_column + x;   // 게임 지형 가로 위치.
    const int surface = SurfaceRow(seed, world_x);  // 지면의 좌우 높이.

    for (int y = 0; y < grid.Size().y; ++y)  // 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    {
      const int world_y = first_row + y;    // 게임 지형 세로 위치.
      const auto tile = ColumnTile(seed, {world_x, world_y}, surface);  // 타일이며 다음 처리 조건을 판단할 때 읽는다.
      if (tile != Tile::Empty) grid.Set({x, y}, tile);
    }
  }
  return grid;
}
}  // namespace game
