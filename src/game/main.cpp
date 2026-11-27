#include "framework/Camera.h"
#include "framework/Game.h"
#include "framework/Scene.h"

namespace 
{
class PlayScene final : public framework::Scene
{
 public:
  PlayScene()
  {
    sun_.setFillColor(sf::Color(255, 195, 74));
    sun_.setPosition({325.f, 225.f});
  }

  void update(float) override {}

  void draw(sf::RenderTarget& target) const override
  {
    camera_.apply(target);
    target.draw(sun_);
  }

 private:
  framework::Camera camera_{sf::FloatRect({0.f, 0.f}, {800.f, 600.f})};
  sf::CircleShape sun_{75.f, 64};
};
}  // namespace

int main()
{
  framework::Game game;
  PlayScene scene;
  game.run(scene);
}
