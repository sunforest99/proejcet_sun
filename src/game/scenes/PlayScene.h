#ifndef GAME_PLAY_SCENE_H_
#define GAME_PLAY_SCENE_H_

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/Graphics/Text.hpp>
#include <cstdint>

#include "game/FieldExpedition.h"
#include "game/JourneyProgress.h"
#include "game/JourneyRun.h"
#include <SFML/Audio/Sound.hpp>
#include "game/PatrolRaid.h"
#include "game/input/PlayerInput.h"
#include "game/ui/PlayerUI.h"
#include "framework/Camera.h"
#include "framework/Scene.h"
#include "game/world/Fortress/Fortress.h"
#include "game/world/Fortress/FortressAnimation.h"
#include "game/world/WorldMap.h"

namespace sf
{
class Font;                                 // SFML 폰트 타입의 이름만 미리 알린다.
}

namespace framework
{
class Game;                                 // 창, 입력, 리소스, 씬 교체의 수명을 관리한다.
}

namespace game
{
class PlayScene final : public framework::Scene  // 성채와 월드를 소유하고 플레이 입력, 카메라, 화면 표시를 연결하는 메인 씬이다.
{
 public:
  PlayScene(framework::Game& game, std::uint32_t seed,  // 시드로 월드와 시작 성채를 구성하고 조작 키와 화면을 준비한다.
            sf::Vector2f view_size = {1344.f, 768.f});  // 카메라가 보는 영역 크기.

  void OnEvent(const sf::Event& event) override;  // 키·마우스 입력 처리.
  void Update(float delta_seconds) override;  // 이번 프레임의 상태 갱신.
  void Draw(sf::RenderTarget& target) const override;  // 지형, 성채, 화면 안내를 순서대로 그린다.

 private:
  friend class JourneySave;
  friend class TestScene;
  friend class PlayerInput;
  friend class PlayerUI;

  void UpdateJourney(int previous_day, Fortress::State previous_mode, PatrolRaid::Phase previous_raid);
  void LogJourneyEvent(std::string_view event, const Json::Value& details = {});
  void SetCameraCenter(sf::Vector2f center);  // 뷰 중심과 주변 청크 갱신.
  void FollowFortress();                    // 카메라를 성채에 맞춰 이동.
  [[nodiscard]] std::optional<sf::Vector2i> BuildCell(sf::Vector2i pixel) const;  // 창에서 클릭한 위치를 성채의 타일 좌표로 변환.

  framework::Game& game_;                   // 입력 처리에서 메뉴 전환을 요청하고 프레임 갱신에서 프레임 입력을 받는다.
  sf::Vector2f view_size_;                  // view_size_는 UI와 카메라의 기준 화면 크기다.
                                            // 클릭 좌표 변환의 UI 좌표 변환, 카메라 이동의 표시 범위 계산, 화면 그리기의 UI 렌더링에 쓰인다.
  framework::Camera camera_;                // 카메라 이동과 휠 입력이 상태를 바꾸고 화면 그리기에서 월드 그리기에 적용한다.
  PlayerInput player_input_;
  bool fractional_zoom_for_tests_ = false;  // 생성자가 테스트용 화면 크기로 결정한다. 휠 배율과 화면 매핑 방식 선택에 사용한다.
  sf::Vector2f camera_center_{};            // 카메라 중심은 월드 픽셀, 이동 속도는 픽셀/초, 확대율은 1을 기준으로 한 배율이다.
  float camera_speed_ = 960.f;              // 프레임 갱신에서 확대와 별개로 관리하며 방향키의 이동량을 계산한다.
  float camera_zoom_ = 1.f;                 // 휠 이벤트에서 갱신하며 클릭 좌표 변환의 역변환과 카메라 이동의 뷰 크기에 쓰인다.
  WorldMap world_;                          // 프레임 갱신에서 이동과 채집에 넘긴다. 카메라 이동에서 청크를 갱신하며 화면 그리기에서 지형을 그린다.
  FortressAnimation fortress_animation_;                // 프레임 갱신이 재생 시간을 갱신하고 화면 그리기와 성장 화면 그리기가 성채를 그릴 때 넘긴다.
  const sf::Texture& terrain_atlas_;        // 화면 그리기가 화면 그리기에 넘기는 타일 텍스처다.
  Fortress fortress_;                       // 입력 처리가 건설과 운영 명령을 전달하고 프레임 갱신이 이동과 운영을 진행한다. 화면 그리기는 최종 자세를 사용한다.

  struct LegReport
  {
    int number;
    float net_income;
    float fuel;
    float food;
    float water;
  };
  FieldExpedition expedition_;
  JourneyProgress journey_;
  PatrolRaid patrol_raid_;
  JourneyRun journey_run_;
  std::uint32_t seed_;
  std::optional<sf::Sound> raid_alert_;
  int starting_hull_ = 0;
  int leg_start_hull_hits_ = 0;
  int leg_start_module_damage_ = 0;
  int insolvent_days_ = 0;
  int stranded_days_ = 0;
  int unrest_days_ = 0;
  float leg_net_ = 0.f;
  std::optional<LegReport> last_leg_;
  PlayerUI player_ui_;

  bool follow_fortress_ = true;             // 수동 카메라 이동 시 자동 추적을 끄고 추적 입력으로 다시 켠다.
                                            // 프레임 갱신이 수동 이동 또는 추적 입력으로 갱신하며 성채 이동 후 카메라 추적 여부에 사용한다.
};
}  // namespace game

#endif
