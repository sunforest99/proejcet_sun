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
}
}  // namespace

void TestScene::RunChecks(framework::Game& game)
{
  CheckFortressBuild();
  CheckOperationsClock();
  CheckPlayerScene(game);
  spdlog::info("TestScene: construction, time, input and HUD checks passed");
}
}  // namespace game
