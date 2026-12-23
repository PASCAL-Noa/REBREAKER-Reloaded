/**
 * @file PhysicsSystem.h
 * @brief 2D rigid-body integration, narrow-phase collision detection, impulse resolution, and game-extensible filter hooks.
 */
#pragma once
#include "ECS/System.h"
#include "Math/Physics.h"
#include "ECS/Entity.h"
#include "ECS/Components/RigidBody.h"
#include <functional>

class EventDispatcher;

/**
 * @class PhysicsSystem
 * @ingroup ECSSystems
 * @brief Integrates @ref RigidBody velocities, detects AABB/Circle intersections, resolves impulses/penetration, and publishes @ref CollisionEvent notifications.
 *
 * Game-specific filtering (such as ghost/phasing bodies or piercing projectiles) can be injected without coupling
 * engine code to game types via @ref SetActiveBoxPredicate, @ref SetCircleBoxIgnoreFilter, and @ref SetCircleBoxPierceFilter.
 */
class PhysicsSystem : public System
{
public:
    /// @brief Predicate controlling whether a box-collider entity participates in dynamic queries.
    using ActiveBoxPredicate   = std::function<bool(const Registry&, Entity)>;
    /// @brief Pair filter predicate evaluated for `(circleEntity, boxEntity)` interactions.
    using CircleBoxPairFilter  = std::function<bool(const Registry&, Entity circleEntity, Entity boxEntity)>;

    /**
     * @brief Constructs a physics system publishing collision events onto @p events.
     * @param registry Scene ECS registry.
     * @param events Event bus receiving @ref CollisionEvent notifications.
     */
    PhysicsSystem(Registry& registry, EventDispatcher& events);

    /** @brief Advances velocity integration and runs all AABB/Circle collision passes. @param dt Frame delta time in seconds. */
    void            OnUpdate(float dt) override;

    /** @brief Installs an optional predicate determining whether a box entity is active for collision checks. @param pred Predicate callback. */
    void            SetActiveBoxPredicate(ActiveBoxPredicate pred) { m_isActiveBoxQuery = std::move(pred); }
    /** @brief Installs an optional filter skipping both events and resolution for matching circle-box pairs. @param filter Pair predicate. */
    void            SetCircleBoxIgnoreFilter(CircleBoxPairFilter filter) { m_shouldIgnoreCircleBox = std::move(filter); }
    /** @brief Installs an optional filter allowing matching circle-box pairs to emit @ref CollisionEvent without bouncing. @param filter Pair predicate. */
    void            SetCircleBoxPierceFilter(CircleBoxPairFilter filter) { m_shouldPierceCircleBox = std::move(filter); }

private:
    void            ResetColliders() const;
    void            ApplyVelocity(float dt) const;
    void            CheckAABBCollisions() const;
    void            CheckCircleAABBCollisions() const;
    void            CheckCircleCollisions() const;

    void            ResolveCollision(Entity e1, Transform2D& t1, Entity e2, Transform2D& t2,
                                        const CollisionManifold& manifold) const;
    static void     ResolvePenetration(Transform2D& t1, float invMass1, Transform2D& t2, float invMass2,
                                        const CollisionManifold& manifold);
    static void     ResolveImpulse(RigidBody* rb1, float invMass1, RigidBody* rb2, float invMass2,
                                        const CollisionManifold& manifold);

    EventDispatcher&    m_events;
    ActiveBoxPredicate  m_isActiveBoxQuery;
    CircleBoxPairFilter m_shouldIgnoreCircleBox;
    CircleBoxPairFilter m_shouldPierceCircleBox;
};
