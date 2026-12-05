#include "TestScene.h"

#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/RenderTexture.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <SFML/Window/Mouse.hpp>
#include <stdexcept>
#include <filesystem>
#include <random>
#include <spdlog/spdlog.h>

#include "PlayScene.h"
#include "framework/Game.h"
#include "framework/SaveData.h"
#include "game/GameManager.h"
#include "game/JourneyProgress.h"
#include "game/JourneySave.h"
#include "game/world/Fortress/Fortress.h"
#include "game/world/WorldMap.h"

namespace game
{
namespace
{
void Require(bool condition, const char* message)
{
  if (!condition) throw std::runtime_error(message);
}

void CheckFortressBuild()
{
  const auto& layout = FortressMap::Haejin();
  WorldMap world(42, layout.Size());
  Fortress fortress(world.FortressStart(), 240.f, Fortress::FuelMode::Consume,
                    layout, Fortress::Drive::Quadruped);
  fortress.EnableOperations();

  auto& build = fortress.Builder();
  const int initial_decks = fortress.Decks();
  const int initial_scrap = fortress.Scrap();
  Require(build.AddDeck(fortress) == "Anchor before expanding",
          "FortressBuild: deck expansion requires anchoring");

  fortress.ToggleAnchor();
  for (int frame = 0; frame < 60; ++frame)
    fortress.Update(world, 0.f, 1.f / 60.f);
  Require(fortress.CanRepair(), "FortressMove: the starter fortress anchors");
  Require(build.AddDeck(fortress) == "Deck added. Install a ladder below it" &&
              fortress.Decks() == initial_decks + 1 &&
              fortress.Scrap() == initial_scrap - 20,
          "FortressBuild: expansion adds a deck and charges 20 scrap");
}

void CheckJourneyProgress()
{
  constexpr float start = 256.f;
  JourneyProgress journey(start);
  const auto position = [=](float km) { return start + km * JourneyProgress::kPixelsPerKm; };
  Require(journey.Update(position(199.f)) == 0 && journey.CurrentLeg() == 1,
          "The first 199 km remain in leg one");
  Require(journey.Update(position(200.f)) == 1 && journey.CurrentLeg() == 2 &&
              journey.LegProgressKm() == 0.f,
          "A 200 km boundary starts the next leg in the same journey");
  Require(journey.Update(position(190.f)) == 0 && journey.Update(position(200.f)) == 0,
          "Crossing an old boundary again does not advance the journey");
  Require(journey.Update(position(402.f)) == 1 && journey.CurrentLeg() == 3 &&
              journey.LegProgressKm() == 2.f,
          "Distance beyond a boundary carries into the next leg");
}

void CheckOperationsClock()
{
  GameManager clock;
  FortressSystems systems;
  systems.Advance(clock, 0.5f, {}, 0.f);
  Require(clock.minute == 360, "FortressSystems: partial seconds do not advance the clock");
  systems.Advance(clock, 0.5f, {}, 0.f);
  Require(clock.minute == 366, "FortressSystems: one real second advances six game minutes");
  systems.Advance(clock, 239.f, {}, 0.f);
  Require(clock.day == 2 && clock.minute == 360 && systems.operations.last_tax > 0.f,
          "FortressSystems: the next 06:00 advances the day and settles taxes");
}

void CheckDaylightAndProduction()
{
  GameManager clock;
  clock.minute = 19 * 60 + 54;
  FortressSystems systems;
  ModuleSpec solar{};
  solar.power = 3;
  solar.operation.requires_daylight = true;
  ModuleSpec farm{};
  farm.operation.food_per_tick = 4.f;
  const float food = systems.supplyStock_.food;

  systems.Advance(clock, 1.f, {&solar, &farm}, 50.f);
  Require(systems.Activity(0) == ModuleActivity::Running &&
              systems.operations.production_efficiency == 0.5f &&
              systems.supplyStock_.food == food + 2.f,
          "Sunlight lasts until 20:00 and shaking reduces food output");
  systems.Advance(clock, 1.f, {&solar, &farm}, 0.f);
  Require(systems.Activity(0) == ModuleActivity::NoSunlight,
          "Solar power stops at 20:00");
}

void CheckMetalProduction()
{
  GameManager clock;
  FortressSystems systems;
  ModuleSpec generator{};
  generator.power = 20;
  const auto& smelter = ModuleById("smelter");
  const auto& workshop = ModuleById("assembly_workshop");
  const std::vector<const ModuleSpec*> modules{&generator, &smelter, &workshop};
  systems.supplyStock_.metal = 0.f;
  systems.supplyStock_.parts = 0.f;
  const auto scrap = systems.supplyStock_.scrap;
  const auto fuel = systems.supplyStock_.fuel;
  systems.Advance(clock, 9.f, modules, 0.f);
  Require(systems.supplyStock_.metal == 0.f, "Smelting takes a full game hour");
  systems.Advance(clock, 1.f, modules, 0.f);
  Require(systems.supplyStock_.metal == 4.f &&
              systems.supplyStock_.scrap == scrap - 10.f &&
              systems.supplyStock_.fuel == fuel - 1.f,
          "Smelting converts ten scrap and one fuel into four metal");
  systems.Advance(clock, 9.f, modules, 0.f);
  Require(systems.supplyStock_.metal == 2.f && systems.supplyStock_.parts == 2.f,
          "The workshop processes two metal into two parts");

  Require(systems.ProcessingTicks(1) == 9, "The second smelting batch is in progress");
  systems.InvalidateActivity();
  Require(systems.Activity(1) == ModuleActivity::Pending && systems.ProcessingTicks(1) == 9,
          "Activity invalidation preserves processing progress");
  systems.RemapProcessing({0, 1, 2}, {1, 2, 3});
  Require(systems.ProcessingTicks(0) == 9 && systems.ProcessingTicks(2) == 0,
          "Removing a preceding module shifts progress and new modules start empty");
  systems.RemapProcessing({1, 2, 3}, {2, 3});
  systems.RemapProcessing({2, 3}, {1, 2, 3});
  Require(systems.ProcessingTicks(0) == 0,
          "A destroyed module starts fresh when repaired");
}

void CheckTradeAndRefinery()
{
  auto layout = FortressMap::Haejin();
  layout.Install(ModuleById("trade_dock"), {-3, 1});
  WorldMap world(42, layout.Size());
  Fortress fortress(world.FortressStart(), 240.f, Fortress::FuelMode::Consume,
                    layout, Fortress::Drive::Quadruped);
  fortress.EnableOperations();
  Require(fortress.Trade(world, true) == "Anchor before trading",
          "A moving fortress cannot trade");
  fortress.ToggleAnchor();
  for (int frame = 0; frame < 60; ++frame)
    fortress.Update(world, 0.f, 1.f / 60.f);
  auto& stock = fortress.Systems().supplyStock_;
  const float cash = stock.money;
  Require(fortress.Trade(world, true) == "Bought 6 crude oil for 12 cash" &&
              stock.crude_oil == 6.f && stock.money == cash - 12.f,
          "An anchored fortress with a dock can buy crude oil");
  const float scrap = stock.scrap;
  Require(fortress.Trade(world, false) == "Sold 10 scrap for 8 cash" &&
              stock.scrap == scrap - 10.f && stock.money == cash - 4.f,
          "Trading scrap credits the agreed cash amount");

  GameManager clock;
  FortressSystems systems;
  ModuleSpec generator{};
  generator.power = 20;
  const std::vector<const ModuleSpec*> modules{&generator, &ModuleById("oil_refinery")};
  systems.supplyStock_.crude_oil = stock.crude_oil;
  systems.supplyStock_.fuel = 0.f;
  systems.Advance(clock, 10.f, modules, 0.f, false);
  Require(systems.supplyStock_.crude_oil == 6.f, "Refining requires anchoring");
  systems.Advance(clock, 10.f, modules, 0.f, true);
  Require(systems.supplyStock_.crude_oil == 0.f && systems.supplyStock_.fuel == 4.f,
          "The refinery converts 6 crude oil into 4 fuel per game hour");
}

void CheckShiftLaw()
{
  const auto& layout = FortressMap::Haejin();
  WorldMap world(42, layout.Size());
  Fortress fortress(world.FortressStart(), 240.f, Fortress::FuelMode::Consume,
                    layout, Fortress::Drive::Quadruped);
  fortress.EnableOperations();
  Require(fortress.EnactShiftLaw() == "Shift law enacted" &&
              fortress.EnactShiftLaw() == "Shift law is already in force" &&
              fortress.Systems().Workers() == FortressSystems::kWorkers + 1,
          "The accessible lord hall enacts a lasting shift law");
  GameManager baseline_clock;
  GameManager law_clock;
  FortressSystems baseline;
  baseline.Advance(baseline_clock, 240.f, {}, 0.f);
  fortress.Systems().Advance(law_clock, 240.f, {}, 0.f);
  Require(fortress.Systems().operations.satisfaction == baseline.operations.satisfaction - 5,
          "The shift law affects satisfaction at the next settlement");
}

void CheckExpedition(bool fill_storage_before_return)
{
  const auto& layout = FortressMap::Haejin();
  WorldMap world(42, layout.Size());
  Fortress fortress(world.FortressStart(), 0.f, Fortress::FuelMode::Consume,
                    layout, Fortress::Drive::Quadruped);
  FieldExpedition expedition;
  Require(expedition.Toggle(fortress, world) == "Anchor before leaving the fortress",
          "An expedition cannot start while travelling");
  fortress.ToggleAnchor();
  for (int frame = 0; frame < 60; ++frame) fortress.Update(world, 0.f, 1.f / 60.f);
  Require(expedition.Toggle(fortress, world) == "Expedition started", "Anchored fortress can send an explorer");

  const auto entry = expedition.Position();
  for (int frame = 0; frame < 44 && expedition.Scrap() + expedition.Fuel() == 0; ++frame)
  {
    expedition.Collect(fortress, world);
    if (expedition.Scrap() + expedition.Fuel() == 0) expedition.Move(world, -1.f, 0.05f);
  }
  const int scrap = expedition.Scrap();
  const int fuel = expedition.Fuel();
  Require(scrap + fuel > 0 && fortress.Scrap() == 0 && fortress.Fuel() == 0.f,
          "Field supplies stay in the expedition bag");
  for (int frame = 0; frame < 44 && std::abs(expedition.Position().x - entry.x) > 8.f; ++frame)
    expedition.Move(world, 1.f, 0.05f);
  if (fill_storage_before_return)
  {
    auto& stock = fortress.Systems().supplyStock_;
    stock.scrap = fortress.SupplyCapacity();
    stock.fuel = fortress.SupplyCapacity(true);
    Require(expedition.Toggle(fortress, world) ==
                "Expedition supplies delivered; excess discarded" &&
                !expedition.Active() && stock.scrap == fortress.SupplyCapacity() &&
                stock.fuel == fortress.SupplyCapacity(true),
            "Returning to a full fortress discards only the overflow");
    return;
  }
  Require(expedition.Toggle(fortress, world) == "Expedition supplies delivered" &&
              !expedition.Active() && fortress.Scrap() == scrap && fortress.Fuel() == fuel,
          "Returning to the fortress transfers the bag contents");
}

void CheckExpeditionPursuit()
{
  const auto& layout = FortressMap::Haejin();
  WorldMap world(42, layout.Size());
  Fortress fortress(world.FortressStart(), 0.f, Fortress::FuelMode::Consume,
                    layout, Fortress::Drive::Quadruped);
  fortress.ToggleAnchor();
  for (int frame = 0; frame < 60; ++frame)
    fortress.Update(world, 0.f, 1.f / 60.f);

  FieldExpedition expedition;
  Require(expedition.Toggle(fortress, world) == "Expedition started",
          "Pursuit fixture can leave the fortress");
  expedition.UpdatePatrol(world, 12 * 60, 0.05f, true);
  expedition.UpdatePatrol(world, 21 * 60, 0.05f, false);
  Require(!expedition.PatrolPosition(), "Daylight noise and a quiet night do not summon a patrol");
  expedition.UpdatePatrol(world, 21 * 60, 0.05f, true);
  Require(expedition.PatrolPosition().has_value(), "Night mining noise summons a patrol");
  const float scout_x = expedition.PatrolPosition()->x;
  const float player_x = expedition.Position().x;
  Require(expedition.UseDecoy() == "Patrol diverted to the noise decoy" &&
              expedition.UseDecoy() == "The noise decoy has already been used",
          "An expedition has one noise decoy");
  expedition.Dodge(1.f);
  expedition.Move(world, 1.f, 0.05f);
  Require(expedition.Position().x - player_x > 110.f * 0.05f,
          "Dodging briefly moves faster than walking");
  for (int frame = 0; frame < 60 && expedition.Active(); ++frame)
  {
    expedition.Move(world, 0.f, 0.05f);
    expedition.UpdatePatrol(world, 21 * 60, 0.05f, false);
  }
  Require(expedition.Active() && expedition.PatrolPosition() &&
              expedition.PatrolPosition()->x > scout_x,
          "The decoy draws the patrol without ending the expedition");
  expedition.UpdatePatrol(world, 6 * 60, 0.05f, false);
  Require(!expedition.PatrolPosition() && expedition.Active(), "Dawn ends the pursuit");

  expedition.UpdatePatrol(world, 21 * 60, 0.05f, true);
  for (int frame = 0; frame < 100 && expedition.Active(); ++frame)
    expedition.UpdatePatrol(world, 21 * 60, 0.05f, false);
  Require(!expedition.Active() && expedition.Scrap() == 0 && expedition.Fuel() == 0,
          "An explorer who stays in range is caught and loses the bag");
}

void CheckPatrolRaid()
{
  Fortress unarmed({}, 240.f, Fortress::FuelMode::Consume, FortressMap::Haejin());
  PatrolRaid raid;
  raid.Update(unarmed, 12 * 60, 20.f, false, false);
  Require(raid.Threat() == 2.f && raid.CurrentPhase() == PatrolRaid::Phase::Quiet,
          "Stopping during daylight raises threat without triggering a raid");
  raid.Update(unarmed, 21 * 60, 245.f, false, false);
  Require(raid.CurrentPhase() == PatrolRaid::Phase::Warning && raid.SecondsLeft() == 10.f,
          "A threat score of 100 starts a ten-second night warning");
  raid.Update(unarmed, 21 * 60, 9.f, false, false);
  Require(raid.CurrentPhase() == PatrolRaid::Phase::Warning && raid.PatrolsLeft() == 0,
          "Patrols stay away during the warning");
  raid.Update(unarmed, 21 * 60, 1.f, false, false);
  Require(raid.CurrentPhase() == PatrolRaid::Phase::Attack && raid.PatrolsLeft() == 3,
          "Patrols arrive after the warning");
  const float before_hit = unarmed.Mass();
  raid.Update(unarmed, 21 * 60, 4.f, false, false);
  Require(unarmed.Mass() < before_hit, "An undefended raid damages the hull");
  raid.Update(unarmed, 21 * 60, 56.f, false, false);
  Require(raid.CurrentPhase() == PatrolRaid::Phase::Quiet &&
              raid.LastResult() == PatrolRaid::Result::Withdrew,
          "A raid withdraws after sixty seconds");
  raid.Update(unarmed, 21 * 60, 300.f, false, false);
  Require(raid.CurrentPhase() == PatrolRaid::Phase::Quiet,
          "A second raid cannot start in the same night");

  FortressMap layout;
  ModuleSpec cannon{};
  cannon.id = "autocannon";
  cannon.power = -1;
  cannon.hp = 1;
  cannon.size = {1, 1};
  ModuleSpec generator = cannon;
  generator.id = "test_generator";
  generator.power = 10;
  layout.Install(cannon, {1, -1});
  layout.Install(generator, {2, -1});
  Fortress armed({}, 240.f, Fortress::FuelMode::Consume, std::move(layout));
  armed.EnableOperations();
  PatrolRaid defended;
  armed.AdvanceOperations(1.f);
  const float ammunition = armed.Systems().supplyStock_.shells;
  for (int step = 0; step < 280 && defended.LastResult() == PatrolRaid::Result::None; ++step)
  {
    armed.AdvanceOperations(1.f);
    defended.Update(armed, 21 * 60, 1.f, false, false);
  }
  Require(defended.LastResult() == PatrolRaid::Result::Repelled &&
              armed.Systems().supplyStock_.shells == ammunition - 4.f,
          "A powered autocannon repels a raid using shells");
}

void CheckWaterCapacity()
{
  GameManager clock;
  FortressSystems systems;
  ModuleSpec producer{};
  producer.operation.water_per_tick = 10.f;
  ModuleSpec fuel_tank{};
  fuel_tank.operation.fuel_capacity = 100.f;
  const std::vector<const ModuleSpec*> modules{&producer, &fuel_tank};
  const float capacity = systems.Capacity(modules);

  systems.supplyStock_.water = capacity - 1.f;
  systems.Advance(clock, 1.f, modules, 0.f);
  Require(systems.supplyStock_.water == capacity,
          "Water production uses cargo capacity even with a fuel tank");
  systems.supplyStock_.water = capacity + 1.f;
  systems.Advance(clock, 1.f, modules, 0.f);
  Require(systems.supplyStock_.water == capacity + 1.f,
          "Water already stored above capacity is preserved");
}

void CheckAnimationCycles()
{
  ModuleAnimation clip{};
  clip.frame_size = {1, 1};
  clip.columns = 30;
  clip.frame_count = 11;
  clip.fps = 2;
  Require(clip.FrameAt(5.5).position.x == 0 && clip.FrameAt(60.0).position.x == 10,
          "The 11-frame clip continues its own cycle across 60 seconds");
  clip.frame_count = 30;
  clip.fps = 15;
  Require(clip.FrameAt(60.0).position.x == 0 && clip.FrameAt(61.0).position.x == 15,
          "The 30-frame clip keeps its two-second cycle");
}

void CheckUndersideMount(const FortressMap& single_deck, const FortressMap& two_decks)
{
  FortressMap map;
  ModuleSpec module{};
  module.mount = Mount::Underside;
  module.size = {1, 1};
  Require(!map.PlacementIssue(module, {1, 3}).empty(),
          "Underside modules cannot be installed inside the cabin");
  Require(!map.PlacementIssue(module, {1, map.Size().y - 1}).empty(),
          "The default hull occupies its last grid row");
  Require(map.PlacementIssue(module, {1, map.Size().y}).empty(),
          "Underside modules may touch the bottom of the hull");
  Require(!map.PlacementIssue(module, {map.Size().x, map.Size().y - 1}).empty(),
          "Side contact does not count as an underside mount");

  Require(single_deck.PlacementIssue(module, {1, 6}).empty(),
          "A single-deck map allows contact just under its girder");
  Require(two_decks.Grid().Get({1, 9}) == Tile::Hull &&
              two_decks.Grid().Get({1, 10}) == Tile::Empty &&
              two_decks.PlacementIssue(module, {1, 10}).empty(),
          "Deck maps allow an underside module under the girder inside the grid");
}

sf::Image Render(PlayScene& scene, sf::RenderTexture& target)
{
  target.clear();
  scene.Draw(target);
  target.display();
  return target.getTexture().copyToImage();
}

bool SameBuildHud(const sf::Image& first, const sf::Image& second)
{
  const auto size = first.getSize();
  for (unsigned y = size.y - 100; y < size.y; ++y)
    for (unsigned x = 0; x < size.x; ++x)
      if (first.getPixel({x, y}) != second.getPixel({x, y})) return false;
  return true;
}

void CheckPlayerScene(framework::Game& game)
{
  using Key = sf::Keyboard::Scancode;
  PlayScene scene(game, 42, {800.f, 600.f});
  sf::RenderTexture target({800, 600});
  const auto press = [&](Key key) {
    sf::Event::KeyPressed event{};
    event.scancode = key;
    scene.OnEvent(event);
  };

  const sf::Vector2u panel_pixel{20, 24};
  const auto closed = Render(scene, target).getPixel(panel_pixel);
  press(Key::O);
  Require(Render(scene, target).getPixel(panel_pixel) != closed,
          "PlayerUI: O opens the operations panel");
  press(Key::O);
  Require(Render(scene, target).getPixel(panel_pixel) == closed,
          "PlayerUI: O closes the operations panel");

  press(Key::B);
  const sf::Vector2i pointer{400, 300};
  scene.OnEvent(sf::Event::MouseMoved{pointer});
  scene.Update(0.f);
  const auto before_click = Render(scene, target);

  scene.OnEvent(sf::Event::MouseButtonPressed{sf::Mouse::Button::Right, pointer});
  Require(SameBuildHud(before_click, Render(scene, target)),
          "PlayerInput: the click waits for the frame update");
  scene.Update(0.f);
  Require(!SameBuildHud(before_click, Render(scene, target)),
          "PlayerUI: the removal message reaches the build HUD");

  scene.OnEvent(sf::Event::MouseMoved{pointer});
  scene.Update(0.f);
  Require(SameBuildHud(before_click, Render(scene, target)),
          "PlayerInput: a consumed click does not restore a cleared build message");

  press(Key::N);
  scene.Update(0.f);
  const auto waiting_for_first = Render(scene, target);
  press(Key::B);
  scene.OnEvent(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, pointer});
  press(Key::B);
  scene.Update(0.f);
  Require(SameBuildHud(waiting_for_first, Render(scene, target)),
          "Opening build mode does not replay an earlier click");

