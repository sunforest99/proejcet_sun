/*=====================================================================
 * Audio | 짧은 효과음을 파일에서 읽어 재생한다.
 * Play(), Pause(), Stop()으로 재생을 제어하고 SetVolume()은 0~100을 받는다.
 * 긴 배경음악은 Audio::Music으로 파일을 열어 스트리밍한다.
 *==================================================================== */

#ifndef AUDIO_H_
#define AUDIO_H_

#include <SFML/Audio/Music.hpp>
#include <SFML/Audio/Sound.hpp>
#include <SFML/Audio/SoundBuffer.hpp>
#include <filesystem>

namespace framework
{
class Audio
{
 public:
  using Music = sf::Music;

  explicit Audio(const std::filesystem::path& path)
      : buffer_(path), sound_(buffer_)
  {
  }

  Audio(const Audio&) = delete;
  Audio& operator=(const Audio&) = delete;

  void Play() { sound_.play(); }
  void Pause() { sound_.pause(); }
  void Stop() { sound_.stop(); }
  void SetVolume(float volume) { sound_.setVolume(volume); }
  void SetLooping(bool loop) { sound_.setLooping(loop); }

 private:
  sf::SoundBuffer buffer_;
  sf::Sound sound_;
};
}  // namespace framework

#endif