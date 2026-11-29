// FortressMap은 시작 성채 타일을 로컬 좌표에 두고 전달받은 변환으로 그린다.
#ifndef GAME_FORTRESS_MAP_H_
#define GAME_FORTRESS_MAP_H_

#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/System/Vector2.hpp>

#include <vector>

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
  static constexpr sf::Vector2i kSize{6, 5};

  struct Module
  {
    sf::Vector2i cell;
    sf::Vector2i size;
  };

  FortressMap();
  [[nodiscard]] static const FortressMap& Haejin();
  [[nodiscard]] sf::Vector2i Size() const { return grid_.Size(); }
  [[nodiscard]] const TileGrid& Grid() const { return grid_; }
  void Draw(sf::RenderTarget& target, sf::RenderStates states) const;

 private:
  FortressMap(const std::vector<int>& deck_widths, std::vector<Module> modules);

  TileGrid grid_{kSize};
  std::vector<Module> modules_;
};
}  // namespace game

#endif
