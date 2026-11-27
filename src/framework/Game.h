#ifndef GAME_H_
#define GAME_H_

#include <SFML/Graphics/RenderWindow.hpp>

namespace framework
{
class Scene;

class Game
{
 public:
  Game();
  void run(Scene& scene);

 private:
  sf::RenderWindow window_;
};
}  // namespace framework

#endif
