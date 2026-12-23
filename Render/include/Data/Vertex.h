/**
 * @file Vertex.h
 * @brief Textured, tinted 2D vertex definition for custom geometry rendering.
 */
#pragma once
#include "Color.h"

/**
 * @struct Vertex
 * @ingroup Render
 * @brief Single 2D vertex containing screen/world coordinates, RGBA tint, and texture UV coordinates.
 */
struct Vertex
{
    float X = 0.0f; ///< Horizontal position in world or target coordinates.
    float Y = 0.0f; ///< Vertical position in world or target coordinates.
    Color Tint;     ///< Per-vertex RGBA color multiplier.
    float U = 0.0f; ///< Horizontal texture coordinate (in texels).
    float V = 0.0f; ///< Vertical texture coordinate (in texels).
};
