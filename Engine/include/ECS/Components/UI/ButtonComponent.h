/**
 * @file ButtonComponent.h
 * @brief Interactive UI button component processed by @ref UISystem.
 */

/**
 * @defgroup UI UI Components & System
 * @ingroup ECS
 * @brief Anchored canvas hierarchy, panels, buttons, labels, dropdowns, text inputs, and @ref UISystem.
 */
#pragma once
#include "Data/Color.h"
#include <functional>
#include <cstdint>

/**
 * @enum ButtonState
 * @ingroup UI
 * @brief Visual and interaction state of a @ref ButtonComponent.
 */
enum class ButtonState
{
    Normal,  ///< Idle resting state.
    Hovered, ///< Pointer or keyboard/gamepad focus is over the button.
    Pressed  ///< Button is actively held down.
};

/**
 * @struct ButtonComponent
 * @ingroup UI
 * @brief Defines colors, textures, audio cues, and click/hover callbacks for an interactive UI button.
 */
struct ButtonComponent
{
    ButtonState State = ButtonState::Normal;  ///< Current interaction state managed by @ref UISystem.

    Color   DefaultColor = Colors::White;     ///< Tint color in @ref ButtonState::Normal.
    Color   HoverColor = Colors::LightGray;   ///< Tint color in @ref ButtonState::Hovered.
    Color   PressedColor = Colors::DarkGray;  ///< Tint color in @ref ButtonState::Pressed.

    uint32_t    DefaultTextureId = 0;         ///< Optional background texture handle in normal state (`0` = solid rectangle).
    uint32_t    HoverTextureId = 0;           ///< Optional background texture handle in hovered state.
    uint32_t    PressedTextureId = 0;         ///< Optional background texture handle in pressed state.

    uint32_t    HoverSoundId = 0;             ///< Optional per-button hover SFX handle (`0` = default UI hover SFX).
    uint32_t    ClickSoundId = 0;             ///< Optional per-button click SFX handle (`0` = default UI click SFX).
    bool        SuppressUniversalSfx = false; ///< When `true`, skips @ref UISystem default hover/click sounds.

    std::function<void()>   OnClick = nullptr;      ///< Callback invoked on click or confirm action.
    std::function<void()>   OnHoverEnter = nullptr; ///< Callback invoked when hover/focus enters.
    std::function<void()>   OnHoverExit = nullptr;  ///< Callback invoked when hover/focus exits.

    bool IgnoreMenuNavigation = false;        ///< Excludes this button from automatic keyboard/gamepad focus cycling.
};
