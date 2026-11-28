#include <spdlog/cfg/env.h>
#include <spdlog/spdlog.h>

#include <exception>
#include <filesystem>
#include <memory>
#include <string_view>

#include "game/scenes/MenuScene.h"
#include "game/scenes/TestScene.h"
#include "framework/Game.h"

int main(int argc, char** argv)
{
  try
  {
    spdlog::cfg::load_env_levels();
    framework::Game app{std::filesystem::path(PROJECT_SUN_TEST_ASSETS)};
    if (argc > 1 && std::string_view(argv[1]) == "--check")
    {
      game::TestScene::RunChecks(app);
      return 0;
    }
    app.Run(std::make_unique<game::MenuScene>(app));
  }
  catch (const std::exception& error)
  {
    spdlog::error("Game failed: {}", error.what());
    return 1;
  }
}
