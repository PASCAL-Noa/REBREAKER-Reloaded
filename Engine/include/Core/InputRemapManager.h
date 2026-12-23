/**
 * @file InputRemapManager.h
 * @brief Singleton managing keyboard/gamepad action bindings, persistence, and OS keyboard layout auto-detection.
 */
#pragma once
#include "Core/InputActions.h"
#include <array>
#include <utility>

/**
 * @class InputRemapManager
 * @ingroup EngineCore
 * @brief Maps logical @ref InputAction values onto primary/secondary keyboard keys and gamepad buttons with @ref PlayerPrefs persistence.
 */
class InputRemapManager
{
public:
    /**
     * @enum KeyboardLayout
     * @brief Detected hardware keyboard layout family used to seed ergonomic default bindings.
     */
    enum class KeyboardLayout
    {
        QWERTY, ///< Standard QWERTY / QWERTZ layout (`A`/`D` horizontal movement).
        AZERTY  ///< French / Belgian AZERTY layout (`Q`/`D` horizontal movement).
    };

    /**
     * @struct ActionBinding
     * @brief Keyboard and gamepad input assignment for a single @ref InputAction.
     */
    struct ActionBinding
    {
        KeyCode PrimaryKey = KeyCode::Count;   ///< Primary keyboard key binding.
        KeyCode SecondaryKey = KeyCode::Count; ///< Alternate keyboard key binding.
        int GamepadButton = -1;                ///< Gamepad button or pseudo-axis code (`-1` = unbound).
    };

    /** @brief Returns the process-wide @ref InputRemapManager singleton instance. @return Singleton reference. */
    static InputRemapManager& Get();

    /**
     * @brief Detects the host OS keyboard layout cross-platform (Windows, macOS, Linux) via hardware scancode localization.
     * @return @ref KeyboardLayout::AZERTY if the physical ANSI `A` key maps to `Q`, otherwise @ref KeyboardLayout::QWERTY.
     */
    [[nodiscard]] static KeyboardLayout DetectSystemKeyboardLayout();

    /**
     * @brief Converts a @ref KeyboardLayout enum to `"AZERTY"` or `"QWERTY"`.
     * @param layout Keyboard layout value.
     * @return Null-terminated layout label.
     */
    [[nodiscard]] static const char* KeyboardLayoutToString(KeyboardLayout layout);

    /// @brief Resets all bindings to layout-aware defaults (auto-detecting AZERTY vs. QWERTY).
    void LoadDefaults();

    /// @brief Loads saved keyboard and gamepad bindings from @ref PlayerPrefs.
    void LoadFromPrefs();

    /// @brief Persists all current bindings to @ref PlayerPrefs.
    void SaveToPrefs();

    /**
     * @brief Assigns primary and optional secondary keyboard keys for @p action.
     * @param action Target action.
     * @param primary Primary key binding.
     * @param secondary Optional alternate key binding.
     */
    void SetBinding(InputAction action, KeyCode primary, KeyCode secondary = KeyCode::Count);

    /**
     * @brief Assigns a gamepad button or pseudo-axis input code for @p action.
     * @param action Target action.
     * @param button Gamepad button index or virtual code (`100+` for D-Pad/sticks/triggers, `-1` to unbind).
     */
    void SetGamepadBinding(InputAction action, int button);

    /** @brief Returns the active @ref ActionBinding for @p action. @param action Target action. @return Const binding reference. */
    [[nodiscard]] const ActionBinding& GetBinding(InputAction action) const;

    /** @brief Returns the assigned gamepad button code for @p action. @param action Target action. @return Button code or `-1`. */
    [[nodiscard]] int GetGamepadBinding(InputAction action) const;

    /**
     * @brief Formats a gamepad button or virtual axis code into a readable UI label (e.g. `"A (BTN 0)"`, `"LT (L TRIGGER)"`).
     * @param button Gamepad button/input code.
     * @return Human-readable display string.
     */
    static std::string GamepadButtonToString(int button);

    /** @brief Evaluates whether any keyboard key bound to @p action is currently held in @p input. @param action Logical action. @param input Active input state. @return `true` if held. */
    [[nodiscard]] bool IsActionActive(InputAction action, const class InputManager& input) const;

    /** @brief Evaluates whether any keyboard key bound to @p action triggered this frame in @p input. @param action Logical action. @param input Active input state. @return `true` if triggered. */
    [[nodiscard]] bool IsActionTriggered(InputAction action, const class InputManager& input) const;

private:
    InputRemapManager();
    std::array<ActionBinding, static_cast<size_t>(InputAction::Count)> m_bindings;
};
