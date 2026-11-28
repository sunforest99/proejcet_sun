/*=====================================================================
 * Collider | 로컬 사각형을 Transform으로 월드에 배치해 겹침을 검사한다.
 * Overlaps()는 두 영역이 겹치는지만 확인한다. GetContact()는 겹치면
 * Solid 또는 Trigger를, 겹치지 않으면 None을 반환한다. 위치는 호출자가
 * 갱신한다.
 *==================================================================== */

#ifndef COLLIDER_H_
#define COLLIDER_H_

#include <SFML/Graphics/Rect.hpp>

#include "Transform.h"

namespace framework
{
class Collider
{
 public:
  enum class Mode
  {
    Solid,
    Trigger
  };
  enum class Contact
  {
    None,
    Solid,
    Trigger
  };

  explicit Collider(sf::FloatRect local_bounds, Mode mode = Mode::Solid)
      : local_bounds_(local_bounds), mode_(mode)
  {
  }

  [[nodiscard]] sf::FloatRect GetWorldBounds(const Transform& transform) const
  {
    return transform.getTransform().transformRect(local_bounds_);
  }

  [[nodiscard]] bool Overlaps(const Transform& transform, const Collider& other,
                              const Transform& otherTransform) const
  {
    return GetWorldBounds(transform)
        .findIntersection(other.GetWorldBounds(otherTransform))
        .has_value();
  }

  [[nodiscard]] Contact GetContact(const Transform& transform,
                                   const Collider& other,
                                   const Transform& other_transform) const
  {
    if (!Overlaps(transform, other, other_transform)) return Contact::None;

    return mode_ == Mode::Trigger || other.mode_ == Mode::Trigger
               ? Contact::Trigger
               : Contact::Solid;
  }

 private:
  sf::FloatRect local_bounds_;
  Mode mode_;
};
}  // namespace framework

#endif
