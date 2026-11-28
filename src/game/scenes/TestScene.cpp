#include "TestScene.h"

#include <spdlog/spdlog.h>

#include <SFML/Graphics/RenderStates.hpp>
#include <SFML/Graphics/RenderTexture.hpp>
#include <SFML/System/Angle.hpp>
#include <SFML/Window/Event.hpp>
#include <SFML/Window/Mouse.hpp>
#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>

#include "game/world/Fortress.h"
#include "game/world/FortressMap.h"
#include "MenuScene.h"
#include "PlayScene.h"
#include "game/world/WorldGenerator.h"
#include "game/world/WorldMap.h"
#include "framework/Collision.h"
#include "framework/Game.h"
#include "framework/UICamera.h"

namespace game
{
namespace
{
const sf::Vector2f kLogicalSize{800.f, 480.f};
constexpr float kTileSize = 32.f;
constexpr float kShakeDuration = 3.f;
constexpr sf::Vector2f kFurnitureStart{220.f, 386.f};
constexpr sf::Vector2f kLampAnchor{160.f, 95.f};
constexpr framework::TriggerTracker::Id kPlayerId = 0;
constexpr sf::Color kCheckpointColor(80, 194, 219);
constexpr sf::Color kReachedColor(106, 211, 139);
using Key = framework::Input::Key;

void Require(bool condition, const char* message)
{
  if (!condition) throw std::runtime_error(message);
}

void CheckFortressDriving()
{
  const WorldMap world(42);
  const auto start = TileGrid::TileToWorld(world.Spawn().ground_cell +
                                           sf::Vector2i(1, -FortressMap::kSize.y));
  Fortress fortress(start);
  constexpr float kStep = 1.f / 60.f;
  const sf::Vector2f crew_size{24.f, 54.f};
  const auto crew_offset = fortress.CrewSpawn(crew_size) - fortress.Position();
  for (int frame = 0; frame < 12; ++frame) fortress.Update(world, -1.f, kStep);
  Require(fortress.Position().x < start.x && fortress.IsGrounded(), "fortress drives on flat ground");
  Require(fortress.CrewSpawn(crew_size) - fortress.Position() == crew_offset,
          "crew moves with the fortress");
  Require(fortress.Fuel() < 20.f, "driving consumes fuel");

  Fortress fixed_fuel(start, 0.f, Fortress::FuelMode::Fixed);
  Require(fixed_fuel.Fuel() == 100.f, "fixed fuel starts full");
  for (int frame = 0; frame < 12; ++frame) fixed_fuel.Update(world, -1.f, kStep);
  Require(fixed_fuel.Position().x < start.x && fixed_fuel.Fuel() == 100.f,
          "fixed fuel allows driving without consuming fuel");

  fortress.ToggleAnchor();
  const auto braking_position = fortress.Position();
  fortress.Update(world, 1.f, kStep);
  Require(fortress.Position().x < braking_position.x && !fortress.CanRepair(),
          "anchoring brakes before deploying supports");
  for (int frame = 0; frame < 90; ++frame) fortress.Update(world, 1.f, kStep);
  Require(fortress.Mode() == Fortress::State::Anchored && fortress.CanRepair(), "grounded fortress anchors");
  const auto anchored = fortress.Position();
  const auto anchored_fuel = fortress.Fuel();
  fortress.Update(world, -1.f, kStep);
  Require(fortress.Position() == anchored && fortress.Fuel() == anchored_fuel,
          "anchored fortress cannot move or consume drive fuel");

  fortress.ToggleAnchor();
  fortress.Update(world, 1.f, kStep);
  Require(fortress.Mode() == Fortress::State::Retracting &&
              fortress.Position() == anchored && !fortress.CanRepair(),
          "fortress waits for supports to retract");
  for (int frame = 0; frame < 45; ++frame) fortress.Update(world, 1.f, kStep);
  Require(fortress.Mode() == Fortress::State::Travel && fortress.Position().x > anchored.x,
          "fortress can leave after retracting its supports");

  Fortress low_fuel(start, 0.03f);
  for (int frame = 0; frame < 90; ++frame) low_fuel.Update(world, -1.f, kStep);
  Require(low_fuel.Fuel() == 0.f && low_fuel.Status() == "Out of fuel" &&
              start.x - low_fuel.Position().x <= 1.93f,
          "fortress runs out of fuel without exceeding its travel budget");
  Fortress damaged(start);
  damaged.SetDriveCondition(0.f);
  damaged.Update(world, 1.f, kStep);
  Require(damaged.Position() == start && damaged.Status() == "Drive broken",
          "broken drive blocks horizontal movement");

  const auto FindSurface = [](int column)
  {
    int row = 0;
    while (WorldGenerator::TileAt(42, {column, row}) == Tile::Empty) ++row;
    return row;
  };
  int wall_column = 96;
  while (wall_column < 2400 &&
         FindSurface(wall_column - 1) - FindSurface(wall_column) <= Fortress::kMaxStepTiles)
    wall_column += 12;
  Require(wall_column < 2400, "test seed has a cliff beyond the camera cache");
  const int floor = FindSurface(wall_column - 1);
  const auto against_wall = TileGrid::TileToWorld({wall_column - FortressMap::kSize.x,
                                                   floor - FortressMap::kSize.y});
  Require(!world.LoadedTile({wall_column, floor - 1}), "terrain is outside the camera cache");
  Fortress blocked(against_wall);
  blocked.Update(world, 1.f, kStep);
  Require(blocked.Position() == against_wall && blocked.IsGrounded() &&
              blocked.Status() == "Terrain blocks the way" && blocked.Fuel() == 20.f,
          "unloaded terrain stops the fortress without consuming fuel");

  const auto FindStep = [&](int direction, int height)
  {
    for (int column = 96; column < 2400; column += 12)
    {
      const int rise = (FindSurface(column - 1) - FindSurface(column)) * direction;
      if (rise == height) return column;
    }
    throw std::runtime_error("test seed has no traversable step");
  };

  const auto PoseSlope = [](const Fortress& house)
  {
    const auto pose = house.RenderPose();
    return pose.transformPoint({100.f, 0.f}).y - pose.transformPoint({0.f, 0.f}).y;
  };

  const auto ReachesFloor = [](const Fortress& house, sf::Vector2f joint, float floor_y)
  {
    if (std::abs(joint.y - floor_y) < 0.1f) return true;
    const auto foot = house.TerrainSupportFoot();
    return foot && joint.y < foot->y &&
           std::abs(foot->x - joint.x) < 0.1f && std::abs(foot->y - floor_y) < 0.1f;
  };

  for (int height = 1; height <= Fortress::kMaxStepTiles; ++height)
  {
    for (const int direction : {-1, 1})
    {
      const int edge = FindStep(direction, height);
      const int low_floor = FindSurface(direction == 1 ? edge - 1 : edge);
      const int high_floor = low_floor - height;
      const int body_left = direction == 1 ? edge - FortressMap::kSize.x : edge;
      const auto lower = TileGrid::TileToWorld({body_left, low_floor - FortressMap::kSize.y});
      const float upper_y = TileGrid::TileToWorld({0, high_floor - FortressMap::kSize.y}).y;

      Fortress climbing(lower);
      climbing.Update(world, static_cast<float>(direction), kStep);
      Require((climbing.Position().x - lower.x) * direction > 0.f &&
                  climbing.Position().y == upper_y && climbing.IsGrounded(),
              "fortress climbs a traversable step in either direction");
      Require(PoseSlope(climbing) * direction < 0.f, "uphill pose raises the front");

      // Most of the hull hangs over the lower ground, with its last edge still resting on the ledge.
      const float edge_x = TileGrid::TileToWorld({edge, 0}).x;
      const auto hull_size = TileGrid::TileToWorld(FortressMap::kSize);
      const float width = hull_size.x;
      const sf::Vector2f ledge_contact{edge_x, upper_y + hull_size.y};
      const sf::Vector2f climbing_rear{
          climbing.Position().x + (direction > 0 ? 0.f : width), ledge_contact.y};
      const auto climb_pose = climbing.RenderPose();
      Require((climb_pose.transformPoint(ledge_contact) - ledge_contact).length() < 0.01f &&
                  ReachesFloor(climbing, climb_pose.transformPoint(climbing_rear),
                               TileGrid::TileToWorld({0, low_floor}).y),
              "ascent keeps contact with both levels as soon as the front climbs");

      const float upper_x = direction == 1 ? edge_x - width + 0.25f : edge_x - 0.25f;
      Fortress descending({upper_x, upper_y});
      for (int frame = 0; frame < 20; ++frame) descending.Update(world, 0.f, kStep);

      constexpr float kOverhang = 24.f;
      const float overhang_x = direction == 1 ? edge_x - width + kOverhang : edge_x - kOverhang;
      Fortress tipping({overhang_x, upper_y});
      tipping.Update(world, static_cast<float>(-direction), kStep);
      Require(tipping.Position().y == upper_y && tipping.IsGrounded() &&
                  PoseSlope(tipping) * -direction > 0.f,
              "front tips downhill before the fortress begins descending");
      Require((tipping.RenderPose().transformPoint(ledge_contact) - ledge_contact).length() < 0.01f,
              "downhill tilt pivots at the actual ground edge");
      for (int frame = 0; frame < 40; ++frame) tipping.Update(world, 0.f, kStep);
      Require(tipping.IsGrounded() && PoseSlope(tipping) * -direction > 0.f,
              "overhanging fortress stays tilted while stopped");
      Require(std::abs(PoseSlope(tipping)) <= (height == 1 ? 22.f : 38.f),
              "short overhang does not tip the chassis onto its side");
      constexpr float kReachableOverhang = 80.f;
      const float reaching_x = direction == 1 ? edge_x - width + kReachableOverhang
                                              : edge_x - kReachableOverhang;
      Fortress reaching({reaching_x, upper_y});
      for (int frame = 0; frame < 40; ++frame) reaching.Update(world, 0.f, kStep);
      const sf::Vector2f reaching_nose{reaching_x + (direction > 0 ? 0.f : width), ledge_contact.y};
      Require(ReachesFloor(reaching, reaching.RenderPose().transformPoint(reaching_nose),
                           TileGrid::TileToWorld({0, low_floor}).y),
              "an overhang reaches the lower surface before descending");

      bool stayed_grounded = descending.IsGrounded();
      for (int frame = 0; frame < 8 && descending.Position().y != lower.y; ++frame)
      {
        descending.Update(world, static_cast<float>(-direction), kStep);
        stayed_grounded &= descending.IsGrounded();
      }
      Require(stayed_grounded && descending.Position().y == lower.y,
              "fortress follows a small descent in either direction");
      const auto lower_floor_y = TileGrid::TileToWorld({0, low_floor}).y;
      const sf::Vector2f landed_nose{
          descending.Position().x + (direction > 0 ? 0.f : width), lower_floor_y};
      Require(PoseSlope(descending) * -direction > 0.f &&
                  (descending.RenderPose().transformPoint(landed_nose) - landed_nose).length() < 0.01f,
              "front stays planted while the rear settles after a descent");
      for (int frame = 0; frame < 45; ++frame) descending.Update(world, 0.f, kStep);
      Require(std::abs(PoseSlope(descending)) < 0.01f, "fortress levels out on the lower floor");
    }
  }

  for (const int drop : {1, 4})
  {
    for (const int direction : {-1, 1})
    {
      int edge = 96;
      while (edge < 2400 && (FindSurface(edge) - FindSurface(edge - 1)) * direction != drop)
        edge += 12;
      Require(edge < 2400, "test seed has the requested drop");
      const int high_row = std::min(FindSurface(edge - 1), FindSurface(edge));
      const auto edge_top = TileGrid::TileToWorld({edge, high_row});
      const auto hull = TileGrid::TileToWorld(FortressMap::kSize);
      constexpr float kSupportedWidth = 24.f;
      const float x = direction > 0 ? edge_top.x - kSupportedWidth
                                    : edge_top.x + kSupportedWidth - hull.x;
      Fortress overhang({x, edge_top.y - hull.y});
      for (int frame = 0; frame < 60; ++frame) overhang.Update(world, 0.f, kStep);
      const auto nose = sf::Vector2f(x + (direction > 0 ? hull.x : 0.f), edge_top.y);
      const auto lowered_nose = overhang.RenderPose().transformPoint(nose);
      Require(overhang.IsGrounded() && overhang.Position().x == x &&
                  overhang.Position().y == edge_top.y - hull.y,
              "fortress still rests on the upper ledge without input");
      Require(ReachesFloor(overhang, lowered_nose, edge_top.y + drop * TileGrid::kTileSize),
              "parked overhang reaches the lower ground");
      Require((overhang.RenderPose().transformPoint(edge_top) - edge_top).length() < 0.01f,
              "parked overhang keeps the ledge in contact");
    }
  }

  int seam = WorldGenerator::kChunkSize.x * 2;
  while (seam < 2400 && FindSurface(seam) != FindSurface(seam - 1))
    seam += WorldGenerator::kChunkSize.x;
  Require(seam < 2400, "test seed has a flat seam");
  const auto at_seam = TileGrid::TileToWorld({seam - FortressMap::kSize.x,
                                              FindSurface(seam) - FortressMap::kSize.y});
  Fortress crossing(at_seam);
  crossing.Update(world, 1.f, kStep);
  Require(crossing.Position().x > at_seam.x && crossing.Position().y == at_seam.y,
          "fortress drives across an unloaded flat chunk boundary");

  Fortress airborne(start - sf::Vector2f(0.f, 64.f));
  airborne.ToggleAnchor();
  airborne.Update(world, 0.f, kStep);
  Require(!airborne.IsGrounded() && !airborne.CanRepair(), "supports cannot deploy in midair");
}

void CheckWorldStart()
{
  const auto left = WorldGenerator::Generate(42, -12);
  const auto right = WorldGenerator::Generate(42, 0);
  for (int y = 0; y < right.Size().y; ++y)
    for (int x = 0; x < left.Size().x - 12; ++x)
      Require(left.Get({x + 12, y}) == right.Get({x, y}), "world generation follows world coordinates");
  Require(TileGrid::WorldToTile({-1.f, -33.f}) == sf::Vector2i(-1, -2), "negative tile coordinates");

  bool underground_scrap = false;
  bool underground_fuel = false;
  for (int x = 0; x < right.Size().x; ++x)
  {
    int surface = 0;
    while (right.Get({x, surface}) == Tile::Empty) ++surface;
    for (int y = surface + 3; y < right.Size().y; ++y)
    {
      underground_scrap |= right.Get({x, y}) == Tile::Scrap;
      underground_fuel |= right.Get({x, y}) == Tile::Fuel;
    }
  }
  Require(underground_scrap && underground_fuel, "both resource types are present below ground");

  bool natural = false;
  bool prepared = false;
  for (std::uint32_t seed = 0; seed < 512; ++seed)
  {
    const WorldMap world(seed);
    const auto& grid = world.Grid();
    const auto& start = world.Spawn();
    natural |= !start.prepared;
    prepared |= start.prepared;
    const auto ground = start.ground_cell;
    for (int x = ground.x; x <= ground.x + FortressMap::kSize.x; ++x)
    {
      const int height = x == ground.x ? 2 : FortressMap::kSize.y;
      Require(grid.Contains({x, ground.y}) && grid.Get({x, ground.y}) != Tile::Empty,
              "start and fortress have a floor");
      for (int y = ground.y - height; y < ground.y; ++y)
        Require(grid.Get({x, y}) == Tile::Empty, "start and fortress have clearance");
    }

    int scrap = 0;
    int fuel = 0;
    for (int x = ground.x - 1; x >= ground.x - 8; --x)
    {
      const auto floor = grid.Get({x, ground.y});
      if (floor == Tile::Empty || grid.Get({x, ground.y - 1}) != Tile::Empty ||
          grid.Get({x, ground.y - 2}) != Tile::Empty)
        break;
      scrap += floor == Tile::Scrap;
      fuel += floor == Tile::Fuel;
    }
    Require(scrap >= WorldMap::kMinScrap && fuel >= WorldMap::kMinFuel, "reachable starter resources");
    Require(scrap == start.scrap && fuel == start.fuel, "count only reachable resources");
    const WorldMap repeated(seed);
    Require(repeated.Spawn().ground_cell == ground && repeated.Spawn().prepared == start.prepared,
            "same seed has the same spawn");
    for (int y = 0; y < grid.Size().y; ++y)
      for (int x = 0; x < grid.Size().x; ++x)
        Require(repeated.Grid().Get({x, y}) == grid.Get({x, y}), "same seed reproduces every tile");
  }
  Require(natural && prepared, "both natural and prepared starts exercised");

  WorldMap streamed(42);
  constexpr int width = WorldGenerator::kChunkSize.x;
  streamed.UpdateVisible(TileGrid::TileToWorld({-width - 1, 0}), {800.f, 600.f});
  const auto expected_left = WorldGenerator::Generate(42, -2 * width);
  const auto expected_right = WorldGenerator::Generate(42, 3 * width);
  Require(streamed.LoadedTile({-width - 1, 16}) == expected_left.Get({width - 1, 16}),
          "negative world column maps to the preceding chunk");
  Require(streamed.LoadedTile({-width, 16}) ==
              WorldGenerator::Generate(42, -width).Get({0, 16}),
          "negative chunk seam is loaded");
  streamed.UpdateVisible(TileGrid::TileToWorld({3 * width, 0}), {800.f, 600.f});
  Require(!streamed.LoadedTile({-width - 1, 16}), "distant chunks leave the cache");
  Require(streamed.LoadedTile({3 * width, 15}) == expected_right.Get({0, 15}),
          "right chunk uses the same world seed");
  streamed.UpdateVisible(TileGrid::TileToWorld({-width - 1, 0}), {800.f, 600.f});
  Require(streamed.LoadedTile({-width - 1, 16}) == expected_left.Get({width - 1, 16}),
          "returning to an unloaded chunk restores its terrain");

  constexpr int last_row = WorldGenerator::kWorldRows - 1;
  constexpr int height = WorldGenerator::kChunkSize.y;
  constexpr int bottom_origin = last_row / height * height;
  const auto bottom = WorldGenerator::Generate(42, -width, bottom_origin);
  const sf::Vector2i deep{-1, last_row};
  streamed.UpdateVisible(TileGrid::TileToWorld(deep), {800.f, 600.f});
  const auto lowest = streamed.LoadedTile(deep);
  Require(lowest == bottom.Get({width - 1, last_row - bottom_origin}) && lowest != Tile::Empty,
          "last underground row is generated");
  Require(!streamed.LoadedTile({deep.x, last_row + 1}), "map ends after 2048 underground rows");
  Require(!streamed.LoadedTile({-width - 1, 16}), "distant surface chunks are released");
  streamed.UpdateVisible({0.f, 0.f}, {800.f, 600.f});
  Require(!streamed.LoadedTile(deep), "distant underground chunks are released");
  streamed.UpdateVisible(TileGrid::TileToWorld(deep), {800.f, 600.f});
  Require(streamed.LoadedTile(deep) == lowest, "returning to depth restores the same tiles");
  FortressMap fortress;
  const sf::Vector2f player_size{24.f, 54.f};
  Require(fortress.Grid().Get({0, 0}) == Tile::Hull &&
              fortress.PlayerSpawn(player_size) == sf::Vector2f(4.f, 74.f),
          "fortress map stores its hull and boarding spawn in local coordinates");
}

void BindControls(framework::Input& input)
{
  input.Bind("left", Key::Left);
  input.Bind("left", Key::A);
  input.Bind("right", Key::Right);
  input.Bind("right", Key::D);
  input.Bind("jump", Key::Space);
  input.Bind("start", Key::Enter);
  input.Bind("reset", Key::R);
  input.Bind("shake", Key::Q);
}

template <typename EventType>
sf::Event MakeKeyEvent(Key key)
{
  EventType event{};
  event.scancode = key;
  return event;
}

void CheckComponents(framework::Game& game)
{
  using namespace framework;
  Input input;
  input.Bind("move", Key::A);
  input.Bind("move", Key::Left);
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::A));
  Require(input.Pressed("move") && input.Held("move"), "first press");
  input.BeginFrame();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::A));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Left));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::A));
  Require(
      input.Held("move") && !input.Pressed("move") && !input.Released("move"),
      "multi-key hold");
  input.HandleEvent(sf::Event::FocusLost{});
  Require(input.Released("move") && !input.Held("move"),
          "focus loss releases actions");

  auto& resources = game.GetResources();
  const auto& texture = resources.GetTexture("player.png");
  Require(&texture == &resources.GetTexture("./player.png"),
          "texture should be shared");
  Require(&resources.GetFont("tuffy.ttf") == &resources.GetFont("tuffy.ttf"),
          "font should be shared");
  Require(&resources.GetSoundBuffer("checkpoint.wav") ==
              &resources.GetSoundBuffer("checkpoint.wav"),
          "sound buffer should be shared");

  Sprite sprite(texture);
  SpriteAnimation animation;
  animation.Play({{{{0, 0}, {8, 8}}, {{8, 0}, {16, 8}}}, 0.1f, false});
  animation.Update(0.25f);
  animation.Apply(sprite);
  Require(animation.IsFinished() && sprite.GetLocalBounds().size.x == 16.f,
          "one-shot animation");
  animation.Play({{{{0, 0}, {8, 8}}, {{8, 0}, {16, 8}}}, 0.1f, true});
  animation.Update(0.65f);
  animation.Apply(sprite);
  Require(!animation.IsFinished() && sprite.GetLocalBounds().size.x == 8.f,
          "looped animation");

  const sf::FloatRect bounds{{0.f, 0.f}, {10.f, 10.f}};
  const Collider solid(bounds);
  const Collider trigger(bounds, Collider::Mode::Trigger);
  Transform moving;
  Transform zone;
  Physics physics;
  physics.velocity_.y = 1000.f;
  const std::vector<sf::FloatRect> platforms{{{0.f, 50.f}, {40.f, 2.f}}};
  auto result = MoveAndSlide(moving, physics, solid, platforms, 0.2f);
  Require(result.grounded && moving.getPosition().y == 40.f &&
              physics.velocity_.y == 0.f,
          "thin platform");
  physics.velocity_.x = 1000.f;
  result = MoveAndSlide(moving, physics, solid, platforms, 0.1f);
  Require(!result.grounded, "walk off platform");
  moving.setPosition({0.f, 0.f});
  physics.velocity_ = {1000.f, 0.f};
  result =
      MoveAndSlide(moving, physics, solid, {{{50.f, 0.f}, {2.f, 30.f}}}, 0.2f);
  Require(result.hit_wall && moving.getPosition().x == 40.f &&
              physics.velocity_.x == 0.f,
          "thin wall");
  physics.velocity_ = {0.f, -1000.f};
  result = MoveAndSlide(moving, physics, solid, {{{30.f, -22.f}, {40.f, 2.f}}},
                        0.2f);
  Require(result.hit_ceiling && moving.getPosition().y == -20.f, "ceiling");

  TriggerTracker tracker;
  moving.setPosition({0.f, 0.f});
  auto CheckPhase = [&](TriggerTracker::Phase expected)
  {
    const auto events = tracker.FinishStep();
    Require(events.size() == 1 && events.front().phase == expected,
            "trigger phase");
  };
  tracker.Observe(1, solid, moving, 2, trigger, zone);
  tracker.Observe(2, trigger, zone, 1, solid, moving);
  CheckPhase(TriggerTracker::Phase::Enter);
  tracker.Observe(1, solid, moving, 2, trigger, zone);
  CheckPhase(TriggerTracker::Phase::Stay);
  CheckPhase(TriggerTracker::Phase::Exit);
  Require(tracker.FinishStep().empty(), "exit must fire only once");

  sf::RenderTexture target({800, 800});
  const auto& font = resources.GetFont("tuffy.ttf");
  Button button({{0.f, 0.f}, {100.f, 100.f}}, font, "Start");
  Require(!UICamera::MapPixel(target, kLogicalSize, {20, 20}),
          "letterbox must reject clicks");
  Require(!button.OnEvent(
              sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, {20, 20}},
              target, kLogicalSize),
          "letterbox press");
  Require(
      !button.OnEvent(
          sf::Event::MouseButtonReleased{sf::Mouse::Button::Left, {20, 180}},
          target, kLogicalSize),
      "click must begin inside button");
  Require(!button.OnEvent(
              sf::Event::MouseButtonPressed{sf::Mouse::Button::Left, {20, 180}},
              target, kLogicalSize),
          "click fires on release");
  Require(button.OnEvent(sf::Event::MouseButtonReleased{sf::Mouse::Button::Left,
                                                        {20, 180}},
                         target, kLogicalSize),
          "button click");
}

}  // namespace

