#include "Input.h"

#include <spdlog/spdlog.h>

#include <algorithm>

namespace framework
{
void Input::Bind(std::string_view action, Key key)  // 행동에 물리 키 연결.
{
  auto& binding = bindings_[std::string(action)];  // 행동과 키 연결.
  binding.keys.insert(key);
  binding.held = binding.held || held_keys_.count(key) != 0;
}

void Input::BeginFrame()                    // 지난 프레임의 키 전환 상태 초기화.
{
  for (auto& entry : bindings_)             // 항목.
  {
    entry.second.pressed = false;
    entry.second.released = false;
  }
}

void Input::HandleEvent(const sf::Event& event)  // 창 이벤트를 입력 상태에 반영.
{
  if (const auto* key = event.getIf<sf::Event::KeyPressed>())  // 키.
  {
    if (held_keys_.insert(key->scancode).second) UpdateBindings();
  }
  else if (const auto* key = event.getIf<sf::Event::KeyReleased>())  // 키.
  {
    if (held_keys_.erase(key->scancode)) UpdateBindings();
  }
  else if (event.is<sf::Event::FocusLost>())
  {
    held_keys_.clear();
    UpdateBindings();
  }
}

void Input::UpdateBindings()                // 눌린 키를 행동별로 다시 집계.
{
  for (auto& entry : bindings_)             // 항목이며 다음 처리 조건을 판단할 때 읽는다.
  {
    auto& binding = entry.second;           // 행동과 키 연결.
    const bool held =                       // 이 행동에 연결된 키 중 눌린 키가 하나라도 있는지 여부.
        std::any_of(binding.keys.begin(), binding.keys.end(),
                    [this](Key key) { return held_keys_.count(key) != 0; });  // 키.
    const bool pressed = !binding.held && held;  // 직전 상태가 해제이고 현재 상태가 눌림인지 여부.
    if (pressed) spdlog::debug("Input action pressed: {}", entry.first);
    binding.pressed |= pressed;
    binding.released |= binding.held && !held;
    binding.held = held;
  }
}

bool Input::Pressed(std::string_view action) const  // 이번 프레임에 행동 키를 눌렀는지 조회.
{
  const auto found = bindings_.find(action);  // 검색 결과이며 호출 결과를 만드는 데 쓴다.
  return found != bindings_.end() && found->second.pressed;
}

bool Input::Held(std::string_view action) const  // 행동 키가 눌린 상태인지 조회.
{
  const auto found = bindings_.find(action);  // 검색 결과이며 호출 결과를 만드는 데 쓴다.
  return found != bindings_.end() && found->second.held;
}

bool Input::Released(std::string_view action) const  // 이번 프레임에 행동 키를 뗐는지 조회.
{
  const auto found = bindings_.find(action);  // 검색 결과이며 호출 결과를 만드는 데 쓴다.
  return found != bindings_.end() && found->second.released;
}
}  // namespace framework
