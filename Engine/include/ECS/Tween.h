/**
 * @file Tween.h
 * @brief Generic type-safe property interpolation (tweening) primitives with easing curves and yoyo support.
 */
#pragma once
#include <functional>
#include <memory>
#include "Math/EasingFunctions.h"

/**
 * @class ITween
 * @ingroup ECS
 * @brief Type-erased interface for time-driven property animations stored in @ref TweenComponent.
 */
class ITween
{
public:
    /// @brief Virtual destructor.
    virtual ~ITween() = default;
    /** @brief Advances the tween by @p dt seconds. @param dt Frame delta time in seconds. */
    virtual void    Update(float dt) = 0;
    /** @brief Checks whether this tween has reached completion. @return `true` if finished. */
    virtual bool    IsFinished() const = 0;
};

/**
 * @ingroup ECS
 * @brief Configuration descriptor specifying start/end values, duration, setter callback, completion callback, and easing curve.
 * @tparam T Interpolatable value type supporting `+`, `-`, and scalar `float` multiplication.
 */
template<typename T>
struct TweenConfig
{
    T   Start{};                                                        ///< Starting value at `t = 0`.
    T   End{};                                                          ///< Destination value at `t = 1`.
    float   Duration = 0.0f;                                            ///< Interpolation duration in seconds.
    std::function<void(T)>  Setter;                                     ///< Callback applying the interpolated value each tick.
    std::function<void()>   OnComplete;                                 ///< Optional callback invoked once upon completion.
    bool    Yoyo = false;                                               ///< If `true`, reverses direction continuously instead of finishing.
    EasingFunctions::EasingType     Ease = EasingFunctions::EasingType::Linear; ///< Easing curve applied to normalized time.
};

/**
 * @class Tween
 * @ingroup ECS
 * @brief Concrete typed implementation of @ref ITween interpolating values of type @p T over time.
 * @tparam T Interpolatable value type.
 */
template<typename T>
class Tween : public ITween
{
public:
    /**
     * @brief Constructs a tween from @p config.
     * @param config Tween parameters and callbacks.
     */
    explicit Tween(const TweenConfig<T>& config) : m_config(config)
    {
        m_easeFunc = EasingFunctions::GetFunction(m_config.Ease);
    }

    /**
     * @brief Advances elapsed time, evaluates the easing curve, invokes @ref TweenConfig::Setter, and fires @ref TweenConfig::OnComplete when done.
     * @param dt Frame delta time in seconds.
     */
    void Update(float dt) override
    {
        if (m_completed) return;

        m_elapsed += dt;

        if (m_elapsed >= m_config.Duration)
        {
            m_config.Setter(m_config.End);
            
            if (m_config.Yoyo)
            {
                T temp = m_config.Start;
                m_config.Start = m_config.End;
                m_config.End = temp;
                
                m_elapsed -= m_config.Duration;
            }
            else
            {
                m_completed = true;
                auto onComplete = std::move(m_config.OnComplete);
                if (onComplete) onComplete();
                return;
            }
        }

        float t = m_elapsed / m_config.Duration;
        if (t > 1.0f) t = 1.0f;
        else if (t < 0.0f) t = 0.0f;
        
        float easedT = m_easeFunc(t);

        T currentValue = m_config.Start + (m_config.End - m_config.Start) * easedT;
        m_config.Setter(currentValue);
    }

    /** @brief Returns whether a non-yoyo tween has finished. @return `true` if completed. */
    [[nodiscard]] bool IsFinished() const override
    {
        return m_completed;
    }

private:
    TweenConfig<T>  m_config;
    float   m_elapsed = 0.0f;
    bool    m_completed = false;
    EasingFunctions::EasingFunction     m_easeFunc;
};
