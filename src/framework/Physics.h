#ifndef PHYSICS_H_
#define PHYSICS_H_

#include "Transform.h"

namespace framework
{
class Physics
{
 public:
  sf::Vector2f velocity_{};
  sf::Vector2f acceleration_{};

  void update(Transform& transform, float deltaSeconds)
  {
    velocity_ += acceleration_ * deltaSeconds;
    transform.move(velocity_ * deltaSeconds);
  }
};
}  // namespace framework

#endif
