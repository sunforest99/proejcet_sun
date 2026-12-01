cmake_minimum_required(VERSION 3.28)
project(project_sun LANGUAGES CXX)

include(FetchContent)
set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(
    SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.1.0
    GIT_SHALLOW TRUE
)
FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.17.0
    GIT_SHALLOW TRUE
)
set(JSONCPP_WITH_TESTS OFF CACHE BOOL "Build JsonCpp tests")
set(JSONCPP_WITH_POST_BUILD_UNITTEST OFF CACHE BOOL "Run JsonCpp post-build tests")
set(BUILD_OBJECT_LIBS OFF CACHE BOOL "Build JsonCpp object libraries")
FetchContent_Declare(
    jsoncpp
    GIT_REPOSITORY https://github.com/open-source-parsers/jsoncpp.git
    GIT_TAG 1.9.6
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SFML spdlog jsoncpp)

file(GLOB_RECURSE framework_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/framework/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/framework/*.h"
)
file(GLOB_RECURSE game_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.h"
)

add_library(project_sun_framework STATIC ${framework_sources})
target_include_directories(project_sun_framework PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(project_sun_framework PUBLIC cxx_std_17)
target_precompile_headers(project_sun_framework PRIVATE src/framework/pch.h)
target_link_libraries(project_sun_framework PUBLIC
    SFML::Audio
    SFML::Graphics
    SFML::Network
    SFML::Window
    SFML::System
    spdlog::spdlog
)

add_executable(project_sun ${game_sources})
target_link_libraries(project_sun PRIVATE project_sun_framework jsoncpp_static)
target_precompile_headers(project_sun PRIVATE src/framework/pch.h)

set(test_assets "${CMAKE_CURRENT_BINARY_DIR}/test-assets")
configure_file("assets/game/module_catalog.json" "${test_assets}/module_catalog_v3.json" COPYONLY)
foreach(asset IN ITEMS example_builds.json atlas_mod.png atlas_hull.png atlas_terrain.png)
    configure_file("assets/game/${asset}" "${test_assets}/${asset}" COPYONLY)
endforeach()
file(GLOB module_animation_assets CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/game/module_animation/*.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/game/module_animation/index.json")
foreach(asset IN LISTS module_animation_assets)
    get_filename_component(name "${asset}" NAME)
    configure_file("${asset}" "${test_assets}/module_animation/${name}" COPYONLY)
endforeach()
foreach(asset IN ITEMS level.txt player.png checkpoint.wav)
    configure_file("assets/test_scene/${asset}" "${test_assets}/${asset}" COPYONLY)
endforeach()
configure_file("${sfml_SOURCE_DIR}/examples/tennis/resources/tuffy.ttf"
               "${test_assets}/tuffy.ttf" COPYONLY)
target_compile_definitions(project_sun PRIVATE PROJECT_SUN_TEST_ASSETS="${test_assets}")

set_target_properties(project_sun_framework project_sun PROPERTIES
    CXX_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
)

# clangd also checks the top-level build directory for the compilation database.
if(APPLE AND CMAKE_EXPORT_COMPILE_COMMANDS AND CMAKE_BINARY_DIR STREQUAL "${CMAKE_SOURCE_DIR}/build/macos")
    set(clangd_database "${CMAKE_SOURCE_DIR}/build/compile_commands.json")
    if(NOT EXISTS "${clangd_database}" AND NOT IS_SYMLINK "${clangd_database}")
        file(CREATE_LINK "macos/compile_commands.json" "${clangd_database}" SYMBOLIC)
    endif()
endif()
