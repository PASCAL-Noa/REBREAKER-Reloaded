/**
 * @file Transform2D.h
 * @brief Fundamental 2D spatial transform component (position, rotation, scale).
 */
#pragma once
#include "Math/Vector2.h"

/**
 * @struct Transform2D
 * @ingroup ECSComponents
 * @brief Represents an entity's 2D world or screen-space position, rotation angle, and non-uniform scale.
 */
struct Transform2D
{
    Vector2f    Position;             ///< Center position in 2D coordinates.
    float       Rotation = 0.0f;      ///< Clockwise rotation angle in degrees.
    Vector2f    Scale{1.0f, 1.0f};    ///< Horizontal and vertical scale multipliers.
};
