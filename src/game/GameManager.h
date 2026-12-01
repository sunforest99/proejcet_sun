#ifndef GAMEMANAGER_H_
#define GAMEMANAGER_H_

namespace game
{

class GameManager
{
 public:
  GameManager() = default;
  GameManager(const GameManager&) = delete;
  GameManager& operator=(const GameManager&) = delete;

 public:
  static GameManager& getInsetance()
  {
    static GameManager s;
    return s;
  }

  int day = 1;  
  int minute = 360;

  bool AdvanceTick();
};

}  // namespace game
#endif