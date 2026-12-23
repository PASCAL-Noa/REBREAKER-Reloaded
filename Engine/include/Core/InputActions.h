/**
 * @file InputActions.h
 * @brief Platform-independent keyboard key codes, high-level input actions, and string serialization helpers.
 */
#pragma once
#include <string>
#include <string_view>
#include <cstdint>

/**
 * @enum KeyCode
 * @ingroup EngineCore
 * @brief Engine-agnostic keyboard key identifiers decoupled from the underlying windowing backend.
 */
enum class KeyCode : uint8_t
{
    A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z, ///< Alphabetic keys `A`–`Z`.
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,                   ///< Top-row digit keys `0`–`9`.
    Left, Right, Up, Down,                                                        ///< Arrow navigation keys.
    Escape, LControl, LShift, LAlt, LSystem, RControl, RShift, RAlt, RSystem, Menu, ///< Modifier and system keys.
    LBracket, RBracket, Semicolon, Comma, Period, Apostrophe, Slash, Backslash, Grave, Equal, Hyphen, ///< Punctuation keys.
    Space, Enter, Backspace, Tab, PageUp, PageDown, End, Home, Insert, Delete, Pause, ///< Editing and navigation keys.
    Add, Subtract, Multiply, Divide,                                              ///< Arithmetic keypad operators.
    Numpad0, Numpad1, Numpad2, Numpad3, Numpad4, Numpad5, Numpad6, Numpad7, Numpad8, Numpad9, ///< Numeric keypad digits.
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, F13, F14, F15,            ///< Function keys `F1`–`F15`.
    Count                                                                         ///< Sentinel representing total key count / unbound key.
};

/**
 * @enum InputAction
 * @ingroup EngineCore
 * @brief Remappable logical gameplay actions queried via @ref InputManager and @ref InputRemapManager.
 */
enum class InputAction : uint8_t
{
    MoveLeft,                  ///< Move primary actor left.
    MoveRight,                 ///< Move primary actor right.
    LaunchBall,                ///< Primary launch / confirm action.
    TriggerStorm,              ///< Trigger active special ability.
    Pause,                     ///< Toggle pause menu.
    Count,                     ///< Sentinel representing total remappable action count.
    FireLaser = TriggerStorm   ///< Legacy alias for @ref TriggerStorm.
};

/**
 * @namespace KeyCodeUtils
 * @ingroup EngineCore
 * @brief String conversion helpers for serializing and displaying @ref KeyCode and @ref InputAction values.
 */
namespace KeyCodeUtils
{
    /** @brief Converts a @ref KeyCode to its human-readable token name. @param key Key enum value. @return Key name string view. */
    std::string_view ToString(KeyCode key);
    /** @brief Parses a token string back into a @ref KeyCode. @param name Key name string. @return Matching @ref KeyCode, or @ref KeyCode::Count if invalid. */
    KeyCode FromString(std::string_view name);
    /** @brief Converts an @ref InputAction to its persistence key name. @param action Action enum value. @return Action name string view. */
    std::string_view ActionToString(InputAction action);
}
