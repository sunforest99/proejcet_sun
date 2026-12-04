#ifndef GAME_JOURNEY_PROGRESS_H_
#define GAME_JOURNEY_PROGRESS_H_

#include <algorithm>

#include "game/world/TileGrid.h"

namespace game
{
class JourneyProgress
{
 public:
  static constexpr int kLegKm = 200;
  static constexpr float kPixelsPerKm = 2.5f * TileGrid::kTileSize;

  explicit JourneyProgress(float start_x) : start_x_(start_x) {}

  int Update(float world_x)
  {
    const int before = completed_legs_;
    // 뒤로 돌아가도 완료한 구간을 지우거나 같은 경계를 다시 집계하지 않는다.
    furthest_km_ = std::max(furthest_km_, (world_x - start_x_) / kPixelsPerKm);
    completed_legs_ = static_cast<int>(furthest_km_ / kLegKm);
    return completed_legs_ - before;
  }

  [[nodiscard]] int CurrentLeg() const { return completed_legs_ + 1; }
  [[nodiscard]] float LegProgressKm() const { return furthest_km_ - completed_legs_ * kLegKm; }

 private:
  friend class JourneySave;
  float start_x_;
  float furthest_km_ = 0.f;
  int completed_legs_ = 0;
};
}  // namespace game

#endif
