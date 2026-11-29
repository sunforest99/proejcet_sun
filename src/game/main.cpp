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
    const bool checking = argc > 1 && std::string_view(argv[1]) == "--check";
    framework::Game app{std::filesystem::path(PROJECT_SUN_TEST_ASSETS),
                        checking ? sf::Vector2u(800, 600) : sf::Vector2u(1344, 768)};
    if (checking)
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
