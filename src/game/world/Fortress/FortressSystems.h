#ifndef GAME_FORTRESS_SYSTEMS_H_
#define GAME_FORTRESS_SYSTEMS_H_

#include <SFML/System/Vector2.hpp>
#include <SFML/Graphics/Rect.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace game
{
class GameManager;
// enum class Supply` { Fuel, Food, Water, Scrap, Metal, Parts, Shells, Wood, Medicine, Money, Fiber, Glass, Count };  // 성채가 보관하는 자원의 종류다.
struct SupplyStock                          // 운행과 생산에 쓰는 현재 재고를 종류별로 저장한다. 연료와 생산량은 소수 단위로 변할 수 있다.
{
  float fuel = 0.f;                         // 프레임 갱신의 이동과 운영 갱신의 발전기가 소비한다.
  float crude_oil = 0.f;  // 교역으로 확보해 정제 설비에서 연료로 바꾼다.
  float food = 0.f;                         // 운영 갱신에서 생산하고 06:00 정산에서 주민에게 배급한다.
  float water = 0.f;                        // 운영 갱신에서 생산하고 06:00 정산에서 주민 소비량을 차감한다.
  float scrap = 0.f;                        // 채집 시 적립되며 성채 확장과 모듈 건설에 사용한다.
  float metal = 0.f;                        // 모듈 건설 결제와 환불, 운영 HUD에 사용한다.
  float parts = 0.f;                        // 부품을 요구하는 모듈의 건설 결제와 환불에 사용한다.
  float shells = 0.f;                       // 재고의 총 질량 계산에서 질량에 반영하며 운영 HUD가 표시한다.
  float wood = 0.f;                         // 모듈 건설비로 차감하거나 반환하고 운영 HUD에서 조회한다.
  float medicine = 0.f;                     // 재고의 총 질량 계산에서 질량에 반영하는 재고이며 운영 HUD가 표시한다.
  float money = 0.f;                        // 운영 갱신의 정산에서 순수익을 적립하며 HUD에 현금으로 표시한다.
  float fiber = 0.f;                        // 섬유를 요구하는 모듈의 건설비에 적용한다.
  float glass = 0.f;                        // 유리를 요구하는 모듈의 건설비에 적용한다.
};

enum class Mount { Interior, Roof, Underside, InsideWall, OutsideWall, Front, Rear, UnderFloor, Any };  // 모듈을 장착할 수 있는 위치의 분류다.
enum class ModuleActivity { Pending, Running, NoSunlight, NoPower, NoCrew, NoFuel, NeedsWater, NeedsAnchor, NoAccess, NoMaterial, StorageFull };  // 모듈의 가동 여부와 정지 원인을 나타낸다.

struct ConstructionCost                     // 설치할 때 차감하고 취소나 철거 시 돌려줄 수 있는 건설 재료의 수량이다.
{
  int scrap = 0;                            // 건설 비용을 내고도 재고가 충분한지 확인, 건설 비용을 재고에서 차감, 건설이 취소되거나 철거될 때 재료 반환이 읽는 건설 고철 수량이다.
  int metal = 0;                            // 건설 비용을 내고도 재고가 충분한지 확인, 건설 비용을 재고에서 차감, 건설이 취소되거나 철거될 때 재료 반환이 읽는 건설 금속 수량이다.
  int parts = 0;                            // 건설 비용을 내고도 재고가 충분한지 확인, 건설 비용을 재고에서 차감, 건설이 취소되거나 철거될 때 재료 반환이 읽는 건설 부품 수량이다.
  int wood = 0;                             // 자원 결제와 하단 안내 갱신의 추가 비용 안내에 사용한다.
  int fiber = 0;                            // 자원 결제와 하단 안내 갱신의 추가 비용 안내에 사용한다.
  int glass = 0;                            // 자원 결제와 하단 안내 갱신의 추가 비용 안내에 사용한다.
};

struct ProcessingRecipe
{
  float SupplyStock::*input;
  float SupplyStock::*output;
  float input_amount;
  float output_amount;
  float fuel_amount;
  int ticks;
};

struct ModuleOperation                      // 모듈이 작동하기 위한 조건과 한 운영 틱의 소비량, 생산량, 추가 적재 한도다.
{
  bool essential_service = false;           // 운영 갱신이 전력·인력 배정 시 필수 서비스와 나머지 모듈을 구분한다.
  bool requires_daylight = false;           // 운영 갱신에서 발전 모듈의 일조 조건을 확인할 때 쓰인다.
  bool requires_anchor = false;             // 운영 갱신에서 정박하지 않은 성채의 운영을 제한한다.
  bool requires_water_source = false;       // 운영 갱신이 수원 없는 위치에서 물 관련 모듈의 정지 사유를 기록할 때 사용한다.
  float fuel_per_tick = 0.f;                // 운영 갱신에서 발전기가 가동할 때 재고에서 차감한다.
  float food_per_tick = 0.f;                // 운영 갱신에서 흔들림에 따른 효율을 곱해 식량 생산량을 구한다.
  float water_per_tick = 0.f;               // 운영 갱신에서 흔들림에 따른 효율을 곱해 물 생산량을 구한다.
  float fuel_capacity = 0.f;                // 모듈이 늘린 적재량을 포함한 보관 한도 계산이 연료 적재 한도 계산에 합산한다.
  std::optional<ProcessingRecipe> processing;
  float cargo_capacity = 0.f;               // 모듈이 늘린 적재량을 포함한 보관 한도 계산이 일반 물자 적재 한도 계산에 합산한다.
};

struct ModuleSpec                           // 카탈로그에 정의된 모듈 한 종류의 공통 데이터다. size는 타일, sprite는 아틀라스 픽셀 영역이다.
                                            // power는 양수면 발전량, 음수면 소비량이다. hp는 설치 시 적용되는 내구도다.
{
  std::string id;                           // ID에 해당하는 모듈 조회가 조회하고 이동이나 운영 규칙이 특정 모듈을 식별할 때 사용한다.
  std::string name;                         // 모듈 상태와 영어 HUD에 표시할 때 읽는다.
  std::string display_name;                 // 하단 안내 갱신이 한국어 안내에서 모듈 이름을 표시한다.
  sf::Vector2i size;                        // FortressMap이 배치 영역을 정하고 운영 갱신이 유지비를 계산할 때 사용한다.
  Mount mount;                              // 설치 영역의 겹침·접촉·접근성 확인이 배치 가능한 위치를 검사할 때 사용한다.
  float mass;                               // 화물을 제외한 선체와 모듈 질량 계산에서 합산하고 하단 안내 갱신에서 건설 정보를 표시한다.
  int power;                                // 운영 갱신에서 발전, 소비, 필요 전력을 계산할 때 사용한다.
  int crew;                                 // 운영 갱신에서 모듈을 작동시킬 인원이 남았는지 검사할 때 쓰인다.
  int hp;                                   // 모듈의 배치 좌표와 초기 내구도 등록이 새 모듈의 현재 내구도 초기값으로 사용한다.
  ConstructionCost cost;                    // 건설 비용을 내고도 재고가 충분한지 확인, 건설 비용을 재고에서 차감, 건설이 취소되거나 철거될 때 재료 반환과 건설 HUD가 사용한다.
  sf::IntRect sprite;                       // 화면 그리기가 정적 모듈 이미지의 텍스처 영역에 사용한다.
  ModuleOperation operation;                // 운영 갱신과 모듈이 늘린 적재량을 포함한 보관 한도 계산이 모듈의 가동 조건, 생산량, 적재 한도를 읽는다.
  float drive_force = 0.f;  // 작동 가능한 모듈이 성채에 더하는 구동력.
  bool buildable = true;                    // 입력 처리의 모듈 선택 순환과 모듈 설치를 막는 조건 확인에서 사용한다.
};

const std::vector<ModuleSpec>& ModuleCatalog();  // 게임의 모듈 정의 목록 읽기.
const ModuleSpec& ModuleById(std::string_view id);  // 카탈로그에서 ID로 모듈 정의 조회.

struct OperationStats
{
  int power_supply = 0;
  int power_demand = 0;
  int crew_demand = 0;
  int inactive_power = 0;
  int inactive_crew = 0;
  int satisfaction = 65;
  float production_efficiency = 1.f;  // 흔들림을 반영한 식량·물 생산 배율.
  float last_food = 1.f;
  float last_water = 1.f;
  float last_tax = 0.f;
  float last_upkeep = 0.f;
  float last_balance = 0.f;
};

class FortressSystems                       // 성채 운영의 재고, 모듈 가동 상태, 게임 시각, 일일 정산을 관리한다.
{
  private:
  void DailyResource(const std::vector<const ModuleSpec*>& modules);
  
  public:
  FortressSystems();                        // 시작 시점의 운영 재고를 채운다.
  SupplyStock supplyStock_;

  static constexpr int kResidents = 16;     // 일일 식량과 물 수요 및 세금 계산에 적용할 주민 수.
  static constexpr int kWorkers = 12;       // 모듈 가동에 한 번에 배정할 수 있는 전체 인원.

  [[nodiscard]] float CargoMass() const;    // 재고의 총 질량 계산.
  [[nodiscard]] float Capacity(const std::vector<const ModuleSpec*>& modules, bool isfuel = false) const;  // 모듈이 늘린 적재량을 포함한 보관 한도 계산.
  [[nodiscard]] bool CanAfford(const ModuleSpec& module) const;  // 건설 비용을 내고도 재고가 충분한지 확인.
  
  void Pay(const ModuleSpec& module);       // 건설 비용을 재고에서 차감.
  void Refund(const ModuleSpec& module);    // 건설이 취소되거나 철거될 때 재료 반환.
  void Advance(GameManager& clock, float seconds, const std::vector<const ModuleSpec*>& modules, float shake, bool anchored = false,  // 누적 시간으로 운영 틱 진행.
               bool at_water = false, const std::vector<bool>& accessible = {});  // 성채가 수원 위에 있는지와 각 모듈에 승무원이 도달할 수 있는지 나타낸다.
  void CycleTax() { tax = (tax + 1) % 3; }  // 세율을 다음 단계로 변경.
  void TogglePriority() { food_first = !food_first; }  // 전력·인력을 필수 시설부터 배정할지 다른 시설부터 배정할지 전환한다.
  void EnactShiftLaw() { shift_law_ = true; }
  [[nodiscard]] bool ShiftLaw() const { return shift_law_; }
  [[nodiscard]] int Residents() const { return residents_; }
  [[nodiscard]] int Workers() const
  {
    return residents_ < kWorkers + (shift_law_ ? 1 : 0) ? residents_ : kWorkers + (shift_law_ ? 1 : 0);
  }
  void EnactRationing() { rationing = true; }  // 식량 절약 배급 시작.

  void RemapProcessing(const std::vector<std::size_t>& previous_ids,
                       const std::vector<std::size_t>& current_ids);
  void InvalidateActivity() { activity_.clear(); }  // 배치 변경으로 이전 가동 상태 무효화.
  [[nodiscard]] int ProcessingTicks(std::size_t index) const
  {
    return index < processing_ticks_.size() ? processing_ticks_[index] : 0;
  }
  [[nodiscard]] ModuleActivity Activity(std::size_t module) const;  // 모듈 가동 상태 조회.

  // int day = 1;                              // minute은 자정 기준 게임 분이며 360은 06:00이다. day는 06:00 정산에서 증가한다.
  //                                           // 운영 갱신에서 일일 정산 때 늘리고 운영 패널 갱신에서 표시한다.
  // int minute = 360;                         // 운영 갱신에서 낮과 정산 시간을 판단하며 운영 패널 갱신이 시각을 표시한다.
  
  int tax = 1;                              // 세율 단계는 0부터 2까지다. 전력과 인력 관련 수치는 최근 운영 틱에서 집계한다.
                                            // 세율을 바꾸면 다음 일일 정산의 세금 수입과 주민 만족도에 반영한다.
  OperationStats operations;
  bool food_first = true;                   // 전력과 인력을 배정할 때 식량·물 생산 같은 필수 시설을 먼저 가동할지 정한다.
                                            // 참이면 필수 시설부터 배정하고, 거짓이면 다른 시설부터 배정한다.
  bool rationing = false;                   // 절약 배급을 켜면 일일 식량 소비량과 주민 만족도가 낮아진다.

 private:
  friend class JourneySave;
  void Tick(int minute, const std::vector<const ModuleSpec*>& modules, float shake,  // 주어진 시각에서 발전·인력 배정·생산을 처리.
            bool anchored, bool at_water, const std::vector<bool>& accessible);  // 정박 상태. 성채가 수원 위에 있는지와 각 모듈에 승무원이 도달할 수 있는지 나타낸다.

  int residents_ = kResidents;
  int shortage_days_ = 0;
  bool shift_law_ = false;  // 제정 후 유지되는 교대 근무 법령.
  std::vector<int> processing_ticks_;  // 설치 모듈별 가공 진행 시간(운영 틱).
  std::vector<ModuleActivity> activity_;    // 설치 모듈 목록과 같은 순서로 최근 틱의 가동 결과를 저장한다.
                                            // elapsed_는 운영 틱에 아직 소비하지 않은 실제 경과 시간(초)이다.
                                            // 운영 갱신이 모듈별 상태를 채우고 모듈 가동 상태 조회가 조회한다.
  double elapsed_ = 0;                      // 누적 시간으로 운영 틱 진행이 실제 초를 누적하고 운영 갱신을 호출할 때마다 한 틱 분량을 차감한다.
};
}  // namespace game
#endif
