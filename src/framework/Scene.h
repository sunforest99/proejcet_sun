/*=====================================================================
 * Scene | 메뉴, 플레이 같은 화면이 구현하는 인터페이스.
 * OnEvent()는 필요한 씬만 구현한다. Update()에서 초 단위 경과 시간으로
 * 상태를 갱신하고, Draw()에서 전달받은 렌더 대상에 화면을 그린다.
 *==================================================================== */

#ifndef SCENE_H_
#define SCENE_H_

namespace sf
{
class Event;                                // SFML이 전달하는 창 이벤트 타입의 이름만 미리 알린다.
class RenderTarget;                         // 창이나 렌더 텍스처에 그리기 위한 SFML 렌더 대상 타입이다.
}  // namespace sf

namespace framework
{
class Scene                                 // 메뉴와 플레이 화면이 구현할 이벤트·갱신·그리기 인터페이스다.
{
 public:
  virtual ~Scene() = default;               // 객체가 종료될 때 소유한 상태와 리소스를 정리한다.

  virtual void OnEvent(const sf::Event&) {}  // 전달받은 창 이벤트에 해당하는 조작 처리.
  virtual void Update(float deltaSeconds) = 0;  // 이번 프레임의 상태 갱신.
  virtual void Draw(sf::RenderTarget& target) const = 0;  // 현재 상태를 화면에 그리기.
};
}  // namespace framework

#endif
