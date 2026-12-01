#include "SpriteAnimation.h"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "Sprite.h"

namespace framework
{
void SpriteAnimation::Play(Clip clip)       // 클립 재생 시작.
{
  if (clip.frames.empty() || !std::isfinite(clip.frame_seconds) ||
      clip.frame_seconds <= 0.f)
    throw std::invalid_argument(
        "Animation requires frames and a positive frame interval");

  clip_ = std::move(clip);
  elapsed_ = 0.0;
  frame_ = 0;
  finished_ = false;
}

void SpriteAnimation::Update(float delta_seconds)  // 이번 프레임의 상태 갱신.
{
  if (finished_ || !std::isfinite(delta_seconds) || delta_seconds <= 0.f)
    return;

  elapsed_ += delta_seconds;
  const double duration =                   // 프레임 수에 프레임당 초를 곱한 한 주기의 총 시간.
      static_cast<double>(clip_.frame_seconds) * clip_.frames.size();
  if (elapsed_ >= duration)
  {
    if (!clip_.looping)
    {
      frame_ = clip_.frames.size() - 1;
      finished_ = true;
      return;
    }
    elapsed_ = std::fmod(elapsed_, duration);
  }
  frame_ = static_cast<std::size_t>(elapsed_ / clip_.frame_seconds);
}

void SpriteAnimation::Apply(Sprite& sprite) const  // 현재 상태를 그리기 대상에 적용.
{
  if (!clip_.frames.empty()) sprite.SetTextureRect(clip_.frames[frame_]);
}

bool SpriteAnimation::IsFinished() const { return finished_; }  // 단발 애니메이션 종료 여부 조회.
}  // namespace framework
