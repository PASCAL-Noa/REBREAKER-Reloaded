#pragma once
#include "Data/Color.h"
#include "Data/Vertex.h"
#include "Math/Vector2.h"
#include <array>
#include <cstdint>
#include <vector>

class Renderer;
class ResourceManager;

// =============================================================================
// Zone1EnvironmentRenderer
// Self-contained animated background & lighting renderer for Chapter 1 (1-1..1-9).
// Strictly clipped inside the TV playfield ([-800, 800] x [-450, 450]) via
// UV-cropped tiling and an exterior TV mask. Zero per-frame heap allocations.
// =============================================================================
class Zone1EnvironmentRenderer
{
public:
    Zone1EnvironmentRenderer();

    void LoadAssets(ResourceManager& resources);
    void Reset();
    void Update(float dt, int subBiome, int stageInChapter);

    // Renders the full animated background strictly inside the TV area ([-800, 800] x [-450, 450]).
    void Render(Renderer& render, int subBiome, int stageInChapter,
                const Vector2f& camPos, const Vector2f& paddlePos) const;

    // Emits dynamic 2D lights (sweeping searchlights, rooftop neon glows, moon & orbital bloom)
    // inside GameScene's BeginLightingPass..EndLightingPass pass.
    void RenderLights(Renderer& render, int subBiome, int stageInChapter,
                      const Vector2f& camPos, const Vector2f& paddlePos) const;

private:
    struct SkyStar
    {
        float   X = 0.0f;
        float   Y = 0.0f;
        float   Depth = 0.5f;
        float   Size = 1.5f;
        float   TwinklePhase = 0.0f;
        float   TwinkleSpeed = 2.0f;
        Color   Tint{190, 230, 255, 255};
    };

    struct FlyingSpeeder
    {
        Vector2f Position{0.0f, 0.0f};
        float    SpeedX = 120.0f;
        float    Depth = 0.5f;      // 0.35 = far lane, 0.75 = mid lane
        float    TrailLen = 36.0f;
        float    Size = 2.6f;
        Color    HeadColor{255, 210, 120, 235};
        Color    TrailColor{80, 235, 255, 160};
    };

    struct AmbientMote
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, -24.0f};
        float    Size = 2.2f;
        float    Phase = 0.0f;
        bool     IsRainStreak = false;
        Color    Tint{105, 235, 255, 130};
    };

    struct Searchlight
    {
        float BaseX = 0.0f;
        float BaseY = 445.0f;
        float CenterAngleDeg = -90.0f;
        float SweepAmpDeg = 24.0f;
        float SweepSpeed = 0.55f;
        float Phase = 0.0f;
        float Range = 740.0f;
        float ConeDeg = 18.0f;
        Color Tint{65, 215, 255, 255};
    };

    struct FloatingCloud
    {
        Vector2f Position{0.0f, 0.0f};
        float    SpeedX = 18.0f;
        float    ScaleX = 1.0f;
        float    ScaleY = 1.0f;
        float    Depth = 0.25f;
        uint8_t  Alpha = 110;
    };

    void RenderNeonCityAct(Renderer& render, int stageInChapter,
                           const Vector2f& camPos, const Vector2f& paddlePos) const;
    void RenderOrbitalAscentAct(Renderer& render, int stageInChapter,
                                const Vector2f& camPos, const Vector2f& paddlePos) const;
    void RenderDeepSpaceAct(Renderer& render, int stageInChapter,
                            const Vector2f& camPos, const Vector2f& paddlePos) const;

    void DrawTiledHorizontalLayer(Renderer& render, uint32_t texId, float centerY,
                                  float texWidth, float scaleX, float scaleY,
                                  float scrollX, const Color& tint) const;

    float m_time = 0.0f;

    // Pre-allocated simulation pools (zero per-frame allocations)
    std::array<SkyStar, 96>       m_stars{};
    std::array<FlyingSpeeder, 14> m_speeders{};
    std::array<AmbientMote, 54>   m_motes{};
    std::array<Searchlight, 4>    m_searchlights{};
    std::array<FloatingCloud, 6>  m_clouds{};

    mutable std::vector<Vertex> m_quadScratch;

    // Bespoke Zone 1 Art Assets (Resources/sprite/story/zone1/)
    uint32_t m_cityFarTexId = 0;       // Distant megastructures & towers
    uint32_t m_cityMidTexId = 0;       // Mid-ground cyber-arcade skyline with lit windows
    uint32_t m_cityNearTexId = 0;      // Foreground industrial rooftops & neon walkways
    uint32_t m_nightCloudTexId = 0;    // Soft layered night cloud / neon smog bank
    uint32_t m_moonHaloTexId = 0;      // Retro crescent/full moon with atmospheric bloom
    uint32_t m_orbitalRingTexId = 0;   // Act II planetary curve & orbital megastructure
    uint32_t m_nebulaTexId = 0;        // Act III deep-space plasma nebula
};
