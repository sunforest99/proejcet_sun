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
class Collider;                             // 객체의 충돌 영역과 접촉 종류를 정의한다.
class Physics;                              // 속도와 가속도를 관리한다.

struct MoveResult                           // 벽·천장·바닥에 닿았는지 반환하는 이동 결과다.
{
  bool hit_wall = false;                    // 충돌 여부 벽.
  bool hit_ceiling = false;                 // 충돌 여부 천장.
  bool grounded = false;                    // 바닥 접촉 여부.
};

[[nodiscard]] MoveResult MoveAndSlide(Transform& transform, Physics& physics,  // Solids are static world-space rectangles; start outside their interiors.
                                      const Collider& collider,  // 충돌 판정 영역.
                                      const std::vector<sf::FloatRect>& solids,  // 통과할 수 없는 충돌 사각형 목록.
                                      float delta_seconds);  // 지난 갱신 이후 경과 시간(초).
}  // namespace framework

#endif
