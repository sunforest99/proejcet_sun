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
FetchContent_MakeAvailable(SFML)

file(GLOB_RECURSE project_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
)

add_executable(project_sun ${project_sources})

target_include_directories(project_sun PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_precompile_headers(project_sun PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/framework/pch.h")

target_compile_features(project_sun PRIVATE cxx_std_17)
set_target_properties(project_sun PROPERTIES
    CXX_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
)
target_link_libraries(project_sun PRIVATE
    SFML::Audio
    SFML::Graphics
    SFML::Network
    SFML::Window
    SFML::System
)

# clangd also checks the top-level build directory for the compilation database.
if(APPLE AND CMAKE_EXPORT_COMPILE_COMMANDS AND CMAKE_BINARY_DIR STREQUAL "${CMAKE_SOURCE_DIR}/build/macos")
    set(clangd_database "${CMAKE_SOURCE_DIR}/build/compile_commands.json")
    if(NOT EXISTS "${clangd_database}" AND NOT IS_SYMLINK "${clangd_database}")
        file(CREATE_LINK "macos/compile_commands.json" "${clangd_database}" SYMBOLIC)
    endif()
endif()
