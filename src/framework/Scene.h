#ifndef SCENE_H_
#define SCENE_H_

namespace sf
{
class RenderTarget;
}

namespace framework
{
class Scene
{
 public:
  virtual ~Scene() = default;

  virtual void update(float deltaSeconds) = 0;
  virtual void draw(sf::RenderTarget& target) const = 0;
};
}  // namespace framework

#endif
