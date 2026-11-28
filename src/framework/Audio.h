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