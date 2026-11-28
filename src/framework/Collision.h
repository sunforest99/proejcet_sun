/*=====================================================================
 * MoveAndSlide() | 움직이는 사각형을 정적인 벽, 바닥, 천장에 맞춰 멈춘다.
 * Physics의 이동량을 X축과 Y축 순서로 검사하고, 막힌 축의 속도를 0으로 만든다.
 * MoveResult에서 벽, 천장, 바닥 접촉을 확인한다. 이미 겹친 상태에서 시작하는
 * 객체는 호출자가 먼저 분리하고, 트리거는 차단 목록에서 제외한다.
 *==================================================================== */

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
