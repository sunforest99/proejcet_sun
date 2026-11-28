#ifndef GAME_H_
#define GAME_H_

#include <SFML/Graphics/RenderWindow.hpp>

#include <filesystem>
#include <memory>

#include "Input.h"
#include "Resources.h"

namespace framework
{
class Scene;

class Game
{
 public:
  explicit Game(std::filesystem::path asset_root = {});
  ~Game();

  void Run(std::unique_ptr<Scene> initial_scene);
  void ChangeScene(std::unique_ptr<Scene> next_scene);

  [[nodiscard]] Input& GetInput() { return input_; }
  [[nodiscard]] Resources& GetResources() { return resources_; }
  [[nodiscard]] const sf::RenderWindow& Window() const { return window_; }

 private:
  sf::RenderWindow window_;
  Input input_;
  Resources resources_;
  std::unique_ptr<Scene> scene_;
  std::unique_ptr<Scene> next_scene_;
};
}  // namespace framework

#endif
