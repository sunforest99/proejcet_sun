#ifndef GAME_PLAYER_UI_H_
#define GAME_PLAYER_UI_H_

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/Text.hpp>
#include <cstddef>
#include <optional>
#include <string_view>

namespace sf
{
class RenderTarget;
}

namespace framework
{
class Resources;
}

namespace game
{
class PlayScene;

class PlayerUI
{
 public:
  PlayerUI(framework::Resources& resources, bool use_korean_font);
  void ToggleInterior() { showing_interior_ = !showing_interior_; }
  [[nodiscard]] bool ShowingInterior() const { return showing_interior_; }
  [[nodiscard]] bool ShowingGrowth() const { return showing_growth_; }
  void ToggleGrowth() { showing_growth_ = !showing_growth_; }
  void ToggleGrowthDetail() { growth_detail_ = !growth_detail_; }
  void SelectGrowthExample(bool next);
  void DrawJourneyResult(const PlayScene& scene, sf::RenderTarget& target) const;
  void DrawGrowth(const PlayScene& scene, sf::RenderTarget& target) const;
  void SetExpeditionMessage(std::string_view message) { expedition_message_ = message; }
  void SetOperationsMessage(std::string_view message) { operations_message_ = message; }
  void ShowOperations(const PlayScene& scene);
  void ToggleOperations(const PlayScene& scene);
  void SetBuildMessage(std::string_view message) { build_message_ = message; }
  void UpdateDriveHud(const PlayScene& scene);
  void UpdateOperationsHud(const PlayScene& scene);
  [[nodiscard]] bool Contains(const PlayScene& scene, sf::Vector2f ui) const;
  void Draw(const PlayScene& scene, sf::RenderTarget& target) const;

 private:
  [[nodiscard]] sf::FloatRect OperationsPanelBounds() const;

  const sf::Font& fallback_font_;
  std::optional<sf::Font> korean_font_;
  const sf::Font& hud_font_;
  bool korean_hud_;
  sf::Text drive_hud_;
  sf::Text operations_hud_;
  bool showing_interior_ = false;
  bool showing_growth_ = false;
  bool growth_detail_ = false;
  std::size_t growth_index_ = 0;
  bool showing_operations_ = false;
  std::string_view operations_message_;
  std::string_view expedition_message_;

  std::string_view
      build_message_;  // 건설 시도 결과를 HUD에 보여 주기 위해 보관한다.
};
}  // namespace game

#endif
