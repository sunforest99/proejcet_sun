#include "PlayerUI.h"

#include <SFML/Graphics/RectangleShape.hpp>
#include <SFML/Graphics/RenderStates.hpp>
#include <algorithm>
#include <SFML/Graphics/RenderTarget.hpp>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <spdlog/spdlog.h>

#include "MiniMap.h"
#include "framework/UICamera.h"
#include "framework/Resources.h"
#include "game/GameManager.h"
#include "game/scenes/PlayScene.h"

namespace game
{
namespace
{
constexpr unsigned int kDriveHudTextSize = 17;  // 주행 입력 화면 안내 출력할 글자 크기.
constexpr float kDriveHudBottomMargin = 12.f;  // 주행 입력 화면 안내 아래쪽 좌표 여유 거리.
constexpr int kDriveHudMaxLines = 5;        // 주행 입력 화면 안내 최대 파일에서 읽은 한 줄 목록.

std::optional<sf::Font> LoadKoreanHudFont()  // 운영체제의 한국어 폰트를 열고 글자 지원 확인.
{
  sf::Font font;                            // 폰트이며 다음 처리 조건을 판단할 때 읽는다.
#if defined(__APPLE__)
    const std::filesystem::path path("/System/Library/Fonts/AppleSDGothicNeo.ttc");  // 파일 경로이며 다음 처리 조건을 판단할 때 읽는다.
#elif defined(_WIN32)
    const char* windows = std::getenv("WINDIR");
    const auto path = std::filesystem::path(windows ? windows : "C:/Windows") / "Fonts/malgun.ttf";
#else
    const std::filesystem::path path("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc");
#endif
  if (std::filesystem::exists(path) && font.openFromFile(path) && font.hasGlyph(U'\ud55c'))
    return font;
  return std::nullopt;
}

sf::String FromUtf8(const std::string& text)  // UTF-8을 화면에 표시할 유니코드 문자열로 변환.
{
  return sf::String::fromUtf8(text.begin(), text.end());
}

}  // namespace

PlayerUI::PlayerUI(framework::Resources& resources, bool use_korean_font)
    : fallback_font_(resources.GetFont("tuffy.ttf")),
      korean_font_(use_korean_font ? LoadKoreanHudFont() : std::nullopt),
      hud_font_(korean_font_ ? *korean_font_ : fallback_font_),
      korean_hud_(korean_font_.has_value()),
      drive_hud_(hud_font_, "", kDriveHudTextSize),
      operations_hud_(hud_font_, "", 16)
{
  operations_hud_.setPosition({28.f, 26.f});
}

void PlayerUI::ShowOperations(const PlayScene& scene)
{
  showing_operations_ = true;
  UpdateOperationsHud(scene);
}

void PlayerUI::ToggleOperations(const PlayScene& scene)
{
  showing_operations_ = !showing_operations_;
  UpdateOperationsHud(scene);
}

bool PlayerUI::Contains(const PlayScene& scene, sf::Vector2f ui) const
{
  if (MiniMapContains(scene.view_size_, ui)) return true;
  const float reserved_height =
      hud_font_.getLineSpacing(kDriveHudTextSize) * kDriveHudMaxLines + kDriveHudBottomMargin;
  const float drive_hud_height = std::max(
      reserved_height, scene.view_size_.y - drive_hud_.getGlobalBounds().position.y);
  const sf::FloatRect drive_hud_area({0.f, scene.view_size_.y - drive_hud_height},  // 주행 입력 화면 안내 판정 영역이며 다음 처리 조건을 판단할 때 읽는다.
                                   {scene.view_size_.x, drive_hud_height});
  return drive_hud_area.contains(ui) ||
         (showing_operations_ && OperationsPanelBounds().contains(ui));
}

void PlayerUI::UpdateDriveHud(const PlayScene& scene)            // 생성자와 프레임 갱신이 주행·건설 안내를 화면 아래에 맞춰 배치할 때 호출한다.
{
  const auto& tools = scene.fortress_.Builder().Tools();
  const auto& build_cell = scene.fortress_.Builder().PreviewCell();
  std::string text;                         // 출력할 글자이며 다음 처리 조건을 판단할 때 읽는다.
  if (scene.expedition_.Active())
  {
    text = spdlog::fmt_lib::format(
        korean_hud_ ? u8"탐험  고철 {} · 연료 {}  |  A/D 이동 · C 채집 · X 귀환\nSpace 회피 · Q 소음 유인기"
                    : "Expedition  Scrap {} · Fuel {}  |  A/D Move · C Gather · X Return\nSpace Dodge · Q Noise decoy",
        scene.expedition_.Scrap(), scene.expedition_.Fuel());
    if (scene.expedition_.PatrolPosition())
      text += korean_hud_ ? u8" · 순찰기동대 추적 중" : " · Patrol pursuing";
    if (!scene.expedition_.DecoyAvailable())
      text += korean_hud_ ? u8" · 유인기 소진" : " · Decoy spent";
    if (!expedition_message_.empty()) text += "\n" + std::string(expedition_message_);
  }
  else if (tools.building && tools.placing_platform)
  {
    const auto issue = tools.platform_start && build_cell  // 작업을 막는 이유.
        ? scene.fortress_.Builder().PlatformIssue(scene.fortress_, *tools.platform_start, *build_cell) : std::string_view{};
    text = tools.platform_start
        ? (korean_hud_ ? u8"발판: 같은 줄의 끝점 클릭 / 우클릭 취소" : "Platform: click the end on the same row / right-click to cancel")
        : (korean_hud_ ? u8"발판: 원하는 시작점 클릭" : "Platform: click the starting tile");
    const auto message = build_message_.empty() ? issue : build_message_;  // 표시할 안내 내용이며 다음 처리 조건을 판단할 때 읽는다.
    if (!message.empty()) text += " | " + std::string(message);
  }
  else if (tools.building)
  {
    const auto& spec = ModuleCatalog()[tools.selected_module];  // 모듈 정의이며 다음 처리 조건을 판단할 때 읽는다.
    const auto& fortress = scene.fortress_;
    std::string_view issue;
    if (build_cell)
    {
      if (!tools.editing_hull)
        issue = fortress.Builder().BuildIssue(fortress, spec, *build_cell);
      else if (!fortress.ModuleStatusAt(*build_cell).empty())
      {
        issue = fortress.ModuleRepairIssue(*build_cell);
        if (issue.empty())
          issue = korean_hud_ ? u8"좌클릭 수리 (고철 1)" : "Left click to repair (1 scrap)";
      }
      else
        issue = fortress.Builder().HullEditIssue(fortress, *build_cell, true);
    }
    auto message = !build_message_.empty() ? build_message_ : issue;  // 표시할 안내 내용이며 다음 처리 조건을 판단할 때 읽는다.
    if (message == "Not enough construction resources" && korean_hud_)
      message = u8"건설 자원 부족";
    if (message == "Anchor before building" || message == "Anchor before editing hull")
      message = korean_hud_ ? u8"E\ub85c \uc815\ubc15\ud55c \ub4a4 \uc124\uce58" : "Press E to anchor before building";
    else if (message == "Overlaps a module")
      message = korean_hud_ ? u8"\uae30\uc874 \ubaa8\ub4c8\uacfc \uacb9\uce68" : message;
    const auto name = tools.editing_hull ? (korean_hud_ ? u8"\uc120\uccb4" : "Hull") : (korean_hud_ ? spec.display_name : spec.name);  // 이름.
    text = spdlog::fmt_lib::format(u8"{} | H \u00b7 N \u00b7 Tab{}{}", name,
                                  message.empty() ? "" : " | ", message);
    if (!tools.editing_hull)
    {
      text += spdlog::fmt_lib::format(
          korean_hud_ ? u8"\n비용  고철 {}  금속 {}  부품 {}  |  모듈 +{:.1f}t · 전력 {:+} · 인력 {}  |  좌클릭 설치 · 우클릭 해체"
                      : "\nCost  scrap {}  metal {}  parts {}  |  Module {:.1f}t  |  Left: build · Right: remove",
          spec.cost.scrap, spec.cost.metal, spec.cost.parts, spec.mass, spec.power, spec.crew);
      if (spec.cost.wood > 0 || spec.cost.fiber > 0 || spec.cost.glass > 0)
        text += spdlog::fmt_lib::format(
            korean_hud_ ? u8"\n추가 비용  목재 {}  섬유 {}  유리 {}" : "\nExtra cost  wood {}  fiber {}  glass {}",
            spec.cost.wood, spec.cost.fiber, spec.cost.glass);
      if (build_cell)
      {
        const auto installed = scene.fortress_.ModuleStatusAt(*build_cell);  // 설치된이며 다음 처리 조건을 판단할 때 읽는다.
        if (!installed.empty()) text += "\n" + installed;
      }
    }
  }
  else
  {
    text = spdlog::fmt_lib::format(
        korean_hud_ ? u8"{} · {:.1f} km/h | B 건설 · O 운영 · I 내부 · X 탐험"
                    : "{} · {:.1f} km/h | B Build · O Operations · I Interior · X Expedition",
        scene.fortress_.Status(), scene.fortress_.SpeedKmH());
  }
  const auto& systems = scene.fortress_.Systems();
  const auto& stock = systems.supplyStock_;
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"\n연료 {:.0f} · 전력 {}/{} · 식량 {:.0f} · 물 {:.0f} · 고철 {:.0f} · 금속 {:.0f} · 부품 {:.0f} · 포탄 {:.0f} · 화폐 {:.0f}"
                  : "\nFuel {:.0f} · Power {}/{} · Food {:.0f} · Water {:.0f} · Scrap {:.0f} · Metal {:.0f} · Parts {:.0f} · Shells {:.0f} · Cash {:.0f}",
      stock.fuel, systems.operations.power_supply, systems.operations.power_demand,
      stock.food, stock.water, stock.scrap, stock.metal, stock.parts, stock.shells, stock.money);
  if (tools.building && !scene.expedition_.Active())
    text += korean_hud_ ? u8"\nPage Up 층 추가" : "\nPage Up Add deck";
  if (!tools.building && !scene.expedition_.Active())
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"\n여정 {}구간  {:.1f}/{} km" : "\nJourney leg {}  {:.1f}/{} km",
        scene.journey_.CurrentLeg(), scene.journey_.LegProgressKm(), JourneyProgress::kLegKm);
  if (!tools.building && !scene.expedition_.Active())
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8" · 다음 보급소 {:.1f} km · O 교역" : " · Next supply stop {:.1f} km · O Trade",
        scene.world_.DistanceToNextTradingPost(scene.fortress_.Position().x));
  if (tools.building && tools.editing_hull)
    text += korean_hud_ ? u8" · 좌클릭 파손 모듈 수리" : " · Left-click damaged module to repair";
  if (!tools.building && !scene.expedition_.Active() && !expedition_message_.empty())
    text += "\n" + std::string(expedition_message_);
  if (scene.fortress_.Builder().BuildSeconds() > 0.f)
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"\n건설 {:.1f}초 남음" : "\nConstruction: {:.1f}s remaining",
        scene.fortress_.Builder().BuildSeconds());
  const auto& raid = scene.patrol_raid_;
  if (raid.CurrentPhase() == PatrolRaid::Phase::Warning)
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"\n경보 · 순찰기동대 {:.0f}초 후 도착"
                    : "\nALERT · Patrol arrives in {:.0f}s", std::ceil(raid.SecondsLeft()));
  else if (raid.CurrentPhase() == PatrolRaid::Phase::Attack)
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"\n습격 · 순찰기동대 {}기 · 남은 시간 {:.0f}초"
                    : "\nRAID · {} patrols · {:.0f}s left",
        raid.PatrolsLeft(), std::ceil(raid.SecondsLeft()));
  else if (!tools.building && !scene.expedition_.Active())
  {
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8" · 위협도 {:.0f}/100" : " · Threat {:.0f}/100", raid.Threat());
    if (raid.LastResult() == PatrolRaid::Result::Repelled)
      text += korean_hud_ ? u8" · 습격 격퇴" : " · Raid repelled";
    if (raid.LastResult() == PatrolRaid::Result::Withdrew)
      text += korean_hud_ ? u8" · 순찰기동대 철수" : " · Patrol withdrew";
  }
  const auto label = FromUtf8(text);        // 화면 문구이며 다음 처리 조건을 판단할 때 읽는다.
  if (drive_hud_.getString() != label)
  {
    drive_hud_.setString(label);
    const auto bounds = drive_hud_.getLocalBounds();  // 영역 경계.
    drive_hud_.setPosition({16.f, scene.view_size_.y - kDriveHudBottomMargin - bounds.position.y - bounds.size.y});
  }
}

