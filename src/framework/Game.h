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
class Scene;

class Game
{
 public:
  explicit Game(std::filesystem::path asset_root = {}, sf::Vector2u window_size = {800, 600});
  ~Game();

  void Run(std::unique_ptr<Scene> initial_scene);
  void ChangeScene(std::unique_ptr<Scene> next_scene);
  void Close();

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
