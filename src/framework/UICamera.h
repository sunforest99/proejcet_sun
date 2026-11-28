#ifndef UICAMERA_H_
#define UICAMERA_H_

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/View.hpp>
#include <SFML/System/Vector2.hpp>

#include <optional>

#include "Viewport.h"

namespace framework
{
class UICamera
{
 public:
  static void Apply(sf::RenderTarget& target)
  {
    Apply(target, sf::Vector2f(target.getSize()));
  }

  static void Apply(sf::RenderTarget& target, sf::Vector2f logical_size)
  {
    if (target.getSize().x != 0 && target.getSize().y != 0)
      target.setView(MakeView(logical_size, target.getSize()));
  }

  [[nodiscard]] static std::optional<sf::Vector2f> MapPixel(
      const sf::RenderTarget& target, sf::Vector2f logical_size, sf::Vector2i pixel)
  {
    const auto view = MakeView(logical_size, target.getSize());
    if (!target.getViewport(view).contains(pixel)) return std::nullopt;
    return target.mapPixelToCoords(pixel, view);
  }

 private:
  [[nodiscard]] static sf::View MakeView(sf::Vector2f logical_size, sf::Vector2u window)
  {
    sf::View view(sf::FloatRect({0.f, 0.f}, logical_size));
    view.setViewport(FitViewport(logical_size, window));
    return view;
  }
};
}  // namespace framework

#endif
