// 카메라가 보는 구역의 타일을 축소해 그리고 성채 위치와 화면 범위를 표시한다.

#include "MiniMap.h"

#include <SFML/Graphics/CircleShape.hpp>
#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/Text.hpp>
#include <SFML/Graphics/VertexArray.hpp>

#include <algorithm>
#include <string>

#include "game/world/WorldGenerator.h"
#include "game/world/WorldMap.h"
#include "framework/UICamera.h"

namespace game
{
namespace
{
constexpr sf::Vector2i kMapTiles{64, 36};   // 지도 또는 타일 배치 타일 목록.
constexpr float kTilePixels = 3.f;          // 타일 픽셀 수.
constexpr float kMargin = 16.f;             // 여유 거리.
constexpr sf::Color kFrameColor(144, 164, 190);  // 프레임 색.
constexpr float kCoordinateGap = 4.f;       // 좌표 간격.
constexpr float kCoordinateHeight = 25.f;   // 좌표 높이.

sf::FloatRect MapPanel(sf::Vector2f ui_size)  // 논리 화면 크기에서 미니맵 패널 위치 결정.
{
  const auto size = sf::Vector2f(kMapTiles) * kTilePixels;  // 크기이며 호출 결과를 만드는 데 쓴다.
  return {{ui_size.x - size.x - kMargin, kMargin}, size};
}

sf::Color MapColor(Tile tile)               // 지형 종류에 맞는 미니맵 색 결정.
{
  switch (tile)
  {
    case Tile::Soil: return sf::Color(106, 78, 65);
    case Tile::Rock: return sf::Color(73, 80, 96);
    case Tile::Scrap: return sf::Color(229, 164, 65);
    case Tile::Fuel: return sf::Color(53, 185, 166);
    default: return sf::Color::Transparent;
  }
}

void AppendTile(sf::VertexArray& vertices, sf::Vector2f start, sf::Color color)  // 타일을 그릴 삼각형 추가.
{
  const auto top_right = start + sf::Vector2f(kTilePixels, 0.f);  // 위쪽 좌표 오른쪽.
  const auto bottom_left = start + sf::Vector2f(0.f, kTilePixels);  // 아래쪽 좌표 왼쪽.
  const auto bottom_right = start + sf::Vector2f(kTilePixels, kTilePixels);  // 아래쪽 좌표 오른쪽.
  vertices.append({start, color});
  vertices.append({top_right, color});
  vertices.append({bottom_right, color});
  vertices.append({start, color});
  vertices.append({bottom_right, color});
  vertices.append({bottom_left, color});
}

void DrawMarker(sf::RenderTarget& target, sf::FloatRect panel, sf::Vector2f position,  // 미니맵 위치에 표식 그리기.
                sf::Color color)            // 색.
{
  constexpr float kRadius = 3.f;            // 반경.
  if (!panel.contains(position - sf::Vector2f(kRadius, kRadius)) ||
      !panel.contains(position + sf::Vector2f(kRadius, kRadius)))
    return;

  sf::CircleShape marker(kRadius);          // 표식.
  marker.setOrigin({kRadius, kRadius});
  marker.setPosition(position);
  marker.setFillColor(color);
  target.draw(marker);
}
}  // namespace

bool MiniMapContains(sf::Vector2f ui_size, sf::Vector2f point)  // 그릴 때와 같은 패널 경계로 입력을 검사한다.
                                                                // 클릭 좌표 변환이 미니맵과 좌표 표시줄 위의 건설 클릭을 제외할 때 호출한다.
{
  const auto panel = MapPanel(ui_size);     // 화면 패널이며 호출 결과를 만드는 데 쓴다.
  const sf::FloatRect coordinates(          // 좌표 목록이며 호출 결과를 만드는 데 쓴다.
      panel.position + sf::Vector2f(0.f, panel.size.y + kCoordinateGap),
      {panel.size.x, kCoordinateHeight});
  return panel.contains(point) || coordinates.contains(point);
}

void DrawMiniMap(sf::RenderTarget& target, const WorldMap& world, const sf::View& camera,  // 보이는 월드 타일을 미니맵의 논리 UI 좌표로 줄여 그린다.
                                                                                           // 화면 그리기가 성채와 지형을 그린 뒤 현재 위치를 UI에 표시할 때 호출한다.
                 sf::Vector2f ui_size, const sf::Font& font, sf::Vector2f fortress, bool integer_scale)  // 화면 표시 좌표 크기. 폰트. 성채. 정수 크기 배율.
{
  const auto panel = MapPanel(ui_size);     // 화면 패널이며 호출 결과를 만드는 데 쓴다.
  const auto camera_tile = TileGrid::WorldToTile(camera.getCenter());  // 카메라 타일.
  auto first = camera_tile - kMapTiles / 2;  // 첫 번째.
  first.y = std::clamp(first.y, 0, WorldGenerator::kWorldRows - kMapTiles.y);
  const auto world_start = TileGrid::TileToWorld(first);  // first는 미니맵이 표시하는 첫 타일이다. 월드 픽셀에서 이 원점을 뺀 뒤 패널 배율을 적용한다.
  const float scale = kTilePixels / TileGrid::kTileSize;  // 월드 픽셀을 미니맵 픽셀로 줄이는 비율.
  const auto ToMiniMap = [&](sf::Vector2f position)  // 월드 좌표를 미니맵 패널 안의 좌표로 변환.
  {
    return panel.position + (position - world_start) * scale;
  };

  framework::UICamera::Apply(target, ui_size, integer_scale);

  sf::RectangleShape frame(panel.size);     // 프레임.
  frame.setPosition(panel.position);
  frame.setFillColor(sf::Color(24, 33, 49));
  target.draw(frame);

  sf::VertexArray terrain(sf::PrimitiveType::Triangles);  // 지형.
  for (int y = 0; y < kMapTiles.y; ++y)     // 세로 위치.
    for (int x = 0; x < kMapTiles.x; ++x)   // 가로 위치.
    {
      const auto tile = world.LoadedTile(first + sf::Vector2i(x, y));  // 타일이며 다음 처리 조건을 판단할 때 읽는다.
      if (!tile || *tile == Tile::Empty) continue;

      const auto top_left = panel.position + sf::Vector2f(x * kTilePixels, y * kTilePixels);  // 위쪽 좌표 왼쪽.
      AppendTile(terrain, top_left, MapColor(*tile));
    }
  target.draw(terrain);

  const sf::FloatRect camera_box(ToMiniMap(camera.getCenter() - camera.getSize() / 2.f),  // 카메라 사각형 범위이며 다음 처리 조건을 판단할 때 읽는다.
                                camera.getSize() * scale);
  if (const auto clipped = panel.findIntersection(camera_box))  // 잘라낸 교차 영역.
  {
    sf::RectangleShape visible(clipped->size);  // 화면에 보이는.
    visible.setPosition(clipped->position);
    visible.setFillColor(sf::Color::Transparent);
    visible.setOutlineColor(sf::Color(214, 233, 247));
    visible.setOutlineThickness(-1.f);
    target.draw(visible);
  }

  DrawMarker(target, panel, ToMiniMap(fortress), sf::Color(248, 161, 91));

  frame.setFillColor(sf::Color::Transparent);
  frame.setOutlineColor(kFrameColor);
  frame.setOutlineThickness(-1.f);
  target.draw(frame);

  sf::RectangleShape coordinate_bar({panel.size.x, kCoordinateHeight});  // 좌표 표시줄.
  coordinate_bar.setPosition(panel.position + sf::Vector2f(0.f, panel.size.y + kCoordinateGap));
  coordinate_bar.setFillColor(sf::Color(24, 33, 49));
  target.draw(coordinate_bar);

  sf::Text coordinates(font, "X: " + std::to_string(camera_tile.x) +  // 좌표 목록.
                             "   Y: " + std::to_string(-camera_tile.y), 15);
  const auto text_bounds = coordinates.getLocalBounds();  // 출력할 글자 영역 경계.
  coordinates.setOrigin(text_bounds.position + text_bounds.size / 2.f);
  coordinates.setPosition(coordinate_bar.getPosition() + coordinate_bar.getSize() / 2.f);
  coordinates.setFillColor(sf::Color(214, 233, 247));
  target.draw(coordinates);
  target.setView(camera);
}
}  // namespace game
