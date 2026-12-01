#include "GameManager.h"

namespace game
{
bool GameManager::AdvanceTick()
{
  minute = (minute + 6) % 1440;
  if (minute != 360) return false;
  ++day;
  return true;
}
}  // namespace game