TestScene::TestScene(framework::Game& game)
    : game_(game),
      map_(framework::TileMap::Load(game.GetResources().Resolve("level.txt"),
                                    kTileSize)),
      camera_({{0.f, 0.f}, kLogicalSize}),
      player_(game.GetResources().GetTexture("player.png")),
      checkpoint_sound_(game.GetResources().GetSoundBuffer("checkpoint.wav")),
      status_(game.GetResources().GetFont("tuffy.ttf"), "", 22),
      start_({{285.f, 205.f}, {230.f, 63.f}},
             game.GetResources().GetFont("tuffy.ttf"), "Start test")
{
  BindControls(game.GetInput());
  status_.setPosition({46.f, 25.f});
  flap_.Play({{{{0, 0}, {32, 24}},
               {{32, 0}, {32, 24}},
               {{64, 0}, {32, 24}},
               {{32, 0}, {32, 24}}},
              0.085f,
              true});
  checkpoint_sound_.setVolume(30.f);
  furniture_.setFillColor(sf::Color(207, 143, 91));
  furniture_.setOutlineThickness(-2.f);
  furniture_.setOutlineColor(sf::Color(99, 64, 49));
  lamp_cord_.setPosition({-2.f, 0.f});
  lamp_cord_.setFillColor(sf::Color(168, 179, 200));
  lamp_shade_.setPosition({-22.f, 65.f});
  lamp_shade_.setFillColor(sf::Color(249, 218, 124));
  for (const auto position : map_.Checkpoints())
  {
    auto& marker = checkpoints_.emplace_back(sf::Vector2f(20.f, 30.f));
    marker.setPosition(position + sf::Vector2f(6.f, 2.f));
  }
  Reset();
}

