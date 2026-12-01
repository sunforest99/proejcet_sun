#include "TestScene.h"

#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/RenderTexture.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <SFML/Window/Mouse.hpp>
#include <stdexcept>
#include <spdlog/spdlog.h>

#include "PlayScene.h"
#include "game/GameManager.h"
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
  CheckOperationsClock();
  CheckWaterCapacity();
  CheckAnimationCycles();
  CheckUndersideMount(FortressMap({{0, 8}}), FortressMap({{0, 8}, {0, 8}}));
  CheckPlayerScene(game);
  spdlog::info("TestScene: construction, time, input and HUD checks passed");
}
}  // namespace game
