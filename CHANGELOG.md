# Changelog

All notable changes to **REBREAKER-Reloaded** and **RebreakerEngine** will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-12-23

### Added
- **Retro 1980s CRT Television Front-End:** Woodgrain TV cabinet with interactive volume and channel knobs, live animated channel previews, CRT curvature/scanline/bloom post-processing, and 3-phase CRT power-off transition.
- **Story Mode (Zone 1 Campaign):** 9 handcrafted stages (`1-1` through `1-9`) with dynamic parallax environments, orbital bricks, patrol/dasher/shield mobs, progressive jukebox playlists, persistent run lives, star evaluations, and a multi-phase **Plasma Dreadnought Boss** (`1-B`) encounter with final-stand sequence.
- **Endless Roguelite Mode:** Procedural wave generator, roguelite mid-run upgrade drafts, dynamic arena events & hazard zones, permanent meta-perks, and dedicated Endless leaderboard tracking waves, survival time, and max combo.
- **Strix Vault & Level Editor:** Full-featured tile, mob, lighting, theme, event-queue, and music-playlist level editor with live background preview, custom level cartridges, custom playlists, and unlock-gated Story Mode stage importing.
- **Workshop & Profile Garage:** Persistent credits economy, 16 upgradable power-ups, 3 upgradable Ultimate abilities (*Plasma Orb*, *Disco Ball*, *Power-Up Rain*) with live animated previews, full cosmetic customization (colors, paddle/ball skins, trails, death bursts), Achievement Showcase, and Codex lore entries.
- **Cross-Platform Comfort & Accessibility:** First-launch automatic keyboard layout detection (**AZERTY / QWERTY**), automatic native **Borderless** resolution configuration, full **Gamepad / Controller support** across all menus, modes, modals, dropdowns, Strix Vault, Profile Garage, Level Editor (virtual stick cursor), and hidden bonus modes, full keyboard & gamepad live rebinding, and unified `SettingsUIController`.
- **Kinetic Post-Match Summary & Arcade HUD Frame:** Animated score/credit tickers, sequential stat reveals, rank badges (`S/A/B/C`), high-score bursts, and CRT bezel HUD framing.
- **Standalone `RebreakerEngine` C++20 SDK:** Cleanly decoupled `Core`, `Render`, `Audio`, and `Engine` static libraries with CMake `find_package(RebreakerEngine)` install/export support, `Samples/HelloEngine` template, complete Doxygen API Reference, and `Docs/GETTING_STARTED.md`.
- **Cross-Platform CI & Automated Release Pipeline:** Verified builds and 249 unit tests across **Windows (MSVC)**, **Linux (GCC)**, and **macOS (Apple Clang)**, plus zero-warning Doxygen documentation published to GitHub Pages.

### Changed
- Disabled all developer debug hotkeys (`F1`–`F12`, `Tab` debug modal/power-up tester, `H` boss 1-HP shortcut, etc.) by default via CMake option `REBREAKER_ENABLE_DEBUG_TOOLS=OFF`.
- Fixed Konami Code unlock so the **Cheats** tab appears immediately inside Options without closing or reopening the menu.
- Hardened save persistence across `playerprefs.json` and `SaveData/profile.json` (timestamp-based sync, 16-character unified player callsigns, and preservation of audio/display/keyboard settings during save reset).
