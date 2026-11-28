/*=====================================================================
 * TriggerTracker | 콜라이더 쌍의 겹침을 비교해 Enter, Stay, Exit를 반환한다.
 * 물리를 갱신한 뒤 Observe()에 검사할 쌍과 고유 ID를 전달한다.
 * 모든 쌍을 전달한 다음 FinishStep()을 한 번 호출해 이벤트를 받는다.
 * 이전 검사에 있던 쌍이 이번 검사에서 빠지면 Exit로 처리한다.
 *==================================================================== */

#ifndef FRAMEWORK_TRIGGER_TRACKER_H_
#define FRAMEWORK_TRIGGER_TRACKER_H_

#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "Collider.h"

namespace framework
{
class TriggerTracker
{
 public:
  using Id = std::uint64_t;
  enum class Phase
  {
    Enter,
    Stay,
    Exit
  };

  struct Event
  {
    Id first;
    Id second;
    Phase phase;
  };

  void Observe(Id first, const Collider& first_collider,
               const Transform& first_transform, Id second,
               const Collider& second_collider,
               const Transform& second_transform);
  [[nodiscard]] std::vector<Event> FinishStep();

 private:
  using Pair = std::pair<Id, Id>;
  std::set<Pair> previous_;
  std::set<Pair> current_;
};
}  // namespace framework

#endif
