/**
 * @file Camera2D.h
 * @brief 2D orthographic camera component consumed by @ref Renderer::SetCamera.
 */
#pragma once
#include "Math/Vector2.h"

/**
 * @struct Camera2D
 * @ingroup ECSComponents
 * @brief Defines the 2D viewport center, zoom magnification, and roll angle for world rendering.
 */
struct Camera2D
{
    Vector2f    Position;        ///< World-space camera center position.
    float       Zoom = 1.0f;     ///< Zoom magnification (`> 1` zooms out / shows more world; `< 1` zooms in).
    float       Rotation = 0.0f; ///< Camera rotation angle in degrees.
};
