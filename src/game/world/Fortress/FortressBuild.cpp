#include "Fortress.h"
#include "FortressBuild.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace game
{

FortressBuild::FortressBuild()
{
  const auto& catalog = ModuleCatalog();
  const auto preferred = std::find_if(catalog.begin(), catalog.end(),
                                      [](const ModuleSpec& spec) { return spec.id == "dozer_plow" && spec.buildable; });
  const auto selected = preferred != catalog.end() ? preferred
      : std::find_if(catalog.begin(), catalog.end(), [](const ModuleSpec& spec) { return spec.buildable; });
  if (selected != catalog.end())
    tools_.selected_module = static_cast<std::size_t>(selected - catalog.begin());
}

std::string_view FortressBuild::Build(Fortress& fortress, const ModuleSpec& spec, sf::Vector2i cell)  // 입력 처리에서 일반 모듈 설치 클릭을 처리할 때 호출한다.
{
  if (&fortress.Builder() != this) return "Construction belongs to another fortress";
  if (const auto issue = BuildIssue(fortress, spec, cell); !issue.empty()) return issue;  // 작업을 막는 이유.
  fortress.systems_.Pay(spec);
  build_job_ = {&spec, cell, 3.f * spec.size.x * spec.size.y};
  return "Construction started";
}

void FortressBuild::Advance(Fortress& fortress, float seconds)
{
  if (!IsBuilding() || !fortress.CanRepair()) return;
  build_job_.remaining = std::max(0.f, build_job_.remaining - seconds);
  if (build_job_.remaining == 0.f) FinishBuild(fortress);
}

bool FortressBuild::FinishBuild(Fortress& fortress)                // 작업 도중 배치 조건이 바뀔 수 있어 완료 직전에 재검사한다. 설치가 불가능하면 재료를 반환한다.
                                            // 성채 운영 진행이 남은 시간이 0이 된 뒤 호출한다. 대기 중 공사 즉시 완료 시도에서도 실행할 수 있다.
{
  if (!build_job_.spec) return false;
  const auto& spec = *build_job_.spec;      // 모듈 정의.
  const bool valid = fortress.map_.PlacementIssue(spec, build_job_.cell).empty();  // 유효 여부이며 다음 처리 조건을 판단할 때 읽는다.
  if (valid)
    fortress.map_.Install(spec, build_job_.cell);
  else
    fortress.systems_.Refund(spec);
  build_job_ = {};
  fortress.RefreshModules();
  return valid;
}

float FortressBuild::BuildSeconds() const
{
  return build_job_.remaining;
}

std::string_view FortressBuild::BuildIssue(const Fortress& fortress, const ModuleSpec& spec, sf::Vector2i cell) const  // 모듈 건설은 실행 가능 여부를 확인하고 PlayScene은 HUD와 미리보기에 결과를 사용한다.
{
  if (!spec.buildable) return "Module must be acquired";
  if (!fortress.fortressMove_.CanRepair()) return "Anchor before building";
  if (build_job_.spec) return "Construction already in progress";
  if (const auto issue = fortress.map_.PlacementIssue(spec, cell); !issue.empty()) return issue;  // 작업을 막는 이유.
  if (!fortress.systems_.CanAfford(spec)) return "Not enough construction resources";
  return {};
}

std::string_view FortressBuild::RemoveModule(Fortress& fortress, sf::Vector2i cell)  // 입력 처리에서 일반 모듈 해체 클릭을 처리할 때 호출한다.
{
  if (!fortress.fortressMove_.CanRepair()) return "Anchor before removing";
  if (build_job_.spec) return "Construction already in progress";
  if (!fortress.map_.ModuleIndexAt(cell)) return "No removable module";
  if (!fortress.map_.Remove(cell)) return "Removal would cut access or detach modules";
  fortress.RefreshModules();
  return "Module removed";
}

std::string_view FortressBuild::AddDeck(Fortress& fortress)        // 성채 위에 층 추가.
{
  if (!fortress.fortressMove_.CanRepair()) return "Anchor before expanding";
  if (build_job_.spec) return "Construction already in progress";
  if (const auto issue = fortress.map_.DeckAdditionIssue(); !issue.empty()) return issue;  // 작업을 막는 이유.
  auto& scrap = fortress.systems_.supplyStock_.scrap;  // 고철이며 다음 처리 조건을 판단할 때 읽는다.
  constexpr float kDeckCost = 20.f;         // 성채 층 비용.
  if (scrap < kDeckCost) return "Deck needs 20 scrap";

  const float previous_height = fortress.Size().y;   // 직전 높이.
  fortress.map_.AddDeck();
  fortress.fortressMove_.transform_.setPosition(fortress.Position() - sf::Vector2f(0.f, fortress.Size().y - previous_height));
  scrap -= kDeckCost;
  fortress.RefreshModules();
  return "Deck added. Install a ladder below it";
}

std::string_view FortressBuild::PlanPlatform(const Fortress& fortress, FortressMap& plan, sf::Vector2i first, sf::Vector2i last) const  // 정박 여부와 비용을 확인한 뒤 복사한 배치에 발판을 놓아 구조 규칙을 검사한다.
                                                                                                         // 발판 설치를 막는 조건 확인과 발판을 설치하고 고철 차감이 동일한 규칙을 사용하도록 공통 호출한다.
{
  if (!fortress.fortressMove_.CanRepair()) return "Press E to anchor before building";
  if (build_job_.spec) return "Construction already in progress";
  if (first.y != last.y) return "Platform ends must be on the same row";
  const int length = std::abs(last.x - first.x) + 1;  // 길이이며 다음 처리 조건을 판단할 때 읽는다.
  if (fortress.systems_.supplyStock_.scrap < length) return "Platform needs one scrap per tile";
  return plan.PlacePlatform(first, last);
}

std::string_view FortressBuild::PlatformIssue(const Fortress& fortress, sf::Vector2i first, sf::Vector2i last) const  // 하단 안내 갱신과 화면 그리기에서 두 끝점의 발판이 유효한지 미리 확인한다.
{
  auto plan = fortress.map_;                         // 검사용 임시 배치이며 호출 결과를 만드는 데 쓴다.
  return PlanPlatform(fortress, plan, first, last);
}

std::string_view FortressBuild::BuildPlatform(Fortress& fortress, sf::Vector2i first, sf::Vector2i last)  // 입력 처리의 두 번째 발판 클릭에서 호출한다.
{
  auto plan = fortress.map_;                         // 검사용 임시 배치이며 다음 처리 조건을 판단할 때 읽는다.
  if (const auto issue = PlanPlatform(fortress, plan, first, last); !issue.empty()) return issue;  // 작업을 막는 이유.
  fortress.map_ = std::move(plan);
  fortress.systems_.supplyStock_.scrap -= std::abs(last.x - first.x) + 1;
  fortress.RefreshModules();
  return "Platform built";
}

std::string_view FortressBuild::HullEditIssue(const Fortress& fortress, sf::Vector2i cell, bool place) const  // 선체 블록을 배치 또는 제거와 PlayScene의 선체 미리보기가 배치 조건을 확인할 때 호출한다.
{
  if (!fortress.fortressMove_.CanRepair()) return "Anchor before editing hull";
  if (build_job_.spec) return "Construction already in progress";
  if (const auto issue = fortress.map_.HullEditIssue(cell, place); !issue.empty()) return issue;  // 작업을 막는 이유.
  if (place && fortress.systems_.supplyStock_.scrap < 1.f) return "Hull block needs 1 scrap";
  return {};
}

std::string_view FortressBuild::EditHull(Fortress& fortress, sf::Vector2i cell, bool place)  // 입력 처리가 선체 편집 모드에서 설치 또는 제거 클릭을 받으면 호출한다.
{
  if (const auto issue = HullEditIssue(fortress, cell, place); !issue.empty()) return issue;  // 작업을 막는 이유.
  const bool repair = fortress.map_.IsBreach(cell);  // 수리이며 호출 결과를 만드는 데 쓴다.
  fortress.map_.EditHull(cell, place);
  if (place) fortress.systems_.supplyStock_.scrap -= 1.f;
  fortress.RefreshModules();
  return repair ? "Breach repaired" : place ? "Hull block placed" : "Hull block removed";
}

}