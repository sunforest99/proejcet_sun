/*=====================================================================
 * Scene | 메뉴, 플레이 같은 화면이 구현하는 인터페이스.
 * OnEvent()는 필요한 씬만 구현한다. Update()에서 초 단위 경과 시간으로
 * 상태를 갱신하고, Draw()에서 전달받은 렌더 대상에 화면을 그린다.
 *==================================================================== */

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
