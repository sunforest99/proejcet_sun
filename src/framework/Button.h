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
class Event;
class Font;
class RenderTarget;
}  // namespace sf

namespace framework
{
class Button
{
 public:
  Button(sf::FloatRect bounds, const sf::Font& font, const sf::String& label);

  [[nodiscard]] bool OnEvent(const sf::Event& event,
                             const sf::RenderTarget& target,
                             sf::Vector2f logical_size);
  void Draw(sf::RenderTarget& target) const;

 private:
  void UpdateHover(std::optional<sf::Vector2f> position);

  sf::FloatRect bounds_;
  sf::RectangleShape background_;
  sf::Text label_;
  bool hovered_ = false;
  bool pressed_ = false;
};
}  // namespace framework

#endif
