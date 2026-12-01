/*=====================================================================
 * Input | 물리 키를 게임 행동에 연결한다.
 * Bind("jump", Key::Space)로 등록하고 Pressed()는 첫 눌림, Held()는 유지,
 * Released()는 연결된 키를 모두 뗀 순간을 읽는다. Game이 프레임마다 입력을
 * 갱신한다.
 *==================================================================== */

#ifndef FRAMEWORK_INPUT_H_
#define FRAMEWORK_INPUT_H_

#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace framework
{
class Input                                 // 물리 키를 게임 행동에 연결하고 프레임별 전환을 기록한다.
{
 public:
  using Key = sf::Keyboard::Scancode;       // 키 배열과 독립적으로 물리 키 위치를 나타내는 SFML 타입이다.

  void Bind(std::string_view action, Key key);  // 행동에 물리 키 연결.
  void BeginFrame();                        // 지난 프레임의 키 전환 상태 초기화.
  void HandleEvent(const sf::Event& event);  // 창 이벤트를 입력 상태에 반영.

  [[nodiscard]] bool Pressed(std::string_view action) const;  // 이번 프레임에 행동 키를 눌렀는지 조회.
  [[nodiscard]] bool Held(std::string_view action) const;  // 행동 키가 눌린 상태인지 조회.
  [[nodiscard]] bool Released(std::string_view action) const;  // 이번 프레임에 행동 키를 뗐는지 조회.

 private:
  struct Binding                            // 행동 하나의 연결 키와 눌림·유지·해제 상태다.
  {
    std::set<Key> keys;                     // 키 목록.
    bool held = false;                      // 눌린 키 상태.
    bool pressed = false;                   // 이번 프레임에 누른 상태.
    bool released = false;                  // 이번 프레임에 뗀 상태.
  };

  void UpdateBindings();                    // 눌린 키를 행동별로 다시 집계.

  std::map<std::string, Binding, std::less<>> bindings_;  // 행동과 키 연결 목록.
  std::set<Key> held_keys_;                 // 눌린 키 상태 키 목록.
};
}  // namespace framework

#endif
