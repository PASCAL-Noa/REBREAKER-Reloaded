/**
 * @file TrailComponent.h
 * @brief Configurable motion-trail component, style presets, and HSV color utilities.
 */
#pragma once
#include "Math/Vector2.h"
#include "Data/Color.h"
#include "Data/BlendMode.h"
#include <vector>
#include <deque>
#include <cmath>
#include <cstdint>
#include <algorithm>

/**
 * @enum TrailShape
 * @ingroup ECSComponents
 * @brief Visual geometry style used to render an entity's motion wake.
 */
enum class TrailShape : uint8_t
{
    Ribbon,       ///< Continuous smooth tapered quad ribbon along the trajectory.
    Particles,    ///< Discrete fading particle streak.
    Stardust,     ///< Twinkling cosmic diamond sparkles along the wake.
    Flame,        ///< Incandescent fiery core with flickering ember sparks.
    MatrixBinary, ///< Digital binary glyphs and glowing data blocks.
    ArcPulse      ///< Crackling jagged electric arc segments.
};

/**
 * @enum TrailCosmeticId
 * @ingroup ECSComponents
 * @brief Built-in visual color/style presets for @ref TrailPresets::GetPreset.
 */
enum class TrailCosmeticId : uint8_t
{
    DefaultNeon,    ///< Pure white neon glow.
    ElectricCyan,   ///< Electric cyan-to-blue gradient.
    FireStreak,     ///< Burning orange-to-red flame trail.
    ElectricViolet, ///< High-voltage magenta/purple plasma trail.
    EmeraldLaser,   ///< Neon cyber-green streak.
    GoldenSun,      ///< Radiant gold/amber trail.
    Rainbow,        ///< Continuously shifting rainbow spectrum.
    Custom          ///< User-customized trail parameters.
};

/**
 * @struct TrailPoint
 * @ingroup ECSComponents
 * @brief Single timestamped sample recorded along an entity's trajectory.
 */
struct TrailPoint
{
    Vector2f Position{0.0f, 0.0f};      ///< World position at emission time.
    float    Age = 0.0f;                ///< Elapsed seconds since this sample was emitted.
    float    Width = 18.0f;             ///< Ribbon width at emission.
    Color    ColorTint = Colors::White; ///< Sample base color.
};

/**
 * @struct TrailConfig
 * @ingroup ECSComponents
 * @brief Appearance and sampling parameters controlling a @ref TrailComponent.
 */
struct TrailConfig
{
    TrailCosmeticId CosmeticId = TrailCosmeticId::DefaultNeon; ///< Active preset identifier.
    TrailShape      Shape = TrailShape::Ribbon;                ///< Trail rendering style.

    float     Lifetime = 0.22f;          ///< Sample lifetime in seconds before expiring.
    float     StartWidth = 18.0f;        ///< Width at the leading head of the trail.
    float     EndWidth = 2.0f;           ///< Width at the trailing tail tip.
    float     MinPointDistance = 4.0f;   ///< Minimum travel distance required before recording a new sample.
    float     MaxPointDistance = 45.0f;  ///< Distance threshold above which intermediate samples are subdivided.

    Color     StartColor{255, 255, 255, 230}; ///< Color at the head of the trail.
    Color     EndColor{255, 255, 255, 0};     ///< Color at the tail tip.

    BlendMode Blend = BlendMode::Add;    ///< Pixel blend mode (typically @ref BlendMode::Add).
    bool      FadeWidth = true;          ///< Tapers width from @ref StartWidth to @ref EndWidth over lifetime.
    bool      FadeAlpha = true;          ///< Smoothly fades opacity to 0 at the tail tip.
};

/**
 * @namespace TrailPresets
 * @ingroup ECSComponents
 * @brief Factory presets and color-space helpers for @ref TrailConfig.
 */
