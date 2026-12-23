# RebreakerEngine

**RebreakerEngine** is a standalone, cross-platform **C++20 2D game engine** built on top of **SFML 3**, designed to be installed as a reusable CMake SDK and consumed directly by external games without copying engine source files.

- **Platforms:** Windows (MSVC), Linux (GCC), macOS (Apple Clang)
- **Standard:** C++20 (`cxx_std_20` propagated automatically by `RebreakerEngine::Engine`)
- **Zero Game Coupling:** Contains zero domain logic for any specific game; game projects link purely against `RebreakerEngine::Engine`.

---

## Module Architecture

RebreakerEngine is composed of four cleanly layered static libraries exposed through a single umbrella CMake target (`RebreakerEngine::Engine`):

| Layer | Library | Key Public APIs |
| :--- | :--- | :--- |
| **Core** | `RebreakerEngine::Core` | `ResourceManager` (sync/async asset cache & GPU upload queue), `ThreadPool`, `EasingFunctions` |
| **Render** | `RebreakerEngine::Render` | `Window`, `Renderer` (logical letterbox viewport, 2D dynamic lighting, post-processing, render target stack), `VideoPlayer` (MPEG-1/MP2), `Color`, `Vertex`, `PostProcessParams` |
| **Audio** | `RebreakerEngine::Audio` | `AudioMixer` (Master/SFX/Music buses, pooled SFX, music crossfades, ducking, low-pass edit filter, temporal pitch warp) |
| **Engine** | `RebreakerEngine::Engine` | Generational `Registry` / `SparseSet` / `CommandBuffer`, `SystemManager`, built-in systems (`PhysicsSystem`, `RenderSystem`, `ParticleSystem`, `AnimatorSystem`, `AudioSystem`, `TweenSystem`, `UISystem`), `EventDispatcher` + `ScopedSubscription`, `Scene` / `SceneManager`, `InputManager` + `InputRemapManager` (AZERTY/QWERTY auto-detection), `PlayerPrefs`, `GameRules`, `Timer`, `StateMachine`, `TweenEffects` |

---

## Installing the Standalone SDK

Build and install the self-contained SDK (`include/`, `lib/`, `lib/cmake/RebreakerEngine/`):

```bash
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Engine --parallel
cmake --install build --prefix ./sdk/RebreakerEngine
```

## Consuming RebreakerEngine in a New Project

Add 5 lines to your game's `CMakeLists.txt` (see `Samples/HelloEngine/` for a working template):

```cmake
cmake_minimum_required(VERSION 3.28)
project(My2DGame LANGUAGES CXX)

find_package(RebreakerEngine REQUIRED)

add_executable(My2DGame main.cpp)
target_link_libraries(My2DGame PRIVATE RebreakerEngine::Engine)
```

Configure your new project pointing `CMAKE_PREFIX_PATH` at your installed SDK directory:

```bash
cmake -B build -S . -DCMAKE_PREFIX_PATH="/path/to/sdk/RebreakerEngine"
cmake --build build
```

---

## Documentation & Guides

- **Quickstart & Architecture Tutorial:** See @ref getting_started ("Getting Started with RebreakerEngine") (`Docs/GETTING_STARTED.md`).
- **API Reference:** Browse the **Modules** and **Classes** tabs in this Doxygen site, or regenerate locally with:
  ```bash
  doxygen Doxyfile
  # or via CMake:
  cmake --build build --target RebreakerEngineDocs
  ```
  The generated HTML documentation is written to `build/docs/html/index.html`.
