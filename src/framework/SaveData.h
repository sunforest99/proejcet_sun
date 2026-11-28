/*=====================================================================
 * SaveData | 점수와 설정 등을 문자열 키와 값으로 저장한다.
 * values_에 값을 넣고 Save(path)로 저장한 뒤 Load(path)로 읽는다.
 * 두 함수 모두 성공하면 true를 반환한다. Load()가 실패하면 기존 values_가
 * 유지된다.
 *==================================================================== */

#ifndef SAVEDATA_H_
#define SAVEDATA_H_

#include <filesystem>
#include <map>
#include <string>

namespace framework
{
class SaveData
{
 public:
  std::map<std::string, std::string> values_;

  [[nodiscard]] bool Save(const std::filesystem::path& path) const;
  [[nodiscard]] bool Load(const std::filesystem::path& path);
};
}  // namespace framework

#endif
