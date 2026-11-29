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
const Resource& GetOrLoad(std::map<std::filesystem::path, Resource>& cache,
                          const std::filesystem::path& path)
{
  try
  {
    const auto [entry, inserted] = cache.try_emplace(path, path);
    if (inserted && spdlog::should_log(spdlog::level::debug))
      spdlog::debug("Asset loaded: {}", path.u8string());
    return entry->second;
  }
  catch (const sf::Exception& error)
  {
    throw std::runtime_error("Could not load asset " + path.u8string() + ": " +
                             error.what());
  }
}
}  // namespace

Resources::Resources(std::filesystem::path root) : root_(std::move(root)) {}

std::filesystem::path Resources::Resolve(
    const std::filesystem::path& path) const
{
  return (root_ / path).lexically_normal();
}

void Resources::Clear()
{
  sounds_.clear();
  fonts_.clear();
  textures_.clear();
}

const sf::Texture& Resources::GetTexture(const std::filesystem::path& path)
{
  return GetOrLoad(textures_, Resolve(path));
}

const sf::Font& Resources::GetFont(const std::filesystem::path& path)
{
  return GetOrLoad(fonts_, Resolve(path));
}

const sf::SoundBuffer& Resources::GetSoundBuffer(
    const std::filesystem::path& path)
{
  return GetOrLoad(sounds_, Resolve(path));
}
}  // namespace framework
