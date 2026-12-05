// 선체와 설치 모듈의 배치, 연결, 층 접근성, 시각화를 성채 로컬 좌표에서 처리한다.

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
sf::IntRect ModuleAnimation::FrameAt(double seconds) const  // 화면 그리기에서 재생 시간에 해당하는 프레임의 텍스처 영역을 선택한다.
{
  const auto frame = static_cast<int>(std::fmod(std::floor(seconds * fps), frame_count));  // 프레임이며 호출 결과를 만드는 데 쓴다.
  return {{(frame % columns) * frame_size.x, (frame / columns) * frame_size.y},
          frame_size};
}

FortressMap::FortressMap()                  // 선체의 초기 벽과 층 구조를 구성한다.
{
  for (int x = 0; x < kSize.x; ++x)         // 가로 위치.
  {
    grid_.Set({x, 0}, Tile::Hull);
    grid_.Set({x, kSize.y - 1}, Tile::Hull);
  }
  for (int y = 1; y < kSize.y - 1; ++y) grid_.Set({kSize.x - 1, y}, Tile::Hull);  // 세로 위치.

  grid_.Set({0, 1}, Tile::Hull);            // Leave the lower two cells of the left end open as an entrance.
}

const FortressMap& FortressMap::Haejin()    // PlayScene 생성자가 시작 성채와 시작 지형 검증에 필요한 크기를 얻을 때 호출한다.
{
  const auto& examples = Examples();        // 예시 배치 목록이며 다음 처리 조건을 판단할 때 읽는다.
  const auto start = std::find_if(examples.begin(), examples.end(), [](const FortressMap& example)  // 시작 위치이며 다음 처리 조건을 판단할 때 읽는다.
  {
    return example.example_id_ == "b01_start";
  });
  if (start == examples.end()) throw std::runtime_error("Missing example build: b01_start");
  return *start;
}

