#pragma once
#include "ECS/System.h"
#include "Math/Physics.h"
#include "ECS/Entity.h"
#include "ECS/Components/RigidBody.h"
#include <functional>

class EventDispatcher;

class PhysicsSystem : public System
{
public:
    using ActiveBoxPredicate   = std::function<bool(const Registry&, Entity)>;
    using CircleBoxPairFilter  = std::function<bool(const Registry&, Entity circleEntity, Entity boxEntity)>;

    PhysicsSystem(Registry& registry, EventDispatcher& events);

    void            OnUpdate(float dt) override;

    // Optional game-domain extension hooks (keep Engine physics 100% game-agnostic)
    void            SetActiveBoxPredicate(ActiveBoxPredicate pred) { m_isActiveBoxQuery = std::move(pred); }
    void            SetCircleBoxIgnoreFilter(CircleBoxPairFilter filter) { m_shouldIgnoreCircleBox = std::move(filter); }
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