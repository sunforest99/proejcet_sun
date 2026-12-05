#include "JourneySave.h"

#include <cmath>
#include <cstdlib>
#include <json/json.h>
#include <set>
#include <sstream>
#include <stdexcept>

#include "framework/SaveData.h"
#include "game/GameManager.h"
#include "game/scenes/PlayScene.h"

namespace game
{
namespace
{
struct StockField
{
  const char* name;
  float SupplyStock::*member;
};

constexpr StockField kStockFields[]{
    {"fuel", &SupplyStock::fuel}, {"crude_oil", &SupplyStock::crude_oil},
    {"food", &SupplyStock::food}, {"water", &SupplyStock::water},
    {"scrap", &SupplyStock::scrap}, {"metal", &SupplyStock::metal},
    {"parts", &SupplyStock::parts}, {"shells", &SupplyStock::shells},
    {"wood", &SupplyStock::wood}, {"medicine", &SupplyStock::medicine},
    {"money", &SupplyStock::money}, {"fiber", &SupplyStock::fiber},
    {"glass", &SupplyStock::glass}};

Json::Value Point(sf::Vector2i cell)
{
  Json::Value result(Json::arrayValue);
  result.append(cell.x);
  result.append(cell.y);
  return result;
}

void Require(bool valid)
{
  if (!valid) throw std::runtime_error("Invalid journey save");
}

sf::Vector2i ReadPoint(const Json::Value& value)
{
  Require(value.isArray() && value.size() == 2 && value[0].isInt() && value[1].isInt());
  const sf::Vector2i result(value[0].asInt(), value[1].asInt());
  Require(result.x >= -100000000 && result.x <= 100000000 &&
          result.y >= -100000000 && result.y <= 100000000);
  return result;
}

float ReadNumber(const Json::Value& value)
{
  Require(value.isNumeric() && std::isfinite(value.asFloat()));
  return value.asFloat();
}
}  // namespace

std::filesystem::path JourneySave::DefaultPath()
{
#ifdef _WIN32
  const char* home = std::getenv("USERPROFILE");
#else
  const char* home = std::getenv("HOME");
#endif
  return (home ? std::filesystem::path(home) : std::filesystem::current_path()) /
         ".project_sun.save";
}

std::string_view JourneySave::Write(const PlayScene& scene, const std::filesystem::path& path)
{
  const auto& fortress = scene.fortress_;
  if (!fortress.CanRepair() || fortress.Builder().IsBuilding() || scene.expedition_.Active())
    return "Save requires an anchored fortress with no active construction or expedition";

  if (scene.patrol_raid_.CurrentPhase() != PatrolRaid::Phase::Quiet)
    return "Save is unavailable during a raid or its warning";

  const auto& clock = GameManager::getInsetance();
  const auto& map = fortress.map_;
  const auto& systems = fortress.systems_;
  Json::Value root;
  root["version"] = 1;
  root["seed"] = scene.world_.seed_;
  root["threat"] = scene.patrol_raid_.threat_;
  root["already_raided"] = scene.patrol_raid_.already_raided_;
  root["run"] = JourneyRunData(scene.journey_run_.SaveState());
  root["leg_net"] = scene.leg_net_;
  root["starting_hull"] = scene.starting_hull_;
  root["hull_hits"] = scene.patrol_raid_.hull_hits_;
  root["leg_start_hull_hits"] = scene.leg_start_hull_hits_;
  root["module_damage"] = scene.patrol_raid_.module_damage_;
  root["leg_start_module_damage"] = scene.leg_start_module_damage_;
  root["insolvent_days"] = scene.insolvent_days_;
  root["stranded_days"] = scene.stranded_days_;
  root["unrest_days"] = scene.unrest_days_;
  root["day"] = clock.day;
  root["minute"] = clock.minute;
  root["x"] = fortress.Position().x;
  root["y"] = fortress.Position().y;
  root["drive"] = static_cast<int>(fortress.DriveMode());
  root["furthest_km"] = scene.journey_.furthest_km_;
  root["tax"] = systems.tax;
  root["food_first"] = systems.food_first;
  root["rationing"] = systems.rationing;
  root["shift_law"] = systems.ShiftLaw();
  root["residents"] = systems.Residents();
  root["shortage_days"] = systems.shortage_days_;
  root["settlement"]["food"] = systems.operations.last_food;
  root["settlement"]["water"] = systems.operations.last_water;
  root["settlement"]["tax"] = systems.operations.last_tax;
  root["settlement"]["upkeep"] = systems.operations.last_upkeep;
  root["settlement"]["balance"] = systems.operations.last_balance;
  root["settlement"]["satisfaction"] = systems.operations.satisfaction;
  if (scene.last_leg_)
  {
    const auto& leg = *scene.last_leg_;
    root["last_leg"]["number"] = leg.number;
    root["last_leg"]["net"] = leg.net_income;
    root["last_leg"]["fuel"] = leg.fuel;
    root["last_leg"]["food"] = leg.food;
    root["last_leg"]["water"] = leg.water;
  }
  for (const auto& field : kStockFields)
    root["stock"][field.name] = systems.supplyStock_.*field.member;

  for (const char* key : {"decks", "hull", "extensions", "breaches", "modules", "mined"})
    root[key] = Json::Value(Json::arrayValue);
  for (const auto deck : map.decks_)
    root["decks"].append(Point(deck));
  for (int y = 0; y < map.Size().y; ++y)
    for (int x = 0; x < map.Size().x; ++x)
      if (map.grid_.Get({x, y}) == Tile::Hull) root["hull"].append(Point({x, y}));
  for (const auto cell : map.extension_blocks_) root["extensions"].append(Point(cell));
  for (const auto cell : map.breaches_) root["breaches"].append(Point(cell));
  std::size_t running_index = 0;
  for (const auto& module : map.modules_)
  {
    Json::Value entry;
    entry["cell"] = Point(module.cell);
    entry["id"] = module.spec->id;
    entry["hp"] = module.hp;
    entry["flip"] = module.flip;
    if (module.hp > 0) entry["processing_ticks"] = systems.ProcessingTicks(running_index++);
    root["modules"].append(entry);
  }
  for (const auto& cell : scene.world_.mined_cells_)
    root["mined"].append(Point({cell.first, cell.second}));

  framework::SaveData file;
  file.values_["journey"] = Json::writeString(Json::StreamWriterBuilder{}, root);
  return file.Save(path) ? "Journey saved" : "Could not save the journey";
}

std::unique_ptr<PlayScene> JourneySave::Read(framework::Game& game, const std::filesystem::path& path)
{
  framework::SaveData file;
  if (!file.Load(path)) throw std::runtime_error("Could not load the journey");
  std::istringstream input(file.values_.at("journey"));
  Json::Value root;
  std::string errors;
  Require(Json::parseFromStream(Json::CharReaderBuilder{}, input, &root, &errors));
  Require(root.isObject() && root["version"].isInt() && root["version"].asInt() == 1 &&
          root["seed"].isUInt());
  for (const char* key : {"decks", "hull", "extensions", "breaches", "modules", "mined"})
    Require(root[key].isArray());
  Require(root["decks"].size() > 0 && root["decks"].size() <= 256);
  std::vector<sf::Vector2i> decks;
  for (const auto& item : root["decks"])
  {
    const auto deck = ReadPoint(item);
    Require(deck.x >= 0 && deck.x < deck.y && deck.y <= 1024);
    decks.push_back(deck);
  }

  FortressMap map(decks);
  map.reference_mass_ = FortressMap::Haejin().reference_mass_;
  map.reference_hull_blocks_ = FortressMap::Haejin().reference_hull_blocks_;
  map.grid_ = TileGrid(map.Size());
  for (const auto& item : root["hull"])
    Require(map.grid_.Set(ReadPoint(item), Tile::Hull));
  for (const auto& item : root["extensions"]) map.extension_blocks_.push_back(ReadPoint(item));
  for (const auto& item : root["breaches"]) map.breaches_.push_back(ReadPoint(item));
  std::vector<int> processing_ticks;
  for (const auto& item : root["modules"])
  {
    Require(item.isObject() && item["id"].isString() && item["hp"].isInt() && item["flip"].isBool());
    const auto& spec = ModuleById(item["id"].asString());
    const int hp = item["hp"].asInt();
    Require(hp >= 0 && hp <= spec.hp);
    if (item.isMember("processing_ticks"))
      Require(item["processing_ticks"].isInt() && item["processing_ticks"].asInt() >= 0);
    if (hp > 0)
    {
      const int ticks = item.get("processing_ticks", 0).asInt();
      const auto& recipe = spec.operation.processing;
      Require(ticks == 0 || (recipe && ticks < recipe->ticks));
      processing_ticks.push_back(ticks);
    }
    map.Install(spec, ReadPoint(item["cell"]), item["flip"].asBool());
    map.modules_.back().hp = hp;
  }

  Require(root["day"].isInt() && root["day"].asInt() >= 1 &&
          root["minute"].isInt() && root["minute"].asInt() >= 0 &&
          root["minute"].asInt() < 1440 &&
          root["drive"].isInt() && root["drive"].asInt() >= 0 && root["drive"].asInt() <= 2 &&
          root["tax"].isInt() && root["tax"].asInt() >= 0 && root["tax"].asInt() <= 2 &&
          root["food_first"].isBool() && root["rationing"].isBool() && root["shift_law"].isBool() &&
          root["stock"].isObject());
  const sf::Vector2f position(ReadNumber(root["x"]), ReadNumber(root["y"]));
  const float furthest = ReadNumber(root["furthest_km"]);
  Require(std::abs(position.x) <= 100000000.f && std::abs(position.y) <= 100000000.f &&
          furthest >= 0.f && furthest <= 100000000.f);
  SupplyStock stock;
  for (const auto& field : kStockFields)
  {
    stock.*field.member = ReadNumber(root["stock"][field.name]);
    Require(field.member == &SupplyStock::money || stock.*field.member >= 0.f);
  }

  OperationStats operations;
  if (root.isMember("settlement"))
  {
    const auto& settlement = root["settlement"];
    Require(settlement.isObject() && settlement["satisfaction"].isInt() &&
            settlement["satisfaction"].asInt() >= 0 && settlement["satisfaction"].asInt() <= 100);
    operations.last_food = ReadNumber(settlement["food"]);
    operations.last_water = ReadNumber(settlement["water"]);
    operations.last_tax = ReadNumber(settlement["tax"]);
    operations.last_upkeep = ReadNumber(settlement["upkeep"]);
    operations.last_balance = ReadNumber(settlement["balance"]);
    operations.satisfaction = settlement["satisfaction"].asInt();
  }
  std::optional<PlayScene::LegReport> last_leg;
  if (root.isMember("last_leg"))
  {
    const auto& leg = root["last_leg"];
    Require(leg.isObject() && leg["number"].isInt() && leg["number"].asInt() >= 1);
    last_leg = PlayScene::LegReport{leg["number"].asInt(), ReadNumber(leg["net"]),
                                   ReadNumber(leg["fuel"]), ReadNumber(leg["food"]),
                                   ReadNumber(leg["water"])};
  }

  const float threat = root.isMember("threat") ? ReadNumber(root["threat"]) : 0.f;
  Require(threat >= 0.f && threat <= 100.f &&
          (!root.isMember("already_raided") || root["already_raided"].isBool()));
  const auto read_counter = [&](const char* key) {
    if (!root.isMember(key)) return 0;
    Require(root[key].isInt() && root[key].asInt() >= 0 && root[key].asInt() <= 10000000);
    return root[key].asInt();
  };
  const auto run = root.isMember("run") ? ReadJourneyRunData(root["run"]) : std::nullopt;
  Require(!root.isMember("run") || run.has_value());
  const float leg_net = root.isMember("leg_net") ? ReadNumber(root["leg_net"]) : 0.f;
  const int starting_hull = read_counter("starting_hull");
  const int hull_hits = read_counter("hull_hits");
  const int module_damage = read_counter("module_damage");
  const int leg_start_hull_hits = read_counter("leg_start_hull_hits");
  const int leg_start_module_damage = read_counter("leg_start_module_damage");
  const int insolvent_days = read_counter("insolvent_days");
  const int stranded_days = read_counter("stranded_days");
  const int unrest_days = read_counter("unrest_days");
  const int residents = root.isMember("residents") ? read_counter("residents") : FortressSystems::kResidents;
  const int shortage_days = read_counter("shortage_days");
  Require(residents <= FortressSystems::kResidents && shortage_days <= 2);
  Require(leg_start_hull_hits <= hull_hits && leg_start_module_damage <= module_damage);
  std::set<std::pair<int, int>> mined_cells;
  for (const auto& item : root["mined"])
  {
    const auto cell = ReadPoint(item);
    mined_cells.emplace(cell.x, cell.y);
  }

  auto& clock = GameManager::getInsetance();
  struct ClockRollback
  {
    GameManager& clock;
    int day;
    int minute;
    bool committed = false;
    ~ClockRollback()
    {
      if (committed) return;
      clock.day = day;
      clock.minute = minute;
    }
  } rollback{clock, clock.day, clock.minute};
  auto scene = std::make_unique<PlayScene>(game, root["seed"].asUInt());
  scene->leg_net_ = leg_net;
  if (starting_hull > 0) scene->starting_hull_ = starting_hull;
  scene->patrol_raid_.hull_hits_ = hull_hits;
  scene->patrol_raid_.module_damage_ = module_damage;
  scene->leg_start_hull_hits_ = leg_start_hull_hits;
  scene->leg_start_module_damage_ = leg_start_module_damage;
  scene->insolvent_days_ = insolvent_days;
  scene->stranded_days_ = stranded_days;
  scene->unrest_days_ = unrest_days;
  scene->patrol_raid_.threat_ = threat;
  scene->patrol_raid_.already_raided_ = root.get("already_raided", false).asBool();
  auto& fortress = scene->fortress_;
  fortress.map_ = std::move(map);
  fortress.fortressMove_.transform_.setPosition(position);
  fortress.fortressMove_.drive_ = static_cast<Drive>(root["drive"].asInt());
  fortress.fortressMove_.state_ = State::Anchored;
  fortress.fortressMove_.grounded_ = true;
  fortress.fortressMove_.anchor_progress_ = 1.f;
  fortress.RefreshModules();
  fortress.systems_.processing_ticks_ = std::move(processing_ticks);
  fortress.systems_.supplyStock_ = stock;
  fortress.systems_.operations = operations;
  scene->last_leg_ = last_leg;
  fortress.systems_.tax = root["tax"].asInt();
  fortress.systems_.food_first = root["food_first"].asBool();
  fortress.systems_.rationing = root["rationing"].asBool();
  fortress.systems_.shift_law_ = root["shift_law"].asBool();
  fortress.systems_.residents_ = residents;
  fortress.systems_.shortage_days_ = shortage_days;
  scene->world_.mined_cells_ = std::move(mined_cells);
  scene->journey_.Update(scene->journey_.start_x_ + furthest * JourneyProgress::kPixelsPerKm);

  clock.day = root["day"].asInt();
  clock.minute = root["minute"].asInt();
  const auto recovered = run.value_or(JourneyRunState{
      scene->journey_.CurrentLeg(),
      scene->journey_.CurrentLeg() == 1 ? 0 : JourneyClockMinutes(clock.day, clock.minute), {}});
  Require(scene->journey_run_.Restore(recovered));
  scene->FollowFortress();
  scene->player_ui_.UpdateDriveHud(*scene);
  rollback.committed = true;
  return scene;
}
}  // namespace game
