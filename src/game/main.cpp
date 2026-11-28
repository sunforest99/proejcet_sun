#include <memory>

#include "MenuScene.h"
#include "framework/Game.h"

int main()
{
  framework::Game app;
  app.Run(std::make_unique<game::MenuScene>(app));
}
