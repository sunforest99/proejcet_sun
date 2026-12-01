#ifndef GAME_TEST_SCENE_H_
#define GAME_TEST_SCENE_H_

namespace framework
{
class Game;
}

namespace game
{
class TestScene
{
 public:
  static void RunChecks(framework::Game& game);  // --check의 테스트 진입점.
};
}  // namespace game

#endif
