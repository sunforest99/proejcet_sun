/*=====================================================================
 * Transform | 위치, 회전, 배율, 기준점에 쓰는 sf::Transformable 별칭.
 * SFML 메서드로 값을 바꾸고 getTransform()으로 좌표 변환을 구한다.
 * Sprite의 배치나 Collider의 월드 영역 계산에 같은 변환을 사용할 수 있다.
 *==================================================================== */

#ifndef TRANSFORM_H_
#define TRANSFORM_H_

#include <SFML/Graphics/Transformable.hpp>

namespace framework
{
using Transform = sf::Transformable;        // 위치·회전·배율을 관리하는 SFML 타입의 별칭이다.
}  // namespace framework

#endif
