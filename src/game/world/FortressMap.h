// FortressMap은 시작 성채 타일을 로컬 좌표에 두고, 위치로 전체를 배치한다.
#ifndef GAME_FORTRESS_MAP_H_
#define GAME_FORTRESS_MAP_H_

#include <SFML/System/Vector2.hpp>

#include "TileGrid.h"

namespace sf
{
class RenderTarget;
}

namespace game
{
class FortressMap
{
 public:
  static constexpr sf::Vector2i kSize{4, 3};

  FortressMap();
  void SetPosition(sf::Vector2f position) { position_ = position; }
  [[nodiscard]] sf::Vector2f Position() const { return position_; }
  [[nodiscard]] const TileGrid& Grid() const { return grid_; }
  void Draw(sf::RenderTarget& target) const;

 private:
  TileGrid grid_{kSize};
  sf::Vector2f position_{};
};
}  // namespace game

#endif
