// DrawMiniMap은 현재 카메라 주변 지형과 성채 위치를 UI에 표시한다.
#ifndef GAME_MINI_MAP_H_
#define GAME_MINI_MAP_H_

#include <SFML/Graphics/View.hpp>
#include <SFML/System/Vector2.hpp>

namespace sf                                // 아래 선언은 함수 인자의 참조 타입을 알린다. 실제 SFML 타입 정의는 MiniMap.cpp가 포함한다.
{
class Font;                                 // SFML 폰트 타입의 이름만 미리 알린다.
class RenderTarget;                         // 창이나 렌더 텍스처에 그리기 위한 SFML 렌더 대상 타입이다.
}  // namespace sf

namespace game
{
class WorldMap;                             // 게임 지형 지도 또는 타일 배치.

[[nodiscard]] bool MiniMapContains(sf::Vector2f ui_size, sf::Vector2f point);  // 미니맵의 영역을 논리 UI 좌표에서 검사한다. PlayScene은 건설 입력이 이 영역에 닿으면 건설 후보에서 제외한다.

void DrawMiniMap(sf::RenderTarget& target, const WorldMap& world,  // 지형·카메라·성채 위치를 작은 지도에 표시.
                 const sf::View& camera, sf::Vector2f ui_size,  // 카메라. 화면 표시 좌표 크기.
                 const sf::Font& font, sf::Vector2f fortress,  // 폰트. 성채.
                 bool integer_scale = false);  // 정수 크기 배율.
}  // namespace game

#endif
