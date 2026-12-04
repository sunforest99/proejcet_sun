// 시작 구역 준비, 카메라 주변 청크, 채굴 기록, 지표면과 지형 렌더링을 관리한다.

#include "WorldMap.h"
#include "game/JourneyProgress.h"

#include <cmath>

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/VertexArray.hpp>
#include <algorithm>
#include <optional>
#include <stdexcept>

#include "WorldGenerator.h"

namespace game
{
namespace
{
constexpr int kSearchRadius = 17;           // 탐색 반경.
constexpr int kResourceRange = 8;           // 보급 자원 범위.
constexpr int kDepotSpacingKm = 20;
constexpr int kFirstGateKm = 80;
constexpr int kDepotSpacingTiles = kDepotSpacingKm * 5 / 2;
constexpr int kGateDistanceTiles = kFirstGateKm * 5 / 2;
constexpr int kPlayerHeight = 2;            // 플레이어 높이.
constexpr auto kChunkSize = WorldGenerator::kChunkSize;  // 타일을 묶은 지형 구역 크기.
constexpr int kLastChunkRow = (WorldGenerator::kWorldRows - 1) / kChunkSize.y;  // 마지막 타일을 묶은 지형 구역 타일 행.

int ChunkIndex(int tile, int extent)        // 타일을 청크 축 인덱스로 변환.
{
  return tile / extent - (tile % extent < 0 ? 1 : 0);
}

sf::Vector2i ChunkFor(sf::Vector2i cell)    // 월드 타일이 속한 청크 좌표 계산.
{
  return {ChunkIndex(cell.x, kChunkSize.x), ChunkIndex(cell.y, kChunkSize.y)};
}

bool HasLevelGround(const TileGrid& grid, int x, int ground, int clearance)  // 지면 높이와 위쪽 빈 공간 확인.
{
  if (!grid.Contains({x, ground - clearance}) ||
      grid.Get({x, ground}) == Tile::Empty)
    return false;
  for (int y = ground - clearance; y < ground; ++y)  // 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    if (grid.Get({x, y}) != Tile::Empty) return false;
  return true;
}

std::optional<WorldMap::Start> CheckStart(const TileGrid& grid, int x,  // 시작 자리의 공간·지면·자원 검증.
                                          sf::Vector2i fortress_size)  // 성채 크기.
{
  int ground = 0;                           // 지면이며 다음 처리 조건을 판단할 때 읽는다.
  while (ground < grid.Size().y && grid.Get({x, ground}) == Tile::Empty)
    ++ground;

  if (!HasLevelGround(grid, x, ground, kPlayerHeight)) return std::nullopt;
  for (int offset = 1; offset <= fortress_size.x; ++offset)  // 기준점에서 떨어진 거리이며 다음 처리 조건을 판단할 때 읽는다.
    if (!HasLevelGround(grid, x + offset, ground, fortress_size.y))
      return std::nullopt;

  WorldMap::Start start{{x, ground}, 0, 0, false};  // This starter path stays to the left of the fortress and requires no jumping
                                                    // or mining.
  for (int offset = 1; offset <= kResourceRange; ++offset)  // 기준점에서 떨어진 거리.
  {
    const int resource_x = x - offset;      // 보급 자원 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    if (!HasLevelGround(grid, resource_x, ground, kPlayerHeight)) break;

    const auto tile = grid.Get({resource_x, ground});  // 타일.
    start.scrap += tile == Tile::Scrap;
    start.fuel += tile == Tile::Fuel;
  }
  if (start.scrap < WorldMap::kMinScrap || start.fuel < WorldMap::kMinFuel)
    return std::nullopt;
  return start;
}

void PrepareStart(TileGrid& grid, int x, sf::Vector2i fortress_size)  // 평지와 가까운 자원을 갖춘 시작 지형 보정.
{
  constexpr int kGround = 13;               // 지면.
  for (int column = x - kResourceRange; column <= x + fortress_size.x; ++column)  // 타일 열.
    for (int y = 0; y < grid.Size().y; ++y)  // 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    {
      if (y <= kGround + 2)
        grid.Set({column, y}, y < kGround ? Tile::Empty : Tile::Soil);
      else
      {
        const auto tile = grid.Get({column, y});  // 타일이며 다음 처리 조건을 판단할 때 읽는다.
        if (tile != Tile::Scrap && tile != Tile::Fuel)
          grid.Set({column, y}, Tile::Rock);
      }
    }

