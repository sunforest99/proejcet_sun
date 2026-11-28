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
  enum class Phase { Enter, Stay, Exit };

  struct Event
  {
    Id first;
    Id second;
    Phase phase;
  };

  void Observe(Id first, const Collider& first_collider, const Transform& first_transform,
               Id second, const Collider& second_collider, const Transform& second_transform);
  [[nodiscard]] std::vector<Event> FinishStep();

 private:
  using Pair = std::pair<Id, Id>;
  std::set<Pair> previous_;
  std::set<Pair> current_;
};
}  // namespace framework

#endif
