#ifndef FORTRESSMOVE_H_
#define FORTRESSMOVE_H_

#include <SFML/Graphics/Transform.hpp>
#include <array>
#include <optional>
#include <string_view>

#include "framework/Transform.h"

namespace sf { class RenderTarget; }

namespace game
{
enum class State  // 성채의 이동·정박 전개·정박·수납 단계를 나타낸다.
{
  Travel,     // 정박 지지대를 수납한 주행 상태.
  Anchoring,  // 정지한 뒤 지지대를 펴는 단계.
  Anchored,   // 지지대를 모두 펴서 고정한 상태.
  Retracting  // 이동 전에 지지대를 수납하는 단계.
};
enum class FuelMode  // 운행 중 연료를 소비할지 고정할지 구분한다.
{
  Consume,  // 이동 거리와 발전에 따라 연료를 소비하는 모드.
  Fixed     // 연료를 고정하는 디버그 모드.
};

enum class Drive  // 성채의 기본·보행·바퀴 구동을 구분한다.
{
  Default,    // 기본 선체 이동 방식.
  Quadruped,  // 네 다리로 이동하는 방식.
  Wheels      // 차축과 바퀴로 이동하는 방식.
};

class Fortress;
class WorldMap;

class FortressMove
{
 public:
  FortressMove(FuelMode fuel_mode, Drive drive) : fuel_mode_(fuel_mode), drive_(drive) {}

 private:
  friend class JourneySave;
  FuelMode fuel_mode_;
  Drive drive_;  // 성채의 구동 방식 전환이 변경하고 프레임 갱신과 화면 그리기가
  // 이동 계산과 다리 표시 여부를 선택한다.

  State state_ = State::Travel;  // 정박 지지대 전개 또는 수납 시작과 프레임
  // 갱신이 전이시키고 완전히 정박했는지 확인과
  // 이동·건설 규칙이 읽는다.
  float anchor_progress_ =
      0.f;  // 정박 지지대가 펼쳐진 비율이다. 0은 수납, 1은 완전 전개다.
  // 프레임 갱신이 정박·수납 진행도를 기록하고 화면 그리기가 지지대
  // 높이를 정한다.
  float drive_condition_ =
      1.f;  // 구동부 상태를 0부터 1 범위로 설정이 설정하고 프레임 갱신에서 주행
  // 가능 여부와 목표 속도를 정한다.

 public:
  FuelMode GetFuelMode() const { return fuel_mode_; }

  // 진행은 고정 연료를 유지한다.
  [[nodiscard]] State Mode() const
  {
    return state_;
  }  // 현재 운행 또는 정박 상태 조회.
  [[nodiscard]] bool CanRepair() const
  {
    return state_ == State::Anchored;
  }  // 완전히 정박했는지 확인.
  [[nodiscard]] Drive DriveMode() const
  {
    return drive_;
  }  // 현재 성채 구동 방식 조회.

  void ToggleAnchor(bool building);  // 정박 지지대 전개 또는 수납 시작.

  void ToggleDrive(const Fortress& fortress);
  void SetDriveCondition(float condition);
  void Update(Fortress& fortress, const WorldMap& world, float drive, float delta_seconds);
  [[nodiscard]] std::string_view Status(const Fortress& fortress) const;
  [[nodiscard]] sf::Transform RenderPose(const Fortress& fortress) const;
  [[nodiscard]] sf::Transform LocalPose(const Fortress& fortress) const;
  [[nodiscard]] std::optional<sf::Vector2f> TerrainSupportFoot() const;

 private:
  friend class Fortress;
  friend class FortressBuild;
  [[nodiscard]] sf::Vector2f Position() const { return transform_.getPosition(); }
  struct TerrainSupport  // 경사면에서 지지대를 그리는 월드 좌표 두 점이다.
                         // joint는 본체 쪽, foot은 바닥 쪽이다.
  {
    sf::Vector2f joint;  // 지지대의 본체 쪽 접점.
    sf::Vector2f foot;   // 발 좌표.
  };

  struct Leg  // 보행 중인 발의 현재 위치와 이번 발걸음의 시작점, 목표점을 월드
              // 좌표로 보관한다.
  {
    sf::Vector2f foot;   // 발 좌표.
    sf::Vector2f start;  // 시작 위치.
    sf::Vector2f goal;   // 발을 옮길 목표 위치.
  };

