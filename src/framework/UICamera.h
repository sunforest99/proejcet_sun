#ifndef UICAMERA_H_
#define UICAMERA_H_

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/View.hpp>
#include <SFML/System/Vector2.hpp>

namespace framework
{
class UICamera
{
 public:
  static void Apply(sf::RenderTarget& target)
  {
    const auto size = sf::Vector2f(target.getSize());
    target.setView(sf::View(sf::FloatRect({0.f, 0.f}, size)));
  }
};
}  // namespace framework

#endif
