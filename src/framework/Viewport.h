#ifndef FRAMEWORK_VIEWPORT_H_
#define FRAMEWORK_VIEWPORT_H_

#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

namespace framework
{
[[nodiscard]] inline sf::FloatRect FitViewport(sf::Vector2f logical, sf::Vector2u window)
{
  if (logical.x <= 0.f || logical.y <= 0.f || window.x == 0 || window.y == 0)
    return {{0.f, 0.f}, {1.f, 1.f}};

  const float height_ratio = static_cast<float>(window.x) / static_cast<float>(window.y) *
                             logical.y / logical.x;
  if (height_ratio > 1.f)
  {
    const float width = 1.f / height_ratio;
    return {{(1.f - width) / 2.f, 0.f}, {width, 1.f}};
  }
  return {{0.f, (1.f - height_ratio) / 2.f}, {1.f, height_ratio}};
}
}  // namespace framework

#endif
