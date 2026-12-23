/**
 * @file InputManager.h
 * @brief Frame-buffered keyboard, mouse, Unicode text, and multi-gamepad input state manager.
 */
#pragma once
#include <cstdint>
#include <array>
#include <string>

#include "Core/InputActions.h"

/**
 * @ingroup EngineCore
 * @brief Cardinal directional inputs synthesized from gamepad left stick and D-Pad axes.
 */
enum class GamepadDirection : uint8_t
{
    Up,    ///< Upward stick or D-Pad input.
    Down,  ///< Downward stick or D-Pad input.
    Left,  ///< Leftward stick or D-Pad input.
    Right  ///< Rightward stick or D-Pad input.
};

/**
 * @ingroup EngineCore
 * @brief Engine-agnostic mouse button identifiers.
 */
enum class MouseButton : uint8_t
{
    Left,   ///< Primary left mouse button.
    Right,  ///< Secondary right mouse button.
    Middle, ///< Middle scroll-wheel button.
    Extra1, ///< Side button 1 (XButton1).
    Extra2, ///< Side button 2 (XButton2).
    Count   ///< Sentinel representing total mouse button count.
};

/**
 * @class InputManager
 * @ingroup EngineCore
 * @brief Tracks previous-frame vs. current-frame input snapshots for edge-triggered press/release detection across keyboard, mouse, and up to 8 gamepads.
 *
 * Call @ref Update once at the start of every frame **before** @ref Window::PollEvents.
 */
class InputManager
{
public:
    /// @brief Default constructor.
    InputManager() = default;
    /// @brief Default destructor.
    ~InputManager() = default;

    /// @brief Advances frame snapshots, clearing per-frame wheel delta, text input buffer, and edge triggers.
    void Update();

    /** @brief Records the pressed/released state of a keyboard key (called by @ref Window::PollEvents). @param key Key identifier. @param isDown `true` if pressed. */
    void SetKeyState(KeyCode key, bool isDown);
    /** @brief Returns whether @p key is currently held down. @param key Key identifier. @return `true` while held. */
    [[nodiscard]] bool IsKeyDown(KeyCode key) const;
    /** @brief Returns whether @p key transitioned from up to down on this frame. @param key Key identifier. @return `true` on initial press frame. */
    [[nodiscard]] bool IsKeyPress(KeyCode key) const;
    /** @brief Returns whether @p key transitioned from down to up on this frame. @param key Key identifier. @return `true` on release frame. */
    [[nodiscard]] bool IsKeyRelease(KeyCode key) const;
    /** @brief Returns the most recent key pressed during this frame (`KeyCode::Count` if none). @return Last pressed @ref KeyCode. */
    [[nodiscard]] KeyCode GetLastKeyPressed() const { return m_lastKeyPressed; }

    /** @brief Records a mouse button state change. @param button Mouse button identifier. @param isDown `true` if pressed. */
    void SetMouseButtonState(MouseButton button, bool isDown);
    /** @brief Returns whether @p button is currently held down. @param button Mouse button identifier. @return `true` while held. */
    [[nodiscard]] bool IsMouseButtonDown(MouseButton button) const;
    /** @brief Returns whether @p button was pressed on this frame. @param button Mouse button identifier. @return `true` on press frame. */
    [[nodiscard]] bool IsMouseButtonPress(MouseButton button) const;
    /** @brief Returns whether @p button was released on this frame. @param button Mouse button identifier. @return `true` on release frame. */
    [[nodiscard]] bool IsMouseButtonRelease(MouseButton button) const;

    /** @brief Updates the current cursor position in logical coordinates. @param x Logical X coordinate. @param y Logical Y coordinate. */
    void SetMousePosition(float x, float y);
    /** @brief Returns the current cursor position `(x, y)` in logical coordinates. @return Const pair reference `(x, y)`. */
    [[nodiscard]] const std::pair<float, float>& GetMousePosition() const;

    /** @brief Accumulates mouse scroll wheel delta for the current frame. @param delta Scroll ticks delta. */
    void SetMouseWheelDelta(float delta);
    /** @brief Returns the vertical scroll wheel delta recorded this frame. @return Wheel delta. */
    [[nodiscard]] float GetMouseWheelDelta() const;

    /** @brief Appends a UTF-32 code point entered on the keyboard during this frame. @param unicode Unicode code point. */
    void AppendEnteredText(uint32_t unicode);
    /** @brief Returns the text string typed during the current frame. @return Entered text buffer. */
    [[nodiscard]] const std::string& GetEnteredText() const;

