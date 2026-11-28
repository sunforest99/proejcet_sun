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
}

namespace framework
{
class Button
{
 public:
  Button(sf::FloatRect bounds, const sf::Font& font, const sf::String& label);

  [[nodiscard]] bool OnEvent(const sf::Event& event, const sf::RenderTarget& target,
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