  scene.OnEvent(sf::Event::MouseButtonPressed{sf::Mouse::Button::Right, pointer});
  scene.OnEvent(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, pointer});
  scene.Update(0.f);
  Require(!SameBuildHud(waiting_for_first, Render(scene, target)),
          "A right click followed by a left click leaves a platform start");

  press(Key::H);
  scene.Update(0.f);
  const auto hull_hud = Render(scene, target);
  press(Key::H);
  scene.OnEvent(sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, pointer});
  press(Key::H);
  scene.Update(0.f);
  Require(SameBuildHud(hull_hud, Render(scene, target)),
          "A click preceding H uses the previous tool and cannot edit the hull");

}
}  // namespace

void TestScene::RunChecks(framework::Game& game)
{
  CheckFortressBuild();
  CheckJourneyProgress();
  CheckOperationsClock();
  {
    GameManager clock;
    FortressSystems supplies;
    supplies.supplyStock_.food = supplies.supplyStock_.water = 0.f;
    supplies.Advance(clock, 480.f, {}, 0.f);
    Require(supplies.Residents() == FortressSystems::kResidents - 2,
            "Two consecutive severe shortages reduce the population");
  }
  CheckDaylightAndProduction();
  CheckMetalProduction();
  CheckTradeAndRefinery();
  CheckShiftLaw();
  CheckExpedition(false);
  CheckExpedition(true);
  CheckExpeditionPursuit();
  CheckPatrolRaid();
  CheckWaterCapacity();
  CheckAnimationCycles();
  CheckUndersideMount(FortressMap({{0, 8}}), FortressMap({{0, 8}, {0, 8}}));
  CheckPlayerScene(game);
  {
    PlayScene timeout(game, 42, {800.f, 600.f});
    auto& clock = GameManager::getInsetance();
    clock.day = 8;
    clock.minute = 17 * 60 + 54;
    timeout.Update(1.f);
    Require(timeout.journey_run_.Result() &&
                timeout.journey_run_.Result()->outcome == JourneyOutcome::TimedOut,
            "The play scene reports missing the 18:00 deadline");
    sf::RenderTexture result_view({800, 600});
    Require(Render(timeout, result_view).getPixel({4, 4}) == sf::Color(19, 28, 39),
            "A timed-out journey displays the result screen");

    JourneyRun exact;
    JourneySample sample;
    sample.distance_km = 200.f;
    Require(exact.Observe(8, 18 * 60, true, sample) &&
                exact.Result()->outcome == JourneyOutcome::ReachedBoundary &&
                !exact.Observe(8, 18 * 60, true, sample),
            "The exact-deadline arrival succeeds and only emits one result");
  }
  {
    PlayScene route(game, 42, {800.f, 600.f});
    auto& ship = route.fortress_;
    auto& input = game.GetInput();
    const auto drive_key = [&](bool held) {
      if (held)
      {
        sf::Event::KeyPressed event{};
        event.scancode = sf::Keyboard::Scancode::D;
        input.HandleEvent(event);
      }
      else
      {
        sf::Event::KeyReleased event{};
        event.scancode = sf::Keyboard::Scancode::D;
        input.HandleEvent(event);
      }
      input.BeginFrame();
    };
    int frames = 0;
    const auto step = [&] {
      route.Update(0.05f);
      ++frames;
    };
    const auto toggle = [&] {
      drive_key(false);
      ship.ToggleAnchor();
      for (int i = 0; i < 100; ++i) step();
    };
    const auto run_to = [&](float km) {
      drive_key(true);
      const float target = route.world_.FortressStart().x + km * JourneyProgress::kPixelsPerKm;
      while (ship.Position().x < target && frames < 36000 && !route.journey_run_.Result()) step();
      drive_key(false);
      Require(ship.Position().x >= target, "Seed 42 route can reach the next stop");
    };
    toggle();
    ship.ToggleDrive();
    Require(ship.DriveMode() == Fortress::Drive::Wheels, "Route starts in wheel drive");
    toggle();
    for (int km : {20, 40, 60})
    {
      run_to(static_cast<float>(km));
      toggle();
      Require(ship.CanRepair(), "The fortress anchors at a supply stop");
      const float fuel_before = ship.Fuel();
      for (int gather = 0; gather < 25; ++gather) ship.CollectSupplies(route.world_);
      Require(ship.Fuel() > fuel_before, "The supply stop replenishes fuel");
      if (km == 20)
      {
        const auto trade = ship.BuyRouteFuel(route.world_);
        Require(trade == "Bought fuel for 2 cash per unit", "The supply stop sells refined fuel");
      }
      toggle();
    }
    drive_key(true);
    for (int i = 0; i < 3500 && ship.Status() != "Rubble: install Dozer plow"; ++i) step();
    Require(ship.Status() == "Rubble: install Dozer plow", "The bare wheel drive stops at rubble");
    toggle();

    bool started = false;
    const auto& plow = ModuleById("dozer_plow");
    const int width = static_cast<int>(ship.Size().x / TileGrid::kTileSize);
    for (int y = -2; y <= ship.Size().y / TileGrid::kTileSize && !started; ++y)
      for (int x = width; x < width + 4 && !started; ++x)
        started = ship.Builder().Build(ship, plow, {x, y}) == "Construction started";
    Require(started, "Collected supplies allow building the plow before crossing");
    for (int i = 0; i < 420; ++i) step();
    Require(!ship.Builder().IsBuilding(), "The plow finishes while anchored");
    toggle();
    for (int km : {80, 100, 120, 140, 160, 180})
    {
      run_to(static_cast<float>(km));
      toggle();
      for (int gather = 0; gather < 25; ++gather) ship.CollectSupplies(route.world_);
      toggle();
    }
    run_to(200.f);
    Require(route.journey_run_.Result() &&
                route.journey_run_.Result()->outcome == JourneyOutcome::ReachedBoundary &&
                route.journey_run_.Result()->sample.distance_km == 200.f,
            "The integrated route reaches 200 km in fuel-consuming mode");
    sf::Event::KeyPressed enter{};
    enter.scancode = sf::Keyboard::Scancode::Enter;
    route.OnEvent(enter);
    Require(!route.journey_run_.Result() && route.journey_run_.SaveState().leg == 2,
            "Continuing the result resumes the same world on leg two");
    spdlog::info("Seed 42 reached 200 km in {:.2f}s of simulation with {:.1f} fuel", frames * 0.05f, ship.Fuel());
  }
  PlayScene saved(game, 42);
  saved.fortress_.ToggleAnchor();
  for (int frame = 0; frame < 60; ++frame)
    saved.fortress_.Update(saved.world_, 0.f, 1.f / 60.f);
  Require(saved.fortress_.Builder().AddDeck(saved.fortress_) ==
              "Deck added. Install a ladder below it",
          "The save fixture changes the starter layout");
  saved.fortress_.Systems().supplyStock_.crude_oil = 7.f;
  GameManager::getInsetance().day = 3;
  GameManager::getInsetance().minute = 720;
  saved.journey_.Update(saved.world_.FortressStart().x + 200.f * JourneyProgress::kPixelsPerKm);
  Require(saved.journey_run_.Restore({2, 100, {}}), "Save test resumes an already completed leg");

  const auto folder = std::filesystem::temp_directory_path() /
      ("project_sun_check_" + std::to_string(std::random_device{}()));
  Require(std::filesystem::create_directory(folder), "Save test reserves a private directory");
  const auto path = folder / "journey.save";
  const auto abandoned = folder / "journey.save.tmp";
  try
  {
    Require(std::filesystem::create_directory(abandoned), "Simulate an abandoned save reservation");
    Require(JourneySave::Write(saved, path) == "Journey saved",
            "An abandoned reservation does not prevent saving");
    auto loaded = JourneySave::Read(game, path);
    loaded->Update(0.f);
    Require(loaded->journey_run_.SaveState().leg == 2 && !loaded->journey_run_.Result(),
            "Loading a completed leg does not emit a second result");
    Require(loaded->fortress_.CanRepair() &&
                loaded->fortress_.Position() == saved.fortress_.Position() &&
                loaded->fortress_.Decks() == saved.fortress_.Decks() &&
                loaded->fortress_.Systems().supplyStock_.crude_oil == 7.f &&
                GameManager::getInsetance().day == 3 &&
                GameManager::getInsetance().minute == 720,
            "Loading restores position, hull, cargo, and game time");

    framework::SaveData checkpoint;
    Require(checkpoint.Load(path), "Read the checkpoint fixture");
    auto& serialized = checkpoint.values_.at("journey");
    Json::Value data;
    Json::Reader reader;
    Require(reader.parse(serialized, data), "Parse the checkpoint fixture");
    const auto original_modules = data["modules"].size();
    Json::Value processor;
    processor["id"] = "oil_refinery";
    processor["hp"] = ModuleById("oil_refinery").hp;
    processor["flip"] = false;
    processor["cell"].append(1);
    processor["cell"].append(1);
    processor["processing_ticks"] = 0;
    auto destroyed = processor;
    destroyed["hp"] = 0;
    data["modules"].append(destroyed);
    processor["processing_ticks"] = 7;
    processor["cell"][0] = 6;
    data["modules"].append(processor);
    serialized = Json::writeString(Json::StreamWriterBuilder{}, data);
    Require(checkpoint.Save(path), "Write a partially processed checkpoint");
    loaded = JourneySave::Read(game, path);
    Require(JourneySave::Write(*loaded, path) == "Journey saved" &&
                checkpoint.Load(path) &&
                reader.parse(checkpoint.values_.at("journey"), data) &&
                data["modules"][original_modules + 1]["processing_ticks"].asInt() == 7,
            "Processing progress survives round-trip even after a destroyed module");

    loaded->fortress_.Systems().supplyStock_.scrap = 100.f;
    Require(loaded->fortress_.RepairModule({1, 1}) == "Module repaired (up to 25 HP)" &&
                loaded->fortress_.Builder().AddDeck(loaded->fortress_) ==
                    "Deck added. Install a ladder below it" &&
                JourneySave::Write(*loaded, path) == "Journey saved" &&
                checkpoint.Load(path) && reader.parse(checkpoint.values_.at("journey"), data) &&
                data["modules"][original_modules]["processing_ticks"].asInt() == 0 &&
                data["modules"][original_modules + 1]["processing_ticks"].asInt() == 7,
            "Repair and deck expansion preserve the surviving refinery's batch");

    data["mined"].append("invalid cell");
    checkpoint.values_.at("journey") = Json::writeString(Json::StreamWriterBuilder{}, data);
    Require(checkpoint.Save(path), "Write a malformed checkpoint");
    bool rejected = false;
    try
    {
      (void)JourneySave::Read(game, path);
    }
    catch (const std::runtime_error&)
    {
      rejected = true;
    }
    Require(rejected && GameManager::getInsetance().day == 3 &&
                GameManager::getInsetance().minute == 720,
            "Rejecting a malformed checkpoint leaves the existing clock intact");
  }
  catch (...)
  {
    std::filesystem::remove(path);
    std::filesystem::remove(abandoned);
    std::filesystem::remove(folder);
    throw;
  }
  std::filesystem::remove(path);
  std::filesystem::remove(abandoned);
  std::filesystem::remove(folder);
  spdlog::info("TestScene: construction, time, input and HUD checks passed");
}
}  // namespace game
