/*=====================================================================
 * Sprite | 텍스처를 위치, 회전, 크기를 적용해 그리는 객체.
 * 스프라이트 시트는 SetTextureRect()로 표시할 영역을 고른다.
 * 변환을 설정한 뒤 target.draw(sprite)로 그린다. 텍스처는 Sprite보다 오래
 * 살아야 한다.
 *==================================================================== */

#ifndef SPRITE_H_
#define SPRITE_H_

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/Drawable.hpp>
#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>

#include "Transform.h"

namespace framework
{
class Sprite : public sf::Drawable, public Transform
{
 public:
  // The texture must outlive the sprite.
  explicit Sprite(const sf::Texture& texture) : sprite_(texture) {}

  Sprite(const sf::Texture&&) = delete;

  void SetTextureRect(const sf::IntRect& rect) { sprite_.setTextureRect(rect); }

  void SetColor(sf::Color color) { sprite_.setColor(color); }

  [[nodiscard]] sf::FloatRect GetLocalBounds() const
  {
    return sprite_.getLocalBounds();
  }

 private:
  void draw(sf::RenderTarget& target, sf::RenderStates states) const override
  {
    states.transform *= getTransform();
    target.draw(sprite_, states);
  }

  sf::Sprite sprite_;
};
}  // namespace framework

#endif
