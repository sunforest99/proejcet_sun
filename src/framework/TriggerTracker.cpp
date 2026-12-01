#include "TriggerTracker.h"

#include <algorithm>

namespace framework
{
void TriggerTracker::Observe(Id first, const Collider& first_collider,  // 이번 물리 갱신의 트리거 겹침 기록.
                             const Transform& first_transform, Id second,  // 첫 번째 좌표 변환. 두 번째.
                             const Collider& second_collider,  // 두 번째 충돌 판정 영역.
                             const Transform& second_transform)  // 두 번째 좌표 변환.
{
  if (first != second &&
      first_collider.GetContact(first_transform, second_collider,
                                second_transform) == Collider::Contact::Trigger)
    current_.insert(std::minmax(first, second));
}

std::vector<TriggerTracker::Event> TriggerTracker::FinishStep()  // 이번 겹침과 지난 겹침을 비교해 진입·유지·이탈 이벤트 생성.
{
  std::vector<Event> events;                // 이벤트 목록이며 호출 결과를 만드는 데 쓴다.
  for (const auto& pair : current_)         // 두 항목의 쌍.
    events.push_back({pair.first, pair.second,
                      previous_.count(pair) ? Phase::Stay : Phase::Enter});
  for (const auto& pair : previous_)        // 두 항목의 쌍이며 다음 처리 조건을 판단할 때 읽는다.
    if (!current_.count(pair))
      events.push_back({pair.first, pair.second, Phase::Exit});

  previous_.swap(current_);
  current_.clear();
  return events;
}
}  // namespace framework
