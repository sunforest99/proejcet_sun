#include "TriggerTracker.h"

#include <algorithm>

namespace framework
{
void TriggerTracker::Observe(Id first, const Collider& first_collider,
                             const Transform& first_transform, Id second,
                             const Collider& second_collider,
                             const Transform& second_transform)
{
  if (first != second &&
      first_collider.GetContact(first_transform, second_collider,
                                second_transform) == Collider::Contact::Trigger)
    current_.insert(std::minmax(first, second));
}

std::vector<TriggerTracker::Event> TriggerTracker::FinishStep()
{
  std::vector<Event> events;
  for (const auto& pair : current_)
    events.push_back({pair.first, pair.second,
                      previous_.count(pair) ? Phase::Stay : Phase::Enter});
  for (const auto& pair : previous_)
    if (!current_.count(pair))
      events.push_back({pair.first, pair.second, Phase::Exit});

  previous_.swap(current_);
  current_.clear();
  return events;
}
}  // namespace framework
