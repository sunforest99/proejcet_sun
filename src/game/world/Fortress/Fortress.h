// Fortress는 성채의 이동, 연료, 구동부와 정박 상태를 관리한다.
#ifndef GAME_FORTRESS_H_
#define GAME_FORTRESS_H_

#include <SFML/Graphics/Transform.hpp>
#include <SFML/System/Vector2.hpp>
#include <cmath>
#include <optional>
#include <string_view>

#include "FortressBuild.h"
#include "FortressMap.h"
#include "framework/Transform.h"
#include "game/world/Fortress/FortressMove.h"

namespace sf
{
class RenderTarget;  // 창이나 렌더 텍스처에 그리기 위한 SFML 렌더 대상
                     // 타입이다.
}

namespace game
{
class WorldMap;  // 게임 지형 지도 또는 타일 배치.

class Fortress  // 성채 본체의 월드 위치와 운행 상태를 소유한다. FortressMap은
                // 배치, FortressSystems는 운영을 담당한다.
{
 public:
  using Drive = game::Drive;
  using FuelMode = game::FuelMode;
  using State = game::State;

  explicit Fortress(sf::Vector2f position, float fuel = 20.f,
                    FuelMode fuel_mode = FuelMode::Consume,
                    FortressMap map = {}, Drive drive = Drive::Default);

  void Update(const WorldMap& world, float drive,
              float delta_seconds);  // 이번 프레임의 상태 갱신.
  void SetDriveCondition(
      float condition);  // 구동부 상태를 0부터 1 범위로 설정.
  void Draw(sf::RenderTarget& target, const FortressArt& art)
      const;  // 성채 본체와 다리 또는 지지대를 그린다.

  void DrawInteriorMotion(sf::RenderTarget& target, double seconds) const;

  [[nodiscard]] sf::Transform RenderPose()
      const;  // 성채 그림의 기울기와 높이 보정 변환 계산.
  [[nodiscard]] sf::Vector2f Position() const  // 성채 본체의 월드 위치 조회.
  {
    return fortressMove_.transform_.getPosition();
  }
  [[nodiscard]] sf::Vector2f Size() const  // 현재 객체의 크기 조회.
  {
    return TileGrid::TileToWorld(map_.Size());
  }
  [[nodiscard]] int Scrap() const  // 현재 고철 재고 조회.
  {
    return static_cast<int>(systems_.supplyStock_.scrap);
  }
  [[nodiscard]] std::optional<sf::Vector2f> TerrainSupportFoot()
      const;  // 지지대 발이 닿는 바닥 좌표 조회.
  [[nodiscard]] bool IsGrounded() const
  {
    return fortressMove_.grounded_;
  }  // 성채가 바닥에 닿았는지 확인.
  [[nodiscard]] float SpeedKmH() const
  {
    return std::abs(fortressMove_.velocity_.x) / (2.5f * TileGrid::kTileSize / 10.f);
  }
  [[nodiscard]] float Fuel() const
  {
    return systems_.supplyStock_.fuel;
  }  // 현재 연료량 조회.
  [[nodiscard]] std::string_view Status()
      const;                // 현재 성채 상태를 HUD 문구로 변환.
  void EnableOperations();  // 성채 운영에 필요한 초기 상태 설정.
  void AdvanceOperations(
      float seconds, WorldMap* world = nullptr);  // 성채의 건설·생산·재고 처리.
  void ToggleDrive();                             // 성채의 구동 방식 전환.
  [[nodiscard]] const FortressSystems& Systems() const
  {
    return systems_;
  }  // 성채 운영 상태에 접근.
  FortressSystems& Systems() { return systems_; }  // 성채 운영 상태에 접근.
  [[nodiscard]] float Mass() const
  {
    return dry_mass_ + systems_.CargoMass();
  }  // 성채와 적재물의 전체 질량 계산.
  void CollectSupplies(WorldMap& world);
  std::string_view Trade(const WorldMap& world, bool buy_oil);
  std::string_view BuyRouteFuel(const WorldMap& world);
  std::string_view EnactShiftLaw();
  bool DamageHull(sf::Vector2i cell);
  int FirePatrolDefense(int targets);
  struct PatrolDamage
  {
    int hull_blocks;
    int module_hp;
  };
  PatrolDamage TakePatrolHit(bool target_module);
  [[nodiscard]] std::string_view ModuleRepairIssue(sf::Vector2i cell) const;
  [[nodiscard]] std::string_view RepairModule(sf::Vector2i cell);
  [[nodiscard]] int HullBlockCount() const { return map_.HullBlockCount(); }
  [[nodiscard]] float ActiveModuleNoise() const;
  [[nodiscard]] float ActiveModuleLighting() const;
  [[nodiscard]] std::string ModuleStatusAt(sf::Vector2i cell) const;
  [[nodiscard]] float SupplyCapacity(bool fuel = false) const
  {
    return systems_.Capacity(installed_specs_, fuel);
  }

  [[nodiscard]] int Decks() const
  {
    return map_.DeckCount();
  }  // 현재 성채의 층 수 조회.
  [[nodiscard]] int ReachableDecks() const
  {
    return map_.ReachableDecks();
  }  // 입구에서 접근 가능한 층 수 계산.

  void ToggleAnchor()
  {
    fortressMove_.ToggleAnchor(fortressBuild_.IsBuilding());
  }
  [[nodiscard]] State Mode() const { return fortressMove_.Mode(); }
  [[nodiscard]] Drive DriveMode() const { return fortressMove_.DriveMode(); }
  [[nodiscard]] bool CanRepair() const { return fortressMove_.CanRepair(); }

  [[nodiscard]] sf::Transform LocalPose() const
  {
    return fortressMove_.LocalPose(*this);
  }

  FortressBuild& Builder() { return fortressBuild_; }
  [[nodiscard]] const FortressBuild& Builder() const { return fortressBuild_; }

 private:
  friend class JourneySave;
  friend class FortressBuild;
  friend class FortressMove;

  FortressBuild fortressBuild_;
  FortressMove fortressMove_;
  FortressMap
      map_;  // 모듈 건설, 선체 블록을 배치 또는 제거, 성채 위에 층 추가 등이
             // 배치를 변경하고 화면 그리기와 모듈 정보 갱신이 그 결과를 읽는다.
  FortressSystems systems_;  // 성채 운영 진행이 운영을 진행하며 모듈 건설과
                             // 채집 함수가 재고를 변경한다.
  std::vector<const ModuleSpec*>
      installed_specs_;  // 배치를 변경한 뒤 모듈 정보 갱신이 갱신하는 목록이다.
                         // 접근 가능 여부도 같은 인덱스로 맞춘다. 모듈 정보
                         // 갱신이 목록을 채우고 성채 운영 진행과 장착 모듈을
                         // 반영한 자원 적재 한도 조회가 읽는다.
  std::vector<std::size_t> active_module_ids_;
  std::vector<bool> accessible_modules_;  // 모듈 정보 갱신이 접근 가능 여부를
                                          // 채우고 운영과 엔진 집계가 읽는다.
  float dry_mass_ =
      0.f;  // 배치에서 계산한 적재물 제외 질량과 접근 가능한 엔진의 구동력을
            // 캐시한다. 모듈 정보 갱신이 계산하며 성채와 적재물의 전체 질량
            // 계산에서 재고의 질량과 더한다.
  float engine_force_ = 0.f;  // 모듈 정보 갱신이 접근 가능한 엔진을 합산하고
                              // 프레임 갱신이 운행 가능 여부와 부하를 계산한다.
  bool blade_installed_ =
      false;  // 프레임 갱신에서 잔해 통과와 턱 오르기 조건에 사용한다.
  bool stabilizer_installed_ =
      false;  // 프레임 갱신이 운행 중 흔들림 양을 줄일지 결정한다.
  bool operations_ =
      false;  // 성채 운영에 필요한 초기 상태 설정이 켜고 성채 운영 진행과
              // 프레임 갱신이 운영 및 이동 모델을 선택할 때 읽는다.
  float recycler_seconds_ =
      0.f;  // 재활용기가 가동된 시간을 초로 누적한다. 가동이 끊기면 0으로
            // 초기화한다. 성채 운영 진행이 누적하며 10초마다 주변 지형에서 보급
            // 자원을 찾아 채집로 고철을 모은다.
  bool axles_installed_ =
      false;              // 프레임 갱신이 바퀴 구동 가능 여부를 판단한다.
  void CollectNearby(WorldMap& world, bool scrap_only);
  [[nodiscard]] bool HasAccessibleModule(std::string_view id) const;
  void RefreshModules();  // 설치 목록에서 접근성·질량·구동력 다시 계산.
};
}  // namespace game

#endif
