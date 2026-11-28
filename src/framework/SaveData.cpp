#include "SaveData.h"

#include <spdlog/spdlog.h>

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <istream>
#include <string>
#include <system_error>
#include <utility>

namespace framework
{
namespace
{
constexpr const char* version = "project_sun_save_v1";

bool ReadQuoted(std::istream& input, std::string& value)
{
  return (input >> std::ws).peek() == '"' &&
         static_cast<bool>(input >> std::quoted(value));
}
}  // namespace

bool SaveData::Save(const std::filesystem::path& path) const
{
  auto directory = path;
  directory += ".tmp";
  std::error_code error;
  if (!std::filesystem::create_directory(directory, error))
  {
    spdlog::warn("Could not reserve save directory {}: {}",
                 directory.u8string(),
                 error ? error.message() : "already exists");
    return false;
  }

  const auto temporary = directory / "data";
  std::ofstream output(temporary, std::ios::binary | std::ios::trunc);

  output << version << '\n';
  for (const auto& [key, value] : values_)
    output << std::quoted(key) << ' ' << std::quoted(value) << '\n';

  output.close();
  bool saved = false;
  if (output)
  {
    std::filesystem::rename(temporary, path, error);
    saved = !error;
    if (error)
      spdlog::warn("Could not replace save file {}: {}", path.u8string(),
                   error.message());
  }
  else
  {
    spdlog::warn("Could not write temporary save file {}",
                 temporary.u8string());
  }

  std::filesystem::remove(temporary, error);
  std::filesystem::remove(directory, error);
  if (error)
    spdlog::warn("Could not clean up save directory {}: {}",
                 directory.u8string(), error.message());

  if (saved && spdlog::should_log(spdlog::level::debug))
    spdlog::debug("Save written: {}", path.u8string());
  return saved;
}

bool SaveData::Load(const std::filesystem::path& path)
{
  std::ifstream input(path, std::ios::binary);
  if (!input)
  {
    spdlog::warn("Could not open save file {}", path.u8string());
    return false;
  }

  std::string header;
  if (!std::getline(input, header) || header != version)
  {
    spdlog::warn("Invalid save header in {}", path.u8string());
    return false;
  }

  decltype(values_) loaded;
  while ((input >> std::ws).peek() != std::char_traits<char>::eof())
  {
    std::string key;
    std::string value;
    if (!ReadQuoted(input, key) || !ReadQuoted(input, value))
    {
      spdlog::warn("Invalid save entry in {}", path.u8string());
      return false;
    }

    if (!loaded.emplace(std::move(key), std::move(value)).second)
    {
      spdlog::warn("Duplicate save key in {}", path.u8string());
      return false;
    }
  }

  if (input.bad() || !input.eof())
  {
    spdlog::warn("Could not finish reading save file {}", path.u8string());
    return false;
  }

  values_ = std::move(loaded);
  if (spdlog::should_log(spdlog::level::debug))
    spdlog::debug("Save loaded: {}", path.u8string());
  return true;
}
}  // namespace framework
