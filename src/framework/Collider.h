#ifndef COLLIDER_H_
#define COLLIDER_H_

#include <SFML/Graphics/Rect.hpp>

#include "Transform.h"

namespace framework
{
class Collider
{
 public:
  explicit Collider(sf::FloatRect local_bounds) : local_bounds_(local_bounds) {}

  [[nodiscard]] sf::FloatRect GetWorldBounds(const Transform& transform) const
  {
    return transform.getTransform().transformRect(local_bounds_);
  }

  // 충돌
  [[nodiscard]] bool Overlaps(const Transform& transform, const Collider& other,
                              const Transform& otherTransform) const
  {
    return GetWorldBounds(transform)
        .findIntersection(other.GetWorldBounds(otherTransform))
        .has_value();
  }

 private:
  sf::FloatRect local_bounds_;
};
}  // namespace framework

#endif
