#ifndef GAME_DATA_JSON_ASSET_H_
#define GAME_DATA_JSON_ASSET_H_

#include <json/json.h>

#include <filesystem>
#include <string_view>

namespace game
{
class JsonAsset                             // 게임 설정 파일 하나를 읽고 필수 필드를 검사한다. 오류 메시지에는 파일 경로가 들어간다.
{
 public:
  JsonAsset(const std::filesystem::path& path, int schema_version);  // JSON 파일을 읽고 지원하는 형식 버전인지 확인한다.

  [[nodiscard]] const Json::Value& Root() const { return root_; }  // 검증한 JSON 최상위 값 조회.
  [[nodiscard]] const Json::Value& Array(const Json::Value& object, const char* key) const;  // JSON 배열 읽기.
  [[nodiscard]] const Json::Value& Object(const Json::Value& object, const char* key) const;  // JSON 객체 읽기.
  [[nodiscard]] int Integer(const Json::Value& object, const char* key) const;  // JSON 정수 읽기.
  [[nodiscard]] float Number(const Json::Value& object, const char* key) const;  // JSON 실수 또는 정수 값을 실수로 읽기.
  [[nodiscard]] std::string String(const Json::Value& object, const char* key) const;  // JSON 문자열 읽기.
  [[nodiscard]] bool Boolean(const Json::Value& object, const char* key) const;  // JSON 참·거짓 값 읽기.
  [[noreturn]] void Fail(std::string_view message) const;  // 파일 경로와 함께 데이터 오류 보고.

 private:
  [[nodiscard]] const Json::Value& Field(const Json::Value& object, const char* key) const;  // JSON 필수 필드 읽기.
  std::filesystem::path path_;              // path_는 오류 보고에 쓰고 root_는 파싱한 JSON과 필드 참조의 수명을 관리한다.
                                            // 파일 경로와 함께 데이터 오류 보고에서 어떤 파일에 오류가 있는지 표시한다.
  Json::Value root_;                        // 생성자가 채우며 JSON 최상위 값로 읽은 값을 카탈로그와 배치 로더가 검사한다.
};
}  // namespace game

#endif
