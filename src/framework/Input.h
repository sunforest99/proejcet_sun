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
class Input
{
 public:
  using Key = sf::Keyboard::Scancode;

  void Bind(std::string_view action, Key key);
  void BeginFrame();
  void HandleEvent(const sf::Event& event);

  [[nodiscard]] bool Pressed(std::string_view action) const;
  [[nodiscard]] bool Held(std::string_view action) const;
  [[nodiscard]] bool Released(std::string_view action) const;

 private:
  struct Binding
  {
    std::set<Key> keys;
    bool held = false;
    bool pressed = false;
    bool released = false;
  };

  void UpdateBindings();

  std::map<std::string, Binding, std::less<>> bindings_;
  std::set<Key> held_keys_;
};
}  // namespace framework

#endif
