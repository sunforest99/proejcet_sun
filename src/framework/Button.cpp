#include "Button.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Mouse.hpp>

#include "UICamera.h"

namespace framework
{
Button::Button(sf::FloatRect bounds, const sf::Font& font,  // 버튼 도형과 라벨의 위치를 설정한다.
               const sf::String& label)     // 화면 문구.
    : bounds_(bounds), background_(bounds.size), label_(font, label, 26)
{
  background_.setPosition(bounds.position);
  const auto glyph_bounds = label_.getLocalBounds();  // 글자 영역 경계.
  label_.setOrigin(glyph_bounds.position + glyph_bounds.size / 2.f);
  label_.setPosition(bounds.position + bounds.size / 2.f);
}

bool Button::OnEvent(const sf::Event& event, const sf::RenderTarget& target,  // 전달받은 창 이벤트에 해당하는 조작 처리.
                     sf::Vector2f logical_size)  // 기준 화면의 크기.
{
  if (const auto* moved = event.getIf<sf::Event::MouseMoved>())  // 마우스 이동 이벤트이며 창 픽셀 변환에 전달한다.
    UpdateHover(UICamera::MapPixel(target, logical_size, moved->position));
  else if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>())  // 마우스 누름 이벤트이며 다음 처리 조건을 판단할 때 읽는다.
  {
    if (press->button != sf::Mouse::Button::Left) return false;
    UpdateHover(UICamera::MapPixel(target, logical_size, press->position));
    pressed_ = hovered_;
  }
  else if (const auto* release = event.getIf<sf::Event::MouseButtonReleased>())  // 마우스 뗌 이벤트이며 다음 처리 조건을 판단할 때 읽는다.
  {
    if (release->button != sf::Mouse::Button::Left) return false;
    UpdateHover(UICamera::MapPixel(target, logical_size, release->position));
    const bool clicked = pressed_ && hovered_;  // 클릭 성립 여부이며 호출 결과를 만드는 데 쓴다.
    pressed_ = false;
    return clicked;
  }
  else if (event.is<sf::Event::FocusLost>() ||
           event.is<sf::Event::MouseLeft>() || event.is<sf::Event::Resized>())
  {
    hovered_ = false;
    if (!event.is<sf::Event::MouseLeft>()) pressed_ = false;
  }
  return false;
}

void Button::UpdateHover(std::optional<sf::Vector2f> position)  // 포인터가 버튼 위에 있는지 갱신.
{
  hovered_ = position && bounds_.contains(*position);
}

void Button::Draw(sf::RenderTarget& target) const  // 버튼 상태에 맞는 배경과 라벨을 그린다.
{
  auto background = background_;            // 배경.
  background.setFillColor(pressed_ && hovered_ ? sf::Color(34, 93, 141)
                          : hovered_           ? sf::Color(64, 144, 203)
                                               : sf::Color(46, 111, 168));
  target.draw(background);
  target.draw(label_);
}
}  // namespace framework
