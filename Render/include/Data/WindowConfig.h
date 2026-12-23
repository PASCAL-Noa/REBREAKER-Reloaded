/**
 * @file WindowConfig.h
 * @brief Window display mode, resolution, and creation configuration structs.
 */
#pragma once
#include <string>

/**
 * @enum WindowMode
 * @ingroup Render
 * @brief Display presentation mode for the OS application window.
 */
enum class WindowMode
{
    Windowed,    ///< Resizable standard OS window with title bar and borders.
    Fullscreen,  ///< Exclusive fullscreen video mode.
    Borderless   ///< Full-desktop borderless window without OS decorations.
};

/**
 * @struct Resolution
 * @ingroup Render
 * @brief 2D display resolution in physical pixels.
 */
struct Resolution
{
    unsigned int Width = 0;  ///< Horizontal pixel count.
    unsigned int Height = 0; ///< Vertical pixel count.
};

/**
 * @struct WindowConfig
 * @ingroup Render
 * @brief Creation and runtime configuration parameters passed to @ref Window.
 */
struct WindowConfig
{
    unsigned int    Width   =  2560;               ///< Initial window width in pixels.
    unsigned int    Height  =  1600;               ///< Initial window height in pixels.
    std::string     Title   =  "Rebreaker Reload"; ///< Window title bar string.
    WindowMode      Mode    =  WindowMode::Fullscreen; ///< Initial display presentation mode.
    unsigned int    MaxFPS  =  120;                ///< Frame rate cap when @ref VSync is disabled (`0` = uncapped).
    bool            VSync   =  false;              ///< Synchronizes presentation with the monitor refresh rate.
};
