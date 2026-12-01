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
class Resources                             // 파일 경로별로 SFML 리소스를 보관하는 캐시다.
{
 public:
  explicit Resources(std::filesystem::path root = {});  // 리소스를 조회할 기준 폴더를 보관한다.
  void Clear();                             // 캐시에 보관한 리소스 해제.

  const sf::Texture& GetTexture(const std::filesystem::path& path);  // 캐시에서 텍스처를 조회하거나 로드.
  const sf::Font& GetFont(const std::filesystem::path& path);  // 캐시에서 폰트를 조회하거나 로드.
  const sf::SoundBuffer& GetSoundBuffer(const std::filesystem::path& path);  // 캐시에서 효과음 버퍼를 조회하거나 로드.
  [[nodiscard]] std::filesystem::path Resolve(  // 자산 기준 경로와 상대 경로를 결합.
      const std::filesystem::path& path) const;  // 파일 경로.

 private:
  std::filesystem::path root_;              // 리소스 상대 경로를 찾을 기준 폴더.
  std::map<std::filesystem::path, sf::Texture> textures_;  // 텍스처 목록.
  std::map<std::filesystem::path, sf::Font> fonts_;  // 폰트 목록.
  std::map<std::filesystem::path, sf::SoundBuffer> sounds_;  // 효과음 캐시.
};
}  // namespace framework

#endif
