#include "Collision.h"

#include "Collider.h"
#include "Physics.h"

namespace framework
{
namespace
{
struct AxisMove                             // 한 축에서 허용한 이동 거리와 충돌 여부다.
{
  float distance;                           // 해당 축에서 충돌을 무시할 때 이동하려는 거리.
  bool hit = false;                         // 충돌 여부.
};

AxisMove SweepAxis(sf::FloatRect body, const std::vector<sf::FloatRect>& solids,  // 한 축에 대해 최초 충돌까지 허용할 이동량 계산.
                   float distance, bool horizontal)  // 해당 축에서 충돌을 무시할 때 이동하려는 거리. 가로.
{
  const float near = horizontal ? body.position.x : body.position.y;  // 가까운 쪽 경계이며 다음 처리 조건을 판단할 때 읽는다.
  const float far = near + (horizontal ? body.size.x : body.size.y);  // 먼 쪽 경계이며 다음 처리 조건을 판단할 때 읽는다.
  const float cross_near = horizontal ? body.position.y : body.position.x;  // 이동 방향에 수직인 축 가까운 쪽 경계이며 다음 처리 조건을 판단할 때 읽는다.
  const float cross_far = cross_near + (horizontal ? body.size.y : body.size.x);  // 이동 방향에 수직인 축 먼 쪽 경계이며 다음 처리 조건을 판단할 때 읽는다.
  AxisMove result{distance};                // 가장 가까운 장애물이 제한한 이동 거리와 충돌 여부.
  for (const auto& solid : solids)          // 통과할 수 없는 충돌 사각형.
  {
    const float solid_cross_near =          // 통과할 수 없는 충돌 사각형 이동 방향에 수직인 축 가까운 쪽 경계이며 다음 처리 조건을 판단할 때 읽는다.
        horizontal ? solid.position.y : solid.position.x;
    const float solid_cross_far =           // 통과할 수 없는 충돌 사각형 이동 방향에 수직인 축 먼 쪽 경계이며 다음 처리 조건을 판단할 때 읽는다.
        solid_cross_near + (horizontal ? solid.size.y : solid.size.x);
    if (cross_far <= solid_cross_near || cross_near >= solid_cross_far)
      continue;

    const float solid_near = horizontal ? solid.position.x : solid.position.y;  // 통과할 수 없는 충돌 사각형 가까운 쪽 경계이며 다음 처리 조건을 판단할 때 읽는다.
    const float solid_far =                 // 통과할 수 없는 충돌 사각형 먼 쪽 경계이며 다음 처리 조건을 판단할 때 읽는다.
        solid_near + (horizontal ? solid.size.x : solid.size.y);
    if (distance > 0.f && far <= solid_near &&
        solid_near - far <= result.distance)
      result = {solid_near - far, true};
    else if (distance < 0.f && near >= solid_far &&
             solid_far - near >= result.distance)
      result = {solid_far - near, true};
  }
  return result;
}
}  // namespace

MoveResult MoveAndSlide(Transform& transform, Physics& physics,  // 벽에 막힌 만큼 이동을 제한하고 접촉 결과 반환.
                        const Collider& collider,  // 충돌 판정 영역.
                        const std::vector<sf::FloatRect>& solids,  // 통과할 수 없는 충돌 사각형 목록.
                        float delta_seconds)  // 지난 갱신 이후 경과 시간(초).
{
  const auto step = physics.GetStep(delta_seconds);  // 이번 물리 갱신에 적용할 시간이며 호출 결과를 만드는 데 쓴다.
  auto bounds = collider.GetWorldBounds(transform);  // 영역 경계.
  const auto horizontal_sweep = SweepAxis(bounds, solids, step.x, true);  // 가로 해당 축의 충돌 이동 결과이며 다음 처리 조건을 판단할 때 읽는다.
  bounds.position.x += horizontal_sweep.distance;
  const auto vertical_sweep = SweepAxis(bounds, solids, step.y, false);  // 세로 해당 축의 충돌 이동 결과이며 다음 처리 조건을 판단할 때 읽는다.
  bounds.position.y += vertical_sweep.distance;
  transform.move({horizontal_sweep.distance, vertical_sweep.distance});

  if (horizontal_sweep.hit) physics.velocity_.x = 0.f;
  if (vertical_sweep.hit) physics.velocity_.y = 0.f;
  constexpr float kGroundProbe = 0.01f;     // 지면 접촉을 확인하는 가상 이동 거리.
  const bool grounded =                     // 바닥 접촉 여부이며 호출 결과를 만드는 데 쓴다.
      step.y >= 0.f && SweepAxis(bounds, solids, kGroundProbe, false).hit;
  return {horizontal_sweep.hit, vertical_sweep.hit && step.y < 0.f, (vertical_sweep.hit && step.y > 0.f) || grounded};
}
}  // namespace framework
