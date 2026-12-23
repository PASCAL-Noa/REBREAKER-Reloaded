/**
 * @file SceneManager.h
 * @brief Manages active @ref Scene ownership, deferred scene switching, and animated screen transitions.
 */
#pragma once
#include "Scene.h"
#include "Data/Color.h"
#include "Core/SceneTransition.h"
#include "ECS/Tween.h"

#include <memory>
#include <functional>
#include <tuple>
#include <utility>

/**
 * @class SceneManager
 * @ingroup EngineCore
 * @brief Controls the active @ref Scene lifecycle and executes two-phase (`Covering` -> swap -> `Uncovering`) transitions.
 */
class SceneManager
{
public:
    /// @brief Constructs an empty scene manager with default fade transition settings.
    SceneManager();
    /// @brief Destructor.
    ~SceneManager();

    /**
     * @brief Calls @ref Scene::OnDestroy on the active scene and releases all pending transition state.
     * @param context Engine service context passed to @ref Scene::OnDestroy.
     */
    void Shutdown(GameContext& context);

    /** @brief Sets the default transition used by @ref LoadScene. @param config Transition style, duration, color, and easing. */
    void SetDefaultTransition(const SceneTransitionConfig& config);
    /**
     * @brief Convenience overload setting default transition parameters.
     * @param type Visual transition style.
     * @param duration Total covering + uncovering duration in seconds.
     * @param color Overlay fade color.
     * @param ease Easing curve for progress interpolation.
     */
    void SetDefaultTransition(SceneTransitionType type, float duration = 0.65f, Color color = Colors::Black, EasingFunctions::EasingType ease = EasingFunctions::EasingType::EaseInOutCubic);
    /** @brief Returns the current default transition configuration. @return Const transition config reference. */
    [[nodiscard]] const SceneTransitionConfig& GetDefaultTransition() const noexcept { return m_defaultTransitionConfig; }

    /** @brief Returns the active transition phase (`Idle`, `Covering`, or `Uncovering`). @return Current @ref SceneTransitionPhase. */
    [[nodiscard]] SceneTransitionPhase GetTransitionPhase() const noexcept { return m_transitionPhase; }
    /** @brief Returns normalized overlay coverage progress in `[0.0f, 1.0f]`. @return Current transition progress. */
    [[nodiscard]] float GetTransitionProgress() const noexcept { return m_transitionProgress; }
    /** @brief Returns whether a scene transition is currently running. @return `true` when phase is not `Idle`. */
    [[nodiscard]] bool IsTransitionActive() const noexcept { return m_transitionPhase != SceneTransitionPhase::Idle; }
    /** @brief Returns the visual type of the active transition. @return Active @ref SceneTransitionType. */
    [[nodiscard]] SceneTransitionType GetCurrentTransitionType() const noexcept { return m_transitionConfig.Type; }

    /**
     * @brief Schedules loading scene type @p T using the default transition.
     * @tparam T Concrete subclass of @ref Scene.
     * @tparam Args Constructor argument types forwarded to @p T.
     * @param args Arguments forwarded to @p T's constructor when instantiated at the transition midpoint.
     */
    template <typename T, typename... Args>
    void LoadScene(Args&&... args);

    /**
     * @brief Schedules loading scene type @p T with an explicit @ref SceneTransitionConfig.
     * @tparam T Concrete subclass of @ref Scene.
     * @tparam Args Constructor argument types forwarded to @p T.
     * @param config Custom transition configuration.
     * @param args Arguments forwarded to @p T's constructor.
     */
    template <typename T, typename... Args>
    void LoadSceneWithTransition(const SceneTransitionConfig& config, Args&&... args);

