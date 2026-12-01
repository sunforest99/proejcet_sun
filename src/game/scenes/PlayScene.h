#ifndef GAME_PLAY_SCENE_H_
#define GAME_PLAY_SCENE_H_

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderWindow.hpp>
#include <SFML/Graphics/Text.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <cstdint>
#include <memory>
#include <string_view>

#include "framework/Camera.h"
#include "framework/Scene.h"
#include "game/world/Fortress/Fortress.h"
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
  void SetCameraCenter(sf::Vector2f center);  // 뷰 중심과 주변 청크 갱신.
  void FollowFortress();                    // 카메라를 성채에 맞춰 이동.
  void UpdateDriveHud();                    // 화면 아래의 주행·건설 안내 갱신.
  void UpdateOperationsHud();               // 운영 패널의 시간·자원·정산 표시 갱신.
  [[nodiscard]] sf::FloatRect OperationsPanelBounds() const;  // 운영 HUD 글자와 여백을 포함한 영역 계산.
  void DrawGrowth(sf::RenderTarget& target) const;  // 성채 성장 예시의 목록 또는 상세 화면 표시.
  [[nodiscard]] std::optional<sf::Vector2i> BuildCell(sf::Vector2i pixel) const;  // 창에서 클릭한 위치를 성채의 타일 좌표로 변환.

  framework::Game& game_;                   // 입력 처리에서 메뉴 전환을 요청하고 프레임 갱신에서 프레임 입력을 받는다.
  sf::Vector2f view_size_;                  // view_size_는 UI와 카메라의 기준 화면 크기다.
                                            // 클릭 좌표 변환의 UI 좌표 변환, 카메라 이동의 표시 범위 계산, 화면 그리기의 UI 렌더링에 쓰인다.
  framework::Camera camera_;                // 카메라 이동과 휠 입력이 상태를 바꾸고 화면 그리기에서 월드 그리기에 적용한다.
  std::size_t selected_module_ = 0;         // 건설 모드에서 선택한 모듈의 카탈로그 인덱스다.
                                            // 입력 처리의 Tab 입력으로 변경한다. 설치 클릭, 하단 안내 갱신, 화면 그리기의 건설 미리보기가 읽는다.
  bool building_ = false;                   // building_은 건설 입력을 허용한다. editing_hull_과 placing_platform_은 클릭으로 편집할 대상을 고른다.
                                            // 입력 처리가 B로 전환하며 프레임 갱신의 건설 위치 계산과 화면 그리기의 미리보기 표시를 제어한다.
  bool showing_operations_ = false;         // 입력 처리가 O로 전환한다. 화면 그리기는 패널 표시를 결정하고 클릭 좌표 변환은 패널 위 클릭을 거른다.
  bool editing_hull_ = false;               // 입력 처리의 H 입력으로 변경하며 클릭과 미리보기에서 선체 편집 규칙을 선택한다.
  bool placing_platform_ = false;           // 입력 처리의 N 입력으로 변경하며 두 끝점을 받는 클릭 처리와 미리보기를 선택한다.
  std::optional<sf::Vector2i> platform_start_;  // 발판의 첫 클릭 좌표를 성채 로컬 타일 단위로 기억한다.
                                                // 첫 클릭에서 저장한다. 두 번째 클릭의 발판을 설치하고 고철 차감과 화면 그리기의 범위 미리보기가 읽는다.
  bool showing_growth_ = false;             // 성장 화면의 표시 여부, 상세 보기 여부, 선택한 예시 인덱스다.
                                            // 입력 처리가 V로 전환한다. 프레임 갱신은 플레이 갱신을 건너뛰고 화면 그리기는 성장 화면을 그린다.
  bool growth_detail_ = false;              // 성장 화면에서 Enter로 바뀌며 성장 화면 그리기가 전체 보기와 상세 보기를 선택한다.
  std::size_t growth_index_ = 0;            // 성장 화면에서 방향키로 바뀌며 성장 화면 그리기가 표시할 예시를 고른다.
  std::optional<sf::Vector2i> pointer_pixel_;  // pointer_pixel_은 창 픽셀, build_cell_은 변환된 성채 로컬 타일이다.
                                               // 포인터가 화면을 벗어나거나 UI에 가려지면 대응하는 값이 비어 있을 수 있다.
                                               // 입력 처리가 마우스 이벤트에서 갱신하며 프레임 갱신이 건설 미리보기 좌표를 얻을 때 읽는다.
  std::optional<sf::Vector2i> build_cell_;  // 입력 처리와 프레임 갱신이 계산하며 클릭 작업, HUD 안내, 화면 그리기의 미리보기에 사용한다.
  std::string_view build_message_;          // 건설 시도 결과를 HUD에 보여 주기 위해 보관한다.
                                            // 건설 클릭에서 결과를 기록하고 하단 안내 갱신에서 현재 안내로 사용한다.
  bool fractional_zoom_for_tests_ = false;  // 생성자가 테스트용 화면 크기로 결정한다. 휠 배율과 화면 매핑 방식 선택에 사용한다.
  sf::Vector2f camera_center_{};            // 카메라 중심은 월드 픽셀, 이동 속도는 픽셀/초, 확대율은 1을 기준으로 한 배율이다.
                                            // 카메라 이동이 기록하고 클릭 좌표 변환과 수동 카메라 이동의 기준점으로 쓴다.
  float camera_speed_ = 960.f;              // 프레임 갱신에서 확대와 별개로 관리하며 방향키의 이동량을 계산한다.
  float camera_zoom_ = 1.f;                 // 휠 이벤트에서 갱신하며 클릭 좌표 변환의 역변환과 카메라 이동의 뷰 크기에 쓰인다.
  WorldMap world_;                          // 프레임 갱신에서 이동과 채집에 넘긴다. 카메라 이동에서 청크를 갱신하며 화면 그리기에서 지형을 그린다.
  const sf::Font& minimap_font_;            // 미니맵 폰트는 리소스 캐시에서 빌린다. HUD 폰트는 한국어 폰트를 열 수 있으면 korean_font_를 참조한다.
                                            // 미니맵과 성장 화면 그리기의 글자를 그릴 때 사용한다. 한국어 폰트를 열지 못했을 때 HUD에도 쓴다.
  std::optional<sf::Font> korean_font_;     // 생성자가 선택적으로 보관한다. 값이 있으면 hud_font_가 이 객체를 참조한다.
  const sf::Font& hud_font_;                // HUD와 디버그 창의 텍스트에 사용한다. 클릭 좌표 변환은 글자 줄 높이로 클릭 차단 범위를 계산한다.
  bool korean_hud_ = false;                 // 하단 안내 갱신과 운영 패널 갱신이 안내문 언어를 선택할 때 읽는다.
  FortressArt fortress_art_;                // 프레임 갱신이 재생 시간을 갱신하고 화면 그리기와 성장 화면 그리기가 성채를 그릴 때 넘긴다.
  const sf::Texture& terrain_atlas_;        // 화면 그리기가 화면 그리기에 넘기는 타일 텍스처다.
  Fortress fortress_;                       // 입력 처리가 건설과 운영 명령을 전달하고 프레임 갱신이 이동과 운영을 진행한다. 화면 그리기는 최종 자세를 사용한다.
  sf::Text drive_hud_;                      // 하단 안내 갱신이 주행·건설 안내를 만들고 화면 그리기가 화면 아래에 그린다.
  sf::Text operations_hud_;                 // 운영 패널 갱신이 내용을 갱신하며 화면 그리기와 운영 HUD 글자와 여백을 포함한 영역 계산이 읽는다.

  bool follow_fortress_ = true;             // 수동 카메라 이동 시 자동 추적을 끄고 추적 입력으로 다시 켠다.
                                            // 프레임 갱신이 수동 이동 또는 추적 입력으로 갱신하며 성채 이동 후 카메라 추적 여부에 사용한다.
};
}  // namespace game

#endif
