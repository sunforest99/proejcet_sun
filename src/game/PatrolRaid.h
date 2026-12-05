#ifndef GAME_PATROL_RAID_H_
#define GAME_PATROL_RAID_H_

#include <cstdint>
#include <vector>

namespace game
{
class Fortress;

class PatrolRaid
{
 public:
  enum class Phase { Quiet, Warning, Attack };
  enum class Result { None, Repelled, Withdrew };

  enum class Kind { Drone, Squad };
  struct Enemy { Kind kind; int hp; int max_hp; };
  struct DetectionScore
  {
    float noise;
    float lighting;
    float movement;
    [[nodiscard]] float Total() const { return noise + lighting + movement; }
  };

  explicit PatrolRaid(std::uint32_t seed = 0) : seed_(seed) {}
  [[nodiscard]] const std::vector<Enemy>& Enemies() const { return enemies_; }
  [[nodiscard]] DetectionScore Detection() const { return detection_; }
  [[nodiscard]] int HullHits() const { return hull_hits_; }
  [[nodiscard]] int ModuleDamage() const { return module_damage_; }

  void Update(Fortress& fortress, int minute, float seconds, bool moving, bool exploring);
  [[nodiscard]] float Threat() const { return threat_; }
  [[nodiscard]] Phase CurrentPhase() const { return phase_; }
  [[nodiscard]] float SecondsLeft() const { return remaining_; }
  [[nodiscard]] int PatrolsLeft() const { return static_cast<int>(enemies_.size()); }
  [[nodiscard]] Result LastResult() const { return result_; }

 private:
  friend class JourneySave;

  Phase phase_ = Phase::Quiet;
  Result result_ = Result::None;
  float threat_ = 0.f;
  bool already_raided_ = false;
  float remaining_ = 0.f;
  float time_until_exchange_ = 0.f;
  std::uint32_t seed_;
  std::vector<Enemy> enemies_;
  DetectionScore detection_{};
  bool next_hit_module_ = false;
  int hull_hits_ = 0;
  int module_damage_ = 0;
};
}  // namespace game

#endif