void TestScene::OnEvent(const sf::Event& event)
{
  const auto* key = event.getIf<sf::Event::KeyPressed>();
  if (key && key->scancode == Key::Escape)
  {
    game_.ChangeScene(std::make_unique<MenuScene>(game_));
    return;
  }
  if (!started_ && start_.OnEvent(event, game_.Window(), kLogicalSize))
    started_ = true;
}

void TestScene::Update(float delta_seconds)
{
  const auto& input = game_.GetInput();
  if (input.Pressed("start")) started_ = true;
  if (!started_) return;
  if (input.Pressed("reset")) Reset();
  if (input.Pressed("shake"))
  {
    shake_remaining_ = kShakeDuration;
    spdlog::info("Test scene shake started");
  }

  const float step = std::clamp(delta_seconds, 0.f, 0.05f);
  UpdateShake(step);

  const float move = static_cast<float>(input.Held("right")) -
                     static_cast<float>(input.Held("left"));
  body_.velocity_.x = move * 245.f + (grounded_ ? shake_ * 90.f : 0.f);
  if (grounded_ && input.Pressed("jump")) body_.velocity_.y = -420.f;

  const auto motion = framework::MoveAndSlide(player_, body_, player_collider_,
                                              map_.Solids(), step);
  grounded_ = motion.grounded;
  flap_.Update(step);
  flap_.Apply(player_);

  for (std::size_t i = 0; i < checkpoints_.size(); ++i)
    triggers_.Observe(kPlayerId, player_collider_, player_, i + 1,
                      checkpoint_collider_, checkpoints_[i]);

  for (const auto& event : triggers_.FinishStep())
  {
    if (event.phase != framework::TriggerTracker::Phase::Enter) continue;
    auto& marker = checkpoints_[event.second - 1];
    if (marker.getFillColor() == kReachedColor) continue;
    marker.setFillColor(kReachedColor);
    SetCheckpointCount(checkpoint_count_ + 1);
    spdlog::info("Checkpoint {} reached ({} of {})", event.second,
                 checkpoint_count_, checkpoints_.size());
    checkpoint_sound_.play();
  }
}

