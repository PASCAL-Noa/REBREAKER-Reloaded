/**
 * @file TweenComponent.h
 * @brief ECS component holding active property tweens stepped by @ref TweenSystem.
 */
#pragma once
#include "ECS/Tween.h"
#include <vector>
#include <memory>

/**
 * @struct TweenComponent
 * @ingroup ECSComponents
 * @brief Stores an entity's active @ref ITween animations, automatically pruned upon completion by @ref TweenSystem.
 */
struct TweenComponent
{
    std::vector<std::shared_ptr<ITween>> ActiveTweens; ///< Currently running tween instances.

    /**
     * @brief Appends a new typed @ref Tween constructed from @p config.
     * @tparam T Interpolatable property type.
     * @param config Tween start/end values, duration, setter, easing, and completion callback.
     */
    template<typename T>
    void AddTween(const TweenConfig<T>& config)
    {
        ActiveTweens.push_back(std::make_shared<Tween<T>>(config));
    }

    /// @brief Cancels and removes all active tweens attached to this entity.
    void Clear()
    {
        ActiveTweens.clear();
    }
};
