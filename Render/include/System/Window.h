/**
 * @file Window.h
 * @brief Cross-platform OS window wrapper managing display modes, event polling, and resolution enumeration.
 */
#pragma once

#include <SFML/Graphics.hpp>

#include "Core/InputManager.h"
#include "Data/WindowConfig.h"

class Renderer;

/**
 * @class Window
 * @ingroup Render
 * @brief Encapsulates an SFML `sf::RenderWindow` with unified Windowed, Fullscreen, and Borderless mode switching.
 */
class Window
{
public:
    /**
     * @brief Creates and opens the OS window using the supplied configuration.
     * @param config Initial window size, title, presentation mode, FPS cap, and VSync setting.
     */
    Window(const WindowConfig& config = WindowConfig{});

    /// @brief Closes and destroys the underlying OS window.
    ~Window();

    /** @brief Checks whether the OS window is still open. @return `true` if open, `false` once closed. */
    bool                IsOpen() const;

    /// @brief Requests window closure.
    void                Close();

    /// @brief Clears the window backbuffer to solid black.
    void                Clear();

    /// @brief Swaps front/back buffers to present rendered content.
    void                Display();

    /**
     * @brief Polls all pending OS events, forwarding input events to @p input and resize events to @p renderer.
     * @param input Engine input manager updated with keyboard, mouse, text, and gamepad events.
     * @param renderer Optional renderer notified on window resize to recalculate viewport letterboxing.
     * @return `true` while the window remains open, `false` if a close event occurred.
     */
    bool                PollEvents(InputManager& input, Renderer* renderer = nullptr);

    /**
     * @brief Recreates or reconfigures the window at runtime with a new @ref WindowConfig.
     * @param config New display mode, resolution, title, and frame rate settings.
     */
    void                ApplyConfig(const WindowConfig& config);

    /** @brief Returns the active window configuration. @return Const reference to @ref WindowConfig. */
    const WindowConfig& GetConfig() const;

    /** @brief Provides direct access to the native `sf::RenderWindow` instance. @return Native window reference. */
    sf::RenderWindow&   GetNative();

    /** @brief Enumerates unique fullscreen resolutions supported by the primary display adapter. @return Sorted list of supported @ref Resolution values. */
    static std::vector<Resolution> GetSupportedResolutions();

    /** @brief Enables or disables vertical synchronization at runtime. @param enabled `true` to enable VSync. */
    void                SetVSync(bool enabled);

    /** @brief Shows or hides the native OS mouse cursor (preserved across display mode changes). @param visible `true` to show OS cursor, `false` to hide it. */
    void                SetMouseCursorVisible(bool visible);

private:
    sf::RenderWindow    m_window;
    WindowConfig        m_config;
    bool                m_mouseCursorVisible = true;
    sf::Vector2i        m_lastPhysicalMousePos{0, 0};
    bool                m_hasLastPhysicalMousePos = false;
};