void TestScene::Draw(sf::RenderTarget& target) const
{
  if (started_)
  {
    camera_.Apply(target);
    map_.Draw(target);
    for (const auto& marker : checkpoints_) target.draw(marker);
    DrawShakeObjects(target);
    sf::RenderStates player_pose;
    player_pose.transform.rotate(
        sf::degrees(shake_ * 18.f),
        player_.getPosition() + sf::Vector2f(16.f, 22.f));
    target.draw(player_, player_pose);
  }
  framework::UICamera::Apply(target, kLogicalSize);
  if (started_)
    target.draw(status_);
  else
    start_.Draw(target);
}
void TestScene::UpdateShake(float step)
{
  const float elapsed = kShakeDuration - shake_remaining_;
  const float strength = shake_remaining_ / kShakeDuration;
  shake_ = std::sin(elapsed * 13.f) * strength;
  shake_remaining_ = std::max(0.f, shake_remaining_ - step);

  // Oppose sliding velocity so the furniture settles after the shaking stops.
  furniture_body_.acceleration_ = {
      shake_ * 950.f - furniture_body_.velocity_.x * 6.f, 900.f};
  const auto motion = framework::MoveAndSlide(
      furniture_, furniture_body_, furniture_collider_, map_.Solids(), step);
  if (motion.grounded && shake_remaining_ == 0.f &&
      std::abs(furniture_body_.velocity_.x) < 0.5f)
    furniture_body_.velocity_.x = 0.f;
}

