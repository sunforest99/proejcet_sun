#ifndef GAME_DATA_JSON_ASSET_H_
#define GAME_DATA_JSON_ASSET_H_

#include <json/json.h>

#include <filesystem>
#include <string_view>

namespace game
{
class JsonAsset
{
 public:
  JsonAsset(const std::filesystem::path& path, int schema_version);

  [[nodiscard]] const Json::Value& Root() const { return root_; }
  [[nodiscard]] const Json::Value& Array(const Json::Value& object, const char* key) const;
  [[nodiscard]] const Json::Value& Object(const Json::Value& object, const char* key) const;
  [[nodiscard]] int Integer(const Json::Value& object, const char* key) const;
  [[nodiscard]] float Number(const Json::Value& object, const char* key) const;
  [[nodiscard]] std::string String(const Json::Value& object, const char* key) const;
  [[nodiscard]] bool Boolean(const Json::Value& object, const char* key) const;
  [[noreturn]] void Fail(std::string_view message) const;

 private:
  [[nodiscard]] const Json::Value& Field(const Json::Value& object, const char* key) const;
  std::filesystem::path path_;
  Json::Value root_;
};
}  // namespace game

#endif
