#include "FortressSystems.h"

#include <algorithm>
#include <stdexcept>

#include "game/data/JsonAsset.h"

namespace game
{
const std::vector<ModuleSpec>& ModuleCatalog()
{
  static const auto catalog = []
  {
    const JsonAsset source(
        std::filesystem::path(PROJECT_SUN_TEST_ASSETS) / "module_catalog.json",
        2);
    const auto& root = source.Root();
    const auto& modules = source.Object(root, "modules");
    const auto& ids = source.Array(root, "runtime_module_ids");
    std::vector<ModuleSpec> result;
    result.reserve(ids.size());
    for (const auto& id : ids)
    {
      if (!id.isString())
        source.Fail("runtime_module_ids must contain strings");
      ModuleSpec spec;
      spec.id = id.asString();
      const auto& definition = source.Object(modules, spec.id.c_str());
      const auto& runtime = source.Object(definition, "runtime");
      spec.buildable = source.String(source.Object(definition, "construction"), "kind") !=
                       "acquire_only";
      const auto& cost = source.Object(runtime, "cost");
      const bool has_atlas = !runtime.isMember("atlas_rect") || !runtime["atlas_rect"].isNull();
      spec.name = source.String(runtime, "label");
      spec.display_name = source.String(definition, "display_name");
      spec.size = {source.Integer(runtime, "width"),
                   source.Integer(runtime, "height")};
      const auto mount = source.String(runtime, "mount");
      spec.mass = source.Number(runtime, "mass_t");
      spec.power = source.Integer(runtime, "power");
      spec.crew = source.Integer(runtime, "crew");
      spec.hp = source.Integer(runtime, "hp");
      spec.cost.scrap = source.Integer(cost, "scrap");
      spec.cost.metal = source.Integer(cost, "metal");
      spec.cost.parts = source.Integer(cost, "parts");
      if (cost.isMember("wood")) spec.cost.wood = source.Integer(cost, "wood");
      if (cost.isMember("fiber")) spec.cost.fiber = source.Integer(cost, "fiber");
      if (cost.isMember("glass")) spec.cost.glass = source.Integer(cost, "glass");
      if (has_atlas)
      {
        const auto& rect = source.Object(runtime, "atlas_rect");
        spec.sprite = {
            {source.Integer(rect, "x"), source.Integer(rect, "y")},
            {source.Integer(rect, "width"), source.Integer(rect, "height")}};
      }
      if (runtime.isMember("operation"))
      {
        const auto& operation = source.Object(runtime, "operation");
        spec.operation.essential_service =
            source.Boolean(operation, "essential_service");
        spec.operation.requires_anchor =
            source.Boolean(operation, "requires_anchor");
        spec.operation.requires_water_source =
            source.Boolean(operation, "requires_water_source");
        spec.operation.fuel_per_tick =
            source.Number(operation, "fuel_per_tick");
        if (spec.operation.fuel_per_tick < 0.f)
          source.Fail("negative fuel_per_tick: " + spec.id);
        if (operation.isMember("requires_daylight"))
          spec.operation.requires_daylight = source.Boolean(operation, "requires_daylight");
        spec.operation.food_per_tick =
            source.Number(operation, "food_per_tick");
        spec.operation.water_per_tick =
            source.Number(operation, "water_per_tick");
        spec.operation.fuel_capacity =
            source.Number(operation, "fuel_capacity");
        spec.operation.cargo_capacity =
            source.Number(operation, "cargo_capacity");
      }
      if (mount == "interior")
        spec.mount = Mount::Interior;
      else if (mount == "roof")
        spec.mount = Mount::Roof;
      else if (mount == "under")
        spec.mount = Mount::Underside;
      else if (mount == "wall_int")
        spec.mount = Mount::InsideWall;
      else if (mount == "front")
        spec.mount = Mount::Front;
      else if (mount == "rear_ext")
        spec.mount = Mount::Rear;
      else if (mount == "floor_under")
        spec.mount = Mount::UnderFloor;
      else if (mount == "wall_ext" || mount == "side_ext")
        spec.mount = Mount::OutsideWall;
      else if (mount == "top_ext")
        spec.mount = Mount::Roof;
      else
        spec.mount = Mount::Any;
      if (spec.size.x <= 0 || spec.size.y <= 0 || spec.hp <= 0 ||
          spec.mass < 0.f || spec.crew < 0 || (has_atlas && (spec.sprite.position.x < 0 ||
          spec.sprite.position.y < 0 || spec.sprite.size.x <= 0 || spec.sprite.size.y <= 0)) ||
          spec.cost.scrap < 0 || spec.cost.metal < 0 || spec.cost.parts < 0 ||
          spec.cost.wood < 0 || spec.cost.fiber < 0 || spec.cost.glass < 0 ||
          std::any_of(
              result.begin(), result.end(),
              [&](const auto& module) { return module.id == spec.id; }))
        source.Fail("invalid module: " + spec.id);
      std::replace(spec.name.begin(), spec.name.end(), '_', ' ');
      result.push_back(spec);
    }
    if (result.empty()) source.Fail("runtime_module_ids is empty");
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

namespace
{
constexpr float kBaseFuelCapacity = 60.f;
constexpr float kBaseCargoCapacity = 80.f;
constexpr double kTickSeconds = 1.0;
constexpr double kTickToleranceSeconds = 0.000001;
constexpr float kMassPerSupplyUnit = 0.06f;
constexpr float kUpkeepPerModuleTile = 0.03f;

float SupplyStock::* SupplyMember(Supply type)
{
  switch (type)
  {
    case Supply::Fuel:
      return &SupplyStock::fuel;
    case Supply::Food:
      return &SupplyStock::food;
    case Supply::Water:
      return &SupplyStock::water;
    case Supply::Scrap:
      return &SupplyStock::scrap;
    case Supply::Metal:
      return &SupplyStock::metal;
    case Supply::Parts:
      return &SupplyStock::parts;
    case Supply::Shells:
      return &SupplyStock::shells;
    case Supply::Wood:
      return &SupplyStock::wood;
    case Supply::Medicine:
      return &SupplyStock::medicine;
    case Supply::Money:
      return &SupplyStock::money;
    case Supply::Fiber: return &SupplyStock::fiber;
    case Supply::Glass: return &SupplyStock::glass;
    case Supply::Count:
      break;
  }
  throw std::invalid_argument("Invalid supply type");
}
}  // namespace

FortressSystems::FortressSystems()
{
  stock_.fuel = 240.f;
  stock_.food = 40.f;
  stock_.water = 40.f;
  stock_.scrap = 60.f;
  stock_.metal = 20.f;
  stock_.parts = 6.f;
  stock_.shells = 30.f;
  stock_.wood = 20.f;
  stock_.medicine = 4.f;
  stock_.money = 50.f;
}

float& FortressSystems::Stock(Supply type)
{
  return stock_.*SupplyMember(type);
}

float FortressSystems::Stock(Supply type) const
{
  return stock_.*SupplyMember(type);
}

float FortressSystems::CargoMass() const
{
  const float cargo = stock_.fuel + stock_.food + stock_.water + stock_.scrap +
                      stock_.metal + stock_.parts + stock_.shells +
                      stock_.wood + stock_.medicine + stock_.fiber + stock_.glass;
  return cargo * kMassPerSupplyUnit;
}

float FortressSystems::Capacity(
    Supply type, const std::vector<const ModuleSpec*>& modules) const
{
  if (type == Supply::Money) return 1e9f;
  const bool is_fuel = type == Supply::Fuel;
  float capacity = is_fuel ? kBaseFuelCapacity : kBaseCargoCapacity;
  for (const auto* module : modules)
    capacity += is_fuel ? module->operation.fuel_capacity
                        : module->operation.cargo_capacity;
  return capacity;
}

bool FortressSystems::CanAfford(const ModuleSpec& module) const
{
  return Stock(Supply::Scrap) >= module.cost.scrap &&
         Stock(Supply::Metal) >= module.cost.metal &&
         Stock(Supply::Parts) >= module.cost.parts &&
         Stock(Supply::Wood) >= module.cost.wood &&
         Stock(Supply::Fiber) >= module.cost.fiber &&
         Stock(Supply::Glass) >= module.cost.glass;
}

void FortressSystems::Pay(const ModuleSpec& module)
{
  Stock(Supply::Scrap) -= module.cost.scrap;
  Stock(Supply::Metal) -= module.cost.metal;
  Stock(Supply::Parts) -= module.cost.parts;
  Stock(Supply::Wood) -= module.cost.wood;
  Stock(Supply::Fiber) -= module.cost.fiber;
  Stock(Supply::Glass) -= module.cost.glass;
}

void FortressSystems::Refund(const ModuleSpec& module)
{
  Stock(Supply::Scrap) += module.cost.scrap;
  Stock(Supply::Metal) += module.cost.metal;
  Stock(Supply::Parts) += module.cost.parts;
  Stock(Supply::Wood) += module.cost.wood;
  Stock(Supply::Fiber) += module.cost.fiber;
  Stock(Supply::Glass) += module.cost.glass;
}

void FortressSystems::Advance(float seconds,
                              const std::vector<const ModuleSpec*>& modules,
                              float shake, bool anchored, bool at_water,
                              const std::vector<bool>& accessible)
{
  // One real second is six game minutes.
  elapsed_ += std::max(0.f, seconds);
  while (elapsed_ + kTickToleranceSeconds >= kTickSeconds)
  {
    elapsed_ -= kTickSeconds;
    Tick(modules, shake, anchored, at_water, accessible);
  }
}

ModuleActivity FortressSystems::Activity(std::size_t module) const
{
  return module < activity_.size() ? activity_[module]
                                   : ModuleActivity::Pending;
}

void FortressSystems::Tick(const std::vector<const ModuleSpec*>& modules,
                           float shake, bool anchored, bool at_water,
                           const std::vector<bool>& accessible)
{
  power_supply = power_demand = crew_demand = inactive_power = inactive_crew =
      0;
  int available_crew = kWorkers;
  constexpr int kSunriseMinute = 6 * 60;
  constexpr int kSunsetMinute = 18 * 60;
  const bool daylight = minute >= kSunriseMinute && minute < kSunsetMinute;
  activity_.assign(modules.size(), ModuleActivity::Running);
  for (std::size_t index = 0; index < modules.size(); ++index)
  {
    const auto* module = modules[index];
    crew_demand += module->crew;
    power_demand += std::max(0, -module->power);
    if (index < accessible.size() && !accessible[index])
    {
      activity_[index] = ModuleActivity::NoAccess;
      continue;
    }
    if (module->power <= 0) continue;
    if (module->operation.requires_daylight && !daylight)
    {
      activity_[index] = ModuleActivity::NoSunlight;
      continue;
    }
    if (available_crew < module->crew)
    {
      activity_[index] = ModuleActivity::NoCrew;
      ++inactive_crew;
      continue;
    }
    const float fuel_cost = module->operation.fuel_per_tick;
    if (Stock(Supply::Fuel) < fuel_cost)
    {
      activity_[index] = ModuleActivity::NoFuel;
      ++inactive_power;
      continue;
    }
    available_crew -= module->crew;
    Stock(Supply::Fuel) -= fuel_cost;
    power_supply += module->power;
  }
  int available_power = power_supply;
  for (bool priority : {true, false})
  {
    for (std::size_t index = 0; index < modules.size(); ++index)
    {
      const auto* module = modules[index];
      if (module->power > 0 || activity_[index] == ModuleActivity::NoAccess)
        continue;
      const auto& operation = module->operation;
      if ((operation.essential_service == food_first) != priority) continue;
      if (operation.requires_anchor && !anchored)
      {
        activity_[index] = ModuleActivity::NeedsAnchor;
        continue;
      }
      if (operation.requires_water_source && !at_water)
      {
        activity_[index] = ModuleActivity::NeedsWater;
        continue;
      }
      if (available_crew < module->crew)
      {
        activity_[index] = ModuleActivity::NoCrew;
        ++inactive_crew;
        continue;
      }
      if (available_power < -module->power)
      {
        activity_[index] = ModuleActivity::NoPower;
        ++inactive_power;
        continue;
      }
      available_crew -= module->crew;
      available_power += module->power;
      const float efficiency = std::clamp(1.f - shake / 100.f, 0.25f, 1.f);
      if (operation.water_per_tick > 0.f)
        Stock(Supply::Water) = std::min(
            Capacity(Supply::Water, modules),
            Stock(Supply::Water) + operation.water_per_tick * efficiency);
      if (operation.food_per_tick > 0.f)
        Stock(Supply::Food) = std::min(
            Capacity(Supply::Food, modules),
            Stock(Supply::Food) + operation.food_per_tick * efficiency);
    }
  }
  minute = (minute + 6) % 1440;
  if (minute != 360) return;

  ++day;
  const float food_needed = kResidents * (rationing ? 0.75f : 1.f);
  last_food = std::min(1.f, Stock(Supply::Food) / food_needed);
  last_water = std::min(1.f, Stock(Supply::Water) / kResidents);
  Stock(Supply::Food) = std::max(0.f, Stock(Supply::Food) - food_needed);
  Stock(Supply::Water) = std::max(0.f, Stock(Supply::Water) - kResidents);
  satisfaction = std::clamp(
      static_cast<int>(75.f - 35.f * (2.f - last_food - last_water)) - tax * 6 -
          (rationing ? 10 : 0) - inactive_power * 3,
      0, 100);
  last_tax = kResidents * (0.6f + tax * 0.35f) * satisfaction / 65.f;
  last_upkeep = 0.f;
  for (const auto* module : modules)
    last_upkeep += kUpkeepPerModuleTile * module->size.x * module->size.y;
  last_balance = last_tax - last_upkeep;
  Stock(Supply::Money) += last_balance;
}
}  // namespace game