  grid.Set({x - 2, kGround}, Tile::Scrap);
  grid.Set({x - 3, kGround}, Tile::Scrap);
  grid.Set({x - 5, kGround}, Tile::Fuel);
  grid.Set({x - 6, kGround}, Tile::Fuel);
}

constexpr float kTilePixels = TileGrid::kTileSize;  // 타일 픽셀 수.

float TerrainAtlasX(Tile tile)              // 지형 종류에 대응하는 텍스처 열 선택.
{
  switch (tile)
  {
    case Tile::Soil:
      return 0.f;
    case Tile::Rock:
      return kTilePixels;
    case Tile::Scrap:
      return 2.f * kTilePixels;
    case Tile::Fuel:
      return 3.f * kTilePixels;
    default:
      throw std::logic_error("Tile has no terrain artwork");
  }
}

void AppendTerrainQuad(sf::VertexArray& mesh, float left, float right,  // 지형 한 칸의 그리기 정점 추가.
                       float left_top, float right_top, float bottom,  // 왼쪽 위쪽 좌표. 오른쪽 위쪽 좌표. 아래쪽 좌표.
                       float atlas_x)       // 여러 이미지를 모아둔 텍스처 가로 위치.
{
  const float top = std::min(left_top, right_top);  // 위쪽 좌표.
  const float texture_scale = kTilePixels / (bottom - top);  // 텍스처 크기 배율.
  const sf::Vertex top_left{{left, left_top},  // 위쪽 좌표 왼쪽.
                            sf::Color::White,
                            {atlas_x, (left_top - top) * texture_scale}};
  const sf::Vertex top_right{               // 위쪽 좌표 오른쪽.
      {right, right_top},
      sf::Color::White,
      {atlas_x + kTilePixels, (right_top - top) * texture_scale}};
  const sf::Vertex bottom_left{             // 아래쪽 좌표 왼쪽.
      {left, bottom}, sf::Color::White, {atlas_x, kTilePixels}};
  const sf::Vertex bottom_right{            // 아래쪽 좌표 오른쪽.
      {right, bottom}, sf::Color::White, {atlas_x + kTilePixels, kTilePixels}};
  for (auto vertex :                        // 그리기 정점.
       {top_left, top_right, bottom_right, top_left, bottom_right, bottom_left})
    mesh.append(vertex);
}
}  // namespace

WorldMap::WorldMap(std::uint32_t seed, sf::Vector2i fortress_size)  // 지형을 생성하고 성채를 배치할 수 있는 시작점을 고른다.
    : seed_(seed),
      fortress_size_(fortress_size),
      grid_(WorldGenerator::Generate(seed, 0))
{
  const int center = grid_.Size().x / 2;    // 중심 좌표이며 다음 처리 조건을 판단할 때 읽는다.
  auto start = CheckStart(grid_, center, fortress_size_);  // 시작 위치이며 다음 처리 조건을 판단할 때 읽는다.
  for (int offset = 1; !start && offset <= kSearchRadius; ++offset)  // 기준점에서 떨어진 거리이며 다음 처리 조건을 판단할 때 읽는다.
  {
    start = CheckStart(grid_, center - offset, fortress_size_);
    if (!start) start = CheckStart(grid_, center + offset, fortress_size_);
  }

  if (!start)
  {
    PrepareStart(grid_, center, fortress_size_);
    start = CheckStart(grid_, center, fortress_size_);
    if (!start)
      throw std::logic_error("Prepared starting area failed validation");
    start->prepared = true;
  }
  start_ = *start;
  fortress_start_ = TileGrid::TileToWorld(start_.ground_cell + sf::Vector2i(1, -fortress_size_.y));
}

