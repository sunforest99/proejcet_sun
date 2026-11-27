# project_sun

C++17과 SFML 3.1.0을 사용하는 시작 프로젝트입니다. 처음 구성할 때 CMake가 SFML과 의존성을 내려받으므로 Git과 인터넷 연결이 필요합니다.

## VS Code에서 F5

VS Code에서 이 폴더를 열고 `src/game/main.cpp`에 중단점을 설정합니다. **실행 및 디버그**에서 운영체제에 맞는 구성을 선택한 뒤 **F5**를 누르면 Debug 구성, 빌드, 디버거 실행이 순서대로 진행됩니다.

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

## VS Code 코드 자동완성

VS Code의 **clangd** 확장과 PATH에서 실행할 수 있는 `clangd`가 필요합니다. 자동완성, 오류 표시, 정의로 이동은 clangd가 담당합니다. Microsoft C/C++ 확장은 Windows F5의 `cppvsdbg` 디버거에 사용합니다.

- **macOS** · F5 또는 `cmake --preset macos`가 clangd용 컴파일 데이터베이스를 생성합니다.
- **Windows x64** · LLVM의 `clangd`와 Ninja를 PATH에 추가합니다. **x64 Native Tools Command Prompt for VS 2022**에서 `cmake --preset windows-clangd`를 실행해 `build/compile_commands.json`을 생성합니다. 대상이나 빌드 옵션을 바꿨을 때 이 명령으로 데이터베이스를 갱신합니다.
