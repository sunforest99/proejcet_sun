// 게임 실행 진입점이다. 일반 실행은 메뉴를 열고 --check는 내장 검사를 실행한다.

#include <spdlog/cfg/env.h>
#include <spdlog/spdlog.h>

#include <exception>
#include <filesystem>
#include <memory>
#include <string_view>

#include "framework/Game.h"
#include "game/scenes/MenuScene.h"
#include "game/scenes/TestScene.h"

int main(int argc, char** argv)             // 게임 창을 열고 메뉴 또는 내장 검사 시작.
{
  try
  {
    spdlog::cfg::load_env_levels();
    const bool checking = argc > 1 && std::string_view(argv[1]) == "--check";  // 자동 검사는 픽셀 검증에 사용하는 고정 해상도로 창을 연다.
    framework::Game app{                    // 게임 앱이며 내장 검사에 전달한다.
        std::filesystem::path(PROJECT_SUN_TEST_ASSETS),
        checking ? sf::Vector2u(800, 600) : sf::Vector2u(1344, 768)};
    if (checking)
    {
      game::TestScene::RunChecks(app);
      return 0;
    }
    app.Run(std::make_unique<game::MenuScene>(app));
  }
  catch (const std::exception& error)       // 실패 원인.
  {
    spdlog::error("Game failed: {}", error.what());
    return 1;
  }
}
