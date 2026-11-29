/*=====================================================================
 * Resources | 텍스처, 폰트, 효과음 버퍼를 필요할 때 읽고 캐시한다.
 * GetTexture(), GetFont(), GetSoundBuffer()는 같은 경로의 리소스를 재사용한다.
 * 반환된 참조는 Resources가 살아 있는 동안 유효하다. 로드에 실패하면 예외를
 * 던진다.
 *==================================================================== */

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
  void Clear();

  const sf::Texture& GetTexture(const std::filesystem::path& path);
  const sf::Font& GetFont(const std::filesystem::path& path);
  const sf::SoundBuffer& GetSoundBuffer(const std::filesystem::path& path);
  [[nodiscard]] std::filesystem::path Resolve(
      const std::filesystem::path& path) const;

 private:
  std::filesystem::path root_;
  std::map<std::filesystem::path, sf::Texture> textures_;
  std::map<std::filesystem::path, sf::Font> fonts_;
  std::map<std::filesystem::path, sf::SoundBuffer> sounds_;
};
}  // namespace framework

#endif
