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
class SaveData                              // 문자열 이름과 값을 파일에 저장하는 객체다.
{
 public:
  std::map<std::string, std::string> values_;  // 읽은 값 목록.

  [[nodiscard]] bool Save(const std::filesystem::path& path) const;  // 문자열 데이터를 임시 파일을 거쳐 저장.
  [[nodiscard]] bool Load(const std::filesystem::path& path);  // 파일의 형식을 검증해 저장했던 값을 복원한다.
};
}  // namespace framework

#endif
