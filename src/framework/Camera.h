/*=====================================================================
 * Camera | 월드 좌표에서 화면에 보이는 영역을 정한다.
 * 생성자의 사각형은 처음에 보여 줄 월드 영역이다. Follow()는 화면 중심을
 * 옮기고, Zoom(0.5f)은 더 가까이 본다. 월드를 그리기 전에 Apply()를 호출하면
 * 창 크기에 맞춰 원래 화면 비율을 유지한다.
 *==================================================================== */

#ifndef CAMERA_H_
#define CAMERA_H_

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/View.hpp>
#include <SFML/System/Vector2.hpp>

#include "Viewport.h"

namespace framework
{
class Camera
{
 public:
  explicit Camera(sf::FloatRect area) : view_(area) {}

  void Follow(sf::Vector2f position) { view_.setCenter(position); }

  void Zoom(float factor) { view_.zoom(factor); }
  void SetSize(sf::Vector2f size) { view_.setSize(size); }

  void Apply(sf::RenderTarget& target) const
  {
    auto fitted = view_;
    fitted.setViewport(FitViewport(view_.getSize(), target.getSize()));
    target.setView(fitted);
  }

 private:
  sf::View view_;
};
}  // namespace framework

#endif
