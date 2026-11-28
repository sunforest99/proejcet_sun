/*=====================================================================
 * Physics | 가속도로 속도를 갱신하고 이번 프레임의 이동량을 계산한다.
 * 시간 인자는 초 단위다. 자유 이동에는 Update(), 벽이나 바닥이 있는 이동에는
 * MoveAndSlide()를 사용한다. 둘 다 속도를 갱신하므로 같은 프레임에 한 번만
 * 호출한다.
 *==================================================================== */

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
