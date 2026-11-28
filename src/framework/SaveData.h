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
