# REBREAKER-Reloaded

[![CI](https://github.com/PASCAL-Noa/REBREAKER-Reloaded/actions/workflows/ci.yml/badge.svg)](https://github.com/PASCAL-Noa/REBREAKER-Reloaded/actions/workflows/ci.yml)
[![Docs (Doxygen)](https://github.com/PASCAL-Noa/REBREAKER-Reloaded/actions/workflows/docs.yml/badge.svg)](https://pascal-noa.github.io/REBREAKER-Reloaded/)
[![Latest Release](https://img.shields.io/github/v/release/PASCAL-Noa/REBREAKER-Reloaded?include_prereleases&label=Release&color=brightgreen)](https://github.com/PASCAL-Noa/REBREAKER-Reloaded/releases/latest)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)](https://en.cppreference.com/w/cpp/20)
[![SFML 3](https://img.shields.io/badge/Render-SFML%203-8CC445.svg)](https://www.sfml-dev.org/)
[![Platforms](https://img.shields.io/badge/Platforms-Windows%20%7C%20Linux%20%7C%20macOS-blue.svg)](#download--play)
[![Tests](https://img.shields.io/badge/Unit%20Tests-249%20Passed%20(4%2C298%20Assertions)-brightgreen.svg)](#automated-testing)
[![License](https://img.shields.io/badge/License-All%20Rights%20Reserved-red.svg)](LICENSE)

> **The classic arcade brick-breaker reinvented.** Built in modern **C++20** atop a custom standalone 2D ECS engine (**RebreakerEngine**), featuring an authentic 1980s CRT television aesthetic, a multi-stage Story Campaign with a multi-phase boss battle, an Endless Roguelite mode, a full Level Editor & Strix Vault, and deep persistent progression.

<p align="center">
  <img src="Docs/screenshots/intro.png" alt="REBREAKER-Reloaded Title Screen" width="90%" />
</p>

---

## Screenshots

| Retro 1980s CRT TV Front-End | Story Mode — Zone 1 City (`1-3`) |
| :---: | :---: |
| ![CRT Main Menu](Docs/screenshots/main.png) | ![Story Mode City](Docs/screenshots/lvl1.png) |
| **Upper Atmosphere (`1-4`)** | **Plasma Dreadnought Boss (`1-B`)** |
| ![Story Mode Orbit](Docs/screenshots/lvl2.png) | ![Plasma Dreadnought Boss](Docs/screenshots/lvl3.png) |
| **Visual Level Editor** | **Workshop — Power-Ups & Ultimates** |
| ![Level Editor](Docs/screenshots/lvl-edit.png) | ![Workshop](Docs/screenshots/workshop.png) |
| **Profile Garage & Cosmetics** | **Hidden Secrets...** |
| ![Profile Garage](Docs/screenshots/profile.png) | ![Hidden Secret](Docs/screenshots/secret.png) |

---

## Download & Play

Prebuilt **Release** packages (with debug tools disabled) are available on the [**Releases Page**](https://github.com/PASCAL-Noa/REBREAKER-Reloaded/releases/latest):

| Platform | Package | How to Run |
| :--- | :--- | :--- |
| **Windows (x64)** | `REBREAKER-Reloaded-vX.Y.Z-windows-x64.zip` | Extract and launch `RebreakerReload.exe` |
| **Linux (x64)** | `REBREAKER-Reloaded-vX.Y.Z-linux-x64.tar.gz` | Extract and run `./run.sh` |
| **macOS (Apple Silicon)** | `REBREAKER-Reloaded-vX.Y.Z-macos-arm64.zip` | Extract and open `REBREAKER-Reloaded.app` |
| **Engine SDK (Windows)** | `RebreakerEngine-SDK-vX.Y.Z-windows-x64.zip` | Consume via `find_package(RebreakerEngine REQUIRED)` |

> On first launch, the game automatically detects your keyboard layout (**AZERTY / QWERTY**) and sets native **Borderless** resolution for zero-friction play.

---

## Key Features

- **Authentic Retro CRT Television Front-End**
  - Interactive 1980s woodgrain TV cabinet with rotatable volume & channel dials and live animated channel previews.
  - Custom GLSL CRT post-processing: barrel curvature, scanlines, chromatic aberration, phosphor bloom, static bursts, and 3-phase power-off collapse.
- **Story Mode (Zone 1 Campaign & Boss Encounter)**
  - 9 handcrafted stages (`1-1` to `1-9`) with dynamic parallax worlds, orbital bricks, turrets, patrol/dasher/reflector enemies, dynamic jukebox playlists, and 3-star ratings.
  - Multi-phase **Plasma Dreadnought (`1-B`)** boss encounter with orbital gravity grabs, meteor showers, shield overdrive, and a cinematic final-stand sequence.
- **Endless Roguelite Mode**
  - Infinite procedural waves, mid-run roguelite upgrade drafts, dynamic arena events & hazard zones, permanent meta-perks, and dedicated survival leaderboards.
- **Level Editor & Strix Vault**
  - Visual grid editor for bricks, mobs, themes, 2D lighting, event queues, and custom music playlists.
  - Organize levels into cartridges and custom playlists in the **Strix Vault**; unlocked Story stages become editable and remixable automatically.
- **Workshop, Profile Garage & Achievements**
  - 16 upgradable Power-Ups and 3 upgradable Ultimate abilities (**Plasma Orb**, **Disco Ball**, **Power-Up Rain**) with live animated simulations.
  - Full cosmetic customization (primary/secondary palettes, paddle & ball skins, motion trails, explosion bursts), Achievement Showcase, and Codex lore.
- **Unified Settings & Accessibility**
  - Audio bus mixing & device switching, display mode/resolution/VSync controls, full **Keyboard & Gamepad** live rebinding, and customizable Gamerules.

---

## Controls

Full **Keyboard** (auto-configured for AZERTY or QWERTY on first launch) and **Gamepad** support with real-time rebinding in **Options -> Inputs**:

| Action | Default Keyboard (QWERTY / AZERTY) | Default Gamepad (Xbox / PS / Generic) |
| :--- | :--- | :--- |
| **Move / Navigate** | `A`/`D` (`Q`/`D`) or Arrow Keys | Left Stick or D-Pad |
| **Launch Ball / Confirm** | `Space` / `Enter` | `A` (Cross) / `RT` |
| **Trigger Ultimate** | `Space` (in flight) | `X` / `Y` / `RB` |
| **Pause / Back** | `Escape` | `Start` (Pause) / `B` (Back) |
| **Switch Tabs / Channels** | Mouse / `PageUp` / `PageDown` | `LB` / `RB` |
| **Volume / Scroll Lists** | Mouse Wheel / `+` / `-` | `LT` / `RT` / Right Stick |
| **Level Editor** | Mouse + Keyboard Shortcuts | Left Stick Cursor, `A` Paint, `X` Erase, `Y` Save, `Start` Playtest |

---

## Architecture & Standalone `RebreakerEngine` SDK

REBREAKER-Reloaded is cleanly separated into a reusable standalone 2D game engine (**RebreakerEngine**) and the game layer (**REBREAKER**), with zero game logic leaking into the engine:

```mermaid
graph TD
    Game["Game (RebreakerReload)"] --> Engine["RebreakerEngine::Engine"]
    Hello["Samples/HelloEngine"] --> Engine
    Engine --> Core["RebreakerEngine::Core"]
    Engine --> Render["RebreakerEngine::Render (SFML 3)"]
    Engine --> Audio["RebreakerEngine::Audio"]
    Tests["Unit Tests (RebreakerTests)"] --> Engine
    Tests --> Game
```

### Directory Layout

```text
REBREAKER-Reloaded/
├── Core/               # ResourceManager (sync/async), ThreadPool, EasingFunctions
├── Render/             # SFML 3 Window, Renderer, 2D Lighting, Post-Processing, VideoPlayer
├── Audio/              # Multi-bus AudioMixer, pooled SFX, music crossfades, ducking, filters
├── Engine/             # Generational ECS Registry, Systems, SceneManager, Input, UI, PlayerPrefs
├── Game/               # REBREAKER scenes, Story Campaign, Boss FSM, Endless, Level Editor, Garage
├── Samples/HelloEngine/# Minimal standalone C++20 app consuming RebreakerEngine
├── Resources/          # Audio, SFX, sprites, fonts, GLSL shaders, campaign/classic levels
├── Tests/              # 249 doctest unit & integration test cases
└── Docs/               # Getting Started guide, Architecture & Gameplay manuals, Doxygen styling
```

### Online Engine Documentation
- **Doxygen API Reference (GitHub Pages):** [https://pascal-noa.github.io/REBREAKER-Reloaded/](https://pascal-noa.github.io/REBREAKER-Reloaded/)
- **Engine Overview & SDK Install Guide:** [`Engine/README.md`](Engine/README.md)
- **Quickstart Tutorial (< 50 lines):** [`Docs/GETTING_STARTED.md`](Docs/GETTING_STARTED.md)

---

## Building from Source

### Prerequisites
- **Compiler:** C++20 compiler — MSVC (Visual Studio 2022+), GCC 13+, or Apple Clang 15+.
- **Build System:** CMake 3.31+ (Ninja or Visual Studio / Xcode / Make).
- **Dependencies:** Managed automatically via `vcpkg` manifest (`vcpkg.json`, SFML 3).

### Configure & Build (Windows / Linux / macOS)

```bash
# 1. Clone the repository
git clone https://github.com/PASCAL-Noa/REBREAKER-Reloaded.git
cd REBREAKER-Reloaded

# 2. Configure (Release, debug hotkeys disabled by default)
cmake -B build -S . \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DTREAT_WARNINGS_AS_ERRORS=ON

# 3. Build the game and unit tests
cmake --build build --config Release --parallel 4

# 4. Run the test suite
ctest --test-dir build --output-on-failure -C Release
```

> **Developer Tip:** To re-enable developer debug hotkeys (`F1`–`F12`, Power-Up Tester, Debug Modal, Boss 1-HP shortcut), configure with `-DREBREAKER_ENABLE_DEBUG_TOOLS=ON`.

### Generate Local Doxygen Documentation
```bash
mkdir -p build/docs && doxygen Doxyfile
# Output: build/docs/html/index.html
```

---

## Automated Testing

All engine primitives, ECS systems, collision physics, persistence layers, Story campaign progression, Strix Vault gating, and UI controllers are verified by an automated `doctest` suite:

```text
[doctest] test cases:  249 |  249 passed | 0 failed | 0 skipped
[doctest] assertions: 4298 | 4298 passed | 0 failed |
[doctest] Status: SUCCESS!
```

### End-to-End Smoke Test
Verify live rendering and automated transitions across every channel (`Intro` -> `Menu` -> `Profile` -> `Achievements` -> `StoryMap` -> `Story` -> `Classic` -> `Endless` -> `Editor` -> `Strix Vault` -> `Menu`):
```bash
./build/bin/RebreakerReload --smoke-test
```

---

## Documentation Manuals

- [**Getting Started with RebreakerEngine (`Docs/GETTING_STARTED.md`)**](Docs/GETTING_STARTED.md)
- [**System Architecture (`Docs/ARCHITECTURE.md`)**](Docs/ARCHITECTURE.md)
- [**Engine Subsystems (`Docs/ENGINE_SUBSYSTEMS.md`)**](Docs/ENGINE_SUBSYSTEMS.md)
- [**Gameplay Systems (`Docs/GAMEPLAY_SYSTEMS.md`)**](Docs/GAMEPLAY_SYSTEMS.md)
- [**UI & Menus (`Docs/UI_AND_MENUS.md`)**](Docs/UI_AND_MENUS.md)
- [**Data & Serialization (`Docs/DATA_AND_SERIALIZATION.md`)**](Docs/DATA_AND_SERIALIZATION.md)
- [**Changelog (`CHANGELOG.md`)**](CHANGELOG.md)

---

## License

Copyright (c) 2025-2026 Noa Pascal (**PASCAL-Noa**). **All Rights Reserved.**
See [`LICENSE`](LICENSE) for full terms.