sf::FloatRect PlayerUI::OperationsPanelBounds() const  // 화면 그리기는 패널 배경을 배치하고 클릭 좌표 변환은 같은 영역의 클릭을 거른다.
{
  const auto bounds = operations_hud_.getGlobalBounds();  // 영역 경계이며 호출 결과를 만드는 데 쓴다.
  const sf::Vector2f padding{12.f, 10.f};   // 여백이며 호출 결과를 만드는 데 쓴다.
  return {bounds.position - padding, bounds.size + padding * 2.f};
}

void PlayerUI::UpdateOperationsHud(const PlayScene& scene)       // 프레임 갱신과 O 키 처리에서 운영 패널의 현재 수치를 갱신한다.
{
  if (!showing_operations_) return;

  const auto& clock = GameManager::getInsetance();

  const auto& systems = scene.fortress_.Systems();  // 성채 운영 정보이며 다음 처리 조건을 판단할 때 읽는다.
  std::string text = spdlog::fmt_lib::format(  // 출력할 글자.
      korean_hud_ ? u8"성채 운영  ·  O 닫기\n{}일 {:02}:{:02}  |  시민 {}명  |  총중량 {:.1f}t\n"
                  : "Fortress operations  ·  O Close\nDay {} {:02}:{:02}  |  {} residents  |  {:.1f}t\n",
      clock.day, clock.minute / 60, clock.minute % 60,
      systems.Residents(), scene.fortress_.Mass());
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"전력 {}/{}  |  인력 {}/{}\n정지  전력 부족 {}  ·  인력 부족 {}\n\n"
                  : "Power {}/{}  |  Crew {}/{}\nOffline  power {}  ·  crew {}\n\n",
      systems.operations.power_supply, systems.operations.power_demand, systems.operations.crew_demand, systems.Workers(),
      systems.operations.inactive_power, systems.operations.inactive_crew);
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"흔들림 반영  식량·물 생산 {:.0f}%\n\n"
                  : "Food and water output under motion: {:.0f}%\n\n",
      systems.operations.production_efficiency * 100.f);
  if (scene.last_leg_)
  {
    const auto& leg = *scene.last_leg_;
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"{}구간 완료 · {} km · 최근 일일 순수익 {:+.1f}\n연료 {:.1f} / 식량 {:.1f} / 물 {:.1f}\n\n"
                    : "Leg {} complete · {} km · Last daily net {:+.1f}\nFuel {:.1f} / Food {:.1f} / Water {:.1f}\n\n",
        leg.number, JourneyProgress::kLegKm, leg.net_income, leg.fuel, leg.food, leg.water);
  }
  const auto& detection = scene.patrol_raid_.Detection();
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"탐지 · 소음 {:.0f} / 조명 {:.0f} / 이동 {:.0f}\n"
                  : "Detection · Noise {:.0f} / Light {:.0f} / Motion {:.0f}\n",
      detection.noise, detection.lighting, detection.movement);
  const auto append_stock = [&](const char* korean, const char* english,
                                float amount, float capacity) {
    text += spdlog::fmt_lib::format("{}  {:.1f}/{:.0f}\n",
        korean_hud_ ? korean : english, amount, capacity);
  };
  const float fuel_capacity = scene.fortress_.SupplyCapacity(true);
  const float cargo_capacity = scene.fortress_.SupplyCapacity();
  append_stock(u8"연료", "Fuel", systems.supplyStock_.fuel, fuel_capacity);
  append_stock(u8"원유", "Crude oil", systems.supplyStock_.crude_oil, cargo_capacity);
  append_stock(u8"식량", "Food", systems.supplyStock_.food, cargo_capacity);
  append_stock(u8"물", "Water", systems.supplyStock_.water, cargo_capacity);
  append_stock(u8"고철", "Scrap", systems.supplyStock_.scrap, cargo_capacity);
  append_stock(u8"금속", "Metal", systems.supplyStock_.metal, cargo_capacity);
  append_stock(u8"부품", "Parts", systems.supplyStock_.parts, cargo_capacity);
  append_stock(u8"포탄", "Shells", systems.supplyStock_.shells, cargo_capacity);
  append_stock(u8"목재", "Wood", systems.supplyStock_.wood, cargo_capacity);
  append_stock(u8"약품", "Medicine", systems.supplyStock_.medicine, cargo_capacity);
  append_stock(u8"섬유", "Fiber", systems.supplyStock_.fiber, cargo_capacity);
  append_stock(u8"유리", "Glass", systems.supplyStock_.glass, cargo_capacity);

  constexpr const char* kKoreanTax[]{u8"낮음", u8"보통", u8"높음"};  // 한국어 문구 세율.
  constexpr const char* kEnglishTax[]{"Low", "Normal", "High"};  // 영어 문구 세율.
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"화폐  {:.1f}\n\nT 세율 {}  |  P 배전 {}  |  L 배급 {}\n\n"
                  : "Cash  {:.1f}\n\nT Tax {}  |  P Priority {}  |  L Rations {}\n\n",
      systems.supplyStock_.money, korean_hud_ ? kKoreanTax[systems.tax] : kEnglishTax[systems.tax],
      systems.food_first ? (korean_hud_ ? u8"생활 우선" : "Services") : (korean_hud_ ? u8"기타 우선" : "Other"),
      systems.rationing ? (korean_hud_ ? u8"절약" : "Reduced") : (korean_hud_ ? u8"일반" : "Normal"));
  text += spdlog::fmt_lib::format(
      korean_hud_ ? u8"U 교대제: {} · J 원유 구매 · K 고철 판매 · M 연료 구매 · F6 저장\n"
                  : "U Shift law: {} · J Buy oil · K Sell scrap · M Buy fuel · F6 Save\n",
      systems.ShiftLaw() ? (korean_hud_ ? u8"시행 중" : "active") :
                           (korean_hud_ ? u8"미제정" : "inactive"));
  if (!operations_message_.empty()) text += std::string(operations_message_) + "\n";
  if (clock.day > 1)
    text += spdlog::fmt_lib::format(
        korean_hud_ ? u8"최근 06:00 정산  |  만족도 {}\n식량 {:.0f}%  ·  물 {:.0f}%\n세금 {:.1f}  ·  유지비 {:.1f}  ·  순수익 {:+.1f}"
                    : "Last 06:00 settlement  |  Satisfaction {}\nFood {:.0f}%  ·  Water {:.0f}%\nTax {:.1f}  ·  Upkeep {:.1f}  ·  Net {:+.1f}",
        systems.operations.satisfaction, systems.operations.last_food * 100.f, systems.operations.last_water * 100.f,
        systems.operations.last_tax, systems.operations.last_upkeep, systems.operations.last_balance);
  else
    text += korean_hud_ ? u8"다음 정산  ·  2일차 06:00" : "Next settlement  ·  Day 2 at 06:00";
  const auto label = FromUtf8(text);        // 화면 문구이며 다음 처리 조건을 판단할 때 읽는다.
  if (operations_hud_.getString() != label) operations_hud_.setString(label);
}

