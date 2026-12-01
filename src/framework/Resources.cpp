#include "Resources.h"

#include <spdlog/spdlog.h>

#include <SFML/System/Exception.hpp>
#include <stdexcept>
#include <utility>

namespace framework
{
namespace
{
template <typename Resource>
const Resource& GetOrLoad(std::map<std::filesystem::path, Resource>& cache,  // 캐시 값을 재사용하거나 리소스 최초 로드.
                          const std::filesystem::path& path)  // 파일 경로.
{
  try
  {
    const auto [entry, inserted] = cache.try_emplace(path, path);
    if (inserted && spdlog::should_log(spdlog::level::debug))
      spdlog::debug("Asset loaded: {}", path.u8string());
    return entry->second;
  }
  catch (const sf::Exception& error)        // 실패 원인.
  {
    throw std::runtime_error("Could not load asset " + path.u8string() + ": " +
                             error.what());
  }
}
}  // namespace

Resources::Resources(std::filesystem::path root) : root_(std::move(root)) {}  // 리소스를 조회할 기준 폴더를 보관한다.

std::filesystem::path Resources::Resolve(   // 자산 기준 경로와 상대 경로를 결합.
    const std::filesystem::path& path) const  // 파일 경로.
{
  return (root_ / path).lexically_normal();
}

void Resources::Clear()                     // 캐시에 보관한 리소스 해제.
{
  sounds_.clear();
  fonts_.clear();
  textures_.clear();
}

const sf::Texture& Resources::GetTexture(const std::filesystem::path& path)  // 캐시에서 텍스처를 조회하거나 로드.
{
  return GetOrLoad(textures_, Resolve(path));
}

const sf::Font& Resources::GetFont(const std::filesystem::path& path)  // 캐시에서 폰트를 조회하거나 로드.
{
  return GetOrLoad(fonts_, Resolve(path));
}

const sf::SoundBuffer& Resources::GetSoundBuffer(  // 캐시에서 효과음 버퍼를 조회하거나 로드.
    const std::filesystem::path& path)      // 파일 경로.
{
  return GetOrLoad(sounds_, Resolve(path));
}
}  // namespace framework
