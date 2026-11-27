#ifndef AUDIO_H_
#define AUDIO_H_

#include <SFML/Audio/Music.hpp>
#include <SFML/Audio/Sound.hpp>
#include <SFML/Audio/SoundBuffer.hpp>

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

  void play() { sound_.play(); }
  void pause() { sound_.pause(); }
  void stop() { sound_.stop(); }
  void setVolume(float volume) { sound_.setVolume(volume); }
  void setLooping(bool loop) { sound_.setLooping(loop); }

 private:
  sf::SoundBuffer buffer_;
  sf::Sound sound_;
};
}  // namespace framework

#endif