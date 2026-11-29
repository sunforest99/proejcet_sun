#ifndef GAME_FORTRESS_SYSTEMS_H_
#define GAME_FORTRESS_SYSTEMS_H_

#include <SFML/System/Vector2.hpp>
#include <SFML/Graphics/Rect.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace game
{
enum class Supply { Fuel, Food, Water, Scrap, Metal, Parts, Shells, Wood, Medicine, Money, Fiber, Glass, Count };
struct SupplyStock
{
  float fuel = 0.f;
  float food = 0.f;
  float water = 0.f;
  float scrap = 0.f;
  float metal = 0.f;
  float parts = 0.f;
  float shells = 0.f;
  float wood = 0.f;
  float medicine = 0.f;
  float money = 0.f;
  float fiber = 0.f;
  float glass = 0.f;
};

enum class Mount { Interior, Roof, Underside, InsideWall, OutsideWall, Front, Rear, UnderFloor, Any };
enum class ModuleActivity { Pending, Running, NoSunlight, NoPower, NoCrew, NoFuel, NeedsWater, NeedsAnchor, NoAccess };

struct ConstructionCost
{
  int scrap = 0;
  int metal = 0;
  int parts = 0;
  int wood = 0;
  int fiber = 0;
  int glass = 0;
};

struct ModuleOperation
{
  bool essential_service = false;
  bool requires_daylight = false;
  bool requires_anchor = false;
  bool requires_water_source = false;
  float fuel_per_tick = 0.f;
  float food_per_tick = 0.f;
  float water_per_tick = 0.f;
  float fuel_capacity = 0.f;
  float cargo_capacity = 0.f;
};

struct ModuleSpec
{
  std::string id;
  std::string name;
  std::string display_name;
  sf::Vector2i size;
  Mount mount;
  float mass;
  int power;
  int crew;
  int hp;
  ConstructionCost cost;
  sf::IntRect sprite;
  ModuleOperation operation;
  bool buildable = true;
};

const std::vector<ModuleSpec>& ModuleCatalog();
const ModuleSpec& ModuleById(std::string_view id);

class FortressSystems
{
 public:
  FortressSystems();

  float& Stock(Supply type);
  [[nodiscard]] float Stock(Supply type) const;
  static constexpr int kResidents = 16;
  static constexpr int kWorkers = 12;
  [[nodiscard]] float CargoMass() const;
  [[nodiscard]] float Capacity(Supply type, const std::vector<const ModuleSpec*>& modules) const;
  [[nodiscard]] bool CanAfford(const ModuleSpec& module) const;
  void Pay(const ModuleSpec& module);
  void Refund(const ModuleSpec& module);
  void Advance(float seconds, const std::vector<const ModuleSpec*>& modules, float shake, bool anchored = false,
               bool at_water = false, const std::vector<bool>& accessible = {});
  void CycleTax() { tax = (tax + 1) % 3; }
  void TogglePriority() { food_first = !food_first; }
  void EnactRationing() { rationing = true; }

  void InvalidateActivity() { activity_.clear(); }
  [[nodiscard]] ModuleActivity Activity(std::size_t module) const;

  int day = 1;
  int minute = 360;
  int tax = 1;
  int power_supply = 0;
  int power_demand = 0;
  int crew_demand = 0;
  int inactive_power = 0;
  int inactive_crew = 0;
  int satisfaction = 65;
  bool food_first = true;
  bool rationing = false;
  float last_food = 1.f;
  float last_water = 1.f;
  float last_tax = 0.f;
  float last_upkeep = 0.f;
  float last_balance = 0.f;

 private:
  void Tick(const std::vector<const ModuleSpec*>& modules, float shake,
            bool anchored, bool at_water, const std::vector<bool>& accessible);

  SupplyStock stock_;
  std::vector<ModuleActivity> activity_;
  double elapsed_ = 0;
};
}  // namespace game
#endif
