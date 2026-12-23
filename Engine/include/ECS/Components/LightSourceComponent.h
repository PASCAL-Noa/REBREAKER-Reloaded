/**
 * @file LightSourceComponent.h
 * @brief Dynamic 2D point and cone light emitter component.
 */
#pragma once
#include "Data/Color.h"
#include "Data/BlendMode.h"
#include <cmath>

/**
 * @enum LightType
 * @ingroup ECSComponents
 * @brief Selects the emission geometry of a @ref LightSourceComponent.
 */
enum class LightType
{
    Point, ///< Radial omnidirectional falloff.
    Cone   ///< Directional spotlight cone.
};

/**
 * @struct LightSourceComponent
 * @ingroup ECSComponents
 * @brief Attaches a dynamic 2D light source rendered during @ref Renderer::BeginLightingPass.
 */
struct LightSourceComponent
{
    LightType Type = LightType::Point;        ///< Emission geometry (`Point` or `Cone`).
    Color LightColor{255, 255, 255, 255};     ///< RGB light color tint.
    float Radius = 250.0f;                    ///< Maximum illumination falloff radius in world units.
    float Intensity = 1.0f;                   ///< Brightness multiplier.
    float InnerRadius = 0.0f;                 ///< Radius of full intensity before falloff begins.
    float DirectionDeg = -90.0f;              ///< Cone aim angle in degrees (`-90` = upward).
    float ConeAngleDeg = 65.0f;               ///< Total cone spread angle in degrees.
    BlendMode Blend = BlendMode::Add;         ///< Lightmap compositing blend mode.
    bool IsActive = true;                     ///< Toggles light emission without removing the component.
};
