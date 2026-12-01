#ifndef GAME_TEST_SCENE_H_
#define GAME_TEST_SCENE_H_

#include <SFML/Audio/Sound.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/Text.hpp>
#include <cstddef>
#include <vector>

#include "framework/Button.h"
#include "framework/Camera.h"
#include "framework/Collider.h"
#include "framework/Physics.h"
#include "framework/Scene.h"
#include "framework/Sprite.h"
#include "framework/SpriteAnimation.h"
#include "framework/TileMap.h"
#include "framework/TriggerTracker.h"

namespace framework
{
class Game;                                 // 창, 입력, 리소스, 씬 교체의 수명을 관리한다.
}

namespace game
{
class TestScene final : public framework::Scene  // 물리, 입력, 트리거, 효과음을 확인하는 데모 씬과 자동 검사 진입점을 제공한다.
{
 public:
  explicit TestScene(framework::Game& game);  // 데모 맵, 플레이어, 버튼, 체크포인트를 준비한다.

  void OnEvent(const sf::Event& event) override;  // 전달받은 창 이벤트에 해당하는 조작 처리.
  void Update(float delta_seconds) override;  // 이번 프레임의 상태 갱신.
  void Draw(sf::RenderTarget& target) const override;  // 데모 월드와 현재 시작 버튼 또는 체크포인트 안내를 그린다.
  static void RunChecks(framework::Game& game);  // 게임의 내장 동작 검사 실행.

 private:
  void Reset();                             // 테스트 씬의 위치·물리·체크포인트 초기화.
  void UpdateShake(float step);             // 남은 시간에 따라 흔들림과 가구 이동 갱신.
  void DrawShakeObjects(sf::RenderTarget& target) const;  // 흔들리는 가구와 램프 그리기.
  void SetCheckpointCount(std::size_t count);  // 도달한 체크포인트 수와 상태 문구 갱신.

  framework::Game& game_;                   // 생성자가 리소스에 접근하고 입력 처리와 프레임 갱신이 입력과 씬 전환에 사용한다.
  framework::TileMap map_;                  // 테스트 씬의 위치·물리·체크포인트 초기화에서 시작점을 읽으며 프레임 갱신과 남은 시간에 따라 흔들림과 가구 이동 갱신이 벽 충돌 목록을 사용한다.
  framework::Camera camera_;                // 화면 그리기에서 UI를 그리기 전 월드 뷰를 적용한다.
  framework::Sprite player_;                // player_는 플레이어의 화면 위치와 스프라이트를 보관하고 body_는 이동 속도와 가속도를 보관한다.
                                            // 프레임 갱신에서 벽에 막힌 만큼 이동을 제한하고 접촉 결과 반환이 이동시키고 TriggerTracker가 체크포인트와의 겹침을 검사한다.
  framework::SpriteAnimation flap_;         // 프레임 갱신이 재생 시간을 진행하고 현재 프레임을 player_에 적용한다.
  framework::Physics body_;                 // 프레임 갱신이 걷기와 점프 속도를 설정한 뒤 벽에 막힌 만큼 이동을 제한하고 접촉 결과 반환에 넘긴다.
  framework::Collider player_collider_{{{5.f, 0.f}, {22.f, 24.f}}};  // 프레임 갱신에서 벽 충돌과 체크포인트 겹침을 검사할 때 공유한다.
  framework::Collider checkpoint_collider_{{{0.f, 0.f}, {20.f, 30.f}},  // 프레임 갱신의 이번 물리 갱신의 트리거 겹침 기록 호출에서 각 체크포인트를 트리거로 검사한다.
                                           framework::Collider::Mode::Trigger};
  framework::TriggerTracker triggers_;      // 체크포인트와 플레이어가 처음 겹친 프레임을 감지한다.
                                            // 프레임 갱신이 겹침을 수집하고 진입 이벤트를 처리한다. 테스트 씬의 위치·물리·체크포인트 초기화에서 초기화한다.
  std::vector<sf::RectangleShape> checkpoints_;  // 프레임 갱신은 이 도형의 변환으로 트리거를 검사하고 화면 그리기는 도달 여부에 따른 색상을 그린다.
  sf::RectangleShape furniture_{{52.f, 30.f}};  // 남은 시간에 따라 흔들림과 가구 이동 갱신이 충돌을 적용해 위치를 바꾸고 흔들리는 가구와 램프 그리기가 그린다.
  framework::Physics furniture_body_;       // 남은 시간에 따라 흔들림과 가구 이동 갱신에서 흔들림과 마찰에 따른 가속도를 계산한 뒤 충돌 이동에 넘긴다.
  framework::Collider furniture_collider_{{{0.f, 0.f}, {52.f, 30.f}}};  // 남은 시간에 따라 흔들림과 가구 이동 갱신에서 가구와 맵 벽의 충돌을 검사하는 영역이다.
  sf::RectangleShape lamp_cord_{{4.f, 70.f}};  // 흔들리는 가구와 램프 그리기에서 램프 갓과 같은 회전 변환으로 그린다.
  sf::RectangleShape lamp_shade_{{44.f, 15.f}};  // 흔들리는 가구와 램프 그리기에서 줄과 함께 흔들리는 램프 외형을 그린다.
  float shake_remaining_ = 0.f;             // 남은 흔들림 시간(초)과 현재 흔들림 값을 따로 보관한다. 현재 값은 램프와 이동 반응에 쓴다.
                                            // 프레임 갱신에서 흔들림 키로 설정하며 남은 시간에 따라 흔들림과 가구 이동 갱신에서 시간과 강도를 계산한다.
  float shake_ = 0.f;                       // 남은 시간에 따라 흔들림과 가구 이동 갱신이 갱신하며 플레이어 이동, 가구 가속도, 램프 회전에 사용한다.
  sf::Sound checkpoint_sound_;              // 프레임 갱신에서 처음 도달한 체크포인트를 처리할 때 재생한다.
  sf::Text status_;                         // 도달한 체크포인트 수와 상태 문구 갱신에서 안내 문자열을 갱신하고 화면 그리기에서 표시한다.
  framework::Button start_;                 // 입력 처리에서 시작 버튼 클릭을 검사하고 화면 그리기에서 시작 전 버튼을 표시한다.
  std::size_t checkpoint_count_ = 0;        // 프레임 갱신에서 새 체크포인트에 도달할 때 늘리고 도달한 체크포인트 수와 상태 문구 갱신에서 HUD에 반영한다.
  bool started_ = false;                    // 입력 처리나 프레임 갱신의 시작 입력이 설정하며 물리 및 플레이 화면 활성화 여부를 정한다.
  bool grounded_ = false;                   // 프레임 갱신이 충돌 결과에서 저장하고 다음 갱신의 점프와 지상 흔들림을 제한한다.
};
}  // namespace game

#endif
