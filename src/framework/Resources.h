#ifndef FRAMEWORK_RESOURCES_H_
#define FRAMEWORK_RESOURCES_H_

#include <SFML/Audio/SoundBuffer.hpp>
#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/Texture.hpp>

#include <filesystem>
#include <map>

namespace framework
{
class Resources
{
 public:
  explicit Resources(std::filesystem::path root = {});

  const sf::Texture& GetTexture(const std::filesystem::path& path);
  const sf::Font& GetFont(const std::filesystem::path& path);
  const sf::SoundBuffer& GetSoundBuffer(const std::filesystem::path& path);
  [[nodiscard]] std::filesystem::path Resolve(const std::filesystem::path& path) const;

 private:
  std::filesystem::path root_;
  std::map<std::filesystem::path, sf::Texture> textures_;
  std::map<std::filesystem::path, sf::Font> fonts_;
  std::map<std::filesystem::path, sf::SoundBuffer> sounds_;
};
}  // namespace framework

#endif
