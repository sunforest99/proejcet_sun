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
class RenderTarget;                         // 창이나 렌더 텍스처에 그리기 위한 SFML 렌더 대상 타입이다.
class Texture;                              // 그리기에 쓰는 SFML 텍스처 타입의 이름만 미리 알린다.
}  // namespace sf

namespace game
{
class WorldMap                              // 시작 청크를 유지하고 화면 근처 청크와 채굴 변경분을 관리하는 월드 상태다.
{
 public:
  struct Start                              // 배치 기준 지면 타일과 주변 보급품 개수를 담는다. prepared는 시작점 검증을 위해 지형을 보정했는지 나타낸다.
  {
    sf::Vector2i ground_cell;               // 시작 성채의 위치를 계산하고 WorldMap에서 관문 기준으로 사용한다.
    int scrap;                              // 시작 구역에서 확보한 고철 타일 수이며 PlayScene 생성자의 로그와 테스트가 읽는다.
    int fuel;                               // 시작 구역에서 확보한 연료 타일 수이며 PlayScene 생성자의 로그와 테스트가 읽는다.
    bool prepared;                          // 생성자가 강제로 시작 지형을 준비했을 때 설정하고 열 전체에서 사용할 지표 시작점·끝점 계산이 보호 구역을 계산할 때 읽는다.
  };

  struct Surface                            // 한 타일 열의 지표면이다. 왼쪽과 오른쪽 높이는 월드 픽셀이며 base_y는 기본 타일의 윗변이다.
  {
    float left_y;                           // 타일 양끝 높이로 열 안의 지면 높이 계산이 열 왼쪽에서 오른쪽까지 지면 높이를 보간하는 데 쓴다.
    float right_y;                          // 타일 양끝 높이로 열 안의 지면 높이 계산의 보간 끝값이며 화면 그리기에서 타일 윗면을 그릴 때 쓴다.
    float base_y;                           // 화면 그리기에서 경사진 윗면과 아래의 기본 타일을 나누는 기준이 된다.

    [[nodiscard]] float Height(float offset) const  // 타일 양끝 높이로 열 안의 지면 높이 계산.
    {
      return left_y + (right_y - left_y) * (offset / TileGrid::kTileSize);
    }
  };

  static constexpr int kMaxRampTiles = 2;   // 최대 경사 타일 목록.
  static constexpr int kMinScrap = 2;       // 최소 고철.
  static constexpr int kMinFuel = 2;        // 최소 연료.

  explicit WorldMap(std::uint32_t seed, sf::Vector2i fortress_size = {6, 5});  // 지형을 생성하고 성채를 배치할 수 있는 시작점을 고른다.
  [[nodiscard]] const TileGrid& Grid() const { return grid_; }  // 카메라가 멀어져도 메모리에 남는 시작 청크를 돌려준다.
  [[nodiscard]] const Start& Spawn() const { return start_; }  // 시작 위치 조회.
  [[nodiscard]] sf::Vector2f FortressStart() const { return fortress_start_; }
  void UpdateVisible(sf::Vector2f center, sf::Vector2f view_size);  // 카메라 근처 청크만 메모리에 유지.
  [[nodiscard]] std::optional<Tile> LoadedTile(sf::Vector2i cell) const;  // 메모리에 있는 타일에 채굴 상태를 반영해 조회.
  [[nodiscard]] std::optional<Tile> MineTile(sf::Vector2i cell);  // 타일의 채굴 위치를 기록하고 원래 자원 반환.
  [[nodiscard]] Surface SurfaceAt(int column) const;  // 열 전체에서 사용할 지표 시작점·끝점 계산.
  [[nodiscard]] float GroundAt(float x) const;  // 특정 월드 X 좌표의 지면 높이 조회.
  void EnableFirstGate();                   // 시작 성채 오른쪽에 첫 관문 지형 적용.
  [[nodiscard]] bool AtTradingPost(float x) const;
  [[nodiscard]] float DistanceToNextTradingPost(float x) const;
  [[nodiscard]] int SupplyYield(sf::Vector2i cell, Tile tile) const;
  [[nodiscard]] bool AtWater(float left, float right) const;  // 성채 아래의 수원 확인.
  [[nodiscard]] bool RubbleBetween(float left, float right) const;  // 진행 방향에 바퀴를 막는 잔해가 있는지 확인.
  [[nodiscard]] float RoughnessAt(float x) const;  // 지형 저항과 흔들림 계산에 쓰는 거칠기 조회.
  void Draw(sf::RenderTarget& target, const sf::Texture& terrain_atlas) const;  // 카메라가 보는 지형을 그린다.

 private:
  friend class JourneySave;
  using Chunk = std::pair<int, int>;        // 청크의 가로·세로 인덱스 쌍이다.

  [[nodiscard]] bool IsRouteColumn(int column) const;
  [[nodiscard]] Tile RouteSupplyAt(int column) const;
  [[nodiscard]] int SurfaceRow(int column) const;  // 해당 열에 생성되는 기본 지표 행 계산.
  [[nodiscard]] Tile ApplyMining(sf::Vector2i cell, Tile tile) const;  // 채굴과 관문 상태를 원래 타일에 반영.
  [[nodiscard]] const TileGrid* FindChunk(Chunk chunk) const;  // 메모리에 있는 청크 조회.

  std::uint32_t seed_;                      // 카메라 근처 청크만 메모리에 유지에서 주변 청크를 생성할 때 사용한다.
  sf::Vector2i fortress_size_;              // 생성자의 시작 공간 검증과 열 전체에서 사용할 지표 시작점·끝점 계산의 시작 구역 보호 범위 계산에 쓰인다.
  TileGrid grid_;                           // grid_는 시작 청크, nearby_는 화면 근처의 가변 청크 집합이다.
                                            // mined_cells_는 전역 타일 좌표를 보관해 청크를 다시 생성해도 채굴 결과를 유지한다.
                                            // 메모리에 있는 청크 조회가 시작 청크를 요청받으면 반환한다.

  std::map<Chunk, TileGrid> nearby_;        // 카메라가 움직일 때 주변 청크를 추가하거나 제거한다. 타일을 찾을 때 이 목록을 조회한다.
  std::set<std::pair<int, int>> mined_cells_;  // 타일의 채굴 위치를 기록하고 원래 자원 반환에서 기록하며 채굴과 관문 상태를 원래 타일에 반영과 열 전체에서 사용할 지표 시작점·끝점 계산이 읽는다.
  sf::Vector2f fortress_start_{};  // 시작 성채의 월드 좌표.
  Start start_{};                           // 생성자가 정하고 시작 위치 조회를 통해 PlayScene이 시작 좌표를 얻는다.

  std::optional<int> gate_column_;          // 초기 이동을 막는 지형이 활성화된 경우 해당 지표 열을 기록한다.
                                            // 시작 성채 오른쪽에 첫 관문 지형 적용이 설정하며 채굴과 관문 상태를 원래 타일에 반영, 진행 방향에 바퀴를 막는 잔해가 있는지 확인, 열 전체에서 사용할 지표 시작점·끝점 계산에서 관문 지형을 반영한다.
};
}  // namespace game

#endif