namespace TrailPresets
{
    /**
     * @brief Converts HSV color coordinates into an opaque RGBA @ref Color.
     * @param h Hue angle in degrees `[0, 360)`.
     * @param s Saturation in `[0, 1]`.
     * @param v Value (brightness) in `[0, 1]`.
     * @return Converted @ref Color with alpha `255`.
     */
    inline Color HsvToRgb(float h, float s, float v)
    {
        float c = v * s;
        float x = c * (1.0f - std::abs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
        float m = v - c;
        float r = 0.0f, g = 0.0f, b = 0.0f;
        if (h < 60.0f)       { r = c; g = x; }
        else if (h < 120.0f) { r = x; g = c; }
        else if (h < 180.0f) { g = c; b = x; }
        else if (h < 240.0f) { g = x; b = c; }
        else if (h < 300.0f) { r = x; b = c; }
        else                 { r = c; b = x; }

        return Color{
            static_cast<uint8_t>((r + m) * 255.0f),
            static_cast<uint8_t>((g + m) * 255.0f),
            static_cast<uint8_t>((b + m) * 255.0f),
            255
        };
    }

    /**
     * @brief Builds a pre-tuned @ref TrailConfig for the requested @ref TrailCosmeticId preset.
     * @param id Preset identifier.
     * @return Populated @ref TrailConfig.
     */
    inline TrailConfig GetPreset(TrailCosmeticId id)
    {
        TrailConfig cfg;
        cfg.CosmeticId = id;
        switch (id)
        {
            case TrailCosmeticId::DefaultNeon:
                cfg.StartColor = Color{255, 255, 255, 230};
                cfg.EndColor = Color{255, 255, 255, 0};
                cfg.Blend = BlendMode::Add;
                cfg.Lifetime = 0.22f;
                cfg.StartWidth = 18.0f;
                cfg.EndWidth = 2.0f;
                break;
            case TrailCosmeticId::ElectricCyan:
                cfg.StartColor = Color{0, 220, 255, 210};
                cfg.EndColor = Color{0, 80, 255, 0};
                cfg.Blend = BlendMode::Add;
                cfg.Lifetime = 0.22f;
                cfg.StartWidth = 18.0f;
                cfg.EndWidth = 2.0f;
                break;
            case TrailCosmeticId::FireStreak:
                cfg.StartColor = Color{255, 140, 20, 240};
                cfg.EndColor = Color{255, 30, 0, 0};
                cfg.Blend = BlendMode::Add;
                cfg.Lifetime = 0.28f;
                cfg.StartWidth = 22.0f;
                cfg.EndWidth = 3.0f;
                break;
            case TrailCosmeticId::ElectricViolet:
                cfg.StartColor = Color{210, 80, 255, 220};
                cfg.EndColor = Color{100, 20, 220, 0};
                cfg.Blend = BlendMode::Add;
                cfg.Lifetime = 0.24f;
                cfg.StartWidth = 18.0f;
                cfg.EndWidth = 2.0f;
                break;
            case TrailCosmeticId::EmeraldLaser:
                cfg.StartColor = Color{50, 255, 120, 220};
                cfg.EndColor = Color{0, 180, 60, 0};
                cfg.Blend = BlendMode::Add;
                cfg.Lifetime = 0.22f;
                cfg.StartWidth = 18.0f;
                cfg.EndWidth = 2.0f;
                break;
            case TrailCosmeticId::GoldenSun:
                cfg.StartColor = Color{255, 215, 60, 220};
                cfg.EndColor = Color{255, 110, 0, 0};
                cfg.Blend = BlendMode::Add;
                cfg.Lifetime = 0.25f;
                cfg.StartWidth = 18.0f;
                cfg.EndWidth = 2.0f;
                break;
            case TrailCosmeticId::Rainbow:
                cfg.StartColor = Color{255, 50, 150, 220};
                cfg.EndColor = Color{50, 200, 255, 0};
                cfg.Blend = BlendMode::Add;
                cfg.Lifetime = 0.30f;
                cfg.StartWidth = 20.0f;
                cfg.EndWidth = 3.0f;
                break;
            default:
                break;
        }
        return cfg;
    }
}

/**
 * @struct TrailComponent
 * @ingroup ECSComponents
 * @brief Stores sampled historical positions rendered as a glowing motion wake by @ref RenderSystem.
 */
struct TrailComponent
{
    TrailConfig Config{};                   ///< Visual appearance and sampling configuration.
    std::deque<TrailPoint> Points{};        ///< Ordered queue of active trail points (front = oldest, back = newest).
    Vector2f LastRecordedPos{0.0f, 0.0f};   ///< Position of the last emitted trail sample.
    bool HasRecordedFirst = false;          ///< Tracks whether an initial anchor sample has been captured.

    /// @brief Clears all trail history points (call when teleporting or respawning an entity).
    void Clear()
    {
        Points.clear();
        HasRecordedFirst = false;
        LastRecordedPos = Vector2f{0.0f, 0.0f};
    }
};