const std::vector<FortressMap>& FortressMap::Examples()  // JSON의 예시 배치를 한 번 읽어 재사용한다. 모듈별 정의는 공용 카탈로그를 참조한다.
                                                         // 예시 목록에서 시작 성채인 해진 조회가 시작 배치를 찾고 성장 화면 그리기가 예시를 표시할 때 호출한다.
{
  static const auto examples = []           // 예시 배치 목록이며 호출 결과를 만드는 데 쓴다.
  {
    const JsonAsset source(std::filesystem::path(PROJECT_SUN_TEST_ASSETS) / "example_builds.json", 1);  // 입력 데이터이며 다음 처리 조건을 판단할 때 읽는다.
    const auto& root = source.Root();       // 최상위 JSON 값.
    const auto& grid = source.Object(root, "grid");  // 타일 격자이며 다음 처리 조건을 판단할 때 읽는다.
    if (source.Integer(grid, "cell_size_px") != TileGrid::kTileSize ||
        source.Integer(grid, "first_deck_y") != 0 || source.String(grid, "coordinates") != "y_up")
      source.Fail("unsupported grid coordinates");

    std::vector<FortressMap> maps;          // 지도 또는 타일 배치 목록이며 다음 처리 조건을 판단할 때 읽는다.
    for (const auto& build : source.Array(root, "builds"))  // 건설.
    {
      const auto id = source.String(build, "id");  // 식별자.
      const auto& deck_data = source.Array(build, "decks");  // 성채 층 데이터이며 다음 처리 조건을 판단할 때 읽는다.
      const auto& modules = source.Array(build, "modules");  // 모듈 목록이며 다음 처리 조건을 판단할 때 읽는다.
      if (deck_data.empty() || deck_data.size() > 12 || modules.size() > 512)
        source.Fail("invalid example build: " + id);
      const int deck_count = static_cast<int>(deck_data.size());  // 성채 층 개수.
      std::vector<sf::Vector2i> decks;      // 성채 층 목록이며 다음 처리 조건을 판단할 때 읽는다.
      for (const auto& definition : deck_data)  // 설정 데이터이며 다음 처리 조건을 판단할 때 읽는다.
      {
        const sf::Vector2i deck{source.Integer(definition, "left"),  // 성채 층.
                                source.Integer(definition, "right_exclusive")};
        if (source.Integer(definition, "level") != static_cast<int>(decks.size()) ||
            deck.x < 0 || deck.y <= deck.x || deck.y > 512)
          source.Fail("invalid deck in " + id);
        decks.push_back(deck);
      }

      FortressMap map(decks);               // 지도 또는 타일 배치이며 다음 처리 조건을 판단할 때 읽는다.
      map.example_id_ = id;
      map.name_ = id.substr(0, 3) + "  " + source.String(build, "name");
      map.reference_mass_ = source.Number(build, "reference_mass_t");
      map.residents_ = source.Integer(build, "residents");
      for (const auto& module : modules)    // 모듈.
      {
        const auto module_id = source.String(module, "module_id");  // 모듈 식별자.
        sf::Vector2i cell{source.Integer(module, "x"), source.Integer(module, "y")};  // 타일 칸이며 다음 처리 조건을 판단할 때 읽는다.
        const bool flip = source.Boolean(module, "flip_x");  // 그림 반전 여부.
        if (cell.x < -512 || cell.x > 512 || cell.y < -512 || cell.y > 512)
          source.Fail("module coordinates out of range in " + id);
        const auto& spec = ModuleById(module_id);  // 모듈 정의이며 다음 처리 조건을 판단할 때 읽는다.
        cell = {cell.x + 1, deck_count * 4 - cell.y - spec.size.y + 1};  // Reference builds use y-up coordinates with the first deck at y=0.
        map.Install(spec, cell, flip);
        if (spec.mount == Mount::Interior && spec.size.y > 3)
          for (int y = cell.y; y < cell.y + spec.size.y; ++y)  // 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
            for (int x = cell.x; x < cell.x + spec.size.x; ++x)  // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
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

FortressMap::FortressMap(const std::vector<sf::Vector2i>& decks)  // 선체의 초기 벽과 층 구조를 구성한다.
    : grid_({std::max_element(decks.begin(), decks.end(), [](auto left_deck, auto right_deck)  // 왼쪽 성채 층. 오른쪽 성채 층.
                { return left_deck.y < right_deck.y; })->y + 2, static_cast<int>(decks.size()) * 4 + 3}),
      decks_(decks)
{
  for (std::size_t deck_index = 0; deck_index < decks_.size(); ++deck_index)  // 성채 층 목록 인덱스.
  {
    const auto deck = decks_[deck_index];   // 성채 층.
    const int floor = (static_cast<int>(decks_.size()) - static_cast<int>(deck_index)) * 4;  // 바닥 높이.
    for (int x = deck.x; x <= deck.y + 1; ++x)  // 가로 위치.
    {
      grid_.Set({x, floor}, Tile::Hull);
      grid_.Set({x, floor - 4}, Tile::Hull);
    }
    for (int y = floor - 3; y < floor; ++y)  // 세로 위치.
    {
      grid_.Set({deck.x, y}, Tile::Hull);
      grid_.Set({deck.y + 1, y}, Tile::Hull);
    }
  }
  for (int x = decks_.front().x; x <= decks_.front().y + 1; ++x)  // 가로 위치.
    grid_.Set({x, Size().y - 2}, Tile::Hull);
}

bool FortressMap::InRoom(sf::Vector2i cell) const  // 좌표가 성채 층 내부에 있는지 확인.
{
  if (cell.y < 0 || cell.y >= static_cast<int>(decks_.size()) * 4) return false;
  const auto deck = decks_[decks_.size() - 1 - cell.y / 4];  // 성채 층이며 호출 결과를 만드는 데 쓴다.
  return cell.x > deck.x && cell.x <= deck.y && cell.y % 4 != 0;
}

namespace
{
const std::array<sf::Vector2i, 4> kNeighbors{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};  // 인접 칸 목록.
}

TileGrid FortressMap::AccessMap(const TileGrid& hull) const  // 입구에서 걸을 수 있는 칸을 찾는다. 층 사이는 파손되지 않은 계단 연결을 통해 이동한다.
                                                             // 배치 검사, 층 접근성 조회, 선체 편집 검사가 같은 경로 탐색을 사용한다.
{
  TileGrid visited(Size());                 // 탐색을 마친 칸이며 다음 처리 조건을 판단할 때 읽는다.
  if (decks_.empty()) return visited;
  const auto IsWalkable = [&](sf::Vector2i cell)  // 내부가 비어 있고 아래에 바닥이 있는지 확인이며 다음 처리 조건을 판단할 때 읽는다.
  {
    return InRoom(cell) && hull.Get(cell) != Tile::Hull &&
           hull.Get({cell.x, (cell.y / 4 + 1) * 4}) == Tile::Hull;
  };

  std::vector<sf::Vector2i> pending;        // visited의 Hull 값은 탐색이 도달한 표시다. pending에는 아직 이웃을 확인할 칸을 넣는다.
  const auto Visit = [&](sf::Vector2i cell)  // 탐색하지 않은 통행 가능 칸을 대기열에 넣기이며 다음 처리 조건을 판단할 때 읽는다.
  {
    if (!IsWalkable(cell) || visited.Get(cell) != Tile::Empty) return;
    visited.Set(cell, Tile::Hull);
    pending.push_back(cell);
  };
  Visit({decks_.front().x + 1, (DeckCount() - 1) * 4 + 3});

  struct Passage { sf::Vector2i lower, upper; };  // 서로 다른 층의 이동 가능 칸 두 개를 잇는다. 아래층. 위쪽.
  std::vector<Passage> passages;            // 층 사이 연결 경로 목록.
  for (const auto& module : modules_)       // 모듈이며 다음 처리 조건을 판단할 때 읽는다.
  {
    if (module.spec->id != "ladder_stairs" || module.hp <= 0) continue;
    const auto landing = module.cell - sf::Vector2i(0, 1);  // 사다리가 닿는 층 입구이며 다음 처리 조건을 판단할 때 읽는다.
    if (landing.y <= 0 || landing.y % 4 != 0 || IsBreach(landing)) continue;
    passages.push_back({module.cell, landing - sf::Vector2i(0, 1)});
  }

  for (std::size_t pending_index = 0; pending_index < pending.size(); ++pending_index)  // 처리 대기 목록 목록 인덱스.
  {
    const auto cell = pending[pending_index];  // 타일 칸이며 다음 처리 조건을 판단할 때 읽는다.
    for (auto offset : kNeighbors) Visit(cell + offset);  // 기준점에서 떨어진 거리.
    for (const auto& passage : passages)    // 층 사이 연결 경로이며 다음 처리 조건을 판단할 때 읽는다.
    {
      if (cell == passage.lower) Visit(passage.upper);
      if (cell == passage.upper) Visit(passage.lower);
    }
  }
  return visited;
}

bool FortressMap::DeckReachable(int deck) const  // 입구에서 접근 가능한 층 수 계산의 접근 가능 층 집계와 선체 연결을 유지할 수 있으면 설치 모듈 제거의 계단 철거 검사가 사용한다.
{
  if (deck < 0 || deck >= DeckCount()) return false;
  return DeckReachable(deck, AccessMap(grid_));
}

bool FortressMap::DeckReachable(int deck, const TileGrid& access) const
{
  const int y = (DeckCount() - 1 - deck) * 4 + 3;  // 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
  for (int x = decks_[deck].x + 1; x <= decks_[deck].y; ++x)  // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    if (access.Get({x, y}) == Tile::Hull) return true;
  return false;
}

int FortressMap::ReachableDecks() const     // 디버그 문구 작성에서 성채의 접근 가능 층 수를 표시할 때 호출한다.
{
  const auto access = AccessMap(grid_);
  int count = 0;
  for (int deck = 0; deck < DeckCount(); ++deck) count += DeckReachable(deck, access);  // 성채 층.
  return count;
}

std::vector<bool> FortressMap::ModuleAccessibility() const  // 모듈 정보 갱신이 운영할 수 있는 모듈을 판단할 때 호출한다.
{
  return ModuleAccessibility(grid_);
}

std::vector<bool> FortressMap::ModuleAccessibility(const TileGrid& hull) const
{
  const auto access = AccessMap(hull);
  std::vector<bool> accessibility;          // 모듈별 접근 가능 여부이며 호출 결과를 만드는 데 쓴다.
  accessibility.reserve(modules_.size());
  for (const auto& module : modules_)       // 모듈이며 다음 처리 조건을 판단할 때 읽는다.
  {
    if (module.hp <= 0) continue;
    const auto cell = module.cell;          // 타일 칸.
    bool reachable = !InRoom(cell);         // 도달 가능 여부.
    for (int y = cell.y; !reachable && y < cell.y + module.spec->size.y; ++y)  // 세로 위치.
      for (int x = cell.x; !reachable && x < cell.x + module.spec->size.x; ++x)  // 가로 위치.
        reachable = access.Get({x, y}) == Tile::Hull;
    accessibility.push_back(reachable);
  }
  return accessibility;
}

std::string_view FortressMap::DeckAdditionIssue() const  // 성채 위에 층 추가에서 확장 전 지붕과 설치 공간을 검사한다.
{
  if (decks_.empty() || DeckCount() >= 6) return "Deck limit reached";
  const auto top = decks_.back();           // 위쪽 좌표이며 다음 처리 조건을 판단할 때 읽는다.
  if (top.y - top.x < 5) return "Roof is too narrow";
  const sf::IntRect extension({top.x + 1, -4}, {top.y - top.x, 4});  // 기본 선체 밖 확장부이며 다음 처리 조건을 판단할 때 읽는다.
  for (auto block : extension_blocks_)      // 선체 블록이며 다음 처리 조건을 판단할 때 읽는다.
    if (extension.contains(block)) return "Clear blocks from the roof first";
  for (const auto& module : modules_)       // 모듈.
    if (extension.findIntersection({module.cell, module.spec->size}))
      return "Clear modules from the roof first";
  for (int x = extension.position.x; x < extension.position.x + extension.size.x; ++x)  // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    if (grid_.Get({x, 0}) != Tile::Hull) return "Repair the roof before adding a deck";
  return {};
}

void FortressMap::AddDeck()                 // 성채 위에 층 추가가 비용과 배치 조건을 확인한 뒤 호출한다.
{
  const auto top = decks_.back();           // 위쪽 좌표.
  auto decks = decks_;                      // 성채 층 목록.
  decks.push_back({top.x + 1, top.y - 1});
  FortressMap expanded(decks);              // 확장한 성채.
  for (int y = 0; y < Size().y; ++y)        // 세로 위치.
    for (int x = 0; x < Size().x; ++x)      // 가로 위치.
      expanded.grid_.Set({x, y + 4}, grid_.Get({x, y}));
  grid_ = std::move(expanded.grid_);
  decks_ = std::move(decks);
  for (auto& module : modules_) module.cell.y += 4;  // 모듈.
  for (auto& breach : breaches_) breach.y += 4;  // 파손 구멍.
  for (auto& block : extension_blocks_) block.y += 4;  // 선체 블록.
  extension_blocks_.erase(std::remove_if(extension_blocks_.begin(), extension_blocks_.end(),
      [&](auto block) { return grid_.Set(block, Tile::Hull); }), extension_blocks_.end());  // 선체 블록.
}

namespace
{
bool SharesFace(sf::IntRect first_area, sf::IntRect second_area)  // 두 사각형이 면 일부를 공유하는지 확인.
{
  const auto first_end = first_area.position + first_area.size;  // 첫 번째 끝 위치이며 호출 결과를 만드는 데 쓴다.
  const auto second_end = second_area.position + second_area.size;  // 두 번째 끝 위치이며 호출 결과를 만드는 데 쓴다.
  return ((first_end.x == second_area.position.x || second_end.x == first_area.position.x) &&
          std::max(first_area.position.y, second_area.position.y) < std::min(first_end.y, second_end.y)) ||
         ((first_end.y == second_area.position.y || second_end.y == first_area.position.y) &&
          std::max(first_area.position.x, second_area.position.x) < std::min(first_end.x, second_end.x));
}
}  // namespace

bool FortressMap::HasBlock(sf::Vector2i cell) const  // 타일에 선체 블록이 있는지 확인.
{
  return grid_.Get(cell) == Tile::Hull ||
         std::find(extension_blocks_.begin(), extension_blocks_.end(), cell) != extension_blocks_.end();
}

bool FortressMap::HasCoreContact(sf::IntRect area, std::optional<sf::Vector2i> ignored) const  // 배치 영역이 기본 선체와 면을 공유하는지 확인.
{
  const auto end = area.position + area.size;  // 끝 위치이며 다음 처리 조건을 판단할 때 읽는다.
  const auto Touches = [&](sf::Vector2i cell)  // 제외한 타일을 건너뛰고 기본 선체에 닿는지 확인이며 다음 처리 조건을 판단할 때 읽는다.
  {
    return ignored != cell && grid_.Get(cell) == Tile::Hull;
  };
  for (int x = area.position.x; x < end.x; ++x)  // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    if (Touches({x, area.position.y - 1}) || Touches({x, end.y})) return true;
  for (int y = area.position.y; y < end.y; ++y)  // 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    if (Touches({area.position.x - 1, y}) || Touches({end.x, y})) return true;
  return false;
}

std::vector<bool> FortressMap::ConnectedConstruction(  // 기본 선체에 직접 닿는 부품부터 공유하는 면을 따라 연결된 부품을 표시한다.
                                                       // 편집하면 기존 건설물이 끊기는지 확인과 배치 영역이 성채에 붙는지 확인이 선체 연결 여부를 확인할 때 호출한다.
    std::optional<std::size_t> ignored_module, std::optional<sf::Vector2i> ignored_block) const  // 검사에서 제외한 모듈. 검사에서 제외한 선체 블록.
{
  std::vector<sf::IntRect> areas;           // 판정 영역 목록이며 호출 결과를 만드는 데 쓴다.
  for (const auto& module : modules_) areas.emplace_back(module.cell, module.spec->size);  // 모듈.
  for (auto block : extension_blocks_) areas.emplace_back(block, sf::Vector2i(1, 1));  // 선체 블록.
  const auto Ignored = [&](std::size_t area_index)  // 연결성 검사에서 제외할 부품인지 확인이며 다음 처리 조건을 판단할 때 읽는다.
  {
    return ignored_module == area_index || (area_index >= modules_.size() && ignored_block == areas[area_index].position);
  };

  std::vector<bool> connected(areas.size());  // 연결된 항목이며 호출 결과를 만드는 데 쓴다.
  std::vector<std::size_t> queue;           // 연결 탐색 대기 목록이며 다음 처리 조건을 판단할 때 읽는다.
  for (std::size_t area_index = 0; area_index < areas.size(); ++area_index)  // 판정 영역 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
    if (!Ignored(area_index) && HasCoreContact(areas[area_index], ignored_block))
    {
      connected[area_index] = true;
      queue.push_back(area_index);
    }

  for (std::size_t queue_index = 0; queue_index < queue.size(); ++queue_index)  // 연결 탐색 대기 목록 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
    for (std::size_t neighbor_index = 0; neighbor_index < areas.size(); ++neighbor_index)  // 인접 칸 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
      if (!connected[neighbor_index] && !Ignored(neighbor_index) && SharesFace(areas[queue[queue_index]], areas[neighbor_index]))
      {
        connected[neighbor_index] = true;
        queue.push_back(neighbor_index);
      }
  return connected;
}

bool FortressMap::WouldDetach(std::optional<std::size_t> module,  // 편집 전후의 연결 상태를 비교해 기존 부품이 선체에서 떨어지는지 판단한다.
                                                                  // 블록 제거와 모듈 철거 가능 여부를 검사하는 함수에서 호출한다.
                              std::optional<sf::Vector2i> block) const  // 선체 블록.
{
  const auto before = ConnectedConstruction();  // 변경 전 상태.
  const auto after = ConnectedConstruction(module, block);  // 변경 후 상태.
  for (std::size_t area_index = 0; area_index < before.size(); ++area_index)  // 판정 영역 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
  {
    if (module == area_index || (area_index >= modules_.size() && block == extension_blocks_[area_index - modules_.size()]))
      continue;
    if (before[area_index] && !after[area_index]) return true;
  }
  return false;
}

bool FortressMap::HasAttachment(sf::IntRect area) const  // 배치 영역이 성채에 붙는지 확인.
{
  if (HasCoreContact(area, {})) return true;
  const auto attached = ConnectedConstruction();  // 선체에 연결된 항목.
  for (std::size_t module_index = 0; module_index < modules_.size(); ++module_index)  // 모듈 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
    if (attached[module_index] && SharesFace(area, {modules_[module_index].cell, modules_[module_index].spec->size})) return true;
  for (std::size_t block_index = 0; block_index < extension_blocks_.size(); ++block_index)  // 선체 블록 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
    if (attached[modules_.size() + block_index] && SharesFace(area, {extension_blocks_[block_index], {1, 1}})) return true;
  return false;
}

bool FortressMap::HullConnected(const TileGrid& grid) const  // 선체의 모든 블록이 기준 부분에 연결되는지 확인.
{
  std::vector<sf::Vector2i> pending;        // 처리 대기 목록이며 다음 처리 조건을 판단할 때 읽는다.
  const auto size = grid.Size();            // 크기이며 다음 처리 조건을 판단할 때 읽는다.
  for (int x = 0; x < size.x && pending.empty(); ++x)  // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    if (grid.Get({x, size.y - 2}) == Tile::Hull) pending.push_back({x, size.y - 2});
  if (pending.empty()) return false;

  TileGrid visited(size);                   // 탐색을 마친 칸이며 다음 처리 조건을 판단할 때 읽는다.
  visited.Set(pending.front(), Tile::Hull);
  for (std::size_t pending_index = 0; pending_index < pending.size(); ++pending_index)  // 처리 대기 목록 목록 인덱스.
    for (auto offset : kNeighbors)          // 기준점에서 떨어진 거리.
    {
      const auto neighbor = pending[pending_index] + offset;  // 인접 칸이며 다음 처리 조건을 판단할 때 읽는다.
      if (grid.Get(neighbor) != Tile::Hull || visited.Get(neighbor) == Tile::Hull) continue;
      visited.Set(neighbor, Tile::Hull);
      pending.push_back(neighbor);
    }

  for (int y = 0; y < size.y; ++y)          // 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    for (int x = 0; x < size.x; ++x)        // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
      if (grid.Get({x, y}) == Tile::Hull && visited.Get({x, y}) != Tile::Hull) return false;
  return true;
}

bool FortressMap::SupportsModule(sf::Vector2i cell) const  // 블록이 모듈의 설치 지지점인지 확인.
{
  for (const auto& module : modules_)       // 모듈이며 다음 처리 조건을 판단할 때 읽는다.
  {
    const auto end = module.cell + module.spec->size;  // 끝 위치이며 다음 처리 조건을 판단할 때 읽는다.
    if (module.spec->mount == Mount::Front || module.spec->mount == Mount::Rear ||
        module.spec->mount == Mount::OutsideWall)
    {
      const int wall = module.cell.x < 0 ? end.x : module.cell.x - 1;  // 벽이며 다음 처리 조건을 판단할 때 읽는다.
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

bool FortressMap::IsBreach(sf::Vector2i cell) const  // 좌표가 파손 기록에 있는지 확인.
{
  return std::find(breaches_.begin(), breaches_.end(), cell) != breaches_.end();
}

std::string_view FortressMap::HullEditIssue(sf::Vector2i cell, bool place) const  // 블록 변경을 실제로 적용하기 전에 구조 연결과 모듈 지지가 유지되는지 검사한다.
{
  if (decks_.empty())
    return "Outside the hull";
  if (place)
  {
    if (HasBlock(cell)) return "Hull block already exists";
    if (ModuleIndexAt(cell)) return "Overlaps a module";
    if (!HasAttachment({cell, {1, 1}})) return "Needs face contact with the fortress";
    for (const auto& module : modules_)     // 모듈이며 다음 처리 조건을 판단할 때 읽는다.
      if (module.spec->id == "ladder_stairs" && cell == module.cell - sf::Vector2i(0, 2))
        return "Blocks a ladder exit";
    if (InRoom(cell) && !IsBreach(cell))
    {
      const auto current_access = AccessMap(grid_);  // 현재 도달 가능한 칸을 표시한 격자이며 다음 처리 조건을 판단할 때 읽는다.
      auto trial = grid_;                   // 규칙 검사용 시험 상태.
      trial.Set(cell, Tile::Hull);
      const auto edited_access = AccessMap(trial);  // 편집 후 도달 가능한 칸을 표시한 격자.
      for (const auto& module : modules_)   // 모듈.
      {
        const auto start = module.cell;     // 시작 위치이며 다음 처리 조건을 판단할 때 읽는다.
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
  auto trial = grid_;                       // 규칙 검사용 시험 상태이며 호출 결과를 만드는 데 쓴다.
  trial.Set(cell, Tile::Empty);
  if (!HullConnected(trial)) return "Would disconnect the hull";
  const auto before = ModuleAccessibility();
  const auto after = ModuleAccessibility(trial);
  for (std::size_t index = 0; index < before.size(); ++index)
    if (before[index] && !after[index]) return "Would block access to an installed module";
  return {};
}

void FortressMap::EditHull(sf::Vector2i cell, bool place)  // 선체 블록을 배치 또는 제거.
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

std::string_view FortressMap::PlacePlatform(sf::Vector2i first, sf::Vector2i last)  // 수평 발판을 배치할 수 있는지 확인하고 블록 추가.
{
  if (first.y != last.y) return "Platform ends must be on the same row";
  if (first.x > last.x) std::swap(first.x, last.x);
  const sf::IntRect row(first, {last.x - first.x + 1, 1});  // 타일 행이며 다음 처리 조건을 판단할 때 읽는다.
  if (!HasAttachment(row)) return "Platform needs face contact";

  for (int x = first.x; x <= last.x; ++x)   // 가로 위치.
  {
    const sf::Vector2i cell{x, first.y};    // 타일 칸이며 다음 처리 조건을 판단할 때 읽는다.
    if (HasBlock(cell) || ModuleIndexAt(cell)) return "Platform overlaps existing construction";
  }

  int contact = first.x;                    // Start at the point touching the existing structure, then grow along the row.
  while (contact < last.x && !HasAttachment({{contact, first.y}, {1, 1}})) ++contact;
  auto trial = *this;
  for (int direction : {1, -1})             // 이동 방향.
    for (int x = direction > 0 ? contact : contact - 1;  // 가로 위치.
         x >= first.x && x <= last.x; x += direction)
    {
      const sf::Vector2i cell{x, first.y};  // 타일 칸이며 다음 처리 조건을 판단할 때 읽는다.
      if (const auto issue = trial.HullEditIssue(cell, true); !issue.empty()) return issue;  // 작업을 막는 이유.
      trial.EditHull(cell, true);
    }
  *this = std::move(trial);
  return {};
}

bool FortressMap::DamageHull(sf::Vector2i cell)  // 선체 블록을 파손 상태로 변경.
{
  if (!HasBlock(cell)) return false;
  EditHull(cell, false);
  breaches_.push_back(cell);
  return true;
}

int FortressMap::RestoreBreaches()          // 비어 있는 파손 위치에 선체 블록 복구.
{
  auto damaged = std::move(breaches_);      // 파손된.
  breaches_.clear();
  int repaired = 0;                         // 복구한이며 호출 결과를 만드는 데 쓴다.
  for (auto cell : damaged)                 // 타일 칸.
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

sf::FloatRect FortressMap::VisualBounds() const  // 블록과 모듈을 모두 포함한 그리기 범위 계산.
{
  sf::Vector2i low{};                       // 낮은 쪽이며 호출 결과를 만드는 데 쓴다.
  auto high = Size();                       // 높은 쪽이며 호출 결과를 만드는 데 쓴다.
  for (const auto& module : modules_)       // 모듈.
  {
    low.x = std::min(low.x, module.cell.x);
    low.y = std::min(low.y, module.cell.y);
    high.x = std::max(high.x, module.cell.x + module.spec->size.x);
    high.y = std::max(high.y, module.cell.y + module.spec->size.y);
  }
  for (auto block : extension_blocks_)      // 선체 블록.
  {
    low.x = std::min(low.x, block.x);
    low.y = std::min(low.y, block.y);
    high.x = std::max(high.x, block.x + 1);
    high.y = std::max(high.y, block.y + 1);
  }
  return {TileGrid::TileToWorld(low), TileGrid::TileToWorld(high - low)};
}

std::string_view FortressMap::PlacementIssue(const ModuleSpec& spec, sf::Vector2i cell) const  // 모듈 설치를 막는 조건 확인과 공사 완료 처리가 모듈 자리의 유효성을 확인할 때 호출한다.
{
  const sf::IntRect area(cell, spec.size);  // 판정 영역이며 다음 처리 조건을 판단할 때 읽는다.
  for (const auto& module : modules_)       // 모듈.
    if (area.findIntersection({module.cell, module.spec->size})) return "Overlaps a module";

  for (int y = cell.y; y < cell.y + spec.size.y; ++y)  // 세로 위치.
    for (int x = cell.x; x < cell.x + spec.size.x; ++x)  // 가로 위치.
    {
      const sf::Vector2i occupied_cell{x, y};  // 차지하는 타일 칸이며 다음 처리 조건을 판단할 때 읽는다.
      if (HasBlock(occupied_cell)) return "Overlaps hull";
      const bool in_room = InRoom(occupied_cell);  // 선실 내부이며 다음 처리 조건을 판단할 때 읽는다.
      const bool open_between_decks =       // 위아래 층 사이에 공간이 이어지는지 여부이며 다음 처리 조건을 판단할 때 읽는다.
          InRoom(occupied_cell - sf::Vector2i(0, 1)) &&
          InRoom(occupied_cell + sf::Vector2i(0, 1));
      if (spec.mount == Mount::Interior && !in_room && !open_between_decks)
        return "Interior module must fit inside the hull";
      if (spec.mount == Mount::Roof && (in_room || open_between_decks))
        return "Roof module must be outside the hull";
    }

  if (spec.mount == Mount::Underside)
  {
    if (cell.y <= Size().y - 2) return "Underside module must be below the hull";
    bool supported = false;
    for (int x = cell.x; x < cell.x + spec.size.x; ++x)
      supported |= HasBlock({x, cell.y - 1});
    if (!supported) return "Underside module needs hull contact above";
  }

  if (!HasAttachment(area)) return "Needs face contact with the fortress";
  if (spec.id == "ladder_stairs" && cell.y > 1 &&
      !InRoom(cell - sf::Vector2i(0, 2))) return "Ladder needs an upper landing";
  if (InRoom(cell) && AccessMap(grid_).Get(cell) == Tile::Empty) return "Deck is unreachable";
  return {};
}

void FortressMap::Install(const ModuleSpec& spec, sf::Vector2i cell, bool flip)  // 성채 예시 목록의 초기 모듈 배치와 공사 완료 처리의 공사 완료에 사용한다.
{
  modules_.push_back({cell, &spec, spec.hp, next_module_id_++, flip});
}

std::optional<std::size_t> FortressMap::ModuleIndexAt(sf::Vector2i cell) const  // 클릭한 칸에 걸쳐 있는 모듈의 인덱스 조회.
{
  for (std::size_t module_index = 0; module_index < modules_.size(); ++module_index)  // 모듈 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
    if (sf::IntRect(modules_[module_index].cell, modules_[module_index].spec->size).contains(cell)) return module_index;
  return std::nullopt;
}

int FortressMap::DamageExposedModule(int damage, bool& destroyed)
{
  Module* target = nullptr;
  for (auto& module : modules_)
  {
    const auto mount = module.spec->mount;
    if (module.hp == 0 || (mount != Mount::Roof && mount != Mount::Front &&
        mount != Mount::Rear && mount != Mount::OutsideWall && mount != Mount::Underside))
      continue;
    if (!target || module.cell.x + module.spec->size.x > target->cell.x + target->spec->size.x)
      target = &module;
  }
  if (!target) return 0;

  const int taken = std::min(target->hp, damage);
  target->hp -= taken;
  destroyed = target->hp == 0;
  return taken;
}

void FortressMap::RepairModule(std::size_t index, int hp)
{
  auto& module = modules_[index];
  module.hp = std::min(module.spec->hp, module.hp + hp);
}

bool FortressMap::Remove(sf::Vector2i cell)  // 모듈 해체 가능 여부를 확인하고 재료 반환이 규칙을 만족하는 모듈을 철거할 때 호출한다.
{
  const auto index = ModuleIndexAt(cell);   // 목록 인덱스이며 다음 처리 조건을 판단할 때 읽는다.
  if (!index || WouldDetach(index, {})) return false;
  if (modules_[*index].spec->id == "ladder_stairs")
  {
    const auto module = modules_[*index];   // 모듈이며 호출 결과를 만드는 데 쓴다.
    modules_.erase(modules_.begin() + *index);
    const int upper = DeckCount() - (module.cell.y - 1) / 4;  // 위쪽이며 다음 처리 조건을 판단할 때 읽는다.
    if (upper < DeckCount() && !DeckReachable(upper))
    {
      const bool blocks_access = std::any_of(modules_.begin(), modules_.end(), [&](const auto& installed_module)  // 선체 블록 목록 도달 가능한 칸을 표시한 격자이며 다음 처리 조건을 판단할 때 읽는다.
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

bool FortressMap::Has(std::string_view id) const  // 해당 ID를 가진 가동 가능한 모듈이 있는지 확인.
{
  return std::any_of(modules_.begin(), modules_.end(), [&](const auto& installed_module)  // 설치된 모듈.
  {
    return installed_module.hp > 0 && installed_module.spec->id == id;
  });
}

std::vector<const ModuleSpec*> FortressMap::Specs() const  // 사용 가능한 설치 모듈의 정의 목록 생성.
{
  std::vector<const ModuleSpec*> specs;     // 모듈 정의 목록이며 호출 결과를 만드는 데 쓴다.
  specs.reserve(modules_.size());
  for (const auto& installed_module : modules_) if (installed_module.hp > 0) specs.push_back(installed_module.spec);  // 설치된 모듈.
  return specs;
}

int FortressMap::HullBlocks() const         // 선체 블록 수 계산.
{
  int count = 0;                            // 개수이며 다음 처리 조건을 판단할 때 읽는다.
  for (int y = 0; y < Size().y; ++y)        // 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
    for (int x = 0; x < Size().x; ++x)      // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
      if (grid_.Get({x, y}) == Tile::Hull) ++count;
  return count + static_cast<int>(extension_blocks_.size());
}

float FortressMap::DryMass() const          // 모듈 정보 갱신에서 배치의 기본 질량을 갱신할 때 호출한다.
{
  float mass = reference_hull_blocks_ > 0   // 질량이며 호출 결과를 만드는 데 쓴다.
      ? 48.8f * HullBlocks() / reference_hull_blocks_ : 0.f;
  for (const auto& module : modules_) mass += module.spec->mass;  // 모듈.
  return mass;
}

void FortressMap::Draw(sf::RenderTarget& target, sf::RenderStates states, const FortressArt& art, bool show_axles) const  // 화면 그리기와 성장 화면 그리기가 실제 성채와 예시 성채를 그리는 데 사용한다.
{
  if (decks_.empty())
  {
    sf::RectangleShape block({32.f, 32.f});  // 선체 블록.
    block.setFillColor(sf::Color(165, 113, 65));
    for (int y = 0; y < Size().y; ++y)      // 세로 위치이며 다음 처리 조건을 판단할 때 읽는다.
      for (int x = 0; x < Size().x; ++x)    // 가로 위치이며 다음 처리 조건을 판단할 때 읽는다.
        if (grid_.Get({x, y}) == Tile::Hull)
        {
          block.setPosition(TileGrid::TileToWorld({x, y}));
          target.draw(block, states);
        }
    return;
  }

  sf::Sprite tile(art.hull, {{0, 0}, {TileGrid::kTileSize, TileGrid::kTileSize}});  // 타일.
  for (int row = 0; row < Size().y; ++row)  // 타일 행.
    for (int column = 0; column < Size().x; ++column)  // 타일 열.
    {
      const sf::Vector2i cell{column, row};  // 타일 칸이며 다음 처리 조건을 판단할 때 읽는다.
      if (HasBlock(cell) || !InRoom(cell)) continue;
      tile.setPosition(TileGrid::TileToWorld(cell));
      target.draw(tile, states);
    }

  constexpr int kTileSize = TileGrid::kTileSize;  // 타일 크기.
  constexpr sf::Vector2i kHullArt{990, 0};  // 선체 그리기에 사용할 이미지 자료.
  constexpr sf::Vector2i kBraceArt{33, 33};  // 선체 보강재 그리기에 사용할 이미지 자료.
  constexpr sf::Vector2i kPlateArt{66, 33};  // 선체 판 그리기에 사용할 이미지 자료.
  constexpr sf::Vector2i kPatchArt{33, 66};  // 보수 판 그리기에 사용할 이미지 자료.
  constexpr int kPanelInset = 4;            // 화면 패널 안쪽 여백.
  constexpr int kPanelSize = kTileSize - 2 * kPanelInset;  // 화면 패널 크기.
  constexpr int kPanelSpacing = 5;          // 화면 패널 간격.
  sf::Sprite panel(art.hull);               // 화면 패널.
  const auto DrawHullTile = [&](sf::Vector2i cell)  // 선체 블록 하나를 해당 텍스처 조각으로 그리기이며 다음 처리 조건을 판단할 때 읽는다.
  {
    const bool mirror_x = cell.x % 2 != 0;  // Mirrored neighbors sample the same edge of the atlas tile at their seam.
    const bool mirror_y = cell.y % 2 != 0;  // 반전 여부 세로 위치.
    tile.setTextureRect({
        kHullArt + sf::Vector2i(mirror_x ? kTileSize : 0, mirror_y ? kTileSize : 0),
        {mirror_x ? -kTileSize : kTileSize, mirror_y ? -kTileSize : kTileSize}});
    const auto position = TileGrid::TileToWorld(cell);  // 위치.
    tile.setPosition(position);
    target.draw(tile, states);

    const bool reinforced_base = cell.y == Size().y - 2 &&  // 보강한 기준이며 다음 처리 조건을 판단할 때 읽는다.
        grid_.Get(cell) == Tile::Hull &&
        HasBlock(cell - sf::Vector2i(1, 0)) && HasBlock(cell + sf::Vector2i(1, 0));
    const int pattern = (cell.x + 2 * cell.y) % kPanelSpacing;  // 검색할 문자열이며 다음 처리 조건을 판단할 때 읽는다.
    if (!reinforced_base && pattern != 0 && std::abs(pattern) != 2) return;

    const auto detail = reinforced_base ? kBraceArt : pattern == 0 ? kPlateArt : kPatchArt;  // 상세 표시.
    const sf::Vector2i inset{kPanelInset, kPanelInset};  // 안쪽 여백.
    panel.setTextureRect({detail + inset, {kPanelSize, kPanelSize}});
    panel.setPosition(position + sf::Vector2f(inset));
    target.draw(panel, states);
  };

  for (int row = 0; row < Size().y; ++row)  // 타일 행이며 다음 처리 조건을 판단할 때 읽는다.
    for (int column = 0; column < Size().x; ++column)  // 타일 열이며 다음 처리 조건을 판단할 때 읽는다.
      if (grid_.Get({column, row}) == Tile::Hull) DrawHullTile({column, row});
  for (const auto cell : extension_blocks_) DrawHullTile(cell);  // 타일 칸.

  sf::Sprite sprite(art.modules);           // 화면에 그릴 이미지.
  for (const auto& module : modules_)       // 모듈이며 다음 처리 조건을 판단할 때 읽는다.
  {
    if (!show_axles && module.spec->id == "wheel_axle") continue;
    const auto size = TileGrid::TileToWorld(module.spec->size);  // 크기.
    const auto position = TileGrid::TileToWorld(module.cell);  // 위치.
    const auto animated = art.animations.find(module.spec->id);  // 애니메이션 적용 여부.
    const auto* animation = animated == art.animations.end() ? nullptr : &animated->second;  // 애니메이션이며 다음 처리 조건을 판단할 때 읽는다.
    if (!animation && module.spec->sprite.size.x == 0) continue;
    const auto footprint = animation ? animation->footprint  // 그림의 타일 맞춤 기준 영역.
                                     : sf::IntRect({}, module.spec->sprite.size);
    sprite.setColor(module.hp == 0 ? sf::Color(115, 102, 108)
                                   : module.hp < module.spec->hp ? sf::Color(255, 185, 173) : sf::Color::White);
    sprite.setTexture(animation ? *animation->sheet : art.modules);
    sprite.setTextureRect(animation ? animation->FrameAt(art.animation_time)
                                    : module.spec->sprite);
    sprite.setOrigin(sf::Vector2f(footprint.position) + sf::Vector2f(footprint.size) / 2.f);

    const float scale = std::min({1.f, size.x / footprint.size.x, size.y / footprint.size.y});  // 크기 배율.
    sprite.setScale({scale, scale});

    auto placed = states;                   // 배치한.
    placed.transform.translate(position + size / 2.f);
    placed.transform.scale({module.flip ? -1.f : 1.f, 1.f});
    target.draw(sprite, placed);
  }
}
void FortressMap::DrawInteriorMotion(sf::RenderTarget& target, sf::RenderStates states,
                                      float shake, double seconds) const
{
  sf::RectangleShape resident({7.f, 15.f});
  resident.setOrigin({3.5f, 15.f});
  resident.setFillColor(sf::Color(240, 197, 137));
  sf::RectangleShape cargo({11.f, 9.f});
  cargo.setOrigin({5.5f, 9.f});
  cargo.setFillColor(sf::Color(153, 181, 187));
  const float strength = std::clamp(shake / 100.f, 0.f, 1.f);

  for (int deck = 0; deck < DeckCount(); ++deck)
  {
    const int row = (DeckCount() - deck) * 4;
    for (int x = decks_[deck].x + 1; x <= decks_[deck].y; x += 3)
    {
      if (!InRoom({x, row - 1}) || HasBlock({x, row - 1}) || !HasBlock({x, row})) continue;
      const auto floor = TileGrid::TileToWorld({x, row});
      const float sway = static_cast<float>(std::sin(seconds * 10.0 + x)) * strength;
      resident.setPosition(floor + sf::Vector2f{10.f + sway * 3.f, -1.f});
      resident.setRotation(sf::degrees(sway * 18.f));
      cargo.setPosition(floor + sf::Vector2f{23.f - sway * 3.f, -1.f});
      cargo.setRotation(sf::degrees(-sway * 9.f));
      target.draw(resident, states);
      target.draw(cargo, states);
    }
  }
}
}  // namespace game
