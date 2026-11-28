/*=====================================================================
 * SpriteAnimation | 스프라이트 시트의 프레임을 시간에 따라 바꾼다.
 * Clip에 프레임 목록, 프레임 간격(초), 반복 여부를 넣고 Play()로 시작한다.
 * 매 프레임 Update() 다음 Apply(sprite)를 호출한다. 한 번만 재생하는 클립은
 * 마지막 프레임에 멈추며 IsFinished()로 종료를 확인할 수 있다.
 *==================================================================== */

#ifndef FRAMEWORK_SPRITE_ANIMATION_H_
#define FRAMEWORK_SPRITE_ANIMATION_H_

#include <SFML/Graphics/Rect.hpp>
#include <cstddef>
#include <vector>

namespace framework
{
class Sprite;

class SpriteAnimation
{
 public:
  struct Clip
  {
    std::vector<sf::IntRect> frames;
    float frame_seconds;
    bool looping;
  };

  void Play(Clip clip);
  void Update(float delta_seconds);
  void Apply(Sprite& sprite) const;
  [[nodiscard]] bool IsFinished() const;

 private:
  Clip clip_{{}, 1.f, false};
  double elapsed_ = 0.0;
  std::size_t frame_ = 0;
  bool finished_ = true;
};
}  // namespace framework

#endif
