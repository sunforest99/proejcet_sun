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
class Camera                                // 월드 좌표에서 카메라가 보여줄 사각형을 관리한다.
{
 public:
  explicit Camera(sf::FloatRect area) : view_(area) {}  // 처음 표시할 월드 영역을 지정한다.

  void Follow(sf::Vector2f position) { view_.setCenter(position); }  // 월드 카메라 중심 이동.

  void Zoom(float factor) { view_.zoom(factor); }  // 월드 카메라 확대 배율 변경.
  void SetSize(sf::Vector2f size) { view_.setSize(size); }  // 카메라가 볼 월드 영역의 크기 설정.

  void Apply(sf::RenderTarget& target) const  // 현재 상태를 그리기 대상에 적용.
  {
    auto fitted = view_;                    // 창 크기에 맞춘 임시 뷰.
    fitted.setViewport(FitViewport(view_.getSize(), target.getSize()));
    target.setView(fitted);
  }

 private:
  sf::View view_;                           // 카메라가 보는 영역.
};
}  // namespace framework

#endif
