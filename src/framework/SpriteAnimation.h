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
