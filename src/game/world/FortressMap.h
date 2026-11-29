// FortressMap은 시작 성채 타일을 로컬 좌표에 두고 전달받은 변환으로 그린다.
#ifndef GAME_FORTRESS_MAP_H_
#define GAME_FORTRESS_MAP_H_

#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/System/Vector2.hpp>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "FortressSystems.h"
#include "TileGrid.h"

namespace sf
{
class RenderTarget;
class Texture;
}  // namespace sf

namespace game
{
struct ModuleAnimation
{
  const sf::Texture* sheet;
  sf::Vector2i frame_size;
  int columns;
  int frame_count;
  int fps;
  sf::IntRect footprint;

  [[nodiscard]] sf::IntRect FrameAt(float seconds) const;
};

struct FortressArt
{
  const sf::Texture& hull;
  const sf::Texture& modules;
  std::map<std::string, ModuleAnimation> animations;
  float animation_time = 0.f;
};

class FortressMap
{
 public:
  static constexpr sf::Vector2i kSize{6, 5};

  struct Module
  {
    sf::Vector2i cell;
    const ModuleSpec* spec;
    int hp;
    bool flip;
  };

  FortressMap();
  [[nodiscard]] static const FortressMap& Haejin();
  [[nodiscard]] static const std::vector<FortressMap>& Examples();
  [[nodiscard]] sf::FloatRect VisualBounds() const;
  [[nodiscard]] const std::string& Name() const { return name_; }
  [[nodiscard]] float ReferenceMass() const { return reference_mass_; }
  [[nodiscard]] int Residents() const { return residents_; }
  [[nodiscard]] int DeckCount() const
  {
    return static_cast<int>(decks_.size());
  }
  [[nodiscard]] int CabinWidth() const { return Size().x - 2; }
  [[nodiscard]] sf::Vector2i Size() const { return grid_.Size(); }
  [[nodiscard]] const TileGrid& Grid() const { return grid_; }
  [[nodiscard]] std::string_view PlacementIssue(const ModuleSpec& spec,
                                                sf::Vector2i cell) const;
  void Install(const ModuleSpec& spec, sf::Vector2i cell, bool flip = false);
  bool Remove(sf::Vector2i cell);
  [[nodiscard]] std::optional<std::size_t> ModuleIndexAt(
      sf::Vector2i cell) const;
  [[nodiscard]] bool Has(std::string_view id) const;
  [[nodiscard]] std::vector<const ModuleSpec*> Specs() const;
  [[nodiscard]] float DryMass() const;
  [[nodiscard]] bool DeckReachable(int deck) const;
  [[nodiscard]] int ReachableDecks() const;
  [[nodiscard]] std::vector<bool> ModuleAccessibility() const;
  [[nodiscard]] std::string_view DeckAdditionIssue() const;
  void AddDeck();
  [[nodiscard]] std::string_view HullEditIssue(sf::Vector2i cell,
                                               bool place) const;
  void EditHull(sf::Vector2i cell, bool place);
  std::string_view PlacePlatform(sf::Vector2i first, sf::Vector2i last);
  bool DamageHull(sf::Vector2i cell);
  int RestoreBreaches();
  [[nodiscard]] bool IsBreach(sf::Vector2i cell) const;
  void Draw(sf::RenderTarget& target, sf::RenderStates states,
            const FortressArt& art, bool show_axles = false) const;

 private:
  explicit FortressMap(const std::vector<sf::Vector2i>& decks);
  [[nodiscard]] bool InRoom(sf::Vector2i cell) const;
  [[nodiscard]] TileGrid AccessMap(const TileGrid& hull) const;
  [[nodiscard]] bool HullConnected(const TileGrid& grid) const;
  [[nodiscard]] bool SupportsModule(sf::Vector2i cell) const;
  [[nodiscard]] bool HasCoreContact(sf::IntRect area,
                                    std::optional<sf::Vector2i> ignored) const;
  [[nodiscard]] std::vector<bool> ConnectedConstruction(
      std::optional<std::size_t> ignored_module = {},
      std::optional<sf::Vector2i> ignored_block = {}) const;
  [[nodiscard]] bool WouldDetach(std::optional<std::size_t> module,
                                 std::optional<sf::Vector2i> block) const;
  [[nodiscard]] bool HasAttachment(sf::IntRect area) const;
  [[nodiscard]] bool HasBlock(sf::Vector2i cell) const;

  TileGrid grid_{kSize};
  std::vector<Module> modules_;
  std::vector<sf::Vector2i> decks_;
  std::vector<sf::Vector2i> breaches_;
  std::vector<sf::Vector2i> extension_blocks_;
  std::string example_id_;
  std::string name_;
  float reference_mass_ = 0.f;
  int residents_ = 0;
  int reference_hull_blocks_ = 0;
  int HullBlocks() const;
};
}  // namespace game

#endif
