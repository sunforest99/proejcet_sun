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
class TriggerTracker                        // 물체가 겹치기 시작했는지, 유지되는지, 벗어났는지 추적한다.
{
 public:
  using Id = std::uint64_t;                 // 트리거에서 객체 하나를 구분하는 정수 ID다.
  enum class Phase                          // 겹침의 시작, 계속, 종료를 구분한다.
  {
    Enter,                                  // 이번 갱신에 처음 겹침.
    Stay,                                   // 직전 갱신부터 겹침 유지.
    Exit                                    // 이번 갱신에 겹침 종료.
  };

  struct Event                              // 충돌 쌍의 두 ID와 접촉 단계를 담는다.
  {
    Id first;                               // 첫 번째.
    Id second;                              // 두 번째.
    Phase phase;                            // 진입·유지·이탈 단계.
  };

  void Observe(Id first, const Collider& first_collider,  // 이번 물리 갱신의 트리거 겹침 기록.
               const Transform& first_transform, Id second,  // 첫 번째 좌표 변환. 두 번째.
               const Collider& second_collider,  // 두 번째 충돌 판정 영역.
               const Transform& second_transform);  // 두 번째 좌표 변환.
  [[nodiscard]] std::vector<Event> FinishStep();  // 이번 겹침과 지난 겹침을 비교해 진입·유지·이탈 이벤트 생성.

 private:
  using Pair = std::pair<Id, Id>;           // 한 번의 트리거 검사에 참여하는 두 객체의 ID를 갖는다.
  std::set<Pair> previous_;                 // 직전.
  std::set<Pair> current_;                  // 현재.
};
}  // namespace framework

#endif
