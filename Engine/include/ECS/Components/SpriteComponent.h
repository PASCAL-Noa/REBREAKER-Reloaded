/**
 * @file SpriteComponent.h
 * @brief 2D textured sprite rendering component and optional per-sprite shader parameters.
 */
#pragma once
#include <cstdint>
#include "Data/Color.h"
#include "Math/Rect.h"
#include "Math/Vector2.h"

#include <optional>

/**
 * @struct ShaderParams
 * @ingroup ECSComponents
 * @brief Optional custom fragment shader binding attached to a @ref SpriteComponent.
 */
struct ShaderParams
{
    uint32_t    ShaderId = 0;         ///< Resource handle of a loaded fragment shader (`0` = default sprite shader).
    uint32_t    OverlayTextureId = 0; ///< Optional secondary overlay texture bound to the shader.
    float       ShaderValue = 0.0f;   ///< Generic scalar shader uniform (e.g. flash, crack, or dissolve progress).
};

/**
 * @struct SpriteComponent
 * @ingroup ECSComponents
 * @brief Renders a texture (or sub-rectangle of a sprite sheet) sorted by @ref Layer in @ref RenderSystem.
 */
struct SpriteComponent
{
    uint32_t    TextureId = 0;                        ///< Resource handle of a loaded `sf::Texture`.
    Color       Tint = Colors::White;                 ///< Multiplicative RGBA color tint.
    int         Layer = 0;                            ///< Draw sort order (higher layers render on top).
    ShaderParams Shader;                              ///< Optional custom per-sprite shader parameters.
    std::optional<IntRect>  TextureRect = std::nullopt; ///< Optional source sub-rectangle in pixels (defaults to full texture).
    std::optional<Vector2f> Origin = std::nullopt;    ///< Optional custom pivot origin in pixels (defaults to sprite center).
};
