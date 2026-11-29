#include "FortressMap.h"
#include "game/data/JsonAsset.h"

#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>

#include <algorithm>
#include <stdexcept>
#include <array>
#include <cmath>
#include <utility>

namespace game
{
sf::IntRect ModuleAnimation::FrameAt(float seconds) const
{
  const auto frame = static_cast<int>(std::floor(seconds * fps)) % frame_count;
  return {{(frame % columns) * frame_size.x, (frame / columns) * frame_size.y},
          frame_size};
}

FortressMap::FortressMap()
{
  for (int x = 0; x < kSize.x; ++x)
  {
    grid_.Set({x, 0}, Tile::Hull);
    grid_.Set({x, kSize.y - 1}, Tile::Hull);
  }
  for (int y = 1; y < kSize.y - 1; ++y) grid_.Set({kSize.x - 1, y}, Tile::Hull);

  // Leave the lower two cells of the left end open as an entrance.
  grid_.Set({0, 1}, Tile::Hull);
}

const FortressMap& FortressMap::Haejin()
{
  const auto& examples = Examples();
  const auto start = std::find_if(examples.begin(), examples.end(), [](const FortressMap& example)
  {
    return example.example_id_ == "b01_start";
  });
  if (start == examples.end()) throw std::runtime_error("Missing example build: b01_start");
  return *start;
}

const std::vector<FortressMap>& FortressMap::Examples()
{
  static const auto examples = []
  {
    const JsonAsset source(std::filesystem::path(PROJECT_SUN_TEST_ASSETS) / "example_builds.json", 1);
    const auto& root = source.Root();
    const auto& grid = source.Object(root, "grid");
    if (source.Integer(grid, "cell_size_px") != TileGrid::kTileSize ||
        source.Integer(grid, "first_deck_y") != 0 || source.String(grid, "coordinates") != "y_up")
      source.Fail("unsupported grid coordinates");

    std::vector<FortressMap> maps;
    for (const auto& build : source.Array(root, "builds"))
    {
      const auto id = source.String(build, "id");
      const auto& deck_data = source.Array(build, "decks");
      const auto& modules = source.Array(build, "modules");
      if (deck_data.empty() || deck_data.size() > 12 || modules.size() > 512)
        source.Fail("invalid example build: " + id);
      const int deck_count = static_cast<int>(deck_data.size());
      std::vector<sf::Vector2i> decks;
      for (const auto& definition : deck_data)
      {
        const sf::Vector2i deck{source.Integer(definition, "left"),
                                source.Integer(definition, "right_exclusive")};
        if (source.Integer(definition, "level") != static_cast<int>(decks.size()) ||
            deck.x < 0 || deck.y <= deck.x || deck.y > 512)
          source.Fail("invalid deck in " + id);
        decks.push_back(deck);
      }

      FortressMap map(decks);
      map.example_id_ = id;
      map.name_ = id.substr(0, 3) + "  " + source.String(build, "name");
      map.reference_mass_ = source.Number(build, "reference_mass_t");
      map.residents_ = source.Integer(build, "residents");
      for (const auto& module : modules)
      {
        const auto module_id = source.String(module, "module_id");
        sf::Vector2i cell{source.Integer(module, "x"), source.Integer(module, "y")};
        const bool flip = source.Boolean(module, "flip_x");
        if (cell.x < -512 || cell.x > 512 || cell.y < -512 || cell.y > 512)
          source.Fail("module coordinates out of range in " + id);
        const auto& spec = ModuleById(module_id);
        // Reference builds use y-up coordinates with the first deck at y=0.
        cell = {cell.x + 1, deck_count * 4 - cell.y - spec.size.y + 1};
        map.Install(spec, cell, flip);
        if (spec.mount == Mount::Interior && spec.size.y > 3)
          for (int y = cell.y; y < cell.y + spec.size.y; ++y)
            for (int x = cell.x; x < cell.x + spec.size.x; ++x)
              if (y % 4 == 0) map.grid_.Set({x, y}, Tile::Empty);
      }
      map.reference_hull_blocks_ = map.HullBlocks();
      maps.push_back(std::move(map));
    }
    if (maps.empty()) source.Fail("no example builds");
    return maps;
  }();
  return examples;
}

FortressMap::FortressMap(const std::vector<sf::Vector2i>& decks)
    : grid_({std::max_element(decks.begin(), decks.end(), [](auto left_deck, auto right_deck)
                { return left_deck.y < right_deck.y; })->y + 2, static_cast<int>(decks.size()) * 4 + 3}),
      decks_(decks)
{
  for (std::size_t deck_index = 0; deck_index < decks_.size(); ++deck_index)
  {
    const auto deck = decks_[deck_index];
    const int floor = (static_cast<int>(decks_.size()) - static_cast<int>(deck_index)) * 4;
    for (int x = deck.x; x <= deck.y + 1; ++x)
    {
      grid_.Set({x, floor}, Tile::Hull);
      grid_.Set({x, floor - 4}, Tile::Hull);
    }
    for (int y = floor - 3; y < floor; ++y)
    {
      grid_.Set({deck.x, y}, Tile::Hull);
      grid_.Set({deck.y + 1, y}, Tile::Hull);
    }
  }
  for (int x = decks_.front().x; x <= decks_.front().y + 1; ++x)
    grid_.Set({x, Size().y - 2}, Tile::Hull);
}

bool FortressMap::InRoom(sf::Vector2i cell) const
{
  if (cell.y < 0 || cell.y >= static_cast<int>(decks_.size()) * 4) return false;
  const auto deck = decks_[decks_.size() - 1 - cell.y / 4];
  return cell.x > deck.x && cell.x <= deck.y && cell.y % 4 != 0;
}

namespace
{
const std::array<sf::Vector2i, 4> kNeighbors{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
}

TileGrid FortressMap::AccessMap(const TileGrid& hull) const
{
  TileGrid visited(Size());
  if (decks_.empty()) return visited;
  const auto IsWalkable = [&](sf::Vector2i cell)
  {
    return InRoom(cell) && hull.Get(cell) != Tile::Hull &&
           hull.Get({cell.x, (cell.y / 4 + 1) * 4}) == Tile::Hull;
  };

  std::vector<sf::Vector2i> pending;
  const auto Visit = [&](sf::Vector2i cell)
  {
    if (!IsWalkable(cell) || visited.Get(cell) != Tile::Empty) return;
    visited.Set(cell, Tile::Hull);
    pending.push_back(cell);
  };
  Visit({decks_.front().x + 1, (DeckCount() - 1) * 4 + 3});

  struct Passage { sf::Vector2i lower, upper; };
  std::vector<Passage> passages;
  for (const auto& module : modules_)
  {
    if (module.spec->id != "ladder_stairs" || module.hp <= 0) continue;
    const auto landing = module.cell - sf::Vector2i(0, 1);
    if (landing.y <= 0 || landing.y % 4 != 0 || IsBreach(landing)) continue;
    passages.push_back({module.cell, landing - sf::Vector2i(0, 1)});
  }

  for (std::size_t pending_index = 0; pending_index < pending.size(); ++pending_index)
  {
    const auto cell = pending[pending_index];
    for (auto offset : kNeighbors) Visit(cell + offset);
    for (const auto& passage : passages)
    {
      if (cell == passage.lower) Visit(passage.upper);
      if (cell == passage.upper) Visit(passage.lower);
    }
  }
  return visited;
}

bool FortressMap::DeckReachable(int deck) const
{
  if (deck < 0 || deck >= DeckCount()) return false;
  const auto access = AccessMap(grid_);
  const int y = (DeckCount() - 1 - deck) * 4 + 3;
  for (int x = decks_[deck].x + 1; x <= decks_[deck].y; ++x)
    if (access.Get({x, y}) == Tile::Hull) return true;
  return false;
}

int FortressMap::ReachableDecks() const
{
  int count = 0;
  for (int deck = 0; deck < DeckCount(); ++deck) count += DeckReachable(deck);
  return count;
}

std::vector<bool> FortressMap::ModuleAccessibility() const
{
  const auto access = AccessMap(grid_);
  std::vector<bool> accessibility;
  accessibility.reserve(modules_.size());
  for (const auto& module : modules_)
  {
    if (module.hp <= 0) continue;
    const auto cell = module.cell;
    bool reachable = !InRoom(cell);
    for (int y = cell.y; !reachable && y < cell.y + module.spec->size.y; ++y)
      for (int x = cell.x; !reachable && x < cell.x + module.spec->size.x; ++x)
        reachable = access.Get({x, y}) == Tile::Hull;
    accessibility.push_back(reachable);
  }
  return accessibility;
}

std::string_view FortressMap::DeckAdditionIssue() const
{
  if (decks_.empty() || DeckCount() >= 6) return "Deck limit reached";
  const auto top = decks_.back();
  if (top.y - top.x < 5) return "Roof is too narrow";
  const sf::IntRect extension({top.x + 1, -4}, {top.y - top.x, 4});
  for (auto block : extension_blocks_)
    if (extension.contains(block)) return "Clear blocks from the roof first";
  for (const auto& module : modules_)
    if (extension.findIntersection({module.cell, module.spec->size}))
      return "Clear modules from the roof first";
  for (int x = extension.position.x; x < extension.position.x + extension.size.x; ++x)
    if (grid_.Get({x, 0}) != Tile::Hull) return "Repair the roof before adding a deck";
  return {};
}

void FortressMap::AddDeck()
{
  const auto top = decks_.back();
  auto decks = decks_;
  decks.push_back({top.x + 1, top.y - 1});
  FortressMap expanded(decks);
  for (int y = 0; y < Size().y; ++y)
    for (int x = 0; x < Size().x; ++x)
      expanded.grid_.Set({x, y + 4}, grid_.Get({x, y}));
  grid_ = std::move(expanded.grid_);
  decks_ = std::move(decks);
  for (auto& module : modules_) module.cell.y += 4;
  for (auto& breach : breaches_) breach.y += 4;
  for (auto& block : extension_blocks_) block.y += 4;
  extension_blocks_.erase(std::remove_if(extension_blocks_.begin(), extension_blocks_.end(),
      [&](auto block) { return grid_.Set(block, Tile::Hull); }), extension_blocks_.end());
}

namespace
{
bool SharesFace(sf::IntRect first_area, sf::IntRect second_area)
{
  const auto first_end = first_area.position + first_area.size;
  const auto second_end = second_area.position + second_area.size;
  return ((first_end.x == second_area.position.x || second_end.x == first_area.position.x) &&
          std::max(first_area.position.y, second_area.position.y) < std::min(first_end.y, second_end.y)) ||
         ((first_end.y == second_area.position.y || second_end.y == first_area.position.y) &&
          std::max(first_area.position.x, second_area.position.x) < std::min(first_end.x, second_end.x));
}
}  // namespace

bool FortressMap::HasBlock(sf::Vector2i cell) const
{
  return grid_.Get(cell) == Tile::Hull ||
         std::find(extension_blocks_.begin(), extension_blocks_.end(), cell) != extension_blocks_.end();
}

bool FortressMap::HasCoreContact(sf::IntRect area, std::optional<sf::Vector2i> ignored) const
{
  const auto end = area.position + area.size;
  const auto Touches = [&](sf::Vector2i cell)
  {
    return ignored != cell && grid_.Get(cell) == Tile::Hull;
  };
  for (int x = area.position.x; x < end.x; ++x)
    if (Touches({x, area.position.y - 1}) || Touches({x, end.y})) return true;
  for (int y = area.position.y; y < end.y; ++y)
    if (Touches({area.position.x - 1, y}) || Touches({end.x, y})) return true;
  return false;
}

std::vector<bool> FortressMap::ConnectedConstruction(
    std::optional<std::size_t> ignored_module, std::optional<sf::Vector2i> ignored_block) const
{
  std::vector<sf::IntRect> areas;
  for (const auto& module : modules_) areas.emplace_back(module.cell, module.spec->size);
  for (auto block : extension_blocks_) areas.emplace_back(block, sf::Vector2i(1, 1));
  const auto Ignored = [&](std::size_t area_index)
  {
    return ignored_module == area_index || (area_index >= modules_.size() && ignored_block == areas[area_index].position);
  };

  std::vector<bool> connected(areas.size());
  std::vector<std::size_t> queue;
  for (std::size_t area_index = 0; area_index < areas.size(); ++area_index)
    if (!Ignored(area_index) && HasCoreContact(areas[area_index], ignored_block))
    {
      connected[area_index] = true;
      queue.push_back(area_index);
    }

  for (std::size_t queue_index = 0; queue_index < queue.size(); ++queue_index)
    for (std::size_t neighbor_index = 0; neighbor_index < areas.size(); ++neighbor_index)
      if (!connected[neighbor_index] && !Ignored(neighbor_index) && SharesFace(areas[queue[queue_index]], areas[neighbor_index]))
      {
        connected[neighbor_index] = true;
        queue.push_back(neighbor_index);
      }
  return connected;
}

bool FortressMap::WouldDetach(std::optional<std::size_t> module,
                              std::optional<sf::Vector2i> block) const
{
  const auto before = ConnectedConstruction();
  const auto after = ConnectedConstruction(module, block);
  for (std::size_t area_index = 0; area_index < before.size(); ++area_index)
  {
    if (module == area_index || (area_index >= modules_.size() && block == extension_blocks_[area_index - modules_.size()]))
      continue;
    if (before[area_index] && !after[area_index]) return true;
  }
  return false;
}

bool FortressMap::HasAttachment(sf::IntRect area) const
{
  if (HasCoreContact(area, {})) return true;
  const auto attached = ConnectedConstruction();
  for (std::size_t module_index = 0; module_index < modules_.size(); ++module_index)
    if (attached[module_index] && SharesFace(area, {modules_[module_index].cell, modules_[module_index].spec->size})) return true;
  for (std::size_t block_index = 0; block_index < extension_blocks_.size(); ++block_index)
    if (attached[modules_.size() + block_index] && SharesFace(area, {extension_blocks_[block_index], {1, 1}})) return true;
  return false;
}

bool FortressMap::HullConnected(const TileGrid& grid) const
{
  std::vector<sf::Vector2i> pending;
  const auto size = grid.Size();
  for (int x = 0; x < size.x && pending.empty(); ++x)
    if (grid.Get({x, size.y - 2}) == Tile::Hull) pending.push_back({x, size.y - 2});
  if (pending.empty()) return false;

  TileGrid visited(size);
  visited.Set(pending.front(), Tile::Hull);
  for (std::size_t pending_index = 0; pending_index < pending.size(); ++pending_index)
    for (auto offset : kNeighbors)
    {
      const auto neighbor = pending[pending_index] + offset;
      if (grid.Get(neighbor) != Tile::Hull || visited.Get(neighbor) == Tile::Hull) continue;
      visited.Set(neighbor, Tile::Hull);
      pending.push_back(neighbor);
    }

  for (int y = 0; y < size.y; ++y)
    for (int x = 0; x < size.x; ++x)
      if (grid.Get({x, y}) == Tile::Hull && visited.Get({x, y}) != Tile::Hull) return false;
  return true;
}

bool FortressMap::SupportsModule(sf::Vector2i cell) const
{
  for (const auto& module : modules_)
  {
    const auto end = module.cell + module.spec->size;
    if (module.spec->mount == Mount::Front || module.spec->mount == Mount::Rear ||
        module.spec->mount == Mount::OutsideWall)
    {
      const int wall = module.cell.x < 0 ? end.x : module.cell.x - 1;
      if (cell.x == wall && cell.y >= module.cell.y && cell.y < end.y) return true;
      continue;
    }
    if (cell.x < module.cell.x || cell.x >= end.x) continue;
    if (module.spec->mount == Mount::Underside || module.spec->mount == Mount::UnderFloor)
    {
      if (cell.y == module.cell.y - 1) return true;
    }
    else if (cell.y == end.y ||
             (module.spec->id == "ladder_stairs" && cell.y == module.cell.y - 1))
      return true;
  }
  return false;
}

bool FortressMap::IsBreach(sf::Vector2i cell) const
{
  return std::find(breaches_.begin(), breaches_.end(), cell) != breaches_.end();
}

std::string_view FortressMap::HullEditIssue(sf::Vector2i cell, bool place) const
{
  if (decks_.empty())
    return "Outside the hull";
  if (place)
  {
    if (HasBlock(cell)) return "Hull block already exists";
    if (ModuleIndexAt(cell)) return "Overlaps a module";
    if (!HasAttachment({cell, {1, 1}})) return "Needs face contact with the fortress";
    for (const auto& module : modules_)
      if (module.spec->id == "ladder_stairs" && cell == module.cell - sf::Vector2i(0, 2))
        return "Blocks a ladder exit";
    if (InRoom(cell) && !IsBreach(cell))
    {
      const auto current_access = AccessMap(grid_);
      auto trial = grid_;
      trial.Set(cell, Tile::Hull);
      const auto edited_access = AccessMap(trial);
      for (const auto& module : modules_)
      {
        const auto start = module.cell;
        if (InRoom(start) && current_access.Get(start) == Tile::Hull &&
            edited_access.Get(start) == Tile::Empty)
          return "Would block access to an installed module";
      }
    }
    return {};
  }
  if (!HasBlock(cell)) return "No hull block";
  if (WouldDetach({}, cell)) return "Would detach built structures";
  if (!grid_.Contains(cell)) return {};
  if (cell.y == Size().y - 2) return "The lower girder is structural";
  if (SupportsModule(cell)) return "Supports an installed module";
  auto trial = grid_;
  trial.Set(cell, Tile::Empty);
  return HullConnected(trial) ? std::string_view{} : "Would disconnect the hull";
}

void FortressMap::EditHull(sf::Vector2i cell, bool place)
{
  if (grid_.Contains(cell))
    grid_.Set(cell, place ? Tile::Hull : Tile::Empty);
  else if (place)
    extension_blocks_.push_back(cell);
  else
    extension_blocks_.erase(std::remove(extension_blocks_.begin(), extension_blocks_.end(), cell),
                            extension_blocks_.end());
  if (place) breaches_.erase(std::remove(breaches_.begin(), breaches_.end(), cell), breaches_.end());
}

std::string_view FortressMap::PlacePlatform(sf::Vector2i first, sf::Vector2i last)
{
  if (first.y != last.y) return "Platform ends must be on the same row";
  if (first.x > last.x) std::swap(first.x, last.x);
  const sf::IntRect row(first, {last.x - first.x + 1, 1});
  if (!HasAttachment(row)) return "Platform needs face contact";

  for (int x = first.x; x <= last.x; ++x)
  {
    const sf::Vector2i cell{x, first.y};
    if (HasBlock(cell) || ModuleIndexAt(cell)) return "Platform overlaps existing construction";
  }

  // Start at the point touching the existing structure, then grow along the row.
  int contact = first.x;
  while (contact < last.x && !HasAttachment({{contact, first.y}, {1, 1}})) ++contact;
  for (int direction : {1, -1})
    for (int x = direction > 0 ? contact : contact - 1;
         x >= first.x && x <= last.x; x += direction)
    {
      const sf::Vector2i cell{x, first.y};
      if (const auto issue = HullEditIssue(cell, true); !issue.empty()) return issue;
      EditHull(cell, true);
    }
  return {};
}

bool FortressMap::DamageHull(sf::Vector2i cell)
{
  if (!HasBlock(cell)) return false;
  EditHull(cell, false);
  breaches_.push_back(cell);
  return true;
}

int FortressMap::RestoreBreaches()
{
  auto damaged = std::move(breaches_);
  breaches_.clear();
  int repaired = 0;
  for (auto cell : damaged)
  {
    if (ModuleIndexAt(cell))
      breaches_.push_back(cell);
    else
    {
      EditHull(cell, true);
      ++repaired;
    }
  }
  return repaired;
}

sf::FloatRect FortressMap::VisualBounds() const
{
  sf::Vector2i low{};
  auto high = Size();
  for (const auto& module : modules_)
  {
    low.x = std::min(low.x, module.cell.x);
    low.y = std::min(low.y, module.cell.y);
    high.x = std::max(high.x, module.cell.x + module.spec->size.x);
    high.y = std::max(high.y, module.cell.y + module.spec->size.y);
  }
  for (auto block : extension_blocks_)
  {
    low.x = std::min(low.x, block.x);
    low.y = std::min(low.y, block.y);
    high.x = std::max(high.x, block.x + 1);
    high.y = std::max(high.y, block.y + 1);
  }
  return {TileGrid::TileToWorld(low), TileGrid::TileToWorld(high - low)};
}

std::string_view FortressMap::PlacementIssue(const ModuleSpec& spec, sf::Vector2i cell) const
{
  const sf::IntRect area(cell, spec.size);
  for (const auto& module : modules_)
    if (area.findIntersection({module.cell, module.spec->size})) return "Overlaps a module";

  for (int y = cell.y; y < cell.y + spec.size.y; ++y)
    for (int x = cell.x; x < cell.x + spec.size.x; ++x)
    {
      const sf::Vector2i occupied_cell{x, y};
      if (HasBlock(occupied_cell)) return "Overlaps hull";
      const bool in_room = InRoom(occupied_cell);
      const bool open_between_decks =
          InRoom(occupied_cell - sf::Vector2i(0, 1)) &&
          InRoom(occupied_cell + sf::Vector2i(0, 1));
      if (spec.mount == Mount::Interior && !in_room && !open_between_decks)
        return "Interior module must fit inside the hull";
      if (spec.mount == Mount::Roof && (in_room || open_between_decks))
        return "Roof module must be outside the hull";
    }

  if (!HasAttachment(area)) return "Needs face contact with the fortress";
  if (spec.id == "ladder_stairs" && cell.y > 1 &&
      !InRoom(cell - sf::Vector2i(0, 2))) return "Ladder needs an upper landing";
  if (InRoom(cell) && AccessMap(grid_).Get(cell) == Tile::Empty) return "Deck is unreachable";
  return {};
}

void FortressMap::Install(const ModuleSpec& spec, sf::Vector2i cell, bool flip)
{
  modules_.push_back({cell, &spec, spec.hp, flip});
}

std::optional<std::size_t> FortressMap::ModuleIndexAt(sf::Vector2i cell) const
{
  for (std::size_t module_index = 0; module_index < modules_.size(); ++module_index)
    if (sf::IntRect(modules_[module_index].cell, modules_[module_index].spec->size).contains(cell)) return module_index;
  return std::nullopt;
}

bool FortressMap::Remove(sf::Vector2i cell)
{
  const auto index = ModuleIndexAt(cell);
  if (!index || WouldDetach(index, {})) return false;
  if (modules_[*index].spec->id == "ladder_stairs")
  {
    const auto module = modules_[*index];
    modules_.erase(modules_.begin() + *index);
    const int upper = DeckCount() - (module.cell.y - 1) / 4;
    if (upper < DeckCount() && !DeckReachable(upper))
    {
      const bool blocks_access = std::any_of(modules_.begin(), modules_.end(), [&](const auto& installed_module)
      {
        return InRoom(installed_module.cell) && installed_module.cell.y < module.cell.y - 1;
      });
      if (blocks_access)
      {
        modules_.insert(modules_.begin() + *index, module);
        return false;
      }
    }
    return true;
  }
  modules_.erase(modules_.begin() + *index);
  return true;
}

bool FortressMap::Has(std::string_view id) const
{
  return std::any_of(modules_.begin(), modules_.end(), [&](const auto& installed_module)
  {
    return installed_module.hp > 0 && installed_module.spec->id == id;
  });
}

std::vector<const ModuleSpec*> FortressMap::Specs() const
{
  std::vector<const ModuleSpec*> specs;
  specs.reserve(modules_.size());
  for (const auto& installed_module : modules_) if (installed_module.hp > 0) specs.push_back(installed_module.spec);
  return specs;
}

int FortressMap::HullBlocks() const
{
  int count = 0;
  for (int y = 0; y < Size().y; ++y)
    for (int x = 0; x < Size().x; ++x)
      if (grid_.Get({x, y}) == Tile::Hull) ++count;
  return count + static_cast<int>(extension_blocks_.size());
}

float FortressMap::DryMass() const
{
  float mass = reference_hull_blocks_ > 0
      ? 48.8f * HullBlocks() / reference_hull_blocks_ : 0.f;
  for (const auto& module : modules_) mass += module.spec->mass;
  return mass;
}

void FortressMap::Draw(sf::RenderTarget& target, sf::RenderStates states, const FortressArt& art, bool show_axles) const
{
  if (decks_.empty())
  {
    sf::RectangleShape block({32.f, 32.f});
    block.setFillColor(sf::Color(165, 113, 65));
    for (int y = 0; y < Size().y; ++y)
      for (int x = 0; x < Size().x; ++x)
        if (grid_.Get({x, y}) == Tile::Hull)
        {
          block.setPosition(TileGrid::TileToWorld({x, y}));
          target.draw(block, states);
        }
    return;
  }

  sf::Sprite tile(art.hull, {{0, 0}, {TileGrid::kTileSize, TileGrid::kTileSize}});
  for (int row = 0; row < Size().y; ++row)
    for (int column = 0; column < Size().x; ++column)
    {
      const sf::Vector2i cell{column, row};
      if (HasBlock(cell) || !InRoom(cell)) continue;
      tile.setPosition(TileGrid::TileToWorld(cell));
      target.draw(tile, states);
    }

  constexpr int kTileSize = TileGrid::kTileSize;
  constexpr sf::Vector2i kHullArt{990, 0};
  constexpr sf::Vector2i kBraceArt{33, 33};
  constexpr sf::Vector2i kPlateArt{66, 33};
  constexpr sf::Vector2i kPatchArt{33, 66};
  constexpr int kPanelInset = 4;
  constexpr int kPanelSize = kTileSize - 2 * kPanelInset;
  constexpr int kPanelSpacing = 5;
  sf::Sprite panel(art.hull);
  const auto DrawHullTile = [&](sf::Vector2i cell)
  {
    // Mirrored neighbors sample the same edge of the atlas tile at their seam.
    const bool mirror_x = cell.x % 2 != 0;
    const bool mirror_y = cell.y % 2 != 0;
    tile.setTextureRect({
        kHullArt + sf::Vector2i(mirror_x ? kTileSize : 0, mirror_y ? kTileSize : 0),
        {mirror_x ? -kTileSize : kTileSize, mirror_y ? -kTileSize : kTileSize}});
    const auto position = TileGrid::TileToWorld(cell);
    tile.setPosition(position);
    target.draw(tile, states);

    const bool reinforced_base = cell.y == Size().y - 2 &&
        grid_.Get(cell) == Tile::Hull &&
        HasBlock(cell - sf::Vector2i(1, 0)) && HasBlock(cell + sf::Vector2i(1, 0));
    const int pattern = (cell.x + 2 * cell.y) % kPanelSpacing;
    if (!reinforced_base && pattern != 0 && std::abs(pattern) != 2) return;

    const auto detail = reinforced_base ? kBraceArt : pattern == 0 ? kPlateArt : kPatchArt;
    const sf::Vector2i inset{kPanelInset, kPanelInset};
    panel.setTextureRect({detail + inset, {kPanelSize, kPanelSize}});
    panel.setPosition(position + sf::Vector2f(inset));
    target.draw(panel, states);
  };

  for (int row = 0; row < Size().y; ++row)
    for (int column = 0; column < Size().x; ++column)
      if (grid_.Get({column, row}) == Tile::Hull) DrawHullTile({column, row});
  for (const auto cell : extension_blocks_) DrawHullTile(cell);

  sf::Sprite sprite(art.modules);
  for (const auto& module : modules_)
  {
    if (!show_axles && module.spec->id == "wheel_axle") continue;
    const auto size = TileGrid::TileToWorld(module.spec->size);
    const auto position = TileGrid::TileToWorld(module.cell);
    const auto animated = art.animations.find(module.spec->id);
    const auto* animation = animated == art.animations.end() ? nullptr : &animated->second;
    if (!animation && module.spec->sprite.size.x == 0) continue;
    const auto footprint = animation ? animation->footprint
                                     : sf::IntRect({}, module.spec->sprite.size);
    sprite.setTexture(animation ? *animation->sheet : art.modules);
    sprite.setTextureRect(animation ? animation->FrameAt(art.animation_time)
                                    : module.spec->sprite);
    sprite.setOrigin(sf::Vector2f(footprint.position) + sf::Vector2f(footprint.size) / 2.f);

    const float scale = std::min({1.f, size.x / footprint.size.x, size.y / footprint.size.y});
    sprite.setScale({scale, scale});

    auto placed = states;
    placed.transform.translate(position + size / 2.f);
    placed.transform.scale({module.flip ? -1.f : 1.f, 1.f});
    target.draw(sprite, placed);
  }
}
}  // namespace game
