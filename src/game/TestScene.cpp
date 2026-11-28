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

#include "MenuScene.h"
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
  TestScene demo(game);
  auto& input = game.GetInput();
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