    /**
     * @brief Schedules loading scene type @p T with inline transition parameters.
     * @tparam T Concrete subclass of @ref Scene.
     * @tparam Args Constructor argument types forwarded to @p T.
     * @param type Transition effect style.
     * @param duration Total transition duration in seconds.
     * @param color Fade color.
     * @param ease Easing curve.
     * @param args Arguments forwarded to @p T's constructor.
     */
    template <typename T, typename... Args>
    void LoadSceneWithTransition(SceneTransitionType type, float duration = 0.65f, Color color = Colors::Black, EasingFunctions::EasingType ease = EasingFunctions::EasingType::EaseInOutCubic, Args&&... args);

    /**
     * @brief Schedules an immediate cut to scene type @p T with zero transition delay.
     * @tparam T Concrete subclass of @ref Scene.
     * @tparam Args Constructor argument types forwarded to @p T.
     * @param args Arguments forwarded to @p T's constructor.
     */
    template <typename T, typename... Args>
    void LoadSceneInstant(Args&&... args);

    /**
     * @brief Advances active transition tweens, performs deferred scene swaps, and ticks the active scene.
     * @param dt Frame delta time in seconds.
     * @param context Shared engine services.
     */
    void Update(float dt, GameContext& context);

    /**
     * @brief Renders the active scene followed by any active transition overlay.
     * @param context Shared engine services.
     */
    void Render(GameContext& context) const;

    /** @brief Queries the active scene's post-process shader handle. @return Shader handle or `0`. */
    [[nodiscard]] uint32_t GetPostProcessShader() const;
    /** @brief Queries the active scene's post-process shader uniforms. @return @ref PostProcessParams struct. */
    [[nodiscard]] PostProcessParams GetPostProcessParams() const;
    /** @brief Queries the active scene's frame clear color. @return Clear @ref Color. */
    [[nodiscard]] Color GetClearColor() const;

private:
    void StartCoveringTween(float startProgress);
    void StartUncoveringTween();

    std::unique_ptr<Scene> m_currentScene = nullptr;
    std::function<std::unique_ptr<Scene>()> m_pendingSceneFactory = nullptr;

    SceneTransitionConfig m_defaultTransitionConfig;
    SceneTransitionConfig m_transitionConfig;
    SceneTransitionPhase m_transitionPhase = SceneTransitionPhase::Idle;
    float m_transitionProgress = 0.0f;
    std::unique_ptr<Tween<float>> m_transitionTween = nullptr;
    bool m_midpointReached = false;
    bool m_uncoverCompleted = false;
    bool m_transitionPending = false;
};

template <typename T, typename... Args>
void SceneManager::LoadScene(Args&&... args)
{
    LoadSceneWithTransition<T>(m_defaultTransitionConfig, std::forward<Args>(args)...);
}

template <typename T, typename... Args>
void SceneManager::LoadSceneWithTransition(SceneTransitionType type, float duration, Color color, EasingFunctions::EasingType ease, Args&&... args)
{
    SceneTransitionConfig config{
        .Type = type,
        .Duration = duration,
        .FadeColor = color,
        .Ease = ease
    };
    LoadSceneWithTransition<T>(config, std::forward<Args>(args)...);
}

template <typename T, typename... Args>
void SceneManager::LoadSceneWithTransition(const SceneTransitionConfig& config, Args&&... args)
{
    auto tupleArgs = std::make_tuple(std::forward<Args>(args)...);
    m_pendingSceneFactory = [tupleArgs = std::move(tupleArgs)]() mutable {
        return std::apply([](auto&&... unpacked) {
            return std::make_unique<T>(std::forward<decltype(unpacked)>(unpacked)...);
        }, std::move(tupleArgs));
    };

    m_transitionConfig = config;
    m_transitionPending = true;
}

template <typename T, typename... Args>
void SceneManager::LoadSceneInstant(Args&&... args)
{
    SceneTransitionConfig config{
        .Type = SceneTransitionType::None,
        .Duration = 0.0f,
        .FadeColor = Colors::Black,
        .Ease = EasingFunctions::EasingType::Linear
    };
    LoadSceneWithTransition<T>(config, std::forward<Args>(args)...);
}
