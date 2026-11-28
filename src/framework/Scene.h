#ifndef SCENE_H_
#define SCENE_H_

namespace sf
{
class Event;
class RenderTarget;
}  // namespace sf

namespace framework
{
class Scene
{
 public:
  virtual ~Scene() = default;

  virtual void OnEvent(const sf::Event&) {}
  virtual void Update(float deltaSeconds) = 0;
  virtual void Draw(sf::RenderTarget& target) const = 0;
};
}  // namespace framework

#endif
