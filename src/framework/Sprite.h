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
class Sprite : public sf::Drawable, public Transform  // 텍스처 조각에 위치와 회전을 적용해 그리는 객체다.
{
 public:
  explicit Sprite(const sf::Texture& texture) : sprite_(texture) {}  // The texture must outlive the sprite.

  Sprite(const sf::Texture&&) = delete;     // 스프라이트가 표시할 원본 텍스처를 연결한다.

  void SetTextureRect(const sf::IntRect& rect) { sprite_.setTextureRect(rect); }  // 스프라이트가 표시할 텍스처 사각형 변경.

  void SetColor(sf::Color color) { sprite_.setColor(color); }  // 스프라이트 색 변경.

  [[nodiscard]] sf::FloatRect GetLocalBounds() const  // 스프라이트 기준의 표시 영역 조회.
  {
    return sprite_.getLocalBounds();
  }

 private:
  void draw(sf::RenderTarget& target, sf::RenderStates states) const override  // 호출자의 렌더 변환에 스프라이트의 변환을 합쳐 표시.
  {
    states.transform *= getTransform();
    target.draw(sprite_, states);
  }

  sf::Sprite sprite_;                       // 화면에 그릴 이미지.
};
}  // namespace framework

#endif
