#ifndef GAME_PLAYER_INPUT_H_
#define GAME_PLAYER_INPUT_H_

#include <SFML/System/Vector2.hpp>
#include <vector>
#include <optional>

namespace sf
{
class Event;
}

namespace framework
{
class Input;
}

namespace game
{
class PlayScene;
class PlayerUI;

class PlayerInput
{
 public:
  void Bind(framework::Input& input) const;
  void HandleEvent(PlayScene& scene, const sf::Event& event);
  void Update(PlayScene& scene, float delta_seconds);
  [[nodiscard]] bool GetMouseButtonDown(unsigned button) const
  {
    return GetMouseButtonDownPosition(button).has_value();
  }
  [[nodiscard]] std::optional<sf::Vector2i> GetMouseButtonDownPosition(
      unsigned button) const;

 private:
  struct Frame
  {
    float drive;
    sf::Vector2f camera_direction;
    int camera_speed_change;
    bool toggle_anchor;
    bool collect_supplies;
    bool follow_fortress;
  };

  [[nodiscard]] Frame ReadFrame(const framework::Input& input) const;
  void ProcessMouseInput(PlayScene& scene);
  void HandleBuildClick(PlayScene& scene, sf::Vector2i cell, bool place);

  std::optional<sf::Vector2i> pointer_pixel_;
  struct BuildClick
  {
    sf::Vector2i pixel;
    sf::Vector2i cell;
    unsigned button;
  };
  std::vector<BuildClick> build_clicks_;
};
}  // namespace game

#endif
