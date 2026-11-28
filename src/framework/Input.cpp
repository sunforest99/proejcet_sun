#include "Input.h"

#include <spdlog/spdlog.h>

#include <algorithm>

namespace framework
{
void Input::Bind(std::string_view action, Key key)
{
  auto& binding = bindings_[std::string(action)];
  binding.keys.insert(key);
  binding.held = binding.held || held_keys_.count(key) != 0;
}

void Input::BeginFrame()
{
  for (auto& entry : bindings_)
  {
    entry.second.pressed = false;
    entry.second.released = false;
  }
}

void Input::HandleEvent(const sf::Event& event)
{
  if (const auto* key = event.getIf<sf::Event::KeyPressed>())
  {
    if (held_keys_.insert(key->scancode).second)
      UpdateBindings();
  }
  else if (const auto* key = event.getIf<sf::Event::KeyReleased>())
  {
    if (held_keys_.erase(key->scancode))
      UpdateBindings();
  }
  else if (event.is<sf::Event::FocusLost>())
  {
    held_keys_.clear();
    UpdateBindings();
  }
}

void Input::UpdateBindings()
{
  for (auto& entry : bindings_)
  {
    auto& binding = entry.second;
    const bool held = std::any_of(binding.keys.begin(), binding.keys.end(),
                                 [this](Key key) { return held_keys_.count(key) != 0; });
    const bool pressed = !binding.held && held;
    if (pressed)
      spdlog::debug("Input action pressed: {}", entry.first);
    binding.pressed |= pressed;
    binding.released |= binding.held && !held;
    binding.held = held;
  }
}

bool Input::Pressed(std::string_view action) const
{
  const auto found = bindings_.find(action);
  return found != bindings_.end() && found->second.pressed;
}

bool Input::Held(std::string_view action) const
{
  const auto found = bindings_.find(action);
  return found != bindings_.end() && found->second.held;
}

bool Input::Released(std::string_view action) const
{
  const auto found = bindings_.find(action);
  return found != bindings_.end() && found->second.released;
}
}  // namespace framework
