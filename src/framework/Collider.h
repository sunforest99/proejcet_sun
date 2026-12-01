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
class Collider                              // 객체의 충돌 영역과 접촉 종류를 정의한다.
{
 public:
  enum class Mode                           // 충돌이 이동을 막을지 겹침만 확인할지 구분한다.
  {
    Solid,                                  // 통과를 막는 고체.
    Trigger                                 // 겹침을 보고하는 트리거.
  };
  enum class Contact                        // 서로 겹친 영역의 충돌 분류다.
  {
    None,                                   // 접촉 없음.
    Solid,                                  // 통과를 막는 고체.
    Trigger                                 // 겹침을 보고하는 트리거.
  };

  explicit Collider(sf::FloatRect local_bounds, Mode mode = Mode::Solid)  // 객체 원점 기준 충돌 영역과 접촉 모드를 지정한다.
      : local_bounds_(local_bounds), mode_(mode)
  {
  }

  [[nodiscard]] sf::FloatRect GetWorldBounds(const Transform& transform) const  // 로컬 충돌 영역을 월드 좌표의 사각형으로 변환.
  {
    return transform.getTransform().transformRect(local_bounds_);
  }

  [[nodiscard]] bool Overlaps(const Transform& transform, const Collider& other,  // 두 물체의 월드 충돌 영역이 겹치는지 확인.
                              const Transform& otherTransform) const  // 비교할 상대 좌표 변환.
  {
    return GetWorldBounds(transform)
        .findIntersection(other.GetWorldBounds(otherTransform))
        .has_value();
  }

  [[nodiscard]] Contact GetContact(const Transform& transform,  // 두 충돌 영역의 접촉 종류 판별.
                                   const Collider& other,  // 비교할 상대.
                                   const Transform& other_transform) const  // 비교할 상대 좌표 변환.
  {
    if (!Overlaps(transform, other, other_transform)) return Contact::None;

    return mode_ == Mode::Trigger || other.mode_ == Mode::Trigger
               ? Contact::Trigger
               : Contact::Solid;
  }

 private:
  sf::FloatRect local_bounds_;              // 청크 또는 성채 내부 좌표 영역 경계.
  Mode mode_;                               // 현재 모드.
};
}  // namespace framework

#endif
