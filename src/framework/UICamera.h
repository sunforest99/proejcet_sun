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
class UICamera                              // HUD와 버튼의 논리 좌표계를 화면에 적용한다.
{
 public:
  static void Apply(sf::RenderTarget& target)  // 현재 상태를 그리기 대상에 적용.
  {
    Apply(target, sf::Vector2f(target.getSize()));
  }

  static void Apply(sf::RenderTarget& target, sf::Vector2f logical_size, bool integer_scale = false)  // 현재 상태를 그리기 대상에 적용.
  {
    if (target.getSize().x != 0 && target.getSize().y != 0)
      target.setView(MakeView(logical_size, target.getSize(), integer_scale));
  }

  [[nodiscard]] static std::optional<sf::Vector2f> MapPixel(  // 창 픽셀을 논리 UI 좌표로 변환.
      const sf::RenderTarget& target, sf::Vector2f logical_size,  // 대상. 기준 화면의 크기.
      sf::Vector2i pixel, bool integer_scale = false)  // 화면 픽셀. 정수 크기 배율.
  {
    const auto view = MakeView(logical_size, target.getSize(), integer_scale);  // 카메라가 보는 영역이며 다음 처리 조건을 판단할 때 읽는다.
    if (!target.getViewport(view).contains(pixel)) return std::nullopt;
    return target.mapPixelToCoords(pixel, view);
  }

 private:
  [[nodiscard]] static sf::View MakeView(sf::Vector2f logical_size,  // UI 좌표계와 표시 영역을 가진 뷰 생성.
                                         sf::Vector2u window, bool integer_scale)  // 게임 창. 정수 크기 배율.
  {
    sf::View view(sf::FloatRect({0.f, 0.f}, logical_size));  // 카메라가 보는 영역이며 호출 결과를 만드는 데 쓴다.
    view.setViewport(integer_scale ? FitPixelViewport(logical_size, window)
                                  : FitViewport(logical_size, window));
    return view;
  }
};
}  // namespace fraㅇmework

#endif
