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
class Audio                                 // 짧은 효과음의 버퍼와 재생 상태를 함께 보관한다.
{
 public:
  using Music = sf::Music;                  // 긴 음원을 스트리밍하는 SFML 타입의 별칭이다.

  explicit Audio(const std::filesystem::path& path)  // 효과음 파일을 읽고 재생 객체에 연결한다.
      : buffer_(path), sound_(buffer_)
  {
  }

  Audio(const Audio&) = delete;             // 효과음 파일을 읽고 재생 객체에 연결한다.
  Audio& operator=(const Audio&) = delete;  // 효과음 버퍼와 재생 객체의 참조 수명을 지키기 위해 복사 대입을 금지한다.

  void Play() { sound_.play(); }            // 클립 재생 시작.
  void Pause() { sound_.pause(); }          // 효과음 일시정지.
  void Stop() { sound_.stop(); }            // 효과음 재생 정지.
  void SetVolume(float volume) { sound_.setVolume(volume); }  // 효과음 볼륨 설정.
  void SetLooping(bool loop) { sound_.setLooping(loop); }  // 효과음 반복 설정.

 private:
  sf::SoundBuffer buffer_;                  // 효과음 재생 객체가 참조하는 실제 음원 데이터.
  sf::Sound sound_;                         // 재생·정지·볼륨 조작을 받는 SFML 효과음 객체.
};
}  // namespace framework

#endif