void PlayerUI::SelectGrowthExample(bool next)
{
  const auto count = FortressMap::Examples().size();
  growth_index_ = (growth_index_ + (next ? 1 : count - 1)) % count;
}

void PlayerUI::DrawJourneyResult(const PlayScene& scene, sf::RenderTarget& target) const
{
  const auto& result = *scene.journey_run_.Result();
  const auto& sample = result.sample;
  const auto& stock = sample.stock;
  const char* outcome = "";
  switch (result.outcome)
  {
    case JourneyOutcome::ReachedBoundary: outcome = korean_hud_ ? u8"목표 도달" : "Boundary reached"; break;
    case JourneyOutcome::TimedOut: outcome = korean_hud_ ? u8"시간 초과" : "Time limit"; break;
    case JourneyOutcome::HullLost: outcome = korean_hud_ ? u8"성채 함락" : "Fortress lost"; break;
    case JourneyOutcome::PopulationLost: outcome = korean_hud_ ? u8"시민 소멸" : "No residents"; break;
    case JourneyOutcome::Rebellion: outcome = korean_hud_ ? u8"반란" : "Rebellion"; break;
    case JourneyOutcome::Bankruptcy: outcome = korean_hud_ ? u8"파산" : "Bankruptcy"; break;
    case JourneyOutcome::Stranded: outcome = korean_hud_ ? u8"고립" : "Stranded"; break;
  }
  framework::UICamera::Apply(target, scene.view_size_, !scene.fractional_zoom_for_tests_);
  sf::RectangleShape background(scene.view_size_);
  background.setFillColor(sf::Color(19, 28, 39));
  target.draw(background);
  const auto summary = spdlog::fmt_lib::format(
      korean_hud_ ? u8"{}구간 · {}\n\n거리 {:.1f}/200 km   시민 {}명   누적 순수익 {:+.1f}\n선체 피격 {}회 · 모듈 피해 {} HP"
                  : "Leg {} · {}\n\nDistance {:.1f}/200 km   Residents {}   Net income {:+.1f}\nHull hits {} · Module damage {} HP",
      result.leg, outcome, sample.distance_km, sample.residents, sample.cumulative_net, sample.hull_damage, sample.module_damage);
  const auto inventory = spdlog::fmt_lib::format(
      korean_hud_ ? u8"\n\n연료 {:.1f} · 식량 {:.1f} · 물 {:.1f} · 원유 {:.1f}\n고철 {:.1f} · 금속 {:.1f} · 부품 {:.1f} · 포탄 {:.1f}\n목재 {:.1f} · 섬유 {:.1f} · 유리 {:.1f} · 약품 {:.1f} · 화폐 {:.1f}"
                  : "\n\nFuel {:.1f} · Food {:.1f} · Water {:.1f} · Crude oil {:.1f}\nScrap {:.1f} · Metal {:.1f} · Parts {:.1f} · Shells {:.1f}\nWood {:.1f} · Fiber {:.1f} · Glass {:.1f} · Medicine {:.1f} · Cash {:.1f}",
      stock.fuel, stock.food, stock.water, stock.crude_oil, stock.scrap, stock.metal, stock.parts,
      stock.shells, stock.wood, stock.fiber, stock.glass, stock.medicine, stock.money);
  std::string hint = korean_hud_ ? u8"\n\nEsc 메뉴" : "\n\nEsc Menu";
  if (result.outcome == JourneyOutcome::ReachedBoundary)
    hint += korean_hud_ ? u8" · Enter 다음 구간" : " · Enter Continue";
  sf::Text label(hud_font_, FromUtf8(summary + inventory + hint), 22);
  label.setPosition({32.f, 38.f});
  target.draw(label);
}

