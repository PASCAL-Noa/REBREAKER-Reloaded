/**
 * @file SceneTransition.h
 * @brief Phase state and configuration descriptor for animated @ref SceneManager transitions.
 */
#pragma once
#include "Data/SceneTransitionType.h"
#include "Data/Color.h"
#include "Math/EasingFunctions.h"

/**
 * @enum SceneTransitionPhase
 * @ingroup EngineCore
 * @brief Represents the current stage of a two-phase scene transition.
 */
enum class SceneTransitionPhase
{
    Idle,       ///< No transition active.
    Covering,   ///< Outgoing phase: overlay masks the current scene (`progress: 0 -> 1`).
    Uncovering  ///< Incoming phase: overlay reveals the newly initialized scene (`progress: 1 -> 0`).
};

/**
 * @struct SceneTransitionConfig
 * @ingroup EngineCore
 * @brief Configuration bundle describing how a scene transition looks and eases over time.
 */
struct SceneTransitionConfig
{
    SceneTransitionType Type = SceneTransitionType::FadeBlack;                    ///< Visual transition effect style.
    float Duration = 0.45f;                                                       ///< Total transition duration in seconds (split across cover + uncover).
    Color FadeColor = Colors::Black;                                              ///< Base color for fade/wipe overlays.
    EasingFunctions::EasingType Ease = EasingFunctions::EasingType::EaseInOutQuad;///< Easing curve driving transition progress.
};
