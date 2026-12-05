#ifndef GAME_FIELD_EXPEDITION_H_
#define GAME_FIELD_EXPEDITION_H_

#include <SFML/System/Vector2.hpp>
#include <optional>
#include <string_view>

namespace game
{
class Fortress;
class WorldMap;

class FieldExpedition
{
 public:
  [[nodiscard]] bool Active() const { return active_; }
  [[nodiscard]] sf::Vector2f Position() const { return position_; }
  [[nodiscard]] int Scrap() const { return scrap_; }
  [[nodiscard]] int Fuel() const { return fuel_; }

  std::string_view Toggle(Fortress& fortress, const WorldMap& world);
  void Move(const WorldMap& world, float direction, float seconds);
  std::string_view Collect(Fortress& fortress, WorldMap& world);
  void Dodge(float direction);
  std::string_view UseDecoy();
  std::string_view UpdatePatrol(const WorldMap& world, int minute, float seconds, bool made_noise);
  [[nodiscard]] const std::optional<sf::Vector2f>& PatrolPosition() const { return patrol_position_; }
  [[nodiscard]] bool DecoyAvailable() const { return decoy_available_; }

 private:
  void End();
  bool active_ = false;
  sf::Vector2f position_{};
  sf::Vector2f entry_{};
  int scrap_ = 0;
  int fuel_ = 0;
  float dodge_time_ = 0.f;
  float dodge_direction_ = 0.f;
  float dodge_cooldown_ = 0.f;
  std::optional<sf::Vector2f> patrol_position_;
  bool decoy_available_ = true;
  float decoy_x_ = 0.f;
  float decoy_time_ = 0.f;
};
}  // namespace game

#endif