    /** @brief Updates connection status for gamepad slot @p id. @param id Joystick index `[0..7]`. @param connected `true` if connected. */
    void SetJoystickConnected(unsigned int id, bool connected);
    /** @brief Checks whether a gamepad is connected in slot @p id. @param id Joystick index `[0..7]`. @return `true` if connected. */
    [[nodiscard]] bool IsJoystickConnected(unsigned int id = 0) const;
    /** @brief Updates an analog axis position for gamepad @p id. @param id Joystick index. @param axis Axis index `[0..7]`. @param position Axis reading in `[-100, 100]`. */
    void SetJoystickAxis(unsigned int id, unsigned int axis, float position);
    /** @brief Reads the current value of analog axis @p axis on gamepad @p id. @param id Joystick index. @param axis Axis index. @return Axis reading. */
    [[nodiscard]] float GetJoystickAxis(unsigned int id, unsigned int axis) const;
    /** @brief Updates a digital button state on gamepad @p id. @param id Joystick index. @param button Button index `[0..31]`. @param isDown `true` if pressed. */
    void SetJoystickButton(unsigned int id, unsigned int button, bool isDown);
    /** @brief Returns whether gamepad button @p button is held down. @param id Joystick index. @param button Button index. @return `true` while held. */
    [[nodiscard]] bool IsJoystickButtonDown(unsigned int id, unsigned int button) const;
    /** @brief Returns whether gamepad button @p button was pressed this frame. @param id Joystick index. @param button Button index. @return `true` on press frame. */
    [[nodiscard]] bool IsJoystickButtonPress(unsigned int id, unsigned int button) const;
    /** @brief Returns whether gamepad button @p button was released this frame. @param id Joystick index. @param button Button index. @return `true` on release frame. */
    [[nodiscard]] bool IsJoystickButtonRelease(unsigned int id, unsigned int button) const;

    /** @brief Returns deadzone-filtered horizontal movement in `[-1.0f, 1.0f]` from Left Stick or D-Pad. @param id Joystick index. @return Normalized X axis. */
    [[nodiscard]] float GetGamepadMoveX(unsigned int id = 0) const;
    /** @brief Returns deadzone-filtered vertical movement in `[-1.0f, 1.0f]` from Left Stick or D-Pad. @param id Joystick index. @return Normalized Y axis. */
    [[nodiscard]] float GetGamepadMoveY(unsigned int id = 0) const;
    /** @brief Checks whether a cardinal direction is currently held on the gamepad. @param dir Target direction. @param id Joystick index. @return `true` if active. */
    [[nodiscard]] bool IsGamepadDirectionActive(GamepadDirection dir, unsigned int id = 0) const;
    /** @brief Checks whether a cardinal direction became active on this frame. @param dir Target direction. @param id Joystick index. @return `true` on trigger frame. */
    [[nodiscard]] bool IsGamepadDirectionTriggered(GamepadDirection dir, unsigned int id = 0) const;
    /** @brief Checks whether the gamepad binding for @p action triggered this frame. @param action Logical action. @param id Joystick index. @return `true` if triggered. */
    [[nodiscard]] bool IsGamepadActionTriggered(InputAction action, unsigned int id = 0) const;
    /** @brief Checks whether the gamepad binding for @p action is currently held. @param action Logical action. @param id Joystick index. @return `true` if active. */
    [[nodiscard]] bool IsGamepadActionActive(InputAction action, unsigned int id = 0) const;
    /** @brief Returns the button/pseudo-button code of any gamepad input triggered this frame (`-1` if none), used for rebinding UI. @param id Joystick index. @return Triggered input code or `-1`. */
    [[nodiscard]] int GetAnyGamepadInputTriggered(unsigned int id = 0) const;

    /** @brief Returns whether menu-up navigation triggered via keyboard or gamepad. @return `true` if triggered. */
    [[nodiscard]] bool IsMenuUpTriggered() const;
    /** @brief Returns whether menu-down navigation triggered via keyboard or gamepad. @return `true` if triggered. */
    [[nodiscard]] bool IsMenuDownTriggered() const;
    /** @brief Returns whether menu-left navigation triggered via keyboard or gamepad. @return `true` if triggered. */
    [[nodiscard]] bool IsMenuLeftTriggered() const;
    /** @brief Returns whether menu-right navigation triggered via keyboard or gamepad. @return `true` if triggered. */
    [[nodiscard]] bool IsMenuRightTriggered() const;
    /** @brief Returns whether menu confirm/select triggered via keyboard or gamepad. @return `true` if triggered. */
    [[nodiscard]] bool IsMenuSelectTriggered() const;
    /** @brief Returns whether menu cancel/back triggered via keyboard or gamepad. @return `true` if triggered. */
    [[nodiscard]] bool IsMenuCancelTriggered() const;

