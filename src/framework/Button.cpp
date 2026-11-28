#include "Button.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Mouse.hpp>

#include "UICamera.h"

namespace framework
{
Button::Button(sf::FloatRect bounds, const sf::Font& font,
               const sf::String& label)
    : bounds_(bounds), background_(bounds.size), label_(font, label, 26)
{
  background_.setPosition(bounds.position);
  const auto glyph_bounds = label_.getLocalBounds();
  label_.setOrigin(glyph_bounds.position + glyph_bounds.size / 2.f);
  label_.setPosition(bounds.position + bounds.size / 2.f);
}

bool Button::OnEvent(const sf::Event& event, const sf::RenderTarget& target,
                     sf::Vector2f logical_size)
{
  if (const auto* moved = event.getIf<sf::Event::MouseMoved>())
    UpdateHover(UICamera::MapPixel(target, logical_size, moved->position));
  else if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>())
  {
    if (press->button != sf::Mouse::Button::Left) return false;
    UpdateHover(UICamera::MapPixel(target, logical_size, press->position));
    pressed_ = hovered_;
  }
  else if (const auto* release = event.getIf<sf::Event::MouseButtonReleased>())
  {
    if (release->button != sf::Mouse::Button::Left) return false;
    UpdateHover(UICamera::MapPixel(target, logical_size, release->position));
    const bool clicked = pressed_ && hovered_;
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

void Button::UpdateHover(std::optional<sf::Vector2f> position)
{
  hovered_ = position && bounds_.contains(*position);
}

void Button::Draw(sf::RenderTarget& target) const
{
  auto background = background_;
  background.setFillColor(pressed_ && hovered_ ? sf::Color(34, 93, 141)
                          : hovered_           ? sf::Color(64, 144, 203)
                                               : sf::Color(46, 111, 168));
  target.draw(background);
  target.draw(label_);
}
}  // namespace framework