  void UpdateWalkingPose(const Fortress& fortress, const WorldMap& world,
                         float step);  // 다리 발걸음과 보행 중 본체 자세 갱신.
  void DrawLegs(
      const Fortress& fortress, sf::RenderTarget& target) const;  // 보행 중인 성채의 다리 외형 그리기.
  void UpdateTerrainPose(
      const Fortress& fortress, const WorldMap& world,
      float step);  // 경사면에 맞춰 본체 기울기와 지지대 계산.

  std::array<Leg, 4>
      legs_{};  // 다리 발걸음과 보행 중 본체 자세 갱신이 발 위치를 갱신하고
                // 보행 중인 성채의 다리 외형 그리기가 읽는다.
  bool legs_initialized_ =
      false;  // 착지 후 발의 초기 위치를 정했는지 기록한다.
              // 다리 발걸음과 보행 중 본체 자세 갱신이 착지 후 초기화하고 보행
              // 중인 성채의 다리 외형 그리기가 발 위치 사용 여부를 판단한다.
  int swing_leg_ = -1;  // 들어 올린 다리의 인덱스다. -1은 들어 올린 다리가
                        // 없다는 뜻이며 swing_progress_는 0부터 1까지 진행한다.
                        // 다리 발걸음과 보행 중 본체 자세 갱신에서 발을 옮길
                        // 다리를 선택하고 이동이 끝나면 -1로 되돌린다.
  float swing_progress_ =
      0.f;  // 다리 발걸음과 보행 중 본체 자세 갱신에서 시작점과 목표점 사이의
            // 발 높이와 위치를 보간할 때 사용한다.
  float walking_body_y_ = 0.f;  // 다리 발걸음과 보행 중 본체 자세 갱신이 본체의
                                // 목표 높이를 서서히 따라가도록 갱신한다.
  framework::Transform
      transform_;  // 본체의 논리 월드 위치를 보관한다. velocity_는 월드 픽셀/초
                   // 단위다. 프레임 갱신과 성채 위에 층 추가가 위치를 바꾸고
                   // 성채 본체의 월드 위치 조회, 성채 로컬 좌표를 월드 좌표로
                   // 옮기는 변환 계산, 본체 기울기와 높이 보정이 읽는다.
  sf::Vector2f velocity_{};  // 프레임 갱신에서 주행과 낙하 이동량을 계산하고
                             // 지면에 닿거나 막힌 축에서 0으로 만든다.
  bool rubble_blocked_ =
      false;  // 잔해로 막힌 상태를 별도로 기록해 HUD에 이동이 멈춘 이유를
              // 표시한다. 프레임 갱신이 바퀴 이동을 막는 잔해를 확인하고 현재
              // 성채 상태를 HUD 문구로 변환이 정지 사유를 구분한다.
  float shake_ = 0.f;  // 프레임 갱신이 속도와 지형으로 계산하고 성채 운영
                       // 진행이 생산 효율 계산에 넘긴다.
  float tilt_ = 0.f;  // 렌더링에 쓰는 본체의 기울기(도)와 위쪽 보정
                      // 거리(픽셀)다. 경사면에 맞춰 본체 기울기와 지지대 계산과
                      // 다리 발걸음과 보행 중 본체 자세 갱신이 갱신하고 본체
                      // 기울기와 높이 보정에서 회전에 쓴다.
  float pose_lift_ = 0.f;  // 자세 갱신에서 지형과 겹침을 보정하고 본체 기울기와
                           // 높이 보정에 수직 이동량을 전달한다.
  std::optional<TerrainSupport>
      terrain_support_;  // 경사면에 맞춰 본체 기울기와 지지대 계산이 설정하고
                         // 화면 그리기에서 지지대를 표시한다.
  bool grounded_ = false;  // 프레임 갱신이 지면 접촉 결과로 갱신하며 정박
                           // 전이와 자세 계산이 읽는다.
  bool blocked_ = false;  // 프레임 갱신이 이동 차단을 판단하고 현재 성채 상태를
                          // HUD 문구로 변환이 정지 상태를 표시한다.

};
}  // namespace game

#endif