void PlayerUI::DrawGrowth(const PlayScene& scene, sf::RenderTarget& target) const  // 선택한 예시가 속한 묶음을 한 기준선에 그리거나, 선택한 예시만 확대한다.
                                                            // 화면 그리기는 성장 화면 모드에서 이 함수를 호출한다.
{
  framework::UICamera::Apply(target, scene.view_size_, !scene.fractional_zoom_for_tests_);
  sf::RectangleShape background(scene.view_size_);  // 배경.
  background.setFillColor(sf::Color(24, 27, 35));
  target.draw(background);

  const auto& examples = FortressMap::Examples();  // 예시 배치 목록.
  if (!growth_detail_)
  {
    constexpr std::size_t kExamplesPerPage = 8;  // 예시 배치 목록 당 한 페이지.
    const std::size_t first = growth_index_ / kExamplesPerPage * kExamplesPerPage;  // 첫 번째.
    const std::size_t last = std::min(first + kExamplesPerPage, examples.size());  // 마지막.
    float total = 0.f;                      // 합계.
    float tallest = 0.f;                    // 가장 높은 배치의 높이.
    for (std::size_t index = first; index < last; ++index)  // 목록 인덱스.
    {
      const auto size = examples[index].VisualBounds().size;  // 크기.
      total += size.x;
      tallest = std::max(tallest, size.y);
    }
    const float gap = 8.f;                  // 간격.
    const float horizontal_scale = (scene.view_size_.x - 48.f - gap * (last - first - 1)) / total;  // 가로 크기 배율.
    float column = 24.f;                    // 타일 열.
    const float baseline = scene.view_size_.y * 0.72f;  // 기준 상태.
    const float scale = std::min(horizontal_scale, (baseline - 105.f) / tallest);  // 크기 배율.
    for (std::size_t index = first; index < last; ++index)  // 목록 인덱스.
    {
      const auto& example = examples[index];  // 예시 배치.
      const auto bounds = example.VisualBounds();  // 영역 경계.
      sf::Transform pose;                   // 위치와 회전 변환.
      pose.translate({column, baseline});
      pose.scale({scale, scale});
      pose.translate({-bounds.position.x, -bounds.position.y - bounds.size.y});
      example.Draw(target, sf::RenderStates(pose), scene.fortress_animation_.Art(), true);
      sf::Text label(fallback_font_, example.Name().substr(0, 3), 16);  // 화면 문구.
      label.setPosition({column, baseline + 10.f});
      label.setFillColor(index == growth_index_ ? sf::Color(250, 193, 106) : sf::Color::White);
      target.draw(label);
      column += bounds.size.x * scale + gap;
    }
    const auto& selected = examples[growth_index_];  // 선택된.
    sf::Text title(fallback_font_, "Fortress growth", 27);  // 제목.
    title.setPosition({24.f, 24.f});
    target.draw(title);
    sf::Text selected_text(fallback_font_, spdlog::fmt_lib::format(  // 선택된 출력할 글자.
        "{}  |  {} decks  |  {} cells  |  {:.1f} t", selected.Name(), selected.DeckCount(),
        selected.CabinWidth(), selected.ReferenceMass()), 18);
    selected_text.setPosition({24.f, 66.f});
    target.draw(selected_text);
    sf::Text controls(fallback_font_, "Left / Right: select   Enter: detail   V: return", 17);  // 조작 키.
    controls.setPosition({24.f, scene.view_size_.y - 50.f});
    target.draw(controls);
    return;
  }

  const auto& map = FortressMap::Examples()[growth_index_];  // 지도 또는 타일 배치.
  const auto bounds = map.VisualBounds();   // 영역 경계.
  const float scale = std::min({1.f, (scene.view_size_.x - 96.f) / bounds.size.x,  // 크기 배율.
                              (scene.view_size_.y - 175.f) / bounds.size.y});
  sf::Transform pose;                       // 위치와 회전 변환.
  pose.translate({scene.view_size_.x / 2.f, scene.view_size_.y - 85.f});
  pose.scale({scale, scale});
  pose.translate({-bounds.position.x - bounds.size.x / 2.f,
                  -bounds.position.y - bounds.size.y});
  map.Draw(target, sf::RenderStates(pose), scene.fortress_animation_.Art(), true);

  sf::Text title(fallback_font_, map.Name(), 27);  // 제목.
  title.setPosition({32.f, 24.f});
  target.draw(title);
  sf::Text details(fallback_font_, spdlog::fmt_lib::format(  // 상세 표시 목록.
      "{} decks   {} cells wide   {} modules   {} residents   {:.1f} t",
      map.DeckCount(), map.CabinWidth(), map.Specs().size(), map.Residents(), map.ReferenceMass()), 18);
  details.setPosition({32.f, 63.f});
  target.draw(details);
  sf::Text controls(fallback_font_, "Left / Right: example   Enter: overview   V: return", 17);  // 조작 키.
  controls.setPosition({32.f, scene.view_size_.y - 50.f});
  target.draw(controls);
}

void PlayerUI::Draw(const PlayScene& scene, sf::RenderTarget& target) const
{
  const auto world_view = target.getView();  // 게임 지형 카메라가 보는 영역.
  DrawMiniMap(
      target, scene.world_, world_view, scene.view_size_, fallback_font_,
      scene.fortress_.Position() + scene.fortress_.Size() / 2.f, !scene.fractional_zoom_for_tests_);
  framework::UICamera::Apply(target, scene.view_size_, !scene.fractional_zoom_for_tests_);
  if (showing_operations_)
  {
    const auto bounds = OperationsPanelBounds();  // 영역 경계.
    sf::RectangleShape panel(bounds.size);  // 화면 패널.
    panel.setPosition(bounds.position);
    panel.setFillColor(sf::Color(18, 25, 39, 235));
    target.draw(panel);
    target.draw(operations_hud_);
  }
  target.draw(drive_hud_);
  target.setView(world_view);
}
}  // namespace game
