#ifndef FORTRESSBUILD_H_
#define FORTRESSBUILD_H_

#include <SFML/System/Vector2.hpp>
#include <string_view>

namespace game
{
class Fortress;
class FortressMap;
struct ModuleSpec;

class FortressBuild
{
 public:
  [[nodiscard]] bool IsBuilding() const { return build_job_.spec != nullptr; }
  [[nodiscard]] float BuildSeconds() const;
  void Advance(Fortress& fortress, float seconds);
  bool FinishBuild(Fortress& fortress);
  [[nodiscard]] std::string_view BuildIssue(const Fortress& fortress, const ModuleSpec& spec, sf::Vector2i cell) const;
  std::string_view Build(Fortress& fortress, const ModuleSpec& spec, sf::Vector2i cell);
  std::string_view RemoveModule(Fortress& fortress, sf::Vector2i cell);
  std::string_view AddDeck(Fortress& fortress);
  [[nodiscard]] std::string_view PlatformIssue(const Fortress& fortress, sf::Vector2i first, sf::Vector2i last) const;
  std::string_view BuildPlatform(Fortress& fortress, sf::Vector2i first, sf::Vector2i last);
  [[nodiscard]] std::string_view HullEditIssue(const Fortress& fortress, sf::Vector2i cell, bool place) const;
  std::string_view EditHull(Fortress& fortress, sf::Vector2i cell, bool place);

 private:
  std::string_view PlanPlatform(const Fortress& fortress, FortressMap& plan, sf::Vector2i first, sf::Vector2i last) const;
  struct BuildJob  // 동시에 하나를 처리하는 설치 작업이다. spec이 비어 있으면
                   // 대기 중인 모듈이 없다. cell은 성채 로컬 타일, remaining은
                   // 정박 중 작업에 필요한 실제 시간(초)이다.
  {
    const ModuleSpec* spec = nullptr;  // 모듈 정의.
    sf::Vector2i cell;                 // 타일 칸.
    float remaining = 0.f;             // 남은.
  };

  BuildJob build_job_{};  // 모듈 건설이 시작하고 성채 운영 진행이 남은 시간을
                          // 줄이며 공사 완료 처리가 설치하거나 환불한다.
};
}  // namespace game
#endif