void WorldMap::UpdateVisible(sf::Vector2f center, sf::Vector2f view_size)  // 뷰에 닿는 청크에 한 청크 여유를 더해 보관한다. 시작 청크는 별도로 유지한다.
                                                                           // 카메라 이동이 카메라 이동이나 확대 때 호출한다.
{
  const auto half = view_size / 2.f;        // 절반 크기이며 타일 좌표 변환에 전달한다.
  auto first =                              // 뷰를 포함하도록 요청할 청크 범위의 첫 좌표.
      ChunkFor(TileGrid::WorldToTile(center - half)) - sf::Vector2i(1, 1);
  auto last =                               // 뷰를 포함하도록 요청할 청크 범위의 마지막 좌표.
      ChunkFor(TileGrid::WorldToTile(center + half)) + sf::Vector2i(1, 1);
  first.y = std::max(0, first.y);
  last.y = std::min(kLastChunkRow, last.y);

  for (auto chunk_entry = nearby_.begin(); chunk_entry != nearby_.end();)  // 타일을 묶은 지형 구역 항목.
  {
    const auto [chunk_column, chunk_row] = chunk_entry->first;
    if (chunk_column < first.x || chunk_column > last.x ||
        chunk_row < first.y || chunk_row > last.y)
      chunk_entry = nearby_.erase(chunk_entry);
    else
      ++chunk_entry;
  }

  for (int y = first.y; y <= last.y; ++y)   // 세로 위치.
    for (int x = first.x; x <= last.x; ++x)  // 가로 위치.
    {
      const Chunk chunk{x, y};              // 타일을 묶은 지형 구역이며 다음 처리 조건을 판단할 때 읽는다.
      if (chunk == Chunk{0, 0} || nearby_.find(chunk) != nearby_.end())
        continue;
      nearby_.emplace(chunk, WorldGenerator::Generate(seed_, x * kChunkSize.x,
                                                      y * kChunkSize.y));
    }
}

const TileGrid* WorldMap::FindChunk(Chunk chunk) const  // 메모리에 있는 청크 조회.
{
  if (chunk == Chunk{0, 0}) return &grid_;
  const auto found = nearby_.find(chunk);   // 검색 결과이며 호출 결과를 만드는 데 쓴다.
  return found == nearby_.end() ? nullptr : &found->second;
}

std::optional<Tile> WorldMap::LoadedTile(sf::Vector2i cell) const  // 화면 그리기, 지형·카메라·성채 위치를 작은 지도에 표시, 타일의 채굴 위치를 기록하고 원래 자원 반환이 현재 보관 중인 타일을 읽는다.
{
  if (cell.y < 0 || cell.y >= WorldGenerator::kWorldRows) return std::nullopt;
  const auto chunk = ChunkFor(cell);        // 타일을 묶은 지형 구역.
  const auto* grid = FindChunk({chunk.x, chunk.y});  // 타일 격자이며 다음 처리 조건을 판단할 때 읽는다.
  const sf::Vector2i local{cell.x - chunk.x * kChunkSize.x,  // 청크 또는 성채 내부 좌표이며 다음 처리 조건을 판단할 때 읽는다.
                           cell.y - chunk.y * kChunkSize.y};
  if (!grid || !grid->Contains(local)) return std::nullopt;
  return ApplyMining(cell, grid->Get(local));
}

Tile WorldMap::ApplyMining(sf::Vector2i cell, Tile tile) const  // 청크의 원본 타일에 첫 관문과 채굴 기록을 반영해 현재 상태를 구한다.
{
  if (IsRouteColumn(cell.x) && cell.y <= WorldGenerator::kSurfaceRows)
  {
    const int surface = SurfaceRow(cell.x);
    if (cell.y < surface) return Tile::Empty;
    if (cell.y == surface)
    {
      const Tile supply = RouteSupplyAt(cell.x);
      if (supply != Tile::Empty)
        return mined_cells_.count({cell.x, cell.y}) ? Tile::Soil : supply;
    }
    if (tile == Tile::Empty) tile = Tile::Soil;
  }
  if (tile != Tile::Empty && mined_cells_.count({cell.x, cell.y}))
    return Tile::Empty;
  return tile;
}

std::optional<Tile> WorldMap::MineTile(sf::Vector2i cell)  // 주변 지형에서 보급 자원을 찾아 채집이 획득할 지형 자원을 제거할 때 호출한다.
{
  const auto tile = LoadedTile(cell);       // 타일이며 다음 처리 조건을 판단할 때 읽는다.
  if (!tile || *tile == Tile::Empty || *tile == Tile::Hull) return std::nullopt;
  if (RouteSupplyAt(cell.x) != Tile::Empty && cell.y == SurfaceRow(cell.x) &&
      mined_cells_.count({cell.x, cell.y}))
    return std::nullopt;
  mined_cells_.emplace(cell.x, cell.y);
  return tile;
}

bool WorldMap::IsRouteColumn(int column) const
{
  return gate_column_ && column > start_.ground_cell.x + fortress_size_.x;
}

Tile WorldMap::RouteSupplyAt(int column) const
{
  if (!IsRouteColumn(column)) return Tile::Empty;
  const int offset = column - (start_.ground_cell.x + 1);
  if (offset % kDepotSpacingTiles == kDepotSpacingTiles - 3) return Tile::Fuel;
  if (offset % kDepotSpacingTiles == kDepotSpacingTiles - 4) return Tile::Scrap;
  return Tile::Empty;
}

