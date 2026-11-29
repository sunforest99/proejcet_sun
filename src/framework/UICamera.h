/*=====================================================================
 * UICamera | HUD와 버튼을 그리는 화면 좌표용 카메라.
 * UI를 그리기 직전에 Apply()를 호출한다. 기준 크기를 넘기면 화면 비율을
 * 유지하며, 크기를 생략하면 창 픽셀을 UI 좌표로 쓴다.
 * MapPixel()에는 그리기와 같은 기준 크기를 사용한다. 여백 클릭은 빈 값을
 * 반환한다.
 *==================================================================== */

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

  static void Apply(sf::RenderTarget& target, sf::Vector2f logical_size, bool integer_scale = false)
  {
    if (target.getSize().x != 0 && target.getSize().y != 0)
      target.setView(MakeView(logical_size, target.getSize(), integer_scale));
  }

  [[nodiscard]] static std::optional<sf::Vector2f> MapPixel(
      const sf::RenderTarget& target, sf::Vector2f logical_size,
      sf::Vector2i pixel, bool integer_scale = false)
  {
    const auto view = MakeView(logical_size, target.getSize(), integer_scale);
    if (!target.getViewport(view).contains(pixel)) return std::nullopt;
    return target.mapPixelToCoords(pixel, view);
  }

 private:
  [[nodiscard]] static sf::View MakeView(sf::Vector2f logical_size,
                                         sf::Vector2u window, bool integer_scale)
  {
    sf::View view(sf::FloatRect({0.f, 0.f}, logical_size));
    view.setViewport(integer_scale ? FitPixelViewport(logical_size, window)
                                  : FitViewport(logical_size, window));
    return view;
  }
};
}  // namespace fraㅇmework

#endif
