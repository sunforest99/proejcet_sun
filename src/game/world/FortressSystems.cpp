#include "FortressSystems.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <stdexcept>

namespace game
{
const std::vector<ModuleSpec>& ModuleCatalog()
{
  static const auto catalog = []
  {
    std::ifstream input(std::filesystem::path(PROJECT_SUN_TEST_ASSETS) / "modules.txt");
    if (!input) throw std::runtime_error("Unable to load modules.txt");
    std::vector<ModuleSpec> result;
    ModuleSpec spec;
    std::string mount;
    while (input >> spec.id >> spec.name >> spec.size.x >> spec.size.y >> mount >>
           spec.mass >> spec.power >> spec.crew >> spec.hp >>
           spec.cost[0] >> spec.cost[1] >> spec.cost[2] >>
           spec.sprite.position.x >> spec.sprite.position.y >> spec.sprite.size.x >> spec.sprite.size.y >> spec.artwork_rotation)
    {
      if (mount == "interior") spec.mount = Mount::Interior;
      else if (mount == "roof") spec.mount = Mount::Roof;
      else if (mount == "under") spec.mount = Mount::Underside;
      else if (mount == "wall_int") spec.mount = Mount::InsideWall;
      else if (mount == "front") spec.mount = Mount::Front;
      else if (mount == "rear_ext") spec.mount = Mount::Rear;
      else if (mount == "floor_under") spec.mount = Mount::UnderFloor;
      else if (mount == "wall_ext" || mount == "side_ext") spec.mount = Mount::OutsideWall;
      else if (mount == "top_ext") spec.mount = Mount::Roof;
      else spec.mount = Mount::Any;
      if (spec.size.x <= 0 || spec.size.y <= 0 || spec.hp <= 0 ||
          std::any_of(result.begin(), result.end(), [&](const auto& m) { return m.id == spec.id; }))
        throw std::runtime_error("Invalid module: " + spec.id);
      std::replace(spec.name.begin(), spec.name.end(), '_', ' ');
      result.push_back(spec);
    }
    if (!input.eof() || result.empty()) throw std::runtime_error("Invalid module catalog");
    return result;
  }();
  return catalog;
}

const ModuleSpec& ModuleById(std::string_view id)
{
  for (const auto& module : ModuleCatalog())
    if (module.id == id) return module;
  throw std::runtime_error("Unknown module: " + std::string(id));
}

FortressSystems::FortressSystems() : stock_{240, 40, 40, 60, 20, 6, 30, 20, 4, 50} {}

float FortressSystems::CargoMass() const
{
  return std::accumulate(stock_.begin(), stock_.end() - 1, 0.f) * 0.06f;
}

float FortressSystems::Capacity(Supply type, const std::vector<const ModuleSpec*>& modules) const
{
  if (type == Supply::Money) return 1e9f;
  const bool fuel = type == Supply::Fuel;
  const auto storage = std::count_if(modules.begin(), modules.end(), [&](const auto* module)
  {
    return module->id == (fuel ? "fuel_tank" : "hull_cargo_net");
  });
  return (fuel ? 60.f : 80.f) + 200.f * storage;
}

bool FortressSystems::CanAfford(const ModuleSpec& m) const
{
  return Stock(Supply::Scrap) >= m.cost[0] && Stock(Supply::Metal) >= m.cost[1] &&
         Stock(Supply::Parts) >= m.cost[2];
}

void FortressSystems::Pay(const ModuleSpec& m)
{
  Stock(Supply::Scrap) -= m.cost[0];
  Stock(Supply::Metal) -= m.cost[1];
  Stock(Supply::Parts) -= m.cost[2];
}

void FortressSystems::Advance(float seconds, const std::vector<const ModuleSpec*>& modules, float shake,
                                bool anchored, bool at_water, const std::vector<bool>& accessible)
{
  // One real second is six game minutes.
  elapsed_ += std::max(0.f, seconds);
  while (elapsed_ + 0.000001 >= 1.0)
  {
    elapsed_ -= 1.0;
    Tick(modules, shake, anchored, at_water, accessible);
  }
}

ModuleActivity FortressSystems::Activity(std::size_t module) const
{
  return module < activity_.size() ? activity_[module] : ModuleActivity::Running;
}

void FortressSystems::Tick(const std::vector<const ModuleSpec*>& modules, float shake,
                                bool anchored, bool at_water, const std::vector<bool>& accessible)
{
  power_supply = power_demand = crew_demand = inactive_power = inactive_crew = 0;
  int crew = kWorkers;
  activity_.assign(modules.size(), ModuleActivity::Running);
  for (std::size_t index = 0; index < modules.size(); ++index)
  {
    const auto* m = modules[index];
    crew_demand += m->crew;
    power_demand += std::max(0, -m->power);
    if (index < accessible.size() && !accessible[index])
    {
      activity_[index] = ModuleActivity::NoAccess;
      continue;
    }
    if (m->power <= 0) continue;
    if (crew < m->crew) { activity_[index] = ModuleActivity::NoCrew; ++inactive_crew; continue; }
    const float fuel_cost = m->id == "diesel_generator" ? 0.2f : 0.f;
    if (Stock(Supply::Fuel) < fuel_cost) { activity_[index] = ModuleActivity::NoFuel; ++inactive_power; continue; }
    crew -= m->crew;
    Stock(Supply::Fuel) -= fuel_cost;
    power_supply += m->power;
  }
  int power = power_supply;
  for (bool priority : {true, false})
  {
    for (std::size_t index = 0; index < modules.size(); ++index)
    {
      const auto* m = modules[index];
      if (m->power > 0 || activity_[index] == ModuleActivity::NoAccess) continue;
      const bool service = m->id == "smart_farm" || m->id == "water_purifier" || m->id == "toilet";
      if ((service == food_first) != priority) continue;
      const bool purifier = m->id == "water_purifier";
      if ((purifier || m->id == "scrap_recycler") && !anchored)
      {
        activity_[index] = ModuleActivity::NeedsAnchor;
        continue;
      }
      if (purifier && !at_water)
      {
        activity_[index] = ModuleActivity::NeedsWater;
        continue;
      }
      if (crew < m->crew) { activity_[index] = ModuleActivity::NoCrew; ++inactive_crew; continue; }
      if (power < -m->power) { activity_[index] = ModuleActivity::NoPower; ++inactive_power; continue; }
      crew -= m->crew;
      power += m->power;
      const float efficiency = std::clamp(1.f - shake / 100.f, 0.25f, 1.f);
      if (purifier)
        Stock(Supply::Water) = std::min(Capacity(Supply::Water, modules), Stock(Supply::Water) + 0.51f * efficiency);
      if (m->id == "smart_farm")
        Stock(Supply::Food) = std::min(Capacity(Supply::Food, modules), Stock(Supply::Food) + 0.025f * efficiency);
    }
  }
  minute = (minute + 6) % 1440;
  if (minute != 360) return;

  ++day;
  const float need = kResidents * (rationing ? 0.75f : 1.f);
  last_food = std::min(1.f, Stock(Supply::Food) / need);
  last_water = std::min(1.f, Stock(Supply::Water) / kResidents);
  Stock(Supply::Food) = std::max(0.f, Stock(Supply::Food) - need);
  Stock(Supply::Water) = std::max(0.f, Stock(Supply::Water) - kResidents);
  satisfaction = std::clamp(static_cast<int>(75.f - 35.f * (2.f - last_food - last_water)) -
                            tax * 6 - (rationing ? 10 : 0) - inactive_power * 3, 0, 100);
  last_tax = kResidents * (0.6f + tax * 0.35f) * satisfaction / 65.f;
  last_upkeep = 0.f;
  for (const auto* m : modules) last_upkeep += 0.03f * m->size.x * m->size.y;
  last_balance = last_tax - last_upkeep;
  Stock(Supply::Money) += last_balance;
}
}  // namespace game