int WorldMap::SupplyYield(sf::Vector2i cell, Tile tile) const
{
  if (RouteSupplyAt(cell.x) != tile || cell.y != SurfaceRow(cell.x)) return 1;
  return tile == Tile::Fuel ? 40 : 10;
}

int WorldMap::SurfaceRow(int column) const
{
  if (start_.prepared && column >= start_.ground_cell.x - kResourceRange &&
      column <= start_.ground_cell.x + fortress_size_.x)
    return start_.ground_cell.y;

  const int row = WorldGenerator::SurfaceRow(seed_, column);
  if (!IsRouteColumn(column)) return row;

  // 주행로에는 연속 경사와 통과 가능한 단차만 남긴다.
  const int offset = column - (start_.ground_cell.x + 1);
  const int remainder = offset % kDepotSpacingTiles;
  if (remainder <= fortress_size_.x + 2 || remainder >= kDepotSpacingTiles - kResourceRange)
    return start_.ground_cell.y;
  return std::clamp(row, start_.ground_cell.y, start_.ground_cell.y + 1);
}

void WorldMap::EnableFirstGate()
{
  gate_column_ = start_.ground_cell.x + 1 + kGateDistanceTiles;
}

bool WorldMap::AtTradingPost(float x) const
{
  constexpr float spacing = kDepotSpacingTiles * kTilePixels;
  const float distance = x - fortress_start_.x;
  constexpr float reach = kResourceRange * kTilePixels;
  return distance >= -reach && std::abs(std::remainder(distance, spacing)) <= reach;
}

float WorldMap::DistanceToNextTradingPost(float x) const
{
  constexpr float spacing = kDepotSpacingTiles * kTilePixels;
  const float distance = x - fortress_start_.x;
  if (distance < 0.f) return -distance / JourneyProgress::kPixelsPerKm;
  return (spacing - std::fmod(distance, spacing)) / JourneyProgress::kPixelsPerKm;
}

bool WorldMap::AtWater(float left, float right) const
{
  if (!gate_column_) return false;
  constexpr float spacing = kDepotSpacingTiles * kTilePixels;
  const float first_spring = fortress_start_.x - 5.f * kTilePixels;
  constexpr float reach = kResourceRange * kTilePixels;
  const float index = std::max(0.f, std::ceil((left - reach - first_spring) / spacing));
  return first_spring + spacing * index <= right + reach;
}

bool WorldMap::RubbleBetween(float left, float right) const  // 프레임 갱신이 바퀴 앞의 잔해를 검사하고 지형 저항과 흔들림 계산에 쓰는 거칠기 조회가 지면 저항을 계산할 때 호출한다.
{
  if (!gate_column_) return false;
  const float start = *gate_column_ * TileGrid::kTileSize;  // 시작 위치이며 호출 결과를 만드는 데 쓴다.
  return right > start && left < start + TileGrid::kTileSize;
}

float WorldMap::RoughnessAt(float x) const  // 프레임 갱신이 지형에 따라 목표 속도와 흔들림을 계산할 때 호출한다.
{
  if (RubbleBetween(x, x + 1.f)) return 1.7f;
  const auto surface = SurfaceAt(TileGrid::WorldToTile({x, 0.f}).x);  // 지면의 좌우 높이이며 호출 결과를 만드는 데 쓴다.
  return surface.left_y == surface.right_y ? 1.f : 1.35f;
}

