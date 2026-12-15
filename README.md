# 생명의 경작자

> **과제 평가 안내**
> 교수님, 제출 및 평가 대상은 **`release` 브랜치**입니다. 최신 제출 내용을 해당 브랜치에서 확인해 주시면 감사하겠습니다.

C++17과 OpenGL 3.3으로 만든 쿼터뷰 농사·전투 RPG 프로토타입입니다. 창과 입력은 GLFW를 사용하며, GLFW와 GLEW 소스를 저장소에 포함해 CMake에서 정적 빌드합니다.

## 빌드

필수 도구는 CMake 3.25 이상과 플랫폼 C/C++ 컴파일러입니다. 실행에는 OpenGL 3.3을 지원하는 그래픽 드라이버가 필요합니다.

### Windows / Visual Studio 2022

저장소 루트를 Visual Studio에서 **폴더 열기**로 연 뒤 `windows-x64` CMake 프리셋과 Debug 구성을 선택하세요. 기존 `BaseProject_SE/SimpleGame.sln`도 CMake 빌드를 호출합니다. 개발자 PowerShell에서는:

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64-debug
```

### Linux

컴파일러, CMake, OpenGL 개발 파일 및 X11 개발 파일을 설치한 다음:

```sh
cmake --preset linux
cmake --build --preset linux
```

일반적인 Debian/Ubuntu 환경에는 `build-essential cmake libgl1-mesa-dev xorg-dev`가 필요합니다. Wayland 전용 환경에서는 GLFW 빌드에 X11 개발 파일이 필요하므로 XWayland/X11 개발 패키지를 준비해야 합니다.

### macOS

Xcode Command Line Tools와 CMake를 설치한 다음:

```sh
cmake --preset macos
cmake --build --preset macos
```

각 빌드의 실행 파일 옆에 `Assets`와 `Shaders`가 자동 복사됩니다. GLFW/GLEW DLL은 필요하지 않습니다. 플랫폼 창 시스템과 그래픽 드라이버는 OS에서 제공되어야 합니다.

## 포함된 외부 구성요소

버전 및 라이선스 안내는 [`third_party/README.md`](third_party/README.md), [`Assets/Fonts`](BaseProject_SE/SimpleGame/Assets/Fonts)에 포함한 한글 글꼴 라이선스 파일을 확인하세요.
