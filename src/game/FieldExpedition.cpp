#include "FieldExpedition.h"

#include <algorithm>
#include <cmath>

#include "game/world/Fortress/Fortress.h"
#include "game/world/WorldMap.h"

namespace game
{
std::string_view FieldExpedition::Toggle(Fortress& fortress, const WorldMap& world)
{
  if (!active_)
  {
    if (!fortress.CanRepair()) return "Anchor before leaving the fortress";
    entry_.x = fortress.Position().x - TileGrid::kTileSize / 2.f;
    entry_.y = world.GroundAt(entry_.x);
    position_ = entry_;
    active_ = true;
    decoy_available_ = true;
    return "Expedition started";
  }

  if ((position_ - entry_).length() > TileGrid::kTileSize)
    return "Return to the fortress entrance";
  auto& stock = fortress.Systems().supplyStock_;
  const float scrap_delivered = std::min<float>(
      scrap_, std::max(0.f, fortress.SupplyCapacity() - stock.scrap));
  const float fuel_delivered = std::min<float>(
      fuel_, std::max(0.f, fortress.SupplyCapacity(true) - stock.fuel));
  stock.scrap += scrap_delivered;
  stock.fuel += fuel_delivered;
  const bool overflow = scrap_delivered < scrap_ || fuel_delivered < fuel_;
  End();
  return overflow ? "Expedition supplies delivered; excess discarded"
                  : "Expedition supplies delivered";
}

void FieldExpedition::Move(const WorldMap& world, float direction, float seconds)
{
  constexpr float walking_speed = 110.f;
  const float step = std::clamp(seconds, 0.f, 0.05f);
  const float dodge_step = std::min(dodge_time_, step);
  const float x = position_.x + direction * walking_speed * (step - dodge_step) +
                  dodge_direction_ * 300.f * dodge_step;
  dodge_time_ -= dodge_step;
  dodge_cooldown_ = std::max(0.f, dodge_cooldown_ - step);
  const float ground = world.GroundAt(x);
  if (std::abs(ground - position_.y) <= TileGrid::kTileSize)
    position_ = {x, ground};
}

std::string_view FieldExpedition::Collect(Fortress& fortress, WorldMap& world)
{
  constexpr int bag_capacity = 12;
  if (scrap_ + fuel_ == bag_capacity) return "Expedition bag is full";

  const int column = TileGrid::WorldToTile(position_).x;
  const auto& stock = fortress.Systems().supplyStock_;
  for (const int offset : {0, -1, 1})
  {
    const int x = column + offset;
    const auto cell = TileGrid::WorldToTile({x * static_cast<float>(TileGrid::kTileSize),
                                            world.SurfaceAt(x).base_y});
    const auto tile = world.LoadedTile(cell);
    if (tile == Tile::Scrap && stock.scrap + scrap_ + 1.f <= fortress.SupplyCapacity())
    {
      if (!world.MineTile(cell)) continue;
      ++scrap_;
      return "Scrap in the expedition bag";
    }
    if (tile == Tile::Fuel && stock.fuel + fuel_ + 1.f <= fortress.SupplyCapacity(true))
    {
      if (!world.MineTile(cell)) continue;
      ++fuel_;
      return "Fuel in the expedition bag";
    }
  }
  return "No collectable supplies nearby";
}
void FieldExpedition::End()
{
  active_ = false;
  scrap_ = 0;
  fuel_ = 0;
  dodge_time_ = 0.f;
  dodge_cooldown_ = 0.f;
  patrol_position_.reset();
  decoy_time_ = 0.f;
}

void FieldExpedition::Dodge(float direction)
{
  if (!active_ || direction == 0.f || dodge_cooldown_ > 0.f) return;
  dodge_direction_ = direction;
  dodge_time_ = 0.25f;
  dodge_cooldown_ = 1.5f;
}

std::string_view FieldExpedition::UseDecoy()
{
  if (!patrol_position_) return "No patrol to distract";
  if (!decoy_available_) return "The noise decoy has already been used";
  decoy_available_ = false;
  decoy_x_ = position_.x;
  decoy_time_ = 3.f;
  return "Patrol diverted to the noise decoy";
}

std::string_view FieldExpedition::UpdatePatrol(
    const WorldMap& world, int minute, float seconds, bool made_noise)
{
  if (!active_) return {};
  if (minute >= 6 * 60 && minute < 20 * 60)
  {
    if (!patrol_position_) return {};
    patrol_position_.reset();
    decoy_time_ = 0.f;
    return "The patrol withdrew at dawn";
  }

  if (!patrol_position_)
  {
    if (!made_noise) return {};
    const float direction = position_.x <= entry_.x ? -1.f : 1.f;
    const float x = position_.x + direction * 8.f * TileGrid::kTileSize;
    patrol_position_ = {x, world.GroundAt(x) - 27.f};
    return "Patrol heard the mining noise";
  }

  const float step = std::clamp(seconds, 0.f, 0.05f);
  const float target_x = decoy_time_ > 0.f ? decoy_x_ : position_.x;
  constexpr float patrol_speed = 140.f;
  auto& patrol = *patrol_position_;
  patrol.x += std::clamp(target_x - patrol.x, -patrol_speed * step, patrol_speed * step);
  patrol.y = world.GroundAt(patrol.x) - 27.f;
  decoy_time_ = std::max(0.f, decoy_time_ - step);
  if (std::abs(patrol.x - position_.x) > 11.f || dodge_time_ > 0.f) return {};
  End();
  return "Patrol caught the explorer. Bag lost";
}
}  // namespace game