WorldMap::Surface WorldMap::SurfaceAt(int column) const  // 채굴 후 지면 높이와 주변 높이 차이를 반영한다. 이동과 렌더링에서 같은 지표면을 사용한다.
                                                         // 특정 월드 X 좌표의 지면 높이 조회, 성채 지면 검사, 지형 렌더링이 한 열의 경사를 읽는다.
{
  constexpr float kTile = TileGrid::kTileSize;  // 타일이며 호출 결과를 만드는 데 쓴다.
  const int low_row = SurfaceRow(column);   // 낮은 쪽 타일 행이며 다음 처리 조건을 판단할 때 읽는다.
  int remaining_row = low_row;              // 남은 타일 행이며 다음 처리 조건을 판단할 때 읽는다.
  if (RouteSupplyAt(column) == Tile::Empty)
    while (mined_cells_.count({column, remaining_row})) ++remaining_row;
  const float base = remaining_row * kTile;  // 기준이며 다음 처리 조건을 판단할 때 읽는다.
  if (gate_column_ == column) return {base - kTile, base - kTile, base};
  if (remaining_row != low_row) return {base, base, base};

  if (!mined_cells_.empty())
  {
    const auto IsShallowCut = [&](int neighbor)  // 이웃 칸이 한 타일만 채굴됐는지 확인.
    {
      return RouteSupplyAt(neighbor) == Tile::Empty && SurfaceRow(neighbor) == low_row &&
             mined_cells_.count({neighbor, low_row}) &&
             !mined_cells_.count({neighbor, low_row + 1});
    };
    const bool cut_left = IsShallowCut(column - 1);  // 채굴로 낮아진 지형 왼쪽이며 다음 처리 조건을 판단할 때 읽는다.
    const bool cut_right = IsShallowCut(column + 1);  // 채굴로 낮아진 지형 오른쪽이며 다음 처리 조건을 판단할 때 읽는다.
    if (cut_left != cut_right)
      return {base + (cut_left ? kTile : 0.f), base + (cut_right ? kTile : 0.f),
              base};
  }

  const int protected_left =                // 보호 구역 왼쪽.
      start_.ground_cell.x - (start_.prepared ? kResourceRange : 0);
  const int protected_right = start_.ground_cell.x + fortress_size_.x;  // 보호 구역 오른쪽이며 다음 처리 조건을 판단할 때 읽는다.
  for (const int side : {-1, 1})            // 방향 부호이며 호출 결과를 만드는 데 쓴다.
  {
    for (int distance = 1; distance <= kMaxRampTiles; ++distance)  // 거리이며 다음 처리 조건을 판단할 때 읽는다.
    {
      const int high_column = column + side * distance;  // 높은 쪽 타일 열.
      const int rise = low_row - SurfaceRow(high_column);  // 올라야 할 높이이며 다음 처리 조건을 판단할 때 읽는다.
      if (rise == 0) continue;
      if (rise < distance || rise > kMaxRampTiles) break;

      const int last_low = high_column - side * rise;  // 마지막 낮은 쪽이며 다음 처리 조건을 판단할 때 읽는다.
      if (SurfaceRow(last_low) != low_row ||
          mined_cells_.count({high_column, low_row - rise}) ||
          mined_cells_.count({high_column - side, low_row}) ||
          mined_cells_.count({last_low, low_row}))
        break;
      const int first_low = high_column - side;  // 첫 번째 낮은 쪽이며 다음 처리 조건을 판단할 때 읽는다.
      if (std::min(first_low, last_low) <= protected_right &&
          std::max(first_low, last_low) >= protected_left)
        break;

      const float high = base - (rise - distance + 1) * kTile;  // 높은 쪽이며 호출 결과를 만드는 데 쓴다.
      return side < 0 ? Surface{high, high + kTile, base}
                      : Surface{high + kTile, high, base};
    }
  }
  return {base, base, base};
}

float WorldMap::GroundAt(float x) const     // Fortress의 바퀴·다리 자세 계산에서 월드 X의 지면 높이가 필요할 때 사용한다.
{
  const int column = TileGrid::WorldToTile({x, 0.f}).x;  // 타일 열이며 호출 결과를 만드는 데 쓴다.
  return SurfaceAt(column).Height(x - column * TileGrid::kTileSize);
}

