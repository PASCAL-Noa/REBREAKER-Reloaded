/**
 * @file TweenEffects.h
 * @brief Reusable procedural animation presets (screen shake, spin, scale-in/out, camera breathing, color cycling) built on @ref TweenComponent.
 */
#pragma once
#include "Data/Color.h"
#include "ECS/Components/TweenComponent.h"
#include "ECS/Entity.h"
#include <functional>

class Registry;

/**
 * @namespace TweenEffects
 * @ingroup ECS
 * @brief High-level helper presets attaching common visual juice tweens to entities in a @ref Registry.
 */
namespace TweenEffects
{
    /**
     * @brief Applies a decaying positional shake tween to @p entity via an existing @p tweenComp.
     * @param tweenComp Target tween component.
     * @param registry ECS registry.
     * @param entity Entity to shake (Camera2D or Transform2D).
     * @param duration Effect duration in seconds.
     * @param intensity Maximum displacement amplitude in world units.
     */
    void    Shake(TweenComponent& tweenComp, Registry& registry, Entity entity, float duration = 0.35f, float intensity = 15.0f);

    /**
     * @brief Convenience overload fetching or attaching @ref TweenComponent on @p entity before shaking.
     * @param registry ECS registry.
     * @param entity Entity to shake.
     * @param duration Effect duration in seconds.
     * @param intensity Maximum displacement amplitude.
     */
    void    Shake(Registry& registry, Entity entity, float duration = 0.35f, float intensity = 15.0f);

    /**
     * @brief Rotates @p entity 360 degrees with easing via @p tweenComp.
     * @param tweenComp Target tween component.
     * @param registry ECS registry.
     * @param entity Entity owning a @ref Transform2D component.
     * @param duration Spin duration in seconds.
     */
    void    Spin(TweenComponent& tweenComp, Registry& registry, Entity entity, float duration = 1.0f);

    /**
     * @brief Convenience overload fetching or attaching @ref TweenComponent before spinning @p entity.
     * @param registry ECS registry.
     * @param entity Entity to spin.
     * @param duration Spin duration in seconds.
     */
    void    Spin(Registry& registry, Entity entity, float duration = 1.0f);

    /**
     * @brief Scales @p entity smoothly in from `0` to `1` with elastic/back pop-in.
     * @param tweenComp Target tween component.
     * @param registry ECS registry.
     * @param entity Entity owning a @ref Transform2D component.
     * @param onComplete Optional completion callback.
     * @param duration Duration in seconds.
     */
    void    BallIn(TweenComponent& tweenComp, Registry& registry, Entity entity, const std::function<void()>& onComplete = nullptr, float duration = 0.5f);

    /**
     * @brief Convenience overload fetching or attaching @ref TweenComponent for scale pop-in.
     * @param registry ECS registry.
     * @param entity Target entity.
     * @param onComplete Optional completion callback.
     * @param duration Duration in seconds.
     */
    void    BallIn(Registry& registry, Entity entity, const std::function<void()>& onComplete = nullptr, float duration = 0.5f);

    /**
     * @brief Scales @p entity smoothly down to `0` before invoking @p onComplete.
     * @param tweenComp Target tween component.
     * @param registry ECS registry.
     * @param entity Target entity.
     * @param onComplete Optional completion callback.
     * @param duration Duration in seconds.
     */
    void    BallOut(TweenComponent& tweenComp, Registry& registry, Entity entity, std::function<void()> onComplete = nullptr, float duration = 0.5f);

    /**
     * @brief Convenience overload fetching or attaching @ref TweenComponent for scale-out.
     * @param registry ECS registry.
     * @param entity Target entity.
     * @param onComplete Optional completion callback.
     * @param duration Duration in seconds.
     */
    void    BallOut(Registry& registry, Entity entity, std::function<void()> onComplete = nullptr, float duration = 0.5f);

    /**
     * @brief Tweens an entity's uniform scale smoothly toward @p targetScale.
     * @param tweenComp Target tween component.
     * @param registry ECS registry.
     * @param entity Target entity.
     * @param targetScale Destination uniform scale.
     */
    void    ComboFlameScale(TweenComponent& tweenComp, Registry& registry, Entity entity, float targetScale);

    /**
     * @brief Convenience overload fetching or attaching @ref TweenComponent for smooth scale pulsing.
     * @param registry ECS registry.
     * @param entity Target entity.
     * @param targetScale Destination uniform scale.
     */
    void    ComboFlameScale(Registry& registry, Entity entity, float targetScale);

    /**
     * @brief Attaches a continuous yoyo zoom breathing animation to a @ref Camera2D entity.
     * @param tweenComp Target tween component.
     * @param registry ECS registry.
     * @param entity Entity owning a @ref Camera2D component.
     * @param minZoom Minimum zoom bound.
     * @param maxZoom Maximum zoom bound.
     * @param duration Half-cycle duration in seconds.
     */
    void    CameraBreathing(TweenComponent& tweenComp, Registry& registry, Entity entity, float minZoom = 0.74f, float maxZoom = 0.76f, float duration = 2.0f);

    /**
     * @brief Convenience overload fetching or attaching @ref TweenComponent for camera breathing.
     * @param registry ECS registry.
     * @param entity Camera entity.
     * @param minZoom Minimum zoom bound.
     * @param maxZoom Maximum zoom bound.
     * @param duration Half-cycle duration in seconds.
     */
    void    CameraBreathing(Registry& registry, Entity entity, float minZoom = 0.74f, float maxZoom = 0.76f, float duration = 2.0f);

    /**
     * @brief Smoothly transitions between @p color1 and @p color2 via @p colorSetter.
     * @param tweenComp Target tween component.
     * @param color1 Starting color.
     * @param color2 Target color.
     * @param colorSetter Callback receiving interpolated @ref Color each tick.
     * @param duration Transition duration in seconds.
     */
    void    BackgroundColorShift(TweenComponent& tweenComp, Color color1, Color color2, std::function<void(Color)> colorSetter, float duration = 3.0f);

    /**
     * @brief Convenience overload fetching or attaching @ref TweenComponent for background color shift.
     * @param registry ECS registry.
     * @param entity Anchor entity.
     * @param color1 Starting color.
     * @param color2 Target color.
     * @param colorSetter Callback receiving interpolated @ref Color values.
     * @param duration Transition duration in seconds.
     */
    void    BackgroundColorShift(Registry& registry, Entity entity, Color color1, Color color2, std::function<void(Color)> colorSetter, float duration = 3.0f);
}
