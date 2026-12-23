/**
 * @file RigidBody.h
 * @brief 2D dynamic/kinematic rigid body physics component.
 */
#pragma once
#include "Math/Vector2.h"

/**
 * @struct RigidBody
 * @ingroup ECSComponents
 * @brief Provides linear velocity, mass, restitution, and kinematic control for @ref PhysicsSystem.
 */
struct RigidBody
{
    Vector2f    Velocity;          ///< Current linear velocity in world units per second.
    float       Mass = 1.0f;       ///< Body mass (`<= 0` or @ref IsKinematic treated as infinite mass).
    float       Restitution = 1.0f;///< Bounciness coefficient in `[0.0f, 1.0f]`.
    bool        IsKinematic = false; ///< When `true`, body is immovable by collision impulses.
};
