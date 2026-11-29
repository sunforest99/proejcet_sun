#ifndef GAME_FORTRESS_SYSTEMS_H_
#define GAME_FORTRESS_SYSTEMS_H_

#include <SFML/System/Vector2.hpp>
#include <SFML/Graphics/Rect.hpp>

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace game
{
enum class Supply { Fuel, Food, Water, Scrap, Metal, Parts, Shells, Wood, Medicine, Money, Count };
enum class Mount { Interior, Roof, Underside, InsideWall, OutsideWall, Front, Rear, UnderFloor, Any };
enum class ModuleActivity { Running, NoPower, NoCrew, NoFuel, NeedsWater, NeedsAnchor, NoAccess };

struct ModuleSpec
{
  std::string id;
  std::string name;
  sf::Vector2i size;
  Mount mount;
  float mass;
  int power;
  int crew;
  int hp;
  std::array<int, 3> cost;
  sf::IntRect sprite;
  int artwork_rotation = 0;
};

const std::vector<ModuleSpec>& ModuleCatalog();
const ModuleSpec& ModuleById(std::string_view id);

class FortressSystems
{
 public:
  FortressSystems();

  float& Stock(Supply type) { return stock_[static_cast<std::size_t>(type)]; }
  [[nodiscard]] float Stock(Supply type) const { return stock_[static_cast<std::size_t>(type)]; }
  static constexpr int kResidents = 16;
  static constexpr int kWorkers = 12;
  [[nodiscard]] float CargoMass() const;
  [[nodiscard]] float Capacity(Supply type, const std::vector<const ModuleSpec*>& modules) const;
  [[nodiscard]] bool CanAfford(const ModuleSpec& module) const;
  void Pay(const ModuleSpec& module);
  void Advance(float seconds, const std::vector<const ModuleSpec*>& modules, float shake, bool anchored = false,
               bool at_water = false, const std::vector<bool>& accessible = {});
  void CycleTax() { tax = (tax + 1) % 3; }
  void TogglePriority() { food_first = !food_first; }
  void EnactRationing() { rationing = true; }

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

  std::array<float, static_cast<std::size_t>(Supply::Count)> stock_{};
  std::vector<ModuleActivity> activity_;
  double elapsed_ = 0;
};
}  // namespace game
#endif
