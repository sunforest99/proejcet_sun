#ifndef FRAMEWORK_COLLISION_H_
#define FRAMEWORK_COLLISION_H_

#include <SFML/Graphics/Rect.hpp>

#include <vector>

#include "Transform.h"

namespace framework
{
class Collider;
class Physics;

struct MoveResult
{
  bool hit_wall = false;
  bool hit_ceiling = false;
  bool grounded = false;
};

// Solids are static world-space rectangles; start outside their interiors.
[[nodiscard]] MoveResult MoveAndSlide(Transform& transform, Physics& physics,
                                     const Collider& collider,
                                     const std::vector<sf::FloatRect>& solids,
                                     float delta_seconds);
}  // namespace framework

#endif
