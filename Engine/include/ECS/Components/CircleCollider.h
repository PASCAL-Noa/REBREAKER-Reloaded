/**
 * @file CircleCollider.h
 * @brief Circular 2D collider component for ball/projectile physics.
 */
#pragma once
#include "Math/Vector2.h"

/**
 * @struct CircleCollider
 * @ingroup ECSComponents
 * @brief 2D circular collision shape evaluated against boxes and other circles by @ref PhysicsSystem.
 */
struct CircleCollider
{
    float       Radius = 0.0f;       ///< Unscaled circle radius in world units.
    Vector2f    Offset;              ///< Local center offset relative to @ref Transform2D::Position.
    bool        IsColliding = false; ///< Set to `true` on frames where a collision occurred.
    bool        IsTrigger = false;   ///< When `true`, emits @ref CollisionEvent without impulse resolution.

    /**
     * @brief Computes scaled radius using a uniform scalar factor.
     * @param scale Uniform scale multiplier.
     * @return Effective collision radius.
     */
    float GetEffectiveRadius(float scale = 1.0f) const
    {
        return Radius * scale;
    }

    /**
     * @brief Computes scaled radius using the X component of a 2D scale vector.
     * @param scale 2D transform scale vector.
     * @return Effective collision radius.
     */
    float GetEffectiveRadius(const Vector2f& scale) const
    {
        return Radius * scale.X;
    }
};
