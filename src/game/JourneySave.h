#ifndef GAME_JOURNEY_SAVE_H_
#define GAME_JOURNEY_SAVE_H_

#include <filesystem>
#include <memory>
#include <string_view>

namespace framework
{
class Game;
}

namespace game
{
class PlayScene;

class JourneySave
{
 public:
  static std::filesystem::path DefaultPath();
  static std::string_view Write(const PlayScene& scene, const std::filesystem::path& path);
  static std::unique_ptr<PlayScene> Read(framework::Game& game, const std::filesystem::path& path);
};
}  // namespace game

#endif
