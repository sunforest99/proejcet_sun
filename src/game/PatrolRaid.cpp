#include "PatrolRaid.h"

#include <algorithm>

#include "game/world/Fortress/Fortress.h"

namespace game
{
void PatrolRaid::Update(Fortress& fortress, int minute, float seconds, bool moving, bool exploring)
{
  const bool night = minute < 6 * 60 || minute >= 20 * 60;
  detection_ = {fortress.ActiveModuleNoise() + (exploring ? 10.f : 0.f),
                night ? fortress.ActiveModuleLighting() : 0.f,
                moving ? 10.f : 0.f};
  if (!night) already_raided_ = false;
  if (seconds <= 0.f) return;

  if (phase_ == Phase::Quiet)
  {
    if (!night)
    {
      threat_ = std::clamp(threat_ + (moving ? -0.2f : 0.1f) * seconds, 0.f, 100.f);
      return;
    }
    if (already_raided_) return;

    const float detection = std::min(40.f, detection_.Total());
    const float threat_per_second = (4.f + detection / 5.f) / 10.f;
    const float until_warning = (100.f - threat_) / threat_per_second;
    if (seconds < until_warning)
    {
      threat_ += threat_per_second * seconds;
      return;
    }

    seconds -= until_warning;
    threat_ = 100.f;
    already_raided_ = true;
    result_ = Result::None;
    phase_ = Phase::Warning;
    remaining_ = 10.f;
  }

  if (phase_ == Phase::Warning)
  {
    if (seconds < remaining_)
    {
      remaining_ -= seconds;
      return;
    }

    seconds -= remaining_;
    phase_ = Phase::Attack;
    remaining_ = 60.f;
    const Enemy drone{Kind::Drone, 40, 40};
    const Enemy squad{Kind::Squad, 80, 80};
    enemies_ = seed_ % 2 == 0 ? std::vector<Enemy>{drone, squad, drone}
                              : std::vector<Enemy>{squad, drone, squad};
    next_hit_module_ = false;
    time_until_exchange_ = 4.f;
  }

  const float duration = std::min(seconds, remaining_);
  time_until_exchange_ -= duration;
  remaining_ -= duration;
  while (time_until_exchange_ <= 0.f && !enemies_.empty())
  {
    constexpr int damage_per_shell = 40;
    int shells_needed = 0;
    for (const auto& enemy : enemies_) shells_needed += enemy.hp / damage_per_shell;
    int shots = fortress.FirePatrolDefense(shells_needed);
    while (shots-- > 0)
    {
      enemies_.front().hp -= damage_per_shell;
      if (enemies_.front().hp == 0) enemies_.erase(enemies_.begin());
    }
    if (!enemies_.empty())
    {
      const auto damage = fortress.TakePatrolHit(next_hit_module_);
      hull_hits_ += damage.hull_blocks;
      module_damage_ += damage.module_hp;
      next_hit_module_ = !next_hit_module_;
    }
    time_until_exchange_ += 4.f;
  }

  if (enemies_.empty() || remaining_ <= 0.f)
  {
    result_ = enemies_.empty() ? Result::Repelled : Result::Withdrew;
    phase_ = Phase::Quiet;
    remaining_ = 0.f;
    threat_ = 0.f;
    enemies_.clear();
  }
}
}  // namespace game
