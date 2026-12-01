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
class Sprite;                               // 텍스처 조각에 위치와 회전을 적용해 그리는 객체다.

class SpriteAnimation                       // 시간에 따라 스프라이트의 텍스처 구역을 바꾼다.
{
 public:
  struct Clip                               // 프레임 목록과 재생 속도가 있는 애니메이션 정의다.
  {
    std::vector<sf::IntRect> frames;        // 재생 순서대로 저장한 텍스처 사각형 목록.
    float frame_seconds;                    // 애니메이션 한 프레임을 유지하는 시간(초).
    bool looping;                           // 반복 재생 여부.
  };

  void Play(Clip clip);                     // 클립 재생 시작.
  void Update(float delta_seconds);         // 이번 프레임의 상태 갱신.
  void Apply(Sprite& sprite) const;         // 현재 상태를 그리기 대상에 적용.
  [[nodiscard]] bool IsFinished() const;    // 단발 애니메이션 종료 여부 조회.

 private:
  Clip clip_{{}, 1.f, false};               // 애니메이션 프레임 묶음.
  double elapsed_ = 0.0;                    // 경과 시간.
  std::size_t frame_ = 0;                   // 프레임.
  bool finished_ = true;                    // 재생 종료 여부.
};
}  // namespace framework

#endif
