/**
 * @file BoxCollider.h
 * @brief Axis-aligned bounding box (AABB) collider component for 2D physics.
 */
#pragma once
#include "Math/Vector2.h"

/**
 * @struct BoxCollider
 * @ingroup ECSComponents
 * @brief 2D axis-aligned box collider evaluated by @ref PhysicsSystem.
 */
struct BoxCollider
{
    Vector2f    Size;                ///< Unscaled full `(width, height)` in world units.
    Vector2f    Offset;              ///< Local center offset relative to @ref Transform2D::Position.
    bool        IsColliding = false; ///< Set to `true` by @ref PhysicsSystem on frames where a collision occurs.
    bool        IsTrigger = false;   ///< When `true`, emits @ref CollisionEvent without applying physical impulse/separation.

    /**
     * @brief Computes scaled collider dimensions given a @ref Transform2D::Scale vector.
     * @param scale Entity scale multiplier.
     * @return Scaled `(width, height)` vector.
     */
    Vector2f GetEffectiveSize(const Vector2f& scale = {1.0f, 1.0f}) const
    {
        return { Size.X * scale.X, Size.Y * scale.Y };
    }
};
