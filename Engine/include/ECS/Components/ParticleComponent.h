/**
 * @file ParticleComponent.h
 * @brief Lightweight ECS particle state component.
 */
#pragma once
#include "Math/Vector2.h"
#include "Data/Color.h"

/**
 * @struct ParticleComponent
 * @ingroup ECSComponents
 * @brief Stores velocity, lifetime, size, and color for entity-based particles.
 */
struct ParticleComponent
{
    Vector2f    Velocity{0.0f, 0.0f}; ///< Linear velocity in world units per second.
    float   Life = 1.0f;              ///< Remaining lifetime in seconds.
    float   MaxLife = 1.0f;           ///< Initial lifetime in seconds (used for alpha/scale fade curves).
    float   Size = 10.0f;             ///< Rendered particle diameter/size in world units.
    Color   Tint = Colors::White;     ///< Base RGBA color.
};
