#ifndef GAME_PLAY_SCENE_H_
#define GAME_PLAY_SCENE_H_

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/Graphics/Text.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <cstdint>
#include <memory>
#include <string_view>

#include "framework/Camera.h"
#include "framework/Scene.h"
#include "game/world/Fortress.h"
#include "game/world/WorldMap.h"

namespace sf
{
class Font;
}

namespace framework
{
class Game;
}

namespace game
{
class PlayScene final : public framework::Scene
{
 public:
  PlayScene(framework::Game& game, std::uint32_t seed,
            sf::Vector2f view_size = {1344.f, 768.f});

  void OnEvent(const sf::Event& event) override;
  void Update(float delta_seconds) override;
  void Draw(sf::RenderTarget& target) const override;

 private:
  void SetCameraCenter(sf::Vector2f center);
  void FollowFortress();
  void UpdateDriveHud();
  void UpdateOperationsHud();
  [[nodiscard]] sf::FloatRect OperationsPanelBounds() const;
  void DrawGrowth(sf::RenderTarget& target) const;
  bool HandleDebugKey(sf::Keyboard::Scancode key);
  void DrawDebugCursor(sf::RenderTarget& target) const;
  void UpdateDebugWindow();
  void CloseDebugWindow();
  [[nodiscard]] std::string DiagnosticsText() const;
  [[nodiscard]] std::optional<sf::Vector2i> BuildCell(sf::Vector2i pixel) const;

  framework::Game& game_;
  sf::Vector2f view_size_;
  std::uint32_t seed_;
  std::unique_ptr<sf::RenderWindow> debug_window_;
  bool debug_frozen_ = false;
  std::optional<sf::Vector2i> debug_cell_;
  std::string debug_message_;
  framework::Camera camera_;
  std::size_t selected_module_ = 0;
  bool building_ = false;
  bool showing_operations_ = false;
  bool editing_hull_ = false;
  bool placing_platform_ = false;
  std::optional<sf::Vector2i> platform_start_;
  bool showing_growth_ = false;
  bool growth_detail_ = false;
  std::size_t growth_index_ = 0;
  std::optional<sf::Vector2i> pointer_pixel_;
  std::optional<sf::Vector2i> build_cell_;
  std::string_view build_message_;
  bool fractional_zoom_for_tests_ = false;
  sf::Vector2f camera_center_{};
  float camera_speed_ = 960.f;
  float camera_zoom_ = 1.f;
  WorldMap world_;
  const sf::Font& minimap_font_;
  std::optional<sf::Font> korean_font_;
  const sf::Font& hud_font_;
  bool korean_hud_ = false;
  FortressArt fortress_art_;
  const sf::Texture& terrain_atlas_;
  Fortress fortress_;
  sf::Text drive_hud_;
  sf::Text operations_hud_;

  bool follow_fortress_ = true;
};
}  // namespace game

#endif
