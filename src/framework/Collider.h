#ifndef COLLIDER_H_
#define COLLIDER_H_

#include <SFML/Graphics/Rect.hpp>

#include "Transform.h"

namespace framework
{
class Collider
{
 public:
  enum class Mode { Solid, Trigger };
  enum class Contact { None, Solid, Trigger };

  explicit Collider(sf::FloatRect local_bounds, Mode mode = Mode::Solid)
      : local_bounds_(local_bounds), mode_(mode) {}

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
    if (!Overlaps(transform, other, other_transform))
      return Contact::None;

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
