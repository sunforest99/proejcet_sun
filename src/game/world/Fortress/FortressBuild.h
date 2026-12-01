#ifndef FORTRESSBUILD_H_
#define FORTRESSBUILD_H_

#include <SFML/System/Vector2.hpp>
#include <cstddef>
#include <optional>
#include <string_view>

namespace game
{
class Fortress;
class FortressMap;
struct ModuleSpec;

class FortressBuild
{
 public:
  FortressBuild();

  struct ToolState
  {
    std::size_t selected_module = 0;  // 모듈 카탈로그에서 현재 선택한 항목.
    bool building = false;  // 플레이어가 건설 모드를 열었는지 표시.
    bool editing_hull = false;  // 클릭으로 선체를 편집할지 결정.
    bool placing_platform = false;  // 클릭 두 번으로 발판을 놓을지 결정.
    std::optional<sf::Vector2i> platform_start;  // 발판의 첫 클릭 타일.
  };

  ToolState& Tools() { return tools_; }
  [[nodiscard]] const ToolState& Tools() const { return tools_; }
  [[nodiscard]] const std::optional<sf::Vector2i>& PreviewCell() const { return build_cell_; }
  void SetPreviewCell(std::optional<sf::Vector2i> cell) { build_cell_ = cell; }
  [[nodiscard]] bool IsBuilding() const { return build_job_.spec != nullptr; }
  [[nodiscard]] float BuildSeconds() const;
  [[nodiscard]] std::string_view BuildIssue(const Fortress& fortress, const ModuleSpec& spec, sf::Vector2i cell) const;
  std::string_view Build(Fortress& fortress, const ModuleSpec& spec, sf::Vector2i cell);
  std::string_view RemoveModule(Fortress& fortress, sf::Vector2i cell);
  std::string_view AddDeck(Fortress& fortress);
  [[nodiscard]] std::string_view PlatformIssue(const Fortress& fortress, sf::Vector2i first, sf::Vector2i last) const;
  std::string_view BuildPlatform(Fortress& fortress, sf::Vector2i first, sf::Vector2i last);
  [[nodiscard]] std::string_view HullEditIssue(const Fortress& fortress, sf::Vector2i cell, bool place) const;
  std::string_view EditHull(Fortress& fortress, sf::Vector2i cell, bool place);

 private:
  friend class Fortress;
  void Advance(Fortress& fortress, float seconds);
  bool FinishBuild(Fortress& fortress);
  std::string_view PlanPlatform(const Fortress& fortress, FortressMap& plan, sf::Vector2i first, sf::Vector2i last) const;
  struct BuildJob  // 동시에 하나를 처리하는 설치 작업이다. spec이 비어 있으면
                   // 대기 중인 모듈이 없다. cell은 성채 로컬 타일, remaining은
                   // 정박 중 작업에 필요한 실제 시간(초)이다.
  {
    const ModuleSpec* spec = nullptr;  // 모듈 정의.
    sf::Vector2i cell;                 // 타일 칸.
    float remaining = 0.f;             // 남은.
  };

  ToolState tools_;
  std::optional<sf::Vector2i> build_cell_;  // 커서가 가리키는 성채 로컬 타일.
  BuildJob build_job_{};  // 모듈 건설이 시작하고 성채 운영 진행이 남은 시간을
                          // 줄이며 공사 완료 처리가 설치하거나 환불한다.
};
}  // namespace game
#endif
