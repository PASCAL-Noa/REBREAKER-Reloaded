/**
 * @file Physics.h
 * @brief Narrow-phase 2D geometric intersection primitives and collision manifold data.
 */

/**
 * @defgroup Math Math & Physics
 * @brief 2D vectors, integer rectangles, and narrow-phase AABB/Circle intersection utilities.
 */
#pragma once
#include "Math/Vector2.h"
#include "ECS/Components/BoxCollider.h"
#include "ECS/Components/CircleCollider.h"
#include "ECS/Components/Transform2D.h"
#include <cmath>

/**
 * @struct CollisionManifold
 * @ingroup Math
 * @brief Result of a 2D narrow-phase intersection test containing contact normal and penetration depth.
 */
struct CollisionManifold
{
    bool        IsColliding = false; ///< `true` if the two shapes overlap.
    float       Penetration = 0.0f;  ///< Minimum translation depth required to separate the shapes.
    Vector2f    Normal;              ///< Unit separation normal pointing from shape A toward shape B.
};

/**
 * @class Physics
 * @ingroup Math
 * @brief Static narrow-phase 2D collision detection helpers used by @ref PhysicsSystem and gameplay queries.
 */
class Physics
{
public:
    /**
     * @brief Clamps @p value to the inclusive range `[@p min, @p max]`.
     * @param value Input scalar.
     * @param min Lower bound.
     * @param max Upper bound.
     * @return Clamped value.
     */
    static float Clamp(float value, float min, float max);

    /**
     * @brief Tests intersection between a circle collider and an axis-aligned box collider.
     * @param circle Circle collider shape.
     * @param circleTransform World transform of the circle entity.
     * @param box Box collider shape.
     * @param boxTransform World transform of the box entity.
     * @return @ref CollisionManifold describing overlap, penetration depth, and separation normal.
     */
    static CollisionManifold IntersectCircleAABB(
        const CircleCollider& circle, const Transform2D& circleTransform,
        const BoxCollider& box, const Transform2D& boxTransform);

    /**
     * @brief Tests intersection between two axis-aligned box colliders.
     * @param boxA First box collider.
     * @param transformA World transform of entity A.
     * @param boxB Second box collider.
     * @param transformB World transform of entity B.
     * @return @ref CollisionManifold describing overlap and minimum separating axis.
     */
    static CollisionManifold IntersectAABB(
        const BoxCollider& boxA, const Transform2D& transformA,
        const BoxCollider& boxB, const Transform2D& transformB);

    /**
     * @brief Tests intersection between two circle colliders.
     * @param circleA First circle collider.
     * @param transformA World transform of entity A.
     * @param circleB Second circle collider.
     * @param transformB World transform of entity B.
     * @return @ref CollisionManifold describing overlap and separation normal.
     */
    static CollisionManifold IntersectCircle(
        const CircleCollider& circleA, const Transform2D& transformA,
        const CircleCollider& circleB, const Transform2D& transformB);
};
