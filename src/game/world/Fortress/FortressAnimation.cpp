#include "FortressAnimation.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

#include "framework/Resources.h"
#include "game/data/JsonAsset.h"

namespace game
{
namespace
{
FortressArt LoadFortressArt(framework::Resources& resources)  // JSON의 프레임 크기와 발자국 영역을 검사한 뒤 리소스 캐시에서 시트를 가져온다.
{
  FortressArt art{resources.GetTexture("atlas_hull.png"), resources.GetTexture("atlas_mod.png"), {}};  // 그리기에 사용할 이미지 자료이며 다음 처리 조건을 판단할 때 읽는다.
  const JsonAsset source(resources.Resolve("module_animation/index.json"), 1);  // 입력 데이터이며 다음 처리 조건을 판단할 때 읽는다.
  const auto& clips = source.Object(source.Root(), "clips");  // 애니메이션 프레임 묶음 목록.
  for (auto clip_entry = clips.begin(); clip_entry != clips.end(); ++clip_entry)  // 애니메이션 프레임 묶음 항목.
  {
    const auto module_id = clip_entry.name();  // 모듈 식별자.
    const auto& definition = *clip_entry;   // 설정 데이터.
    const auto sheet_file = source.String(definition, "sheet");  // 프레임 이미지 모음 파일이며 다음 처리 조건을 판단할 때 읽는다.
    if (sheet_file.empty() || std::filesystem::path(sheet_file).filename().string() != sheet_file ||
        std::filesystem::path(sheet_file).extension() != ".png")
      source.Fail("invalid sheet filename for " + module_id);

    const auto& size = source.Object(definition, "frame_size_px");  // 크기.
    const auto& foot = source.Object(definition, "footprint_px");  // 발 좌표.
    ModuleAnimation clip{};                 // 애니메이션 프레임 묶음이며 다음 처리 조건을 판단할 때 읽는다.
    clip.frame_size = {source.Integer(size, "width"), source.Integer(size, "height")};
    clip.columns = source.Integer(definition, "columns");
    clip.frame_count = source.Integer(definition, "frame_count");
    clip.fps = source.Integer(definition, "fps");
    clip.footprint = {{source.Integer(foot, "x"), source.Integer(foot, "y")},
                      {source.Integer(foot, "width"), source.Integer(foot, "height")}};
    if (clip.frame_size.x <= 0 || clip.frame_size.y <= 0 || clip.columns <= 0 ||
        clip.frame_count <= 0 || clip.fps <= 0 || clip.footprint.size.x <= 0 ||
        clip.footprint.size.y <= 0 ||
        !sf::IntRect({}, clip.frame_size).contains(clip.footprint.position) ||
        clip.footprint.size.x > clip.frame_size.x - clip.footprint.position.x ||
        clip.footprint.size.y > clip.frame_size.y - clip.footprint.position.y)
      source.Fail("invalid module animation: " + module_id);
    clip.sheet = &resources.GetTexture("module_animation/" + sheet_file);
    const auto sheet = sf::Vector2i(clip.sheet->getSize());  // 프레임 이미지 모음이며 다음 처리 조건을 판단할 때 읽는다.
    if (clip.columns > sheet.x / clip.frame_size.x ||
        (clip.frame_count - 1) / clip.columns >= sheet.y / clip.frame_size.y ||
        !art.animations.emplace(module_id, clip).second)
      source.Fail("invalid module animation sheet: " + module_id);
  }
  if (art.animations.empty()) source.Fail("clips is empty");
  for (const auto& module : ModuleCatalog())  // 모듈이며 다음 처리 조건을 판단할 때 읽는다.
    if (module.sprite.size.x == 0 && art.animations.count(module.id) == 0)
      source.Fail("missing animation for " + module.id);
  return art;
}

}  // namespace

FortressAnimation::FortressAnimation(framework::Resources& resources)
    : art_(LoadFortressArt(resources))
{
}

void FortressAnimation::Update(float delta_seconds)
{
  art_.animation_time = art_.animation_time + std::max(0.f, delta_seconds);
}
}  // namespace game
