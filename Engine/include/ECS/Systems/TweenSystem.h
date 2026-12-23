/**
 * @file TweenSystem.h
 * @brief ECS system updating and pruning active @ref TweenComponent animations each frame.
 */
#pragma once
#include "ECS/System.h"

/**
 * @class TweenSystem
 * @ingroup ECSSystems
 * @brief Steps all @ref ITween instances inside every @ref TweenComponent and removes completed tweens automatically.
 */
class TweenSystem : public System
{
public:
    /** @brief Constructs the tween system. @param registry Scene ECS registry. */
    explicit TweenSystem(Registry& registry);

    /** @brief Advances all active tweens by @p dt seconds and erases finished ones. @param dt Frame delta time in seconds. */
    void    OnUpdate(float dt) override;
};
