/**
 * @file EasingFunctions.h
 * @brief Standard normalized easing curves for animations, tweens, and transitions.
 */

/**
 * @defgroup Core Core Module
 * @brief Foundational utilities including asset management, threading, and easing math.
 */
#pragma once
#include <cmath>

/**
 * @namespace EasingFunctions
 * @ingroup Core
 * @brief Normalized easing functions mapping progress @f$ t \in [0, 1] @f$ to eased output values.
 * @see https://easings.net/
 */
namespace EasingFunctions
{
    /// @brief Mathematical constant @f$ \pi @f$ in single-precision floating point.
    constexpr float PI = 3.14159265358979323846f;

    /**
     * @brief Enumerates all built-in easing curves supported by @ref EasingFunctions::GetFunction.
     */
    enum class EasingType
    {
        Linear,           ///< Constant speed with no acceleration.
        EaseInSine,       ///< Gentle sinusoidal acceleration.
        EaseOutSine,      ///< Gentle sinusoidal deceleration.
        EaseInOutSine,    ///< Sinusoidal acceleration and deceleration.
        EaseInCubic,      ///< Cubic acceleration (@f$ t^3 @f$).
        EaseOutCubic,     ///< Cubic deceleration.
        EaseInOutCubic,   ///< Cubic acceleration and deceleration.
        EaseInQuint,      ///< Quintic acceleration (@f$ t^5 @f$).
        EaseOutQuint,     ///< Quintic deceleration.
        EaseInOutQuint,   ///< Quintic acceleration and deceleration.
        EaseInCirc,       ///< Circular acceleration.
        EaseOutCirc,      ///< Circular deceleration.
        EaseInOutCirc,    ///< Circular acceleration and deceleration.
        EaseInElastic,    ///< Elastic spring pull-back at the start.
        EaseOutElastic,   ///< Elastic spring overshoot at the end.
        EaseInOutElastic, ///< Elastic spring at both ends.
        EaseInQuad,       ///< Quadratic acceleration (@f$ t^2 @f$).
        EaseOutQuad,      ///< Quadratic deceleration.
        EaseInOutQuad,    ///< Quadratic acceleration and deceleration.
        EaseInQuart,      ///< Quartic acceleration (@f$ t^4 @f$).
        EaseOutQuart,     ///< Quartic deceleration.
        EaseInOutQuart,   ///< Quartic acceleration and deceleration.
        EaseInExpo,       ///< Exponential acceleration.
        EaseOutExpo,      ///< Exponential deceleration.
        EaseInOutExpo,    ///< Exponential acceleration and deceleration.
        EaseInBack,       ///< Overshoots backwards before accelerating forward.
        EaseOutBack,      ///< Overshoots target before settling back.
        EaseInOutBack,    ///< Back overshoot on both entry and exit.
        EaseInBounce,     ///< Bouncing acceleration from rest.
        EaseOutBounce,    ///< Bouncing settle at the destination.
        EaseInOutBounce,  ///< Bouncing entry and exit.
        TransiFeuille     ///< Custom leaf-wipe transition curve.
    };

    /// @brief Function pointer signature for a normalized easing curve.
    using EasingFunction = float(*)(float);

    /**
     * @brief Resolves an @ref EasingType enum value into its corresponding curve function pointer.
     * @param type The desired easing curve identifier.
     * @return Pointer to the matching easing function (defaults to @ref Linear).
     */
    EasingFunction GetFunction(EasingType type);

    /** @brief Linear interpolation @f$ f(t) = t @f$. @param t Normalized progress in [0, 1]. @return Eased value. */
    float Linear(float t);
    /** @brief Sine ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float SineIn(float t);
    /** @brief Sine ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float SineOut(float t);
    /** @brief Sine ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float SineInOut(float t);
    /** @brief Cubic ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float CubicIn(float t);
    /** @brief Cubic ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float CubicOut(float t);
    /** @brief Cubic ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float CubicInOut(float t);
    /** @brief Quintic ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float QuintIn(float t);
    /** @brief Quintic ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float QuintOut(float t);
    /** @brief Quintic ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float QuintInOut(float t);
    /** @brief Circular ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float CircIn(float t);
    /** @brief Circular ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float CircOut(float t);
    /** @brief Circular ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float CircInOut(float t);
    /** @brief Elastic ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float ElasticIn(float t);
    /** @brief Elastic ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float ElasticOut(float t);
    /** @brief Elastic ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float ElasticInOut(float t);
    /** @brief Quadratic ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float QuadIn(float t);
    /** @brief Quadratic ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float QuadOut(float t);
    /** @brief Quadratic ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float QuadInOut(float t);
    /** @brief Quartic ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float QuartIn(float t);
    /** @brief Quartic ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float QuartOut(float t);
    /** @brief Quartic ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float QuartInOut(float t);
    /** @brief Exponential ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float ExpoIn(float t);
    /** @brief Exponential ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float ExpoOut(float t);
    /** @brief Exponential ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float ExpoInOut(float t);
    /** @brief Back ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float BackIn(float t);
    /** @brief Back ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float BackOut(float t);
    /** @brief Back ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float BackInOut(float t);
    /** @brief Bounce ease-in. @param t Normalized progress in [0, 1]. @return Eased value. */
    float BounceIn(float t);
    /** @brief Bounce ease-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float BounceOut(float t);
    /** @brief Bounce ease-in-out. @param t Normalized progress in [0, 1]. @return Eased value. */
    float BounceInOut(float t);
}
