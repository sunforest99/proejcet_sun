// 게임 데이터의 JSON 문법, 스키마 버전, 필드 타입을 검사한다.

#include "JsonAsset.h"

#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string>

namespace game
{
JsonAsset::JsonAsset(const std::filesystem::path& path, int schema_version) : path_(path)  // 모듈 카탈로그, 성채 예시, 애니메이션 로더가 버전이 있는 JSON을 읽을 때 사용한다.
{
  std::ifstream input(path);                // 조작 입력이며 다음 처리 조건을 판단할 때 읽는다.
  if (!input) Fail("cannot open JSON");
  Json::CharReaderBuilder options;          // 비교할 선택지이며 다음 처리 조건을 판단할 때 읽는다.
  options["allowComments"] = false;
  options["allowTrailingCommas"] = false;
  options["failIfExtra"] = true;
  options["rejectDupKeys"] = true;
  std::string errors;                       // 실패 원인 목록이며 다음 처리 조건을 판단할 때 읽는다.
  if (!Json::parseFromStream(options, input, &root_, &errors))
    Fail(errors);
  if (Integer(root_, "schema_version") != schema_version)
    Fail("unsupported schema_version");
}

const Json::Value& JsonAsset::Field(const Json::Value& object, const char* key) const  // 누락된 필드 검사와 경로가 포함된 오류 처리를 여러 타입의 접근자가 공유한다.
{
  if (!object.isObject() || !object.isMember(key))
    Fail(std::string("missing field: ") + key);
  return object[key];
}

const Json::Value& JsonAsset::Array(const Json::Value& object, const char* key) const  // 모듈 목록과 성채 예시 목록이 목록 필드를 꺼낼 때 사용한다.
{
  const auto& field = Field(object, key);   // 형식 검사를 거쳐 요청한 타입으로 반환할 JSON 필드.
  if (!field.isArray()) Fail(std::string("expected array: ") + key);
  return field;
}

const Json::Value& JsonAsset::Object(const Json::Value& object, const char* key) const  // 카탈로그와 애니메이션 로더가 하위 설정 객체를 읽을 때 사용한다.
{
  const auto& field = Field(object, key);   // 형식 검사를 거쳐 요청한 타입으로 반환할 JSON 필드.
  if (!field.isObject()) Fail(std::string("expected object: ") + key);
  return field;
}

int JsonAsset::Integer(const Json::Value& object, const char* key) const  // JSON 정수 읽기.
{
  const auto& field = Field(object, key);   // 형식 검사를 거쳐 요청한 타입으로 반환할 JSON 필드.
  if (!field.isInt()) Fail(std::string("expected integer: ") + key);
  return field.asInt();
}

float JsonAsset::Number(const Json::Value& object, const char* key) const  // JSON 실수 또는 정수 값을 실수로 읽기.
{
  const auto& field = Field(object, key);   // 형식 검사를 거쳐 요청한 타입으로 반환할 JSON 필드.
  if (!field.isNumeric() || !std::isfinite(field.asFloat()))
    Fail(std::string("expected finite number: ") + key);
  return field.asFloat();
}

std::string JsonAsset::String(const Json::Value& object, const char* key) const  // JSON 문자열 읽기.
{
  const auto& field = Field(object, key);   // 형식 검사를 거쳐 요청한 타입으로 반환할 JSON 필드.
  if (!field.isString()) Fail(std::string("expected string: ") + key);
  return field.asString();
}

bool JsonAsset::Boolean(const Json::Value& object, const char* key) const  // JSON 참·거짓 값 읽기.
{
  const auto& field = Field(object, key);   // 형식 검사를 거쳐 요청한 타입으로 반환할 JSON 필드.
  if (!field.isBool()) Fail(std::string("expected boolean: ") + key);
  return field.asBool();
}

void JsonAsset::Fail(std::string_view message) const  // JSON 접근자와 각 게임 데이터 로더에서 파일 경로를 포함한 검증 오류를 보고한다.
{
  throw std::runtime_error(path_.u8string() + ": " + std::string(message));
}
}  // namespace game