void WorldMap::Draw(sf::RenderTarget& target,  // 화면 그리기에서 지형 아틀라스를 받아 현재 뷰에 보이는 월드를 그린다.
                    const sf::Texture& terrain_atlas) const  // 지형 여러 이미지를 모아둔 텍스처.
{
  sf::VertexArray terrain(sf::PrimitiveType::Triangles);  // 지형.
  const auto& view = target.getView();      // 카메라가 보는 영역.
  const auto half_size = view.getSize() / 2.f;  // 절반 크기 크기.
  const auto first = TileGrid::WorldToTile(view.getCenter() - half_size);  // 뷰를 포함하도록 요청할 청크 범위의 첫 좌표.
  const auto last = TileGrid::WorldToTile(view.getCenter() + half_size);  // 뷰를 포함하도록 요청할 청크 범위의 마지막 좌표.
  if (first.y <= WorldGenerator::kSurfaceRows)
  {
    for (int x = first.x; x <= last.x; ++x)  // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    {
      const auto surface = SurfaceAt(x);    // 지면의 좌우 높이이며 다음 처리 조건을 판단할 때 읽는다.
      if (std::min(surface.left_y, surface.right_y) >= surface.base_y) continue;
      const float left = x * kTilePixels;   // 왼쪽.
      const float right = left + kTilePixels;  // 오른쪽.
      if (gate_column_ == x)
      {
        constexpr float kRubbleAtlasX = 4.f * kTilePixels;  // 바퀴를 막는 잔해 여러 이미지를 모아둔 텍스처 가로 위치.
        AppendTerrainQuad(terrain, left, right, surface.left_y, surface.right_y,
                          surface.base_y, kRubbleAtlasX);
      }
      else
        AppendTerrainQuad(terrain, left, right, surface.left_y, surface.right_y,
                          surface.base_y, TerrainAtlasX(Tile::Soil));
    }
  }

  const auto first_chunk = ChunkFor(first);  // 첫 번째 타일을 묶은 지형 구역.
  const auto last_chunk = ChunkFor(last);   // 마지막 타일을 묶은 지형 구역.
  for (int chunk_y = std::max(0, first_chunk.y);  // 타일을 묶은 지형 구역 세로 위치.
       chunk_y <= std::min(kLastChunkRow, last_chunk.y); ++chunk_y)
    for (int chunk_x = first_chunk.x; chunk_x <= last_chunk.x; ++chunk_x)  // 타일을 묶은 지형 구역 가로 위치.
    {
      const auto* grid = FindChunk({chunk_x, chunk_y});  // 타일 격자이며 다음 처리 조건을 판단할 때 읽는다.
      if (!grid) continue;

      const sf::Vector2i origin{chunk_x * kChunkSize.x, chunk_y * kChunkSize.y};  // 좌표 원점.
      const int left = std::max(first.x, origin.x);  // 왼쪽.
      const int right = std::min(last.x, origin.x + grid->Size().x - 1);  // 오른쪽.
      const int top = std::max(first.y, origin.y);  // 위쪽 좌표.
      const int bottom = std::min({last.y, origin.y + grid->Size().y - 1,  // 아래쪽 좌표.
                                   WorldGenerator::kWorldRows - 1});
      for (int x = left; x <= right; ++x)   // 가로 위치.
      {
        const auto surface = SurfaceAt(x);  // 지면의 좌우 높이.
        for (int y = top; y <= bottom; ++y)  // 세로 위치.
        {
          const sf::Vector2i cell{x, y};    // 타일 칸.
          const auto tile = ApplyMining(cell, grid->Get(cell - origin));  // 타일이며 다음 처리 조건을 판단할 때 읽는다.
          if (tile == Tile::Empty) continue;

          const auto position = TileGrid::TileToWorld(cell);  // 위치.
          const float bottom = position.y + kTilePixels;  // 아래쪽 좌표.
          const bool cut_surface =          // 채굴로 낮아진 지형 지면의 좌우 높이.
              position.y == surface.base_y &&
              std::max(surface.left_y, surface.right_y) > surface.base_y;
          AppendTerrainQuad(terrain, position.x, position.x + kTilePixels,
                            cut_surface ? surface.left_y : position.y,
                            cut_surface ? surface.right_y : position.y, bottom,
                            TerrainAtlasX(tile));
        }
      }
    }
  target.draw(terrain, sf::RenderStates(&terrain_atlas));

  if (gate_column_)
  {
    const int first_stop_column = start_.ground_cell.x + 1;
    const int first_stop = std::max(0, static_cast<int>(std::ceil(
        (first.x - first_stop_column) / static_cast<float>(kDepotSpacingTiles))));
    for (int column = first_stop_column + first_stop * kDepotSpacingTiles;
         column - 5 <= last.x; column += kDepotSpacingTiles)
    {
      const float x = column * kTilePixels;
      const float ground = GroundAt(x);
      sf::RectangleShape pole({3.f, 33.f});
      pole.setPosition({x, ground - 33.f});
      pole.setFillColor(sf::Color(170, 152, 120));
      target.draw(pole);
      sf::RectangleShape sign({22.f, 11.f});
      sign.setPosition({x - 9.f, ground - 34.f});
      sign.setFillColor(sf::Color(229, 179, 75));
      target.draw(sign);

      const int spring = column - 5;
      sf::RectangleShape water({kTilePixels, kTilePixels / 4.f});
      water.setPosition({spring * kTilePixels, SurfaceAt(spring).left_y - kTilePixels / 4.f});
      water.setFillColor(sf::Color(73, 163, 218));
      target.draw(water);
    }
  }
}
}  // namespace game