    /** @brief Returns deadzone-filtered horizontal reading from the right analog stick. @param id Joystick index. @return Normalized right stick X in `[-1.0f, 1.0f]`. */
    [[nodiscard]] float GetGamepadRightStickX(unsigned int id = 0) const;
    /** @brief Returns deadzone-filtered vertical reading from the right analog stick. @param id Joystick index. @return Normalized right stick Y in `[-1.0f, 1.0f]`. */
    [[nodiscard]] float GetGamepadRightStickY(unsigned int id = 0) const;
    /** @brief Edge-triggered check for right stick flicked up. @param id Joystick index. @return `true` if triggered. */
    [[nodiscard]] bool IsGamepadRightStickUpTriggered(unsigned int id = 0) const;
    /** @brief Edge-triggered check for right stick flicked down. @param id Joystick index. @return `true` if triggered. */
    [[nodiscard]] bool IsGamepadRightStickDownTriggered(unsigned int id = 0) const;
    /** @brief Edge-triggered check for right stick flicked left. @param id Joystick index. @return `true` if triggered. */
    [[nodiscard]] bool IsGamepadRightStickLeftTriggered(unsigned int id = 0) const;
    /** @brief Edge-triggered check for right stick flicked right. @param id Joystick index. @return `true` if triggered. */
    [[nodiscard]] bool IsGamepadRightStickRightTriggered(unsigned int id = 0) const;
    /** @brief Edge-triggered check for left bumper (LB). @param id Joystick index. @return `true` if triggered. */
    [[nodiscard]] bool IsGamepadLeftBumperTriggered(unsigned int id = 0) const;
    /** @brief Edge-triggered check for right bumper (RB). @param id Joystick index. @return `true` if triggered. */
    [[nodiscard]] bool IsGamepadRightBumperTriggered(unsigned int id = 0) const;
    /** @brief Checks whether left trigger (LT) is currently held. @param id Joystick index. @return `true` while held. */
    [[nodiscard]] bool IsGamepadLeftTriggerActive(unsigned int id = 0) const;
    /** @brief Checks whether right trigger (RT) is currently held. @param id Joystick index. @return `true` while held. */
    [[nodiscard]] bool IsGamepadRightTriggerActive(unsigned int id = 0) const;
    /** @brief Edge-triggered check for left trigger (LT) press. @param id Joystick index. @return `true` on trigger frame. */
    [[nodiscard]] bool IsGamepadLeftTriggerTriggered(unsigned int id = 0) const;
    /** @brief Edge-triggered check for right trigger (RT) press. @param id Joystick index. @return `true` on trigger frame. */
    [[nodiscard]] bool IsGamepadRightTriggerTriggered(unsigned int id = 0) const;

    /** @brief Polls whether @p action is currently held across remapped keyboard and gamepad bindings. @param action Logical action. @return `true` while active. */
    [[nodiscard]] bool IsActionActive(InputAction action) const;
    /** @brief Polls whether @p action was newly triggered this frame across remapped keyboard and gamepad bindings. @param action Logical action. @return `true` on trigger frame. */
    [[nodiscard]] bool IsActionTriggered(InputAction action) const;

    /** @brief Edge-triggered check returning `true` if any keyboard key, mouse button, or gamepad button was pressed this frame. @return `true` if any input triggered. */
    [[nodiscard]] bool IsAnyInputTriggered() const;

private:
    static constexpr size_t KEY_COUNT = static_cast<size_t>(KeyCode::Count);
    static constexpr size_t MOUSE_COUNT = static_cast<size_t>(MouseButton::Count);
    static constexpr size_t MAX_JOYSTICKS = 8;
    static constexpr size_t MAX_JOYSTICK_BUTTONS = 32;
    static constexpr size_t MAX_JOYSTICK_AXES = 8;

    std::array<bool, KEY_COUNT> m_currentKeys{false};
    std::array<bool, KEY_COUNT> m_previousKeys{false};
    KeyCode m_lastKeyPressed = KeyCode::Count;

    std::array<bool, MOUSE_COUNT>   m_currentMouse{false};
    std::array<bool, MOUSE_COUNT>   m_previousMouse{false};
    std::pair<float, float> m_mousePosition{0.0f, 0.0f};
    float m_mouseWheelDelta = 0.0f;
    std::string m_enteredText;

    std::array<bool, MAX_JOYSTICKS> m_joystickConnected{false};
    std::array<std::array<bool, MAX_JOYSTICK_BUTTONS>, MAX_JOYSTICKS> m_currentJoyButtons{};
    std::array<std::array<bool, MAX_JOYSTICK_BUTTONS>, MAX_JOYSTICKS> m_previousJoyButtons{};
    std::array<std::array<float, MAX_JOYSTICK_AXES>, MAX_JOYSTICKS> m_joystickAxes{};
    std::array<std::array<float, MAX_JOYSTICK_AXES>, MAX_JOYSTICKS> m_previousJoyAxes{};
};
