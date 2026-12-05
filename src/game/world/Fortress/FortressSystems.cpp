// 모듈 카탈로그를 읽고 성채의 재고, 전력, 인력, 생산과 일일 정산을 계산한다.

#include "FortressSystems.h"
#include "game/GameManager.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "game/data/JsonAsset.h"

namespace game
{

namespace
{
float SupplyStock::* ReadProcessingResource(const JsonAsset& source,
                                            const Json::Value& rule,
                                            const char* key)
{
  const auto name = source.String(rule, key);
  if (name == "scrap") return &SupplyStock::scrap;
  if (name == "metal") return &SupplyStock::metal;
  if (name == "parts") return &SupplyStock::parts;
  if (name == "crude_oil") return &SupplyStock::crude_oil;
  if (name == "fuel") return &SupplyStock::fuel;
  source.Fail("unknown processing resource: " + name);
}
}  // namespace

// 배치된 모듈은 카탈로그 항목의 주소를 보관한다.
const std::vector<ModuleSpec>& ModuleCatalog()
{
  static const auto catalog = []
  {
    const JsonAsset source(
        std::filesystem::path(PROJECT_SUN_TEST_ASSETS) / "module_catalog_v3.json",
        3);
    const auto& modules = source.Object(source.Root(), "modules");
    if (modules.empty()) source.Fail("modules is empty");

    std::vector<ModuleSpec> result;
    result.reserve(modules.size());
    for (const auto& id : modules.getMemberNames())
    {
      ModuleSpec spec;
      spec.id = id;
      spec.name = id;
      const auto& definition = source.Object(modules, id.c_str());
      if (!definition["construction"].isString())
        source.Fail("construction must be a string for module " + id);
      const auto construction = definition["construction"].asString();
      if (construction != "craft" && construction != "acquire_only")
        source.Fail("invalid construction for module " + id);
      spec.buildable = construction == "craft";
      spec.display_name = source.String(definition, "display_name");
      const auto& cost = source.Object(definition, "cost");
      const bool has_atlas = !definition.isMember("atlas_rect") ||
                             !definition["atlas_rect"].isNull();
      spec.size = {source.Integer(definition, "width"),
                   source.Integer(definition, "height")};
      const auto mount = source.String(definition, "mount");
      spec.mass = source.Number(definition, "mass_t");
      if (definition.isMember("drive_force"))
      {
        spec.drive_force = source.Number(definition, "drive_force");
        if (spec.drive_force < 0.f) source.Fail("negative drive_force for module " + id);
      }
      spec.power = source.Integer(definition, "power");
      spec.crew = source.Integer(definition, "crew");
      spec.hp = source.Integer(definition, "hp");
      spec.cost.scrap = source.Integer(cost, "scrap");
      spec.cost.metal = source.Integer(cost, "metal");
      spec.cost.parts = source.Integer(cost, "parts");
      if (cost.isMember("wood")) spec.cost.wood = source.Integer(cost, "wood");
      if (cost.isMember("fiber"))
        spec.cost.fiber = source.Integer(cost, "fiber");
      if (cost.isMember("glass"))
        spec.cost.glass = source.Integer(cost, "glass");
      if (has_atlas)
      {
        const auto& rect = source.Object(definition, "atlas_rect");
        spec.sprite = {
            {source.Integer(rect, "x"), source.Integer(rect, "y")},
            {source.Integer(rect, "width"), source.Integer(rect, "height")}};
      }
      if (definition.isMember("operation"))
      {
        const auto& operation = source.Object(definition, "operation");
        if (operation.isMember("essential_service"))
          spec.operation.essential_service =
              source.Boolean(operation, "essential_service");
        if (operation.isMember("requires_anchor"))
          spec.operation.requires_anchor =
              source.Boolean(operation, "requires_anchor");
        if (operation.isMember("requires_water_source"))
          spec.operation.requires_water_source =
              source.Boolean(operation, "requires_water_source");
        if (operation.isMember("requires_daylight"))
          spec.operation.requires_daylight =
              source.Boolean(operation, "requires_daylight");
        if (operation.isMember("fuel_per_tick"))
          spec.operation.fuel_per_tick =
              source.Number(operation, "fuel_per_tick");
        if (operation.isMember("food_per_tick"))
          spec.operation.food_per_tick =
              source.Number(operation, "food_per_tick");
        if (operation.isMember("water_per_tick"))
          spec.operation.water_per_tick =
              source.Number(operation, "water_per_tick");
        if (operation.isMember("fuel_capacity"))
          spec.operation.fuel_capacity =
              source.Number(operation, "fuel_capacity");
        if (operation.isMember("cargo_capacity"))
          spec.operation.cargo_capacity =
              source.Number(operation, "cargo_capacity");
        if (operation.isMember("processing"))
        {
          const auto& rule = source.Object(operation, "processing");
          const ProcessingRecipe recipe{
              ReadProcessingResource(source, rule, "input"),
              ReadProcessingResource(source, rule, "output"),
              source.Number(rule, "input_amount"), source.Number(rule, "output_amount"),
              source.Number(rule, "fuel_amount"), source.Integer(rule, "ticks")};
          if (recipe.input == recipe.output || recipe.input_amount <= 0.f ||
              recipe.output_amount <= 0.f || recipe.fuel_amount < 0.f || recipe.ticks <= 0)
            source.Fail("invalid processing rule for " + spec.id);
          spec.operation.processing = recipe;
        }
        if (spec.operation.fuel_per_tick < 0.f)
          source.Fail("negative fuel_per_tick: " + spec.id);
      }
      if (mount == "interior")
        spec.mount = Mount::Interior;
      else if (mount == "roof" || mount == "top_ext")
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
      else
        spec.mount = Mount::Any;
      if (spec.size.x <= 0 || spec.size.y <= 0 || spec.hp <= 0 ||
          spec.mass < 0.f || spec.crew < 0 ||
          (has_atlas &&
           (spec.sprite.position.x < 0 || spec.sprite.position.y < 0 ||
            spec.sprite.size.x <= 0 || spec.sprite.size.y <= 0)) ||
          spec.cost.scrap < 0 || spec.cost.metal < 0 || spec.cost.parts < 0 ||
          spec.cost.wood < 0 || spec.cost.fiber < 0 || spec.cost.glass < 0)
        source.Fail("invalid module: " + spec.id);
      std::replace(spec.name.begin(), spec.name.end(), '_', ' ');
      result.push_back(std::move(spec));
    }
    return result;
  }();
  return catalog;
}

const ModuleSpec& ModuleById(
    std::string_view id)  // 성채 예시 목록이 배치 JSON의 모듈 ID를 카탈로그
                          // 항목에 연결할 때 사용한다.
{
  for (const auto& module :
       ModuleCatalog())  // 현재 전력과 승무원 배정 조건을 검사하는 모듈.
    if (module.id == id) return module;
  throw std::runtime_error("Unknown module: " + std::string(id));
}

namespace
{
constexpr float kBaseFuelCapacity = 60.f;   // 기준 연료 보관 한도.
constexpr float kBaseCargoCapacity = 80.f;  // 기준 적재물 보관 한도.
constexpr double kTickSeconds = 1.0;        // 운영 갱신 단위 두 번째 목록.
constexpr double kTickToleranceSeconds =
    0.000001;  // 운영 갱신 단위 허용 오차 두 번째 목록.
constexpr float kMassPerSupplyUnit = 0.06f;    // 질량 당 보급 자원 한 단위.
constexpr float kUpkeepPerModuleTile = 0.03f;  // 일일 유지비 당 모듈 타일.
}  // namespace

FortressSystems::FortressSystems()  // 시작 시점의 운영 재고를 채운다.
{
  (void)ModuleCatalog();  // 모듈 정의를 처음 사용할 때 공용 카탈로그를 불러온다.
  supplyStock_.fuel = 240.f;
  supplyStock_.food = 40.f;
  supplyStock_.water = 40.f;
  supplyStock_.scrap = 60.f;
  supplyStock_.metal = 20.f;
  supplyStock_.parts = 6.f;
  supplyStock_.shells = 30.f;
  supplyStock_.wood = 20.f;
  supplyStock_.medicine = 4.f;
  supplyStock_.money = 50.f;
}

float FortressSystems::CargoMass() const  // 재고의 총 질량 계산.
{
  const float cargo =
      supplyStock_.fuel + supplyStock_.food + supplyStock_.water +
      supplyStock_.scrap +  // 적재물이며 호출 결과를 만드는 데 쓴다.
      supplyStock_.metal + supplyStock_.parts + supplyStock_.shells +
      supplyStock_.wood + supplyStock_.medicine + supplyStock_.fiber +
      supplyStock_.crude_oil +
      supplyStock_.glass;
  return cargo * kMassPerSupplyUnit;
}

float FortressSystems::Capacity(const std::vector<const ModuleSpec*>& modules,
                                bool isfuel) const  // 종류. 모듈 목록.
{
  if (isfuel)
  {
    float capacity = kBaseFuelCapacity;
    for (const auto* module : modules)
      capacity += module->operation.fuel_capacity;
    return capacity;
  }
  else
  {
    float capacity = kBaseCargoCapacity;
    for (const auto* module : modules)
      capacity += module->operation.cargo_capacity;
    return capacity;
  }
  return 0.f;
}

bool FortressSystems::CanAfford(
    const ModuleSpec& module) const  // 건설 비용을 내고도 재고가 충분한지 확인.
{
  return supplyStock_.scrap >= module.cost.scrap &&
         supplyStock_.metal >= module.cost.metal &&
         supplyStock_.parts >= module.cost.parts &&
         supplyStock_.wood >= module.cost.wood &&
         supplyStock_.fiber >= module.cost.fiber &&
         supplyStock_.glass >= module.cost.glass;
}

void FortressSystems::Pay(
    const ModuleSpec& module)  // 건설 비용을 재고에서 차감.
{
  supplyStock_.scrap -= module.cost.scrap;
  supplyStock_.metal -= module.cost.metal;
  supplyStock_.parts -= module.cost.parts;
  supplyStock_.wood -= module.cost.wood;
  supplyStock_.fiber -= module.cost.fiber;
  supplyStock_.glass -= module.cost.glass;
}

void FortressSystems::Refund(
    const ModuleSpec& module)  // 건설이 취소되거나 철거될 때 재료 반환.
{
  supplyStock_.scrap += module.cost.scrap;
  supplyStock_.metal += module.cost.metal;
  supplyStock_.parts += module.cost.parts;
  supplyStock_.wood += module.cost.wood;
  supplyStock_.fiber += module.cost.fiber;
  supplyStock_.glass += module.cost.glass;
}

void FortressSystems::Advance(
    GameManager& clock,
    float seconds,  // 성채 운영 진행이 시간, 지형 조건, 모듈 목록과 접근성
                    // 정보를 넘긴다.
    const std::vector<const ModuleSpec*>& modules,  // 모듈 목록.
    float shake, bool anchored,
    bool at_water,  // 운행 중 흔들림, 정박 여부, 성채 아래 수원이 있는지
                    // 전달받는다.
    const std::vector<bool>& accessible)  // 접근 가능 여부.
{
  elapsed_ +=
      std::max(0.f, seconds);  // 현실 시간 1초마다 게임 시간이 6분 흐른다.
  while (elapsed_ + kTickToleranceSeconds >= kTickSeconds)
  {
    elapsed_ -= kTickSeconds;
    Tick(clock.minute, modules, shake, anchored, at_water, accessible);
    if (clock.AdvanceTick()) DailyResource(modules);
  }
}

void FortressSystems::RemapProcessing(const std::vector<std::size_t>& previous_ids,
                                      const std::vector<std::size_t>& current_ids)
{
  std::vector<int> remapped;
  remapped.reserve(current_ids.size());
  // IDs increase in installation order, even when a destroyed module is repaired.
  std::size_t previous = 0;
  for (const auto id : current_ids)
  {
    while (previous < previous_ids.size() && previous_ids[previous] < id)
      ++previous;
    remapped.push_back(previous < previous_ids.size() && previous_ids[previous] == id
                           ? ProcessingTicks(previous) : 0);
  }
  processing_ticks_.swap(remapped);
}

ModuleActivity FortressSystems::Activity(
    std::size_t module) const  // 모듈 가동 상태 조회.
{
  return module < activity_.size() ? activity_[module]
                                   : ModuleActivity::Pending;
}

void FortressSystems::Tick(
    int minute,
    const std::vector<const ModuleSpec*>&
        modules,  // 실제 시간이 1초 쌓일 때마다 발전·인력 배정·생산을 처리하고
                  // 게임 시계를 6분 진행한다.
    float shake, bool anchored,
    bool at_water,  // 운행 중 흔들림, 정박 여부, 성채 아래 수원이 있는지
                    // 전달받는다.
    const std::vector<bool>& accessible)  // 접근 가능 여부.
{
  operations.power_supply = operations.power_demand = operations.crew_demand =
      0;
  operations.inactive_power = operations.inactive_crew = 0;
  operations.production_efficiency = std::clamp(1.f - shake / 100.f, 0.25f, 1.f);
  int available_crew =
      Workers();  // 발전 모듈에 인력을 먼저 배정한다. 그래야 소비 모듈을 처리할
                 // 때 실제 발전량을 알 수 있다.
  constexpr int kSunriseMinute =
      6 * 60;  // 태양광 발전을 시작하는 게임 시각 06:00.
  constexpr int kSunsetMinute =
      20 * 60;  // 태양광 발전을 멈추는 게임 시각 20:00.
  const bool daylight =
      minute >= kSunriseMinute &&
      minute <
          kSunsetMinute;  // 낮 시간 여부이며 다음 처리 조건을 판단할 때 읽는다.
  activity_.assign(modules.size(), ModuleActivity::Running);
  processing_ticks_.resize(modules.size());
  for (std::size_t index = 0; index < modules.size();
       ++index)  // 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
  {
    const auto* module =
        modules[index];  // 현재 전력과 승무원 배정 조건을 검사하는 모듈.
    operations.crew_demand += module->crew;
    operations.power_demand += std::max(0, -module->power);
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
      ++operations.inactive_crew;
      continue;
    }
    const float fuel_cost =
        module->operation
            .fuel_per_tick;  // 연료 비용이며 다음 처리 조건을 판단할 때 읽는다.
    if (supplyStock_.fuel < fuel_cost)
    {
      activity_[index] = ModuleActivity::NoFuel;
      ++operations.inactive_power;
      continue;
    }
    available_crew -= module->crew;
    supplyStock_.fuel -= fuel_cost;
    operations.power_supply += module->power;
  }
  int available_power =
      operations
          .power_supply;  // 남은 인력과 생산 전력을 소비 모듈에 배정한다.
                          // food_first에 따라 필수 서비스의 우선순위가
                          // 달라진다. 정해진 순서로 가동되는 모듈의 소비량을
                          // 차감하며 전력이 부족한 모듈을 판별한다.
  for (bool priority :
       {true, false})  // 이번 배정 차례에 우선 모듈을 처리할지 여부.
  {
    for (std::size_t index = 0; index < modules.size();
         ++index)  // 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
    {
      const auto* module =
          modules[index];  // 현재 전력과 승무원 배정 조건을 검사하는 모듈.
      if (module->power > 0 || activity_[index] == ModuleActivity::NoAccess)
        continue;
      const auto& operation =
          module->operation;  // 모듈 가동 규칙이며 다음 처리 조건을 판단할 때
                              // 읽는다.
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
        ++operations.inactive_crew;
        continue;
      }
      if (available_power < -module->power)
      {
        activity_[index] = ModuleActivity::NoPower;
        ++operations.inactive_power;
        continue;
      }
      available_crew -= module->crew;
      available_power += module->power;

      if (operation.processing)
      {
        const auto& recipe = *operation.processing;
        float& material = supplyStock_.*recipe.input;
        float& product = supplyStock_.*recipe.output;
        const float fuel_required = recipe.fuel_amount +
            (recipe.input == &SupplyStock::fuel ? recipe.input_amount : 0.f);
        const float net_output = recipe.output_amount -
            (recipe.output == &SupplyStock::fuel ? recipe.fuel_amount : 0.f);
        if (material < recipe.input_amount) activity_[index] = ModuleActivity::NoMaterial;
        else if (supplyStock_.fuel < fuel_required) activity_[index] = ModuleActivity::NoFuel;
        else if (product + net_output > Capacity(modules, recipe.output == &SupplyStock::fuel))
          activity_[index] = ModuleActivity::StorageFull;
        else if (++processing_ticks_[index] >= recipe.ticks)
        {
          material -= recipe.input_amount;
          supplyStock_.fuel -= recipe.fuel_amount;
          product += recipe.output_amount;
          processing_ticks_[index] = 0;
        }
      }

      const float efficiency =
          operations.production_efficiency;  // 생산 효율.
      if (operation.water_per_tick > 0.f)
      {
        const float water_capacity = Capacity(modules);
        // 기존 재고는 보존하고 저장 공간이 생길 때까지 생산만 멈춘다.
        if (supplyStock_.water < water_capacity)
          supplyStock_.water = std::min(
              water_capacity, supplyStock_.water + operation.water_per_tick * efficiency);
      }
      if (operation.food_per_tick > 0.f)
        supplyStock_.food =
            std::min(Capacity(modules),
                     supplyStock_.food + operation.food_per_tick * efficiency);
    }
  }
}

