#include "SaveData.h"

#include <spdlog/spdlog.h>

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <istream>
#include <random>
#include <string>
#include <system_error>
#include <utility>

namespace framework
{
namespace
{
constexpr const char* version = "project_sun_save_v1";  // 파일 형식 버전.

bool ReadQuoted(std::istream& input, std::string& value)  // 저장 파일의 따옴표로 둘러싼 문자열 읽기.
{
  return (input >> std::ws).peek() == '"' &&
         static_cast<bool>(input >> std::quoted(value));
}
}  // namespace

bool SaveData::Save(const std::filesystem::path& path) const  // 문자열 데이터를 임시 파일을 거쳐 저장.
{
  auto directory = path;                    // 폴더 경로이며 다음 처리 조건을 판단할 때 읽는다.
  // Reserve a directory per write so an interrupted write cannot block future saves.
  std::random_device nonce;
  directory += ".tmp." + std::to_string(nonce()) + "." + std::to_string(nonce());
  std::error_code error;                    // 실패 원인이며 다음 처리 조건을 판단할 때 읽는다.
  if (!std::filesystem::create_directory(directory, error))
  {
    spdlog::warn("Could not reserve save directory {}: {}",
                 directory.u8string(),
                 error ? error.message() : "already exists");
    return false;
  }

  const auto temporary = directory / "data";  // 최종 저장 파일로 이름을 바꾸기 전에 내용을 쓰는 임시 파일.
  std::ofstream output(temporary, std::ios::binary | std::ios::trunc);  // 출력.

  output << version << '\n';
  for (const auto& [key, value] : values_)
    output << std::quoted(key) << ' ' << std::quoted(value) << '\n';

  output.close();
  bool saved = false;                       // 저장 성공 여부이며 다음 처리 조건을 판단할 때 읽는다.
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

bool SaveData::Load(const std::filesystem::path& path)  // 파일의 형식을 검증해 저장했던 값을 복원한다.
{
  std::ifstream input(path, std::ios::binary);  // 조작 입력이며 다음 처리 조건을 판단할 때 읽는다.
  if (!input)
  {
    spdlog::warn("Could not open save file {}", path.u8string());
    return false;
  }

  std::string header;                       // 파일 형식 머리글이며 다음 처리 조건을 판단할 때 읽는다.
  if (!std::getline(input, header) || header != version)
  {
    spdlog::warn("Invalid save header in {}", path.u8string());
    return false;
  }

  decltype(values_) loaded;                 // 읽어들인 데이터이며 다음 처리 조건을 판단할 때 읽는다.
  while ((input >> std::ws).peek() != std::char_traits<char>::eof())
  {
    std::string key;                        // 키.
    std::string value;                      // 읽은 값이며 다음 처리 조건을 판단할 때 읽는다.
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
