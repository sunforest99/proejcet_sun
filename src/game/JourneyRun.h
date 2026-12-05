#ifndef GAME_JOURNEY_RUN_H_
#define GAME_JOURNEY_RUN_H_

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

#include <json/json.h>

#include "game/world/Fortress/FortressSystems.h"

namespace game
{
enum class JourneyOutcome
{
  ReachedBoundary,
  TimedOut,
  HullLost,
  PopulationLost,
  Rebellion,
  Bankruptcy,
  Stranded
};

struct JourneySample
{
  float distance_km = 0.f;
  int residents = 0;
  float cumulative_net = 0.f;
  int hull_damage = 0;
  SupplyStock stock;
  int module_damage = 0;
};

struct JourneyResult
{
  JourneyOutcome outcome;
  int leg;
  std::int64_t elapsed_minutes;
  JourneySample sample;
};

struct JourneyRunState
{
  int leg = 1;
  std::int64_t started_at = 0;
  std::optional<JourneyResult> result;
};

// GameManager advances its day at 06:00, so Day 1 06:00 is minute zero.
[[nodiscard]] constexpr std::int64_t JourneyClockMinutes(int day, int minute)
{
  return (static_cast<std::int64_t>(day) - 1) * 1440 + (minute + 1080) % 1440;
}

class JourneyRun
{
 public:
  static constexpr int kTimeLimitMinutes = 10800;

  // True only on the frame that produces the result.
  bool Observe(int day, int minute, bool reached_boundary,
               const JourneySample& sample, std::optional<JourneyOutcome> failure = {});
  bool Continue();
  [[nodiscard]] const std::optional<JourneyResult>& Result() const { return state_.result; }
  [[nodiscard]] JourneyRunState SaveState() const { return state_; }
  bool Restore(const JourneyRunState& state);

 private:
  JourneyRunState state_;
};

[[nodiscard]] std::string_view JourneyOutcomeId(JourneyOutcome outcome);
[[nodiscard]] Json::Value JourneyResultData(const JourneyResult& result);
[[nodiscard]] Json::Value JourneyRunData(const JourneyRunState& state);
[[nodiscard]] std::optional<JourneyRunState> ReadJourneyRunData(const Json::Value& data);
bool AppendJourneyEvent(const std::filesystem::path& path, std::uint32_t seed,
                        int day, int minute, std::string_view event,
                        const Json::Value& details = {});
}  // namespace game

#endif
