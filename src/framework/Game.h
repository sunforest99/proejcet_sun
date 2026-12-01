/*=====================================================================
 * Game | 창과 메인 루프를 관리하고 현재 씬 하나를 소유한다.
 * Run()에 첫 씬을 넘긴다. 이후 ChangeScene()은 교체를 예약하고,
 * 현재 씬의 Update()가 끝난 뒤 적용한다. 입력과 리소스는 GetInput()과
 * GetResources()로 접근하며 씬을 바꿔도 유지된다.
 *==================================================================== */

#ifndef GAME_H_
#define GAME_H_

#include <SFML/Graphics/RenderWindow.hpp>
#include <filesystem>
#include <memory>

#include "Input.h"
#include "Resources.h"

namespace framework
{
class Scene;                                // 메뉴와 플레이 화면이 구현할 이벤트·갱신·그리기 인터페이스다.

class Game                                  // 창, 입력, 리소스, 씬 교체의 수명을 관리한다.
{
 public:
  explicit Game(std::filesystem::path asset_root = {}, sf::Vector2u window_size = {800, 600});  // 창을 열고 자산 경로를 설정한다.
  ~Game();                                  // 객체가 종료될 때 소유한 상태와 리소스를 정리한다.

  void Run(std::unique_ptr<Scene> initial_scene);  // 게임 창의 이벤트·갱신·렌더링 루프 실행.
  void ChangeScene(std::unique_ptr<Scene> next_scene);  // 현재 프레임이 끝난 뒤 화면을 교체하도록 예약.
  void Close();                             // 씬과 리소스 정리 후 게임 창 종료.

  [[nodiscard]] Input& GetInput() { return input_; }  // 게임의 현재 입력 상태에 접근.
  [[nodiscard]] Resources& GetResources() { return resources_; }  // 게임이 소유한 리소스 캐시에 접근.
  [[nodiscard]] const sf::RenderWindow& Window() const { return window_; }  // 입력 변환과 렌더링에 쓰는 게임 창 조회.

 private:
  sf::RenderWindow window_;                 // 게임 창.
  Input input_;                             // 조작 입력.
  Resources resources_;                     // 텍스처·폰트·효과음 캐시.
  std::unique_ptr<Scene> scene_;            // 현재 씬.
  std::unique_ptr<Scene> next_scene_;       // 교체할 씬.
};
}  // namespace framework

#endif
