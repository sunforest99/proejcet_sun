#ifndef GAME_FORTRESS_ANIMATION_H_
#define GAME_FORTRESS_ANIMATION_H_

#include "FortressMap.h"

namespace framework
{
class Resources;
}

namespace game
{
class FortressAnimation
{
 public:
  explicit FortressAnimation(framework::Resources& resources);
  void Update(float delta_seconds);
  [[nodiscard]] const FortressArt& Art() const { return art_; }

 private:
  FortressArt art_;
};
}  // namespace game

#endif
