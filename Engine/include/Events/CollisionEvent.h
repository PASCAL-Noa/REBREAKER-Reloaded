/**
 * @file CollisionEvent.h
 * @brief Built-in physics collision event emitted by @ref PhysicsSystem.
 */

/**
 * @defgroup Events Event System
 * @brief Type-safe publish/subscribe event bus and RAII subscription lifetime guards.
 */
#pragma once
#include "Events/Event.h"
#include "ECS/Entity.h"

/**
 * @struct CollisionEvent
 * @ingroup Events
 * @brief Published whenever two collider entities intersect during a @ref PhysicsSystem tick.
 */
struct CollisionEvent : public Event
{
    Entity EntityA; ///< First colliding entity handle.
    Entity EntityB; ///< Second colliding entity handle.

    /**
     * @brief Constructs a collision event for a pair of entities.
     * @param entityA First entity.
     * @param entityB Second entity.
     */
    CollisionEvent(Entity entityA, Entity entityB) : EntityA(entityA), EntityB(entityB) {}
};