void FortressSystems::DailyResource(
    const std::vector<const ModuleSpec*>& modules)
{
  const float food_needed =
      residents_ * (rationing ? 0.75f : 1.f);  // 식량 필요한 양.
  operations.last_food = food_needed > 0.f ? std::min(1.f, supplyStock_.food / food_needed) : 1.f;
  operations.last_water = residents_ > 0 ? std::min(1.f, supplyStock_.water / residents_) : 1.f;
  supplyStock_.food = std::max(0.f, supplyStock_.food - food_needed);
  supplyStock_.water = std::max(0.f, supplyStock_.water - residents_);
  // 첫 플레이테스트 가설: 필수 배급을 절반도 채우지 못한 상태가 이틀 연속이면 이탈한다.
  const bool severe_shortage = std::min(operations.last_food, operations.last_water) < 0.5f;
  shortage_days_ = severe_shortage ? std::min(2, shortage_days_ + 1) : 0;
  if (shortage_days_ >= 2) residents_ = std::max(0, residents_ - 2);
  operations.satisfaction = std::clamp(
      static_cast<int>(
          75.f - 35.f * (2.f - operations.last_food - operations.last_water)) -
          tax * 6 - (rationing ? 10 : 0) - (shift_law_ ? 5 : 0) - operations.inactive_power * 3,
      0, 100);
  operations.last_tax =
      residents_ * (0.6f + tax * 0.35f) * operations.satisfaction / 65.f;
  operations.last_upkeep = 0.f;
  for (const auto* module :
       modules)  // 현재 전력과 승무원 배정 조건을 검사하는 모듈.
    operations.last_upkeep +=
        kUpkeepPerModuleTile * module->size.x * module->size.y;
  operations.last_balance = operations.last_tax - operations.last_upkeep;
  supplyStock_.money += operations.last_balance;
}
}  // namespace game
