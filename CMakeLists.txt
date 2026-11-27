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

add_executable(project_sun src/main.cpp)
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
