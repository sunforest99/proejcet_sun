#include "JsonAsset.h"

#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string>

namespace game
{
JsonAsset::JsonAsset(const std::filesystem::path& path, int schema_version) : path_(path)
{
  std::ifstream input(path);
  if (!input) Fail("cannot open JSON");
  Json::CharReaderBuilder options;
  options["allowComments"] = false;
  options["allowTrailingCommas"] = false;
  options["failIfExtra"] = true;
  options["rejectDupKeys"] = true;
  std::string errors;
  if (!Json::parseFromStream(options, input, &root_, &errors))
    Fail(errors);
  if (Integer(root_, "schema_version") != schema_version)
    Fail("unsupported schema_version");
}

const Json::Value& JsonAsset::Field(const Json::Value& object, const char* key) const
{
  if (!object.isObject() || !object.isMember(key))
    Fail(std::string("missing field: ") + key);
  return object[key];
}

const Json::Value& JsonAsset::Array(const Json::Value& object, const char* key) const
{
  const auto& field = Field(object, key);
  if (!field.isArray()) Fail(std::string("expected array: ") + key);
  return field;
}

const Json::Value& JsonAsset::Object(const Json::Value& object, const char* key) const
{
  const auto& field = Field(object, key);
  if (!field.isObject()) Fail(std::string("expected object: ") + key);
  return field;
}

int JsonAsset::Integer(const Json::Value& object, const char* key) const
{
  const auto& field = Field(object, key);
  if (!field.isInt()) Fail(std::string("expected integer: ") + key);
  return field.asInt();
}

float JsonAsset::Number(const Json::Value& object, const char* key) const
{
  const auto& field = Field(object, key);
  if (!field.isNumeric() || !std::isfinite(field.asFloat()))
    Fail(std::string("expected finite number: ") + key);
  return field.asFloat();
}

std::string JsonAsset::String(const Json::Value& object, const char* key) const
{
  const auto& field = Field(object, key);
  if (!field.isString()) Fail(std::string("expected string: ") + key);
  return field.asString();
}

bool JsonAsset::Boolean(const Json::Value& object, const char* key) const
{
  const auto& field = Field(object, key);
  if (!field.isBool()) Fail(std::string("expected boolean: ") + key);
  return field.asBool();
}

void JsonAsset::Fail(std::string_view message) const
{
  throw std::runtime_error(path_.u8string() + ": " + std::string(message));
}
}  // namespace game
