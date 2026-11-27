# project_sun

C++17과 SFML 3.1.0을 사용하는 시작 프로젝트입니다. 처음 구성할 때 CMake가 SFML과 의존성을 내려받으므로 Git과 인터넷 연결이 필요합니다.

## VS Code에서 F5

VS Code에서 이 폴더를 열고 `src/main.cpp`에 중단점을 설정합니다. **실행 및 디버그**에서 운영체제에 맞는 구성을 선택한 뒤 **F5**를 누르면 Debug 구성, 빌드, 디버거 실행이 순서대로 진행됩니다.

- **macOS** · Xcode Command Line Tools, CMake 3.28 이상, CodeLLDB 확장. `project_sun (macOS · LLDB)`를 선택합니다. Apple Clang은 `/usr/bin/clang++`를 사용합니다.
- **Windows x64** · Visual Studio 2022 또는 Build Tools 2022의 **C++를 사용한 데스크톱 개발** 워크로드(MSVC, Windows SDK), PATH에 등록된 CMake 3.28 이상, Microsoft C/C++ 확장. `project_sun (Windows · MSVC)`를 선택합니다.

## 터미널에서 빌드

macOS

```sh
cmake --preset macos
cmake --build --preset macos --parallel
```

Windows

```powershell
cmake --preset windows
cmake --build --preset windows --parallel
```

VS Code에서 CMake Tools 확장의 CMake 프리셋을 선택하면 Microsoft C/C++ 확장을 통해 CMake가 계산한 헤더 경로를 IntelliSense에 연결할 수 있습니다.
