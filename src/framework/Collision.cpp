#include "Collision.h"

#include "Collider.h"
#include "Physics.h"

namespace framework
{
namespace
{
struct AxisMove
{
  float distance;
  bool hit = false;
};

AxisMove SweepAxis(sf::FloatRect body, const std::vector<sf::FloatRect>& solids,
                   float distance, bool horizontal)
{
  const float near = horizontal ? body.position.x : body.position.y;
  const float far = near + (horizontal ? body.size.x : body.size.y);
  const float cross_near = horizontal ? body.position.y : body.position.x;
  const float cross_far = cross_near + (horizontal ? body.size.y : body.size.x);
  AxisMove result{distance};
  for (const auto& solid : solids)
  {
    const float solid_cross_near =
        horizontal ? solid.position.y : solid.position.x;
    const float solid_cross_far =
        solid_cross_near + (horizontal ? solid.size.y : solid.size.x);
    if (cross_far <= solid_cross_near || cross_near >= solid_cross_far)
      continue;

    const float solid_near = horizontal ? solid.position.x : solid.position.y;
    const float solid_far =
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

MoveResult MoveAndSlide(Transform& transform, Physics& physics,
                        const Collider& collider,
                        const std::vector<sf::FloatRect>& solids,
                        float delta_seconds)
{
  const auto step = physics.GetStep(delta_seconds);
  auto bounds = collider.GetWorldBounds(transform);
  const auto horizontal_sweep = SweepAxis(bounds, solids, step.x, true);
  bounds.position.x += horizontal_sweep.distance;
  const auto vertical_sweep = SweepAxis(bounds, solids, step.y, false);
  bounds.position.y += vertical_sweep.distance;
  transform.move({horizontal_sweep.distance, vertical_sweep.distance});

  if (horizontal_sweep.hit) physics.velocity_.x = 0.f;
  if (vertical_sweep.hit) physics.velocity_.y = 0.f;
  constexpr float kGroundProbe = 0.01f;
  const bool grounded =
      step.y >= 0.f && SweepAxis(bounds, solids, kGroundProbe, false).hit;
  return {horizontal_sweep.hit, vertical_sweep.hit && step.y < 0.f, (vertical_sweep.hit && step.y > 0.f) || grounded};
}
}  // namespace framework
