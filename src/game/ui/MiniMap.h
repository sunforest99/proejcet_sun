// DrawMiniMap은 현재 카메라 주변 지형과 성채 위치를 UI에 표시한다.
#ifndef GAME_MINI_MAP_H_
#define GAME_MINI_MAP_H_

#include <SFML/Graphics/View.hpp>
#include <SFML/System/Vector2.hpp>

namespace sf
{
class Font;
class RenderTarget;
}

namespace game
{
class WorldMap;

[[nodiscard]] bool MiniMapContains(sf::Vector2f ui_size, sf::Vector2f point);

void DrawMiniMap(sf::RenderTarget& target, const WorldMap& world, const sf::View& camera,
                 sf::Vector2f ui_size, const sf::Font& font, sf::Vector2f fortress, bool integer_scale = false);
}  // namespace game

#endif
