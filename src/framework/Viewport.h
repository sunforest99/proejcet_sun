/*=====================================================================
 * FitViewport() | 기준 화면 비율을 유지하며 창 안에 들어가는 최대 영역을
 * 구한다. 반환 사각형은 픽셀 값이 아닌 0~1 범위의 비율이다. Camera와 UICamera가
 * 이 결과를 sf::View의 뷰포트에 적용한다.
 *==================================================================== */

#ifndef FRAMEWORK_VIEWPORT_H_
#define FRAMEWORK_VIEWPORT_H_

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>
#include <algorithm>
#include <cmath>

namespace framework
{
[[nodiscard]] inline sf::FloatRect FitViewport(sf::Vector2f logical,
                                               sf::Vector2u window)
{
  if (logical.x <= 0.f || logical.y <= 0.f || window.x == 0 || window.y == 0)
    return {{0.f, 0.f}, {1.f, 1.f}};

  const float height_ratio = static_cast<float>(window.x) /
                             static_cast<float>(window.y) * logical.y /
                             logical.x;
  if (height_ratio > 1.f)
  {
    const float width = 1.f / height_ratio;
    return {{(1.f - width) / 2.f, 0.f}, {width, 1.f}};
  }
  return {{0.f, (1.f - height_ratio) / 2.f}, {1.f, height_ratio}};
}
[[nodiscard]] inline sf::FloatRect FitPixelViewport(sf::Vector2f logical, sf::Vector2u window)
{
  if (logical.x <= 0.f || logical.y <= 0.f || window.x == 0 || window.y == 0)
    return FitViewport(logical, window);
  const float scale = std::floor(std::min(window.x / logical.x, window.y / logical.y));
  if (scale < 1.f) return FitViewport(logical, window);
  const sf::Vector2f size{logical.x * scale / window.x, logical.y * scale / window.y};
  return {(sf::Vector2f(1.f, 1.f) - size) / 2.f, size};
}
}  // namespace framework

#endif
