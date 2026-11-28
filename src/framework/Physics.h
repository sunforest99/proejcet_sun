#ifndef PHYSICS_H_
#define PHYSICS_H_

#include <SFML/System/Vector2.hpp>

#include "Transform.h"

namespace framework
{
class Physics
{
 public:
  sf::Vector2f velocity_{};
  sf::Vector2f acceleration_{};

  void Update(Transform& transform, float deltaSeconds)
  {
    transform.move(GetStep(deltaSeconds));
  }
  [[nodiscard]] sf::Vector2f GetStep(float delta_seconds)
  {
    velocity_ += acceleration_ * delta_seconds;
    return velocity_ * delta_seconds;
  }
};
}  // namespace framework

#endif
