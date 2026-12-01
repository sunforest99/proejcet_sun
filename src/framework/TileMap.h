/*=====================================================================
 * TileMap | 텍스트 맵에서 그릴 지형과 충돌 영역을 만든다.
 * Load(path, tile_size)의 맵은 한 줄이 한 행이다.
 * '.'은 빈칸, '#'은 벽, 'P'는 시작점 하나, 'C'는 체크포인트를 뜻한다.
 * Draw()로 지형을 그리고 Solids()를 MoveAndSlide()에 넘긴다.
 *==================================================================== */

#ifndef FRAMEWORK_TILE_MAP_H_
#define FRAMEWORK_TILE_MAP_H_

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>
#include <filesystem>
#include <vector>

namespace sf
{
class RenderTarget;                         // 창이나 렌더 텍스처에 그리기 위한 SFML 렌더 대상 타입이다.
}

namespace framework
{
class TileMap                               // 테스트 씬의 벽과 체크포인트를 읽어 보관한다.
{
 public:
  [[nodiscard]] static TileMap Load(const std::filesystem::path& path,  // 문자 레벨을 읽어 벽, 시작점과 체크포인트를 구성한다.
                                    float tile_size);  // 타일 크기.
  void Draw(sf::RenderTarget& target) const;  // 맵의 벽을 그린다.

  [[nodiscard]] sf::Vector2f WorldSize() const { return world_size_; }  // 맵이 차지하는 월드 픽셀 크기 조회.
  [[nodiscard]] sf::Vector2f Spawn() const { return spawn_; }  // 시작 위치 조회.
  [[nodiscard]] const std::vector<sf::Vector2f>& Checkpoints() const  // 맵의 체크포인트 좌표 목록 조회.
  {
    return checkpoints_;
  }
  [[nodiscard]] const std::vector<sf::FloatRect>& Solids() const  // 맵의 고체 충돌 사각형 목록 조회.
  {
    return solids_;
  }

 private:
  sf::Vector2f world_size_{};               // 게임 지형 크기.
  sf::Vector2f spawn_{};                    // 시작 위치.
  std::vector<sf::Vector2f> checkpoints_;   // 통과 지점 목록.
  std::vector<sf::FloatRect> solids_;       // 통과할 수 없는 충돌 사각형 목록.
};
}  // namespace framework

#endif