void TestScene::DrawShakeObjects(sf::RenderTarget& target) const
{
  target.draw(furniture_);
  sf::RenderStates lamp_pose;
  lamp_pose.transform.translate(kLampAnchor);
  lamp_pose.transform.rotate(sf::degrees(shake_ * 32.f));
  target.draw(lamp_cord_, lamp_pose);
  target.draw(lamp_shade_, lamp_pose);
}

void TestScene::Reset()
{
  shake_remaining_ = 0.f;
  shake_ = 0.f;
  furniture_.setPosition(kFurnitureStart);
  furniture_body_.velocity_ = {};
  player_.setPosition(map_.Spawn());
  body_.velocity_ = {};
  body_.acceleration_ = {0.f, 900.f};
  triggers_ = {};
  grounded_ = false;
  SetCheckpointCount(0);
  flap_.Apply(player_);
  for (auto& marker : checkpoints_) marker.setFillColor(kCheckpointColor);
}

void TestScene::SetCheckpointCount(std::size_t count)
{
  checkpoint_count_ = count;
  status_.setString(
      "Checkpoints: " + std::to_string(count) +
      "   |   Move: arrows / A D   Jump: Space   Shake: Q   Reset: R");
}

void TestScene::RunChecks(framework::Game& game)
{
  CheckComponents(game);
  CheckWorldStart();
  CheckFortressDriving();
  sf::RenderTexture world_preview({800, 600});
  PlayScene play_preview(game, 42);
  world_preview.clear();
  play_preview.Draw(world_preview);
  world_preview.display();
  const auto image = world_preview.getTexture().copyToImage();
  Require(image.getPixel({592, 18}) == sf::Color(144, 164, 190), "minimap frame at top right");
  const auto ground_cell = WorldMap(42).Spawn().ground_cell;
  const auto ground = TileGrid::TileToWorld(ground_cell);
  const auto fortress_position = TileGrid::TileToWorld(
      ground_cell + sf::Vector2i(1, -FortressMap::kSize.y));
  const Fortress expected_fortress(fortress_position);
  const sf::Vector2f player_size{24.f, 54.f};
  const auto player_center = expected_fortress.CrewSpawn(player_size) + player_size / 2.f;
  const auto fortress_center = expected_fortress.Position() + TileGrid::TileToWorld(FortressMap::kSize) / 2.f;
  const auto view_center_tile = TileGrid::WorldToTile(world_preview.getView().getCenter());
  const auto mini_start = TileGrid::TileToWorld({view_center_tile.x - 32, 0});
  const auto MiniPixel = [&](sf::Vector2f position)
  {
    return sf::Vector2u(sf::Vector2f(592.f, 16.f) + (position - mini_start) * (3.f / TileGrid::kTileSize));
  };
  Require(image.getPixel(MiniPixel(player_center)) == sf::Color(255, 228, 162),
          "minimap highlights the boarded player");
  Require(image.getPixel(MiniPixel(fortress_center)) == sf::Color(248, 161, 91),
          "minimap highlights the starter fortress");
  const auto player_pixel = world_preview.mapCoordsToPixel(player_center);
  Require(image.getPixel(sf::Vector2u(player_pixel)) == sf::Color(255, 228, 162),
          "PlayScene starts the player inside the fortress");
  const auto hull_pixel = world_preview.mapCoordsToPixel(expected_fortress.Position() + sf::Vector2f(16.f, 16.f));
  Require(image.getPixel(sf::Vector2u(hull_pixel)) == sf::Color(165, 113, 65),
          "PlayScene spawns a prebuilt fortress");
  const auto border = world_preview.mapCoordsToPixel(ground + sf::Vector2f(0.f, 16.f));
  const auto interior = world_preview.mapCoordsToPixel(ground + sf::Vector2f(16.f, 16.f));
  Require(image.getPixel(sf::Vector2u(border)) != image.getPixel(sf::Vector2u(interior)),
          "terrain tile outline is visible");

  auto& input = game.GetInput();
  const auto before_pan = world_preview.getView().getCenter();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  play_preview.Update(0.25f);
  play_preview.Draw(world_preview);
  const auto after_pan = world_preview.getView().getCenter();
  Require(after_pan.x - before_pan.x == 240.f, "arrow key pans the world camera");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Equal));
  play_preview.Update(0.25f);
  play_preview.Draw(world_preview);
  Require(world_preview.getView().getCenter().x - after_pan.x == 260.f, "camera speed increases");
  const auto after_acceleration = world_preview.getView().getCenter();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Equal));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Right));
  input.BeginFrame();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Left));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Hyphen));
  play_preview.Update(0.25f);
  play_preview.Draw(world_preview);
  Require(after_acceleration.x - world_preview.getView().getCenter().x == 240.f,
          "camera speed decreases");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Hyphen));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Left));
  input.BeginFrame();

  auto CheckPan = [&](Key key, int frames, bool left)
  {
    input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(key));
    for (int frame = 0; frame < frames; ++frame) play_preview.Update(0.25f);
    input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(key));
    input.BeginFrame();
    world_preview.clear(sf::Color::Transparent);
    play_preview.Draw(world_preview);
    world_preview.display();
    const float camera_x = world_preview.getView().getCenter().x;
    Require(left ? camera_x < 0.f
                 : camera_x > TileGrid::TileToWorld({WorldGenerator::kChunkSize.x, 0}).x,
            "camera passes the starter chunk boundary");
    Require(world_preview.getTexture().copyToImage().getPixel({400, 550}).a == 255,
            "terrain renders beyond the starter chunk");
  };
  CheckPan(Key::Right, 18, false);
  CheckPan(Key::Left, 44, true);

  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Down));
  play_preview.Update(250.f);
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Down));
  input.BeginFrame();
  world_preview.clear(sf::Color::Transparent);
  play_preview.Draw(world_preview);
  world_preview.display();
  constexpr float bottom_center = WorldGenerator::kWorldRows * TileGrid::kTileSize - 300.f;
  Require(world_preview.getView().getCenter().y == bottom_center, "camera stops at the world floor");
  const auto deep_image = world_preview.getTexture().copyToImage();
  Require(deep_image.getPixel({400, 599}).a == 255,
          "deep terrain renders down to the bottom of the view");
  Require(deep_image.getPixel({592, 18}) == sf::Color(144, 164, 190),
          "minimap stays fixed while panning underground");
  Require(deep_image.getPixel({600, 25}) != image.getPixel({600, 25}),
          "minimap terrain updates with camera position");
  Require(deep_image.getPixel({780, 140}) == sf::Color(24, 33, 49),
          "coordinate bar appears under the minimap");
  bool label_changed = false;
  for (unsigned y = 132; y < 150; ++y)
    for (unsigned x = 604; x < 772; ++x)
      label_changed |= image.getPixel({x, y}) != deep_image.getPixel({x, y});
  Require(label_changed, "camera tile coordinates update when the camera moves");

  for (int step = 0; step < 13; ++step)
  {
    input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Equal));
    play_preview.Update(0.f);
    input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Equal));
    input.BeginFrame();
  }
  const float before_fast_pan = world_preview.getView().getCenter().x;
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  play_preview.Update(0.25f);
  play_preview.Draw(world_preview);
  Require(world_preview.getView().getCenter().x - before_fast_pan == 480.f,
          "camera speed caps at 1920 pixels per second");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Right));
  input.BeginFrame();

  const auto initial_view = world_preview.getView();
  play_preview.OnEvent(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, 1.f, {}});
  play_preview.Draw(world_preview);
  Require(world_preview.getView().getSize().x < initial_view.getSize().x &&
              world_preview.getView().getCenter() == initial_view.getCenter(),
          "wheel up zooms in around the camera center");
  play_preview.OnEvent(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, 100.f, {}});
  play_preview.Draw(world_preview);
  Require(world_preview.getView().getSize().x == 320.f, "camera zoom-in limit");
  play_preview.OnEvent(sf::Event::MouseWheelScrolled{sf::Mouse::Wheel::Vertical, -100.f, {}});
  world_preview.clear(sf::Color::Transparent);
  play_preview.Draw(world_preview);
  world_preview.display();
  const auto& zoomed_view = world_preview.getView();
  Require(zoomed_view.getSize() == sf::Vector2f(1280.f, 960.f), "camera zoom-out limit");
  Require(zoomed_view.getCenter().y + zoomed_view.getSize().y / 2.f ==
              WorldGenerator::kWorldRows * TileGrid::kTileSize,
          "zoom out respects the underground boundary");
  Require(world_preview.getTexture().copyToImage().getPixel({400, 599}).a == 255,
          "zoom out loads the enlarged underground view");

  PlayScene drive_preview(game, 42);
  drive_preview.Draw(world_preview);
  const float before_driving = world_preview.getView().getCenter().x;
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::A));
  drive_preview.Update(0.05f);
  drive_preview.Draw(world_preview);
  const float during_driving = world_preview.getView().getCenter().x;
  Require(during_driving < before_driving, "A drives the fortress and the camera follows");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::A));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  input.BeginFrame();
  drive_preview.Update(0.1f);
  drive_preview.Draw(world_preview);
  const float detached = world_preview.getView().getCenter().x;
  Require(detached > before_driving, "arrow keys detach the camera");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Right));
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::F));
  drive_preview.Update(0.f);
  drive_preview.Draw(world_preview);
  Require(world_preview.getView().getCenter().x <= during_driving, "F brings the camera back to the fortress");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::F));
  input.BeginFrame();

  TestScene demo(game);
  constexpr float kStep = 1.f / 120.f;
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Enter));
  for (int frame = 0; frame < 30; ++frame)
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  Require(demo.grounded_, "demo player lands");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Right));
  for (int frame = 0; frame < 130; ++frame)
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  const auto before_jump = demo.player_.getPosition();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Space));
  demo.Update(kStep);
  Require(demo.player_.getPosition().y < before_jump.y, "demo player jumps");
  input.BeginFrame();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Space));
  for (int frame = 0; frame < 200 && demo.player_.getPosition().x < 641.f;
       ++frame)
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  Require(demo.player_.getPosition().x >= 641.f,
          "demo player crosses obstacle");
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Right));
  for (int frame = 0; frame < 90; ++frame)
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  Require(demo.checkpoint_count_ == 1, "demo checkpoint updates HUD");

  demo.Reset();
  for (int frame = 0; frame < 30; ++frame) demo.Update(kStep);
  const auto before_shake = demo.player_.getPosition();
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyPressed>(Key::Q));
  for (int frame = 0; frame < 23; ++frame)
  {
    demo.Update(kStep);
    input.BeginFrame();
  }
  input.HandleEvent(MakeKeyEvent<sf::Event::KeyReleased>(Key::Q));
  Require(std::abs(demo.shake_) > 0.4f, "shake drives the lamp");
  Require(demo.furniture_.getPosition().x > kFurnitureStart.x + 2.f,
          "furniture slides");
  Require(demo.player_.getPosition().x > before_shake.x + 2.f,
          "player staggers");
  for (int frame = 0; frame < 600; ++frame) demo.Update(kStep);
  Require(demo.shake_ == 0.f && demo.furniture_body_.velocity_.x == 0.f,
          "shake ends and furniture settles");
  demo.Reset();
  Require(demo.furniture_.getPosition() == kFurnitureStart,
          "reset restores furniture");

  sf::RenderTexture target({800, 600});
  target.clear();
  demo.Draw(target);
  target.display();
  spdlog::info("Framework and test scene checks passed");
}
}  // namespace game
