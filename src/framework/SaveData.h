#ifndef SAVEDATA_H_
#define SAVEDATA_H_

namespace framework
{
class SaveData
{
 public:
  std::map<std::string, std::string> values_;

  [[nodiscard]] bool save(const std::filesystem::path& path) const;
  [[nodiscard]] bool load(const std::filesystem::path& path);
};
}  // namespace framework

#endif
