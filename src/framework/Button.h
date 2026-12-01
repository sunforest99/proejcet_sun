/*=====================================================================
 * Button | 사각형 영역과 텍스트를 가진 마우스 버튼.
 * OnEvent()에 창 이벤트와 UI 기준 크기를 넘긴다. 버튼 안에서 누르고
 * 버튼 안에서 뗐을 때 true를 반환한다. UI 카메라를 적용한 뒤 Draw()를 호출한다.
 * 생성자에 넘긴 폰트는 버튼보다 오래 살아 있어야 한다.
 *==================================================================== */

#ifndef FRAMEWORK_BUTTON_H_
#define FRAMEWORK_BUTTON_H_

#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/Text.hpp>
#include <SFML/System/String.hpp>
#include <optional>

namespace sf
{
class Event;                                // SFML이 전달하는 창 이벤트 타입의 이름만 미리 알린다.
class Font;                                 // SFML 폰트 타입의 이름만 미리 알린다.
class RenderTarget;                         // 창이나 렌더 텍스처에 그리기 위한 SFML 렌더 대상 타입이다.
}  // namespace sf

namespace framework
{
class Button                                // 포인터 입력과 표시 상태가 있는 UI 버튼이다.
{
 public:
  Button(sf::FloatRect bounds, const sf::Font& font, const sf::String& label);  // 버튼 도형과 라벨의 위치를 설정한다.

  [[nodiscard]] bool OnEvent(const sf::Event& event,  // 전달받은 창 이벤트에 해당하는 조작 처리.
                             const sf::RenderTarget& target,  // 대상.
                             sf::Vector2f logical_size);  // 기준 화면의 크기.
  void Draw(sf::RenderTarget& target) const;  // 버튼 상태에 맞는 배경과 라벨을 그린다.

 private:
  void UpdateHover(std::optional<sf::Vector2f> position);  // 포인터가 버튼 위에 있는지 갱신.

  sf::FloatRect bounds_;                    // 사각형의 범위.
  sf::RectangleShape background_;           // 배경.
  sf::Text label_;                          // 화면 문구.
  bool hovered_ = false;                    // 포인터가 위에 있는지 여부.
  bool pressed_ = false;                    // 이번 프레임에 누른 상태.
};
}  // namespace framework

#endif
