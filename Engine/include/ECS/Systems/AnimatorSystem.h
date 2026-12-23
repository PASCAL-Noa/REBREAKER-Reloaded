/**
 * @file AnimatorSystem.h
 * @brief ECS system advancing frame-based sprite-sheet animations.
 */

/**
 * @defgroup ECSSystems ECS Systems
 * @ingroup ECS
 * @brief Built-in per-frame processors for animation, audio, particles, physics, rendering, tweening, and UI.
 */
#pragma once
#include "ECS/System.h"

/**
 * @class AnimatorSystem
 * @ingroup ECSSystems
 * @brief Steps all @ref AnimatorComponent instances and updates their corresponding @ref SpriteComponent::TextureRect.
 */
class AnimatorSystem : public System
{
public:
    /** @brief Constructs the animator system. @param registry Scene ECS registry. */
    AnimatorSystem(Registry& registry);
    /// @brief Default virtual destructor.
    ~AnimatorSystem() override = default;

    /** @brief Advances frame timers and updates sprite source rectangles. @param dt Frame delta time in seconds. */
    void OnUpdate(float dt) override;
};
