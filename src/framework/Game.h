#ifndef GAME_H_
#define GAME_H_

#include <SFML/Graphics/RenderWindow.hpp>

#include <memory>

namespace framework
{
class Scene;

class Game
{
 public:
  Game();
  ~Game();

  void Run(std::unique_ptr<Scene> initial_scene);
  void ChangeScene(std::unique_ptr<Scene> next_scene);

 private:
  sf::RenderWindow window_;
  std::unique_ptr<Scene> scene_;
  std::unique_ptr<Scene> next_scene_;
};
}  // namespace framework

#endif
