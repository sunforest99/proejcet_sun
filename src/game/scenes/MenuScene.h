#ifndef GAME_MENU_SCENE_H_
#define GAME_MENU_SCENE_H_

#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/Text.hpp>

#include "framework/Scene.h"

namespace framework
{
class Game;                                 // 창, 입력, 리소스, 씬 교체의 수명을 관리한다.
}

namespace game
{
class MenuScene final : public framework::Scene  // 시작 화면의 입력과 표시를 맡고 Game에 씬 전환을 요청한다.
{
 public:
  explicit MenuScene(framework::Game& game);  // 메뉴 표시를 초기화한다.

  void OnEvent(const sf::Event& event) override;  // 전달받은 창 이벤트에 해당하는 조작 처리.
  void Update(float) override {}            // 이번 프레임의 상태 갱신.
  void Draw(sf::RenderTarget& target) const override;  // 메뉴에 시작 표시를 그린다.

 private:
  framework::Game& game_;                   // game_은 씬을 소유한 Game에 대한 참조이고 start_marker_는 시작 화면에 그리는 사각형이다.
                                            // 입력 처리가 플레이 씬 전환을 요청할 때 사용한다.
  sf::Text controls_;
  sf::RectangleShape start_marker_{{180.f, 50.f}};  // 생성자에서 표시 속성을 정하고 화면 그리기에 전달한다.
};
}  // namespace game

#endif
