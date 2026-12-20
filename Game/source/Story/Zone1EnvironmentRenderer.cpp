#include "Story/Zone1EnvironmentRenderer.h"
#include "Story/StoryRenderHelpers.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include "Graphics/Renderer.h"
#include "Resources/ResourceManager.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr float kDegToRad = StoryHelpers::kPi / 180.0f;
// Full-viewport extended world backdrop bounds (at Zoom=0.75, 16:9 covers [-1067, +1067] x [-600, +600])
constexpr float kBgHalfW  = 1450.0f;
constexpr float kBgHalfH  = 780.0f;

// Deterministic lightweight hash in [0, 1) so particle/star distributions stay repeatable across runs
[[nodiscard]] float Hash01(uint32_t seed) noexcept
{
    seed ^= seed >> 16;
    seed *= 0x7feb352du;
    seed ^= seed >> 15;
    seed *= 0x846ca68bu;
    seed ^= seed >> 16;
    return static_cast<float>(seed & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

void PushGradientQuad(std::vector<Vertex>& out, float left, float top, float right, float bottom,
                      const Color& topCol, const Color& botCol)
{
    out.push_back(Vertex{left,  top,    topCol, 0.0f, 0.0f});
    out.push_back(Vertex{right, top,    topCol, 0.0f, 0.0f});
    out.push_back(Vertex{right, bottom, botCol, 0.0f, 0.0f});
    out.push_back(Vertex{left,  top,    topCol, 0.0f, 0.0f});
    out.push_back(Vertex{right, bottom, botCol, 0.0f, 0.0f});
    out.push_back(Vertex{left,  bottom, botCol, 0.0f, 0.0f});
}
} // namespace

Zone1EnvironmentRenderer::Zone1EnvironmentRenderer()
{
    m_quadScratch.reserve(64);
    Reset();
}

void Zone1EnvironmentRenderer::LoadAssets(ResourceManager& resources)
{
    m_cityFarTexId       = resources.LoadResource("Resources/sprite/story/zone1/z1_city_far.png");
    m_cityMidTexId       = resources.LoadResource("Resources/sprite/story/zone1/z1_city_mid.png");
    m_cityNearTexId      = resources.LoadResource("Resources/sprite/story/zone1/z1_city_near.png");
    m_nightCloudTexId    = resources.LoadResource("Resources/sprite/story/zone1/z1_night_cloud.png");
    m_moonHaloTexId      = resources.LoadResource("Resources/sprite/story/zone1/z1_moon_halo.png");
    m_planetHorizonTexId  = resources.LoadResource("Resources/sprite/story/zone1/z1_planet_city_horizon.png");
    m_stratoCloudTexId    = resources.LoadResource("Resources/sprite/story/zone1/z1_strato_cloud_layer.png");
    m_orbitalMoonTexId    = resources.LoadResource("Resources/sprite/story/zone1/z1_orbital_moon.png");
    m_orbitalShipTexId    = resources.LoadResource("Resources/sprite/story/zone1/z1_orbital_ship.png");
    m_orbitalStationTexId = resources.LoadResource("Resources/sprite/story/zone1/z1_orbital_station.png");
    m_satelliteTexId      = resources.LoadResource("Resources/sprite/story/zone1/z1_orbital_satellite.png");
    m_orbitalRingTexId    = resources.LoadResource("Resources/sprite/story/zone1/z1_orbital_ring_gate.png");
    m_auroraRibbonTexId   = resources.LoadResource("Resources/sprite/story/zone1/z1_aurora_ribbon.png");
    m_nebulaTexId           = resources.LoadResource("Resources/sprite/boss/space_nebula_cloud.png");
    m_deepSpaceOutpostTexId = resources.LoadResource("Resources/sprite/story/zone1/z1_deep_space_outpost.png");
    m_spaceDebrisTexId      = resources.LoadResource("Resources/sprite/boss/space_debris_cluster.png");
    for (size_t i = 0; i < m_galaxyFrames.size(); ++i)
    {
        const int frameIdx = static_cast<int>(i * 3);
        m_galaxyFrames[i] = resources.LoadResource("Resources/sprite/boss/space_galaxy_f" + std::to_string(frameIdx) + ".png");
    }
}

void Zone1EnvironmentRenderer::Reset()
{
    m_time = 0.0f;

    // 1. Starfield spanning the full extended viewport (never interacts with playfield)
    for (size_t i = 0; i < m_stars.size(); ++i)
    {
        const uint32_t s = static_cast<uint32_t>(i * 7919u + 137u);
        auto& st = m_stars[i];
        st.X = -1240.0f + Hash01(s + 1u) * 2480.0f;
        st.Y = -630.0f + Hash01(s + 2u) * 1260.0f;
        st.Depth = 0.22f + Hash01(s + 3u) * 0.78f;
        st.Size = 1.0f + st.Depth * 1.65f;
        st.TwinklePhase = Hash01(s + 4u) * 6.28318f;
        st.TwinkleSpeed = 1.4f + Hash01(s + 5u) * 3.2f;

        const float tintRoll = Hash01(s + 6u);
        if (tintRoll < 0.62f)
            st.Tint = Color{185, 228, 255, 255};
        else if (tintRoll < 0.86f)
            st.Tint = Color{240, 245, 255, 255};
        else
            st.Tint = Color{215, 165, 255, 255};
    }

    // 2. Flying aerial speeders cruising across 2 depth lanes between skyscrapers
    for (size_t i = 0; i < m_speeders.size(); ++i)
    {
        const uint32_t s = static_cast<uint32_t>(i * 4211u + 53u);
        const bool isMidLane = (i >= m_speeders.size() / 2);
        const bool goingRight = ((i % 2) == 0);
        auto& sp = m_speeders[i];
        sp.Depth = isMidLane ? 0.72f : 0.36f;
        sp.Position.X = -1260.0f + Hash01(s + 1u) * 2520.0f;
        sp.Position.Y = isMidLane
            ? (235.0f + Hash01(s + 2u) * 140.0f)
            : (145.0f + Hash01(s + 2u) * 125.0f);
        const float baseSpeed = isMidLane ? (125.0f + Hash01(s + 3u) * 85.0f) : (58.0f + Hash01(s + 3u) * 48.0f);
        sp.SpeedX = goingRight ? baseSpeed : -baseSpeed;
        sp.TrailLen = isMidLane ? (34.0f + Hash01(s + 4u) * 24.0f) : (20.0f + Hash01(s + 4u) * 14.0f);
        sp.Size = isMidLane ? 2.4f : 1.6f;

        if (goingRight)
        {
            sp.HeadColor  = Color{255, 235, 165, 240};
            sp.TrailColor = isMidLane ? Color{70, 225, 255, 175} : Color{75, 190, 245, 130};
        }
        else
        {
            sp.HeadColor  = Color{255, 120, 185, 235};
            sp.TrailColor = isMidLane ? Color{255, 85, 195, 165} : Color{195, 95, 245, 125};
        }
    }

    // 3. Atmospheric city particles (gentle rising glowing motes + soft diagonal neon rain streaks)
    for (size_t i = 0; i < m_motes.size(); ++i)
    {
        const uint32_t s = static_cast<uint32_t>(i * 3571u + 911u);
        auto& m = m_motes[i];
        m.IsRainStreak = (i >= 30);
        m.Position.X = -1200.0f + Hash01(s + 1u) * 2400.0f;
        m.Position.Y = -620.0f + Hash01(s + 2u) * 1240.0f;
        m.Phase = Hash01(s + 3u) * 6.28318f;

        if (m.IsRainStreak)
        {
            m.Velocity = Vector2f{-42.0f - Hash01(s + 4u) * 20.0f, 235.0f + Hash01(s + 5u) * 125.0f};
            m.Size = 14.0f + Hash01(s + 6u) * 12.0f; // streak length
            m.Tint = ((i % 3) == 0) ? Color{210, 125, 255, 62} : Color{95, 220, 255, 68};
        }
        else
        {
            m.Velocity = Vector2f{-12.0f + Hash01(s + 4u) * 24.0f, -16.0f - Hash01(s + 5u) * 26.0f};
            m.Size = 1.4f + Hash01(s + 6u) * 1.9f;
            const float roll = Hash01(s + 7u);
            if (roll < 0.55f)
                m.Tint = Color{85, 228, 255, 145};
            else if (roll < 0.82f)
                m.Tint = Color{255, 198, 108, 130};
            else
                m.Tint = Color{235, 115, 255, 130};
        }
    }

    // 4. Sweeping nocturnal city searchlights anchored behind the skyline
    m_searchlights[0] = Searchlight{-640.0f, 540.0f, -74.0f, 22.0f, 0.42f, 0.30f, 920.0f, 20.0f, Color{65, 210, 255, 255}};
    m_searchlights[1] = Searchlight{ 615.0f, 540.0f, -106.0f, 24.0f, 0.36f, 2.40f, 920.0f, 20.0f, Color{75, 220, 255, 255}};
    m_searchlights[2] = Searchlight{-185.0f, 540.0f, -84.0f, 28.0f, 0.52f, 4.10f, 860.0f, 17.0f, Color{235, 95, 220, 255}};
    m_searchlights[3] = Searchlight{ 240.0f, 540.0f, -96.0f, 25.0f, 0.46f, 1.35f, 870.0f, 17.0f, Color{110, 175, 255, 255}};

    // 5. Drifting nocturnal cloud banks across full extended sky
    m_clouds[0] = FloatingCloud{Vector2f{-760.0f, -385.0f},  11.0f, 0.96f, 0.84f, 0.14f, 130};
    m_clouds[1] = FloatingCloud{Vector2f{ 140.0f, -260.0f},  15.5f, 1.12f, 0.90f, 0.18f, 118};
    m_clouds[2] = FloatingCloud{Vector2f{ 820.0f, -430.0f},   9.5f, 0.82f, 0.74f, 0.12f, 112};
    m_clouds[3] = FloatingCloud{Vector2f{-260.0f, -155.0f},  19.0f, 0.88f, 0.72f, 0.24f,  92};
    m_clouds[4] = FloatingCloud{Vector2f{ 520.0f, -185.0f},  13.5f, 0.98f, 0.76f, 0.20f, 102};
    m_clouds[5] = FloatingCloud{Vector2f{-980.0f, -220.0f},  16.5f, 0.86f, 0.70f, 0.22f,  96};

    // 6. Act II Drifting Orbital Satellites (gliding across upper stratosphere / low orbit)
    m_satellites[0] = OrbitalSatellite{Vector2f{-520.0f, -245.0f},  24.0f, 0.86f, 0.35f, 0.4f, -6.0f};
    m_satellites[1] = OrbitalSatellite{Vector2f{ 460.0f, -125.0f}, -19.0f, 0.68f, 0.24f, 2.2f,  5.0f};
    m_satellites[2] = OrbitalSatellite{Vector2f{ -80.0f, -355.0f},  15.0f, 0.56f, 0.16f, 4.1f, -3.5f};
    m_satellites[3] = OrbitalSatellite{Vector2f{ 890.0f,   55.0f}, -28.0f, 0.74f, 0.30f, 1.3f,  4.0f};

    // 7. Act II Decorative Orbital Ships (cruising smoothly & emitting dynamic engine/headlamp light)
    m_orbitalShips[0] = OrbitalShip{Vector2f{-780.0f,  -65.0f},  74.0f, 0.82f, 0.48f, 0.8f, Color{75, 228, 255, 255}};
    m_orbitalShips[1] = OrbitalShip{Vector2f{ 640.0f,   95.0f}, -62.0f, 0.70f, 0.40f, 2.7f, Color{195, 115, 255, 255}};
    m_orbitalShips[2] = OrbitalShip{Vector2f{-210.0f, -295.0f},  52.0f, 0.56f, 0.26f, 4.4f, Color{110, 235, 225, 255}};
    m_orbitalShips[3] = OrbitalShip{Vector2f{ 960.0f, -185.0f}, -84.0f, 0.66f, 0.36f, 1.9f, Color{255, 195, 115, 255}};

    // 8. Act II Periodic High-Altitude Shooting Stars
    m_shootingStars[0] = ShootingStar{Vector2f{ 520.0f, -440.0f}, Vector2f{-620.0f, 210.0f}, 0.0f, 0.65f, 1.6f, Color{165, 240, 255, 255}};
    m_shootingStars[1] = ShootingStar{Vector2f{-420.0f, -470.0f}, Vector2f{ 560.0f, 195.0f}, 0.0f, 0.70f, 4.2f, Color{225, 170, 255, 255}};
    m_shootingStars[2] = ShootingStar{Vector2f{ 860.0f, -360.0f}, Vector2f{-680.0f, 240.0f}, 0.0f, 0.60f, 6.8f, Color{255, 235, 165, 255}};
}

void Zone1EnvironmentRenderer::Update(float dt, int subBiome, int stageInChapter)
{
    m_time += dt;

    // Cloud drift (brisker in stage 1-3 & Act II upper atmosphere)
    const float cloudBoost = (subBiome == 1) ? 1.55f : ((stageInChapter >= 3) ? 1.35f : 1.0f);
    for (auto& c : m_clouds)
    {
        c.Position.X += c.SpeedX * cloudBoost * dt;
        if (c.Position.X > 1520.0f)
        {
            c.Position.X = -1520.0f;
        }
    }

    // Aerial speeders (Act I cyber-city traffic & Act II high-altitude orbital shuttles)
    if (subBiome <= 1)
    {
        const float trafficBoost = (subBiome == 1) ? 1.15f : ((stageInChapter == 2) ? 1.22f : 1.0f);
        for (auto& sp : m_speeders)
        {
            sp.Position.X += sp.SpeedX * trafficBoost * dt;
            if (sp.SpeedX > 0.0f && sp.Position.X > 1320.0f)
                sp.Position.X = -1320.0f;
            else if (sp.SpeedX < 0.0f && sp.Position.X < -1320.0f)
                sp.Position.X = 1320.0f;
        }
    }

    // Act II Orbital Satellites, Decorative Orbital Ships & High-Altitude Shooting Stars
    if (subBiome == 1)
    {
        for (auto& sat : m_satellites)
        {
            sat.Position.X += sat.SpeedX * dt;
            if (sat.SpeedX > 0.0f && sat.Position.X > 1380.0f) sat.Position.X = -1380.0f;
            else if (sat.SpeedX < 0.0f && sat.Position.X < -1380.0f) sat.Position.X = 1380.0f;
        }

        for (auto& ship : m_orbitalShips)
        {
            ship.Position.X += ship.SpeedX * dt;
            if (ship.SpeedX > 0.0f && ship.Position.X > 1440.0f) ship.Position.X = -1440.0f;
            else if (ship.SpeedX < 0.0f && ship.Position.X < -1440.0f) ship.Position.X = 1440.0f;
        }

        for (size_t i = 0; i < m_shootingStars.size(); ++i)
        {
            auto& ss = m_shootingStars[i];
            if (ss.Life > 0.0f)
            {
                ss.Position += ss.Velocity * dt;
                ss.Life -= dt;
                if (ss.Life <= 0.0f)
                {
                    ss.Cooldown = 3.2f + static_cast<float>(i) * 1.9f;
                }
            }
            else
            {
                ss.Cooldown -= dt;
                if (ss.Cooldown <= 0.0f)
                {
                    const uint32_t seed = static_cast<uint32_t>(m_time * 100.0f) + static_cast<uint32_t>(i * 977u);
                    const bool leftToRight = (i == 1);
                    ss.Position.X = leftToRight ? (-950.0f + Hash01(seed + 1u) * 520.0f) : (420.0f + Hash01(seed + 1u) * 560.0f);
                    ss.Position.Y = -520.0f + Hash01(seed + 2u) * 240.0f;
                    const float spd = 560.0f + Hash01(seed + 3u) * 240.0f;
                    ss.Velocity = Vector2f{leftToRight ? spd : -spd, 180.0f + Hash01(seed + 4u) * 110.0f};
                    ss.MaxLife = 0.55f + Hash01(seed + 5u) * 0.25f;
                    ss.Life = ss.MaxLife;
                }
            }
        }
    }

    // Atmospheric motes & diagonal rain streaks
    for (auto& m : m_motes)
    {
        m.Position += m.Velocity * dt;
        if (!m.IsRainStreak)
        {
            m.Position.X += std::sin(m_time * 1.7f + m.Phase) * 14.0f * dt;
        }

        if (m.Position.Y < -630.0f) m.Position.Y = 630.0f;
        if (m.Position.Y >  630.0f) m.Position.Y = -630.0f;
        if (m.Position.X < -1240.0f) m.Position.X = 1240.0f;
        if (m.Position.X >  1240.0f) m.Position.X = -1240.0f;
    }

    // Scroll stars downward in Orbital Ascent (Act II) & Deep Space Approach (Act III)
    if (subBiome >= 1)
    {
        const float baseFall = (subBiome == 1) ? 34.0f : 94.0f;
        for (auto& st : m_stars)
        {
            st.Y += baseFall * (0.45f + st.Depth * 0.95f) * dt;
            if (st.Y > 630.0f)
            {
                st.Y = -630.0f;
            }
        }
    }
}

void Zone1EnvironmentRenderer::DrawTiledHorizontalLayer(Renderer& render, uint32_t texId, float centerY,
                                                        float texWidth, float scaleX, float scaleY,
                                                        float scrollX, const Color& tint) const
{
    if (texId == 0) return;

    const float tileW = texWidth * scaleX;
    if (tileW <= 1.0f) return;

    // Wrap scroll offset cleanly into (-tileW, 0]
    float wrapped = std::fmod(scrollX, tileW);
    if (wrapped > 0.0f) wrapped -= tileW;

    SpriteComponent sp{texId, tint};
    // Tile seamlessly across the full extended viewport [-kBgHalfW, +kBgHalfW]
    float drawX = wrapped;
    while (drawX - tileW * 0.5f > -kBgHalfW)
    {
        drawX -= tileW;
    }
    while (drawX - tileW * 0.5f < kBgHalfW)
    {
        render.DrawSprite(sp, Transform2D{Vector2f{drawX, centerY}, 0.0f, Vector2f{scaleX, scaleY}}, BlendMode::Alpha);
        drawX += tileW;
    }
}

void Zone1EnvironmentRenderer::Render(Renderer& render, int subBiome, int stageInChapter,
                                      const Vector2f& camPos, const Vector2f& paddlePos) const
{
    if (subBiome == 0)
    {
        RenderNeonCityAct(render, stageInChapter, camPos, paddlePos);
    }
    else if (subBiome == 1)
    {
        RenderOrbitalAscentAct(render, stageInChapter, camPos, paddlePos);
    }
    else
    {
        RenderDeepSpaceAct(render, stageInChapter, camPos, paddlePos);
    }

    // Soft translucent focus veil outside the [-800, 800] x [-450, 450] playfield:
    // lets the animated world extend edge-to-edge seamlessly while keeping the gameplay zone crisp and unmistakable!
    StoryHelpers::DrawTvExteriorMask(render, Color{6, 8, 16, 118});
}

void Zone1EnvironmentRenderer::RenderNeonCityAct(Renderer& render, int stageInChapter,
                                                 const Vector2f& camPos, const Vector2f& paddlePos) const
{
    using StoryHelpers::kTvHalfWidth;
    using StoryHelpers::kTvHalfHeight;
    using StoryHelpers::WithAlpha;

    const float parallaxX = paddlePos.X + camPos.X * 0.35f;

    // Subtle visual progression across stages 1-1 -> 1-2 -> 1-3 (outskirts -> neon midtown -> high skyline)
    Color skyTop{6, 10, 26, 255};
    Color skyMid{13, 21, 50, 255};
    Color skyBot{28, 24, 68, 255};
    float skylineDropY = 0.0f; // Stage 1-3 lifts the camera slightly higher above the rooftops!

    if (stageInChapter == 2)
    {
        skyTop = Color{8, 9, 28, 255};
        skyMid = Color{18, 17, 52, 255};
        skyBot = Color{40, 20, 74, 255};
    }
    else if (stageInChapter >= 3)
    {
        skyTop = Color{5, 8, 24, 255};
        skyMid = Color{11, 20, 48, 255};
        skyBot = Color{24, 30, 72, 255};
        skylineDropY = 38.0f;
    }

    // 1. Deep nocturnal 3-stop sky gradient spanning the full extended viewport
    m_quadScratch.clear();
    PushGradientQuad(m_quadScratch, -kBgHalfW, -kBgHalfH, kBgHalfW, 110.0f, skyTop, skyMid);
    PushGradientQuad(m_quadScratch, -kBgHalfW, 110.0f, kBgHalfW, kBgHalfH, skyMid, skyBot);
    render.DrawVertices(m_quadScratch, PrimitiveType::Triangles);

    // 2. Crisp upper-sky twinkling starfield
    const float starHorizonY = 175.0f + skylineDropY;
    for (size_t i = 0; i < m_stars.size(); ++i)
    {
        const auto& st = m_stars[i];
        if (st.Y > starHorizonY) continue;
        const float twinkle = 0.45f + 0.55f * std::sin(m_time * st.TwinkleSpeed + st.TwinklePhase);
        const float heightFade = std::clamp((starHorizonY - st.Y) / 145.0f, 0.0f, 1.0f);
        const uint8_t alpha = static_cast<uint8_t>(std::clamp((65.0f + twinkle * 165.0f) * heightFade, 0.0f, 235.0f));
        const Vector2f pos{st.X - parallaxX * (0.012f * st.Depth), st.Y};
        render.DrawCircle(st.Size * 0.78f, Transform2D{pos}, WithAlpha(st.Tint, alpha));
    }

    // 3. Retro glowing full moon with smooth atmospheric halo
    if (m_moonHaloTexId != 0)
    {
        const float moonY = (stageInChapter >= 3) ? -322.0f : -292.0f;
        const Vector2f moonPos{495.0f - parallaxX * 0.018f, moonY + std::sin(m_time * 0.35f) * 3.0f};
        const float moonScale = (stageInChapter >= 3) ? 1.06f : 0.96f;
        SpriteComponent moonSp{m_moonHaloTexId, Color{255, 255, 255, 232}};
        render.DrawSprite(moonSp, Transform2D{moonPos, 0.0f, Vector2f{moonScale, moonScale}}, BlendMode::Alpha);
    }

    // 4. Drifting nocturnal clouds passing gently across the sky & moon
    if (m_nightCloudTexId != 0)
    {
        for (const auto& c : m_clouds)
        {
            const Vector2f cPos{c.Position.X - parallaxX * (c.Depth * 0.08f), c.Position.Y};
            SpriteComponent csp{m_nightCloudTexId, Color{230, 240, 255, c.Alpha}};
            render.DrawSprite(csp, Transform2D{cPos, 0.0f, Vector2f{c.ScaleX, c.ScaleY}}, BlendMode::Alpha);
        }
    }

    // 5. Soft volumetric additive sweeping searchlight beams rising behind the skyline
    const size_t beamCount = (stageInChapter == 1) ? 2u : ((stageInChapter == 2) ? 3u : 4u);
    m_quadScratch.clear();
    for (size_t i = 0; i < beamCount && i < m_searchlights.size(); ++i)
    {
        const auto& sl = m_searchlights[i];
        const float angleDeg = sl.CenterAngleDeg + std::sin(m_time * sl.SweepSpeed + sl.Phase) * sl.SweepAmpDeg;
        const float centerRad = angleDeg * kDegToRad;
        const float halfCone = (sl.ConeDeg * 0.5f) * kDegToRad;

        const Vector2f base{sl.BaseX - parallaxX * 0.032f, sl.BaseY + skylineDropY * 0.5f};
        const Vector2f tipL{base.X + std::cos(centerRad - halfCone) * sl.Range,
                            base.Y + std::sin(centerRad - halfCone) * sl.Range};
        const Vector2f tipR{base.X + std::cos(centerRad + halfCone) * sl.Range,
                            base.Y + std::sin(centerRad + halfCone) * sl.Range};

        const Color baseCol = WithAlpha(sl.Tint, 34);
        const Color tipCol  = WithAlpha(sl.Tint, 0);
        m_quadScratch.push_back(Vertex{base.X, base.Y, baseCol, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{tipL.X, tipL.Y, tipCol,  0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{tipR.X, tipR.Y, tipCol,  0.0f, 0.0f});
    }
    if (!m_quadScratch.empty())
    {
        render.DrawVertices(m_quadScratch, PrimitiveType::Triangles, 0, BlendMode::Add);
    }

    // 6. Parallax Layer 1: Distant Megastructures (auto-scrolling across full viewport)
    const float farScroll = -m_time * 13.0f - parallaxX * 0.028f;
    const Color farTint = (stageInChapter == 2) ? Color{215, 200, 255, 240} : Color{225, 238, 255, 238};
    DrawTiledHorizontalLayer(render, m_cityFarTexId, 235.0f + skylineDropY, 1600.0f, 1.0f, 1.0f, farScroll, farTint);
    render.DrawRectangle(kBgHalfW * 2.0f, 360.0f, Transform2D{Vector2f{0.0f, 610.0f + skylineDropY}}, Color{12, 22, 48, 255});

    // 7. Far-lane flying aerial speeders (cruising between far & mid towers with tapered neon light trails)
    m_quadScratch.clear();
    for (const auto& sp : m_speeders)
    {
        if (sp.Depth >= 0.5f) continue;
        const Vector2f pos{sp.Position.X - parallaxX * 0.042f, sp.Position.Y + skylineDropY * 0.7f};
        const float dir = (sp.SpeedX >= 0.0f) ? 1.0f : -1.0f;
        const Vector2f tail{pos.X - dir * sp.TrailLen, pos.Y};
        const float halfH = sp.Size * 0.65f;
        const Color tailCol = WithAlpha(sp.TrailColor, 0);
        m_quadScratch.push_back(Vertex{tail.X, tail.Y - halfH * 0.4f, tailCol, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{pos.X,  pos.Y  - halfH, sp.TrailColor, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{pos.X,  pos.Y  + halfH, sp.TrailColor, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{tail.X, tail.Y - halfH * 0.4f, tailCol, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{pos.X,  pos.Y  + halfH, sp.TrailColor, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{tail.X, tail.Y + halfH * 0.4f, tailCol, 0.0f, 0.0f});
    }
    if (!m_quadScratch.empty())
    {
        render.DrawVertices(m_quadScratch, PrimitiveType::Triangles, 0, BlendMode::Add);
    }
    for (const auto& sp : m_speeders)
    {
        if (sp.Depth >= 0.5f) continue;
        const Vector2f pos{sp.Position.X - parallaxX * 0.042f, sp.Position.Y + skylineDropY * 0.7f};
        render.DrawCircle(sp.Size * 1.1f, Transform2D{pos}, sp.HeadColor, BlendMode::Add);
    }

    // 8. Parallax Layer 2: Detailed Mid-Ground Retro Cyber Skyline
    const float midScroll = -m_time * 28.0f - parallaxX * 0.058f;
    const Color midTint = (stageInChapter == 2) ? Color{250, 232, 255, 246} : Color{245, 250, 255, 246};
    DrawTiledHorizontalLayer(render, m_cityMidTexId, 305.0f + skylineDropY, 1600.0f, 1.0f, 1.0f, midScroll, midTint);

    // 9. Mid-lane flying aerial speeders (faster tapered neon trails in front of mid-ground towers)
    m_quadScratch.clear();
    for (const auto& sp : m_speeders)
    {
        if (sp.Depth < 0.5f) continue;
        const Vector2f pos{sp.Position.X - parallaxX * 0.075f, sp.Position.Y + skylineDropY * 0.5f};
        const float dir = (sp.SpeedX >= 0.0f) ? 1.0f : -1.0f;
        const Vector2f tail{pos.X - dir * sp.TrailLen, pos.Y};
        const float halfH = sp.Size * 0.75f;
        const Color tailCol = WithAlpha(sp.TrailColor, 0);
        m_quadScratch.push_back(Vertex{tail.X, tail.Y - halfH * 0.35f, tailCol, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{pos.X,  pos.Y  - halfH, sp.TrailColor, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{pos.X,  pos.Y  + halfH, sp.TrailColor, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{tail.X, tail.Y - halfH * 0.35f, tailCol, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{pos.X,  pos.Y  + halfH, sp.TrailColor, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{tail.X, tail.Y + halfH * 0.35f, tailCol, 0.0f, 0.0f});
    }
    if (!m_quadScratch.empty())
    {
        render.DrawVertices(m_quadScratch, PrimitiveType::Triangles, 0, BlendMode::Add);
    }
    for (const auto& sp : m_speeders)
    {
        if (sp.Depth < 0.5f) continue;
        const Vector2f pos{sp.Position.X - parallaxX * 0.075f, sp.Position.Y + skylineDropY * 0.5f};
        render.DrawCircle(sp.Size * 1.35f, Transform2D{pos}, sp.HeadColor, BlendMode::Add);
        render.DrawCircle(sp.Size * 0.65f, Transform2D{pos}, Color{255, 255, 255, 235}, BlendMode::Add);
    }

    // 10. Subtle breathing city horizon neon wash nestled along the lower skyline
    const float glowPulse = 0.72f + 0.28f * std::sin(m_time * 1.6f);
    const Color horizonGlow = (stageInChapter == 2)
        ? Color{180, 62, 215, static_cast<uint8_t>(26.0f * glowPulse)}
        : Color{42, 175, 235, static_cast<uint8_t>(24.0f * glowPulse)};
    m_quadScratch.clear();
    PushGradientQuad(m_quadScratch, -kBgHalfW, 300.0f, kBgHalfW, kBgHalfH,
                     WithAlpha(horizonGlow, 0), horizonGlow);
    render.DrawVertices(m_quadScratch, PrimitiveType::Triangles, 0, BlendMode::Add);

    // 11. Parallax Layer 3: Dark Foreground Rooftop Silhouettes anchored cleanly to screen bottom
    const float nearScroll = -m_time * 48.0f - parallaxX * 0.095f;
    DrawTiledHorizontalLayer(render, m_cityNearTexId, 488.0f + skylineDropY * 0.25f, 1600.0f, 1.0f, 1.0f, nearScroll, Color{235, 244, 255, 252});
    render.DrawRectangle(kBgHalfW * 2.0f, 240.0f, Transform2D{Vector2f{0.0f, 705.0f}}, Color{7, 11, 24, 255});

    // 12. Atmospheric particles (rising luminous city motes + subtle neon mist rain in Stage 1-2)
    for (const auto& m : m_motes)
    {
        if (m.IsRainStreak)
        {
            if (stageInChapter != 2) continue;
            const Vector2f dir = m.Velocity.Normalized();
            const Vector2f head = m.Position;
            const Vector2f tail = head - dir * m.Size;
            render.DrawLine(tail, head, m.Tint, 1.2f);
        }
        else
        {
            const float shimmer = 0.40f + 0.60f * std::sin(m_time * 3.1f + m.Phase);
            const uint8_t alpha = static_cast<uint8_t>(static_cast<float>(m.Tint.a) * shimmer);
            render.DrawCircle(m.Size, Transform2D{m.Position}, WithAlpha(m.Tint, alpha), BlendMode::Add);
        }
    }
}

void Zone1EnvironmentRenderer::RenderOrbitalAscentAct(Renderer& render, int stageInChapter,
                                                      const Vector2f& camPos, const Vector2f& paddlePos) const
{
    using StoryHelpers::WithAlpha;

    const float parallaxX = paddlePos.X + camPos.X * 0.35f;
    // Normalized altitude progression across Act II: 0.0 (Stage 1-4), 0.5 (Stage 1-5), 1.0 (Stage 1-6)
    const int clampedStage = std::clamp(stageInChapter, 4, 6);
    const float altT = static_cast<float>(clampedStage - 4) * 0.5f;

    // 1. Progressive stratospheric -> near-space sky gradient spanning the full extended viewport
    Color skyTop{5, 9, 26, 255};
    Color skyMid{11, 22, 54, 255};
    Color skyBot{18, 36, 78, 255};
    if (clampedStage == 5)
    {
        skyTop = Color{4, 6, 22, 255};
        skyMid = Color{10, 14, 42, 255};
        skyBot = Color{18, 24, 62, 255};
    }
    else if (clampedStage >= 6)
    {
        skyTop = Color{3, 4, 15, 255};
        skyMid = Color{9, 10, 32, 255};
        skyBot = Color{16, 18, 48, 255};
    }

    m_quadScratch.clear();
    PushGradientQuad(m_quadScratch, -kBgHalfW, -kBgHalfH, kBgHalfW, 80.0f, skyTop, skyMid);
    PushGradientQuad(m_quadScratch, -kBgHalfW, 80.0f, kBgHalfW, kBgHalfH, skyMid, skyBot);
    render.DrawVertices(m_quadScratch, PrimitiveType::Triangles);

    // 2. Faint deep-space nebula preview softly emerging at the edge of space (Stage 1-6)
    if (clampedStage >= 6 && m_nebulaTexId != 0)
    {
        const Vector2f nebPos{-240.0f - parallaxX * 0.014f, -210.0f + std::sin(m_time * 0.22f) * 14.0f};
        render.DrawSprite(SpriteComponent{m_nebulaTexId, Color{145, 72, 255, 34}},
                          Transform2D{nebPos, m_time * 1.4f, Vector2f{1.35f, 1.15f}}, BlendMode::Add);
    }

    // 3. Multi-depth twinkling & slowly descending orbital starfield (denser & brighter at higher altitude)
    const float starHorizonY = 285.0f + altT * 130.0f;
    for (size_t i = 0; i < m_stars.size(); ++i)
    {
        const auto& st = m_stars[i];
        if (st.Y > starHorizonY) continue;
        const float heightFade = std::clamp((starHorizonY - st.Y) / 140.0f, 0.0f, 1.0f);
        const float twinkle = 0.48f + 0.52f * std::sin(m_time * st.TwinkleSpeed + st.TwinklePhase);
        const float brightness = (0.72f + altT * 0.28f) * heightFade;
        const uint8_t alpha = static_cast<uint8_t>((75.0f + twinkle * 165.0f) * brightness);
        const Vector2f pos{st.X - parallaxX * (0.020f * st.Depth), st.Y};
        render.DrawCircle(st.Size * (0.82f + altT * 0.14f), Transform2D{pos}, WithAlpha(st.Tint, alpha));
        if (st.Depth > 0.78f && twinkle > 0.82f && heightFade > 0.55f)
        {
            const float arm = st.Size * 2.5f;
            const Color glintCol = WithAlpha(st.Tint, static_cast<uint8_t>(alpha * 0.45f));
            render.DrawLine(pos - Vector2f{arm, 0.0f}, pos + Vector2f{arm, 0.0f}, glintCol, 1.0f);
            render.DrawLine(pos - Vector2f{0.0f, arm}, pos + Vector2f{0.0f, arm}, glintCol, 1.0f);
        }
    }

    // 4. Shimmering ionized upper-atmosphere Aurora Ribbon (undulating gently across the upper sky)
    if (m_auroraRibbonTexId != 0)
    {
        const float auroraBaseAlpha = (clampedStage == 4) ? 68.0f : ((clampedStage == 5) ? 116.0f : 96.0f);
        const float auroraPulse = 0.82f + 0.18f * std::sin(m_time * 0.75f);
        const float auroraY = -285.0f - altT * 42.0f + std::sin(m_time * 0.35f) * 14.0f;
        const float auroraX = std::sin(m_time * 0.18f) * 65.0f - parallaxX * 0.015f;
        const uint8_t a1 = static_cast<uint8_t>(auroraBaseAlpha * auroraPulse);
        const uint8_t a2 = static_cast<uint8_t>(auroraBaseAlpha * 0.55f * (1.0f - 0.18f * std::cos(m_time * 0.62f)));
        render.DrawSprite(SpriteComponent{m_auroraRibbonTexId, Color{190, 255, 245, a1}},
                          Transform2D{Vector2f{auroraX, auroraY}, -3.0f, Vector2f{2.15f, 1.05f}}, BlendMode::Add);
        render.DrawSprite(SpriteComponent{m_auroraRibbonTexId, Color{185, 145, 255, a2}},
                          Transform2D{Vector2f{-auroraX * 0.6f + 140.0f, auroraY + 34.0f}, 2.5f, Vector2f{1.85f, 0.85f}}, BlendMode::Add);
    }

    // 5. Crisp Crescent Orbital Moon with realistic high-altitude perspective (rises & sharpens from 1-4 -> 1-6)
    if (m_orbitalMoonTexId != 0)
    {
        const Vector2f moonPos{(710.0f - altT * 95.0f) - parallaxX * 0.012f, -345.0f - altT * 52.0f};
        const float moonScale = 0.56f + altT * 0.26f;
        const uint8_t moonAlpha = static_cast<uint8_t>(208.0f + altT * 42.0f);
        render.DrawSprite(SpriteComponent{m_orbitalMoonTexId, Color{235, 245, 255, moonAlpha}},
                          Transform2D{moonPos, -8.0f, Vector2f{moonScale, moonScale}}, BlendMode::Alpha);
    }

    // 5b. Distant High-Orbit Relay Station floating quietly in the upper-left sky
    if (m_orbitalStationTexId != 0)
    {
        const float statBob = std::sin(m_time * 0.45f) * 8.0f;
        const Vector2f statPos{(-725.0f + altT * 115.0f) - parallaxX * 0.024f, (-255.0f + altT * 28.0f) + statBob};
        const float statScale = 0.58f + altT * 0.24f;
        const uint8_t statAlpha = static_cast<uint8_t>(145.0f + altT * 85.0f);
        render.DrawSprite(SpriteComponent{m_orbitalStationTexId, Color{225, 240, 255, statAlpha}},
                          Transform2D{statPos, 4.0f + std::sin(m_time * 0.25f) * 2.0f, Vector2f{statScale, statScale}}, BlendMode::Alpha);

        // Subtle blinking station spire beacon
        const float blink = std::sin(m_time * 3.1f + 0.7f);
        if (blink > 0.2f)
        {
            const float pulse = (blink - 0.2f) / 0.8f;
            const Vector2f beaconPos{statPos.X + 4.0f * statScale, statPos.Y - 64.0f * statScale};
            render.DrawCircle(6.0f * statScale * pulse, Transform2D{beaconPos},
                              Color{255, 85, 135, static_cast<uint8_t>(165.0f * pulse)}, BlendMode::Add);
        }
    }

    // 6. High-altitude Shooting Stars streaking across the upper sky (Stages 1-5 & 1-6)
    if (clampedStage >= 5)
    {
        m_quadScratch.clear();
        for (const auto& ss : m_shootingStars)
        {
            if (ss.Life <= 0.0f || ss.MaxLife <= 0.0f) continue;
            const float norm = std::clamp(ss.Life / ss.MaxLife, 0.0f, 1.0f);
            const float fade = std::sin(norm * 3.14159265f);
            const Vector2f dir = ss.Velocity.Normalized();
            const Vector2f perp{-dir.Y, dir.X};
            const Vector2f head{ss.Position.X - parallaxX * 0.022f, ss.Position.Y};
            const Vector2f tail = head - dir * (115.0f + 55.0f * fade);
            const float halfW = 2.6f * fade;
            const Color headCol = WithAlpha(ss.Tint, static_cast<uint8_t>(235.0f * fade));
            const Color tailCol = WithAlpha(ss.Tint, 0);

            m_quadScratch.push_back(Vertex{tail.X, tail.Y, tailCol, 0.0f, 0.0f});
            m_quadScratch.push_back(Vertex{head.X + perp.X * halfW, head.Y + perp.Y * halfW, headCol, 0.0f, 0.0f});
            m_quadScratch.push_back(Vertex{head.X - perp.X * halfW, head.Y - perp.Y * halfW, headCol, 0.0f, 0.0f});
        }
        if (!m_quadScratch.empty())
        {
            render.DrawVertices(m_quadScratch, PrimitiveType::Triangles, 0, BlendMode::Add);
        }
        for (const auto& ss : m_shootingStars)
        {
            if (ss.Life <= 0.0f || ss.MaxLife <= 0.0f) continue;
            const float fade = std::sin(std::clamp(ss.Life / ss.MaxLife, 0.0f, 1.0f) * 3.14159265f);
            const Vector2f head{ss.Position.X - parallaxX * 0.022f, ss.Position.Y};
            render.DrawCircle(4.2f * fade, Transform2D{head}, WithAlpha(ss.Tint, static_cast<uint8_t>(220.0f * fade)), BlendMode::Add);
            render.DrawCircle(2.0f * fade, Transform2D{head}, Color{255, 255, 255, static_cast<uint8_t>(245.0f * fade)}, BlendMode::Add);
        }
    }

    // 7. Curved Planet Cyber-City Horizon viewed from very high altitude (sinks lower from 1-4 -> 1-6)
    const float planetY = 435.0f + altT * 90.0f;
    if (m_planetHorizonTexId != 0)
    {
        const float planetScaleX = 1.65f;
        const float planetScaleY = 1.15f;
        const Vector2f planetPos{-parallaxX * 0.022f, planetY};
        render.DrawSprite(SpriteComponent{m_planetHorizonTexId, Color{240, 248, 255, 252}},
                          Transform2D{planetPos, 0.0f, Vector2f{planetScaleX, planetScaleY}}, BlendMode::Alpha);

        // Seamless dark planetary body fill beneath the curved sprite so no gap appears at the viewport bottom
        const float fillTop = planetY + 180.0f * planetScaleY - 8.0f;
        if (fillTop < kBgHalfH)
        {
            const float fillH = (kBgHalfH - fillTop) + 40.0f;
            render.DrawRectangle(kBgHalfW * 2.0f, fillH,
                                 Transform2D{Vector2f{0.0f, fillTop + fillH * 0.5f}},
                                 Color{6, 11, 26, 255});
        }

        // Gentle twinkling distant metropolis light clusters along the planetary curve
        for (int i = 0; i < 16; ++i)
        {
            const float normX = -0.82f + static_cast<float>(i) * (1.64f / 15.0f);
            const float px = normX * 1120.0f - parallaxX * 0.022f;
            const float curveY = (normX * normX) * 95.0f;
            const float py = planetY - 12.0f + curveY + static_cast<float>((i * 19) % 48);
            const float twinkle = 0.45f + 0.55f * std::sin(m_time * (2.2f + (i % 4) * 0.7f) + static_cast<float>(i) * 1.3f);
            const Color cityCol = (i % 3 == 0) ? Color{255, 195, 110, static_cast<uint8_t>(145.0f * twinkle)}
                                : (i % 3 == 1) ? Color{85, 230, 255, static_cast<uint8_t>(140.0f * twinkle)}
                                               : Color{235, 115, 255, static_cast<uint8_t>(120.0f * twinkle)};
            render.DrawCircle(2.6f + (i % 2) * 1.2f, Transform2D{Vector2f{px, py}}, cityCol, BlendMode::Add);
        }
    }

    // 8. Stratospheric Cloud Deck gliding between the distant city and our ascent altitude
    if (m_stratoCloudTexId != 0)
    {
        const uint8_t cloudAlpha = (clampedStage == 4) ? 165 : ((clampedStage == 5) ? 112 : 64);
        const float cloudY = planetY - 82.0f + altT * 18.0f;
        const float cloudScroll = -m_time * (18.0f - altT * 5.0f) - parallaxX * 0.036f;
        DrawTiledHorizontalLayer(render, m_stratoCloudTexId, cloudY, 1600.0f, 1.12f, 0.92f,
                                 cloudScroll, Color{205, 232, 255, cloudAlpha});
    }

    // 9. Monumental Orbital Ring Gate (distant silhouette in 1-5, full dramatic arrival in 1-6)
    if (clampedStage >= 5 && m_orbitalRingTexId != 0)
    {
        const bool isGateStage = (clampedStage >= 6);
        const float ringScaleX = isGateStage ? 1.42f : 1.08f;
        const float ringScaleY = isGateStage ? 1.24f : 0.94f;
        const float ringY = (isGateStage ? 235.0f : 185.0f) + std::sin(m_time * 0.42f) * 14.0f;
        const float ringX = std::sin(m_time * 0.22f) * 28.0f - parallaxX * (isGateStage ? 0.048f : 0.032f);
        const uint8_t ringAlpha = isGateStage ? 238 : 142;

        render.DrawSprite(SpriteComponent{m_orbitalRingTexId, Color{242, 248, 255, ringAlpha}},
                          Transform2D{Vector2f{ringX, ringY}, 0.0f, Vector2f{ringScaleX, ringScaleY}}, BlendMode::Alpha);
    }

    // 10. Drifting Orbital Satellites with gentle bobbing & blinking telemetry beacons (pure decor)
    if (m_satelliteTexId != 0)
    {
        const size_t satCount = (clampedStage == 4) ? 2u : ((clampedStage == 5) ? 3u : m_satellites.size());
        for (size_t i = 0; i < satCount && i < m_satellites.size(); ++i)
        {
            const auto& sat = m_satellites[i];
            const float bobY = std::sin(m_time * 0.9f + sat.BobPhase) * 10.0f;
            const Vector2f pos{sat.Position.X - parallaxX * (0.042f * sat.Depth), sat.Position.Y + bobY};
            const float rot = sat.TiltDeg + std::sin(m_time * 0.5f + sat.BobPhase) * 4.0f;
            const float flipX = (sat.SpeedX < 0.0f) ? -sat.Scale : sat.Scale;
            render.DrawSprite(SpriteComponent{m_satelliteTexId, Color{235, 245, 255, 228}},
                              Transform2D{pos, rot, Vector2f{flipX, sat.Scale}}, BlendMode::Alpha);

            // Blinking red/cyan telemetry beacon
            const float blink = std::sin(m_time * 3.8f + sat.BobPhase * 2.1f);
            if (blink > 0.25f)
            {
                const float pulse = (blink - 0.25f) / 0.75f;
                const Vector2f beaconPos{pos.X, pos.Y - 24.0f * sat.Scale};
                render.DrawCircle(6.5f * sat.Scale * pulse, Transform2D{beaconPos},
                                  Color{255, 70, 110, static_cast<uint8_t>(165.0f * pulse)}, BlendMode::Add);
            }
        }
    }

    // 11. Decorative Orbital Cruisers / Transport Ships gliding across the sky (no collision, emits dynamic light)
    if (m_orbitalShipTexId != 0)
    {
        const size_t shipCount = (clampedStage == 4) ? 2u : ((clampedStage == 5) ? 3u : m_orbitalShips.size());

        // Soft ion exhaust trails behind each ship
        m_quadScratch.clear();
        for (size_t i = 0; i < shipCount && i < m_orbitalShips.size(); ++i)
        {
            const auto& ship = m_orbitalShips[i];
            const float bobY = std::sin(m_time * 1.15f + ship.BobPhase) * 7.5f;
            const Vector2f pos{ship.Position.X - parallaxX * (0.052f * ship.Depth), ship.Position.Y + bobY};
            const float dir = (ship.SpeedX >= 0.0f) ? 1.0f : -1.0f;
            const Vector2f thruster{pos.X - dir * (58.0f * ship.Scale), pos.Y};
            const Vector2f tail{thruster.X - dir * (135.0f * ship.Scale), thruster.Y};
            const float halfH = 7.5f * ship.Scale;
            const Color headCol = WithAlpha(ship.LightColor, 95);
            const Color tailCol = WithAlpha(ship.LightColor, 0);

            m_quadScratch.push_back(Vertex{tail.X, tail.Y - halfH * 0.25f, tailCol, 0.0f, 0.0f});
            m_quadScratch.push_back(Vertex{thruster.X, thruster.Y - halfH, headCol, 0.0f, 0.0f});
            m_quadScratch.push_back(Vertex{thruster.X, thruster.Y + halfH, headCol, 0.0f, 0.0f});
            m_quadScratch.push_back(Vertex{tail.X, tail.Y - halfH * 0.25f, tailCol, 0.0f, 0.0f});
            m_quadScratch.push_back(Vertex{thruster.X, thruster.Y + halfH, headCol, 0.0f, 0.0f});
            m_quadScratch.push_back(Vertex{tail.X, tail.Y + halfH * 0.25f, tailCol, 0.0f, 0.0f});
        }
        if (!m_quadScratch.empty())
        {
            render.DrawVertices(m_quadScratch, PrimitiveType::Triangles, 0, BlendMode::Add);
        }

        for (size_t i = 0; i < shipCount && i < m_orbitalShips.size(); ++i)
        {
            const auto& ship = m_orbitalShips[i];
            const float bobY = std::sin(m_time * 1.15f + ship.BobPhase) * 7.5f;
            const Vector2f pos{ship.Position.X - parallaxX * (0.052f * ship.Depth), ship.Position.Y + bobY};
            const float flipX = (ship.SpeedX < 0.0f) ? -ship.Scale : ship.Scale;
            const float tilt = std::cos(m_time * 1.15f + ship.BobPhase) * 1.8f;
            render.DrawSprite(SpriteComponent{m_orbitalShipTexId, Color{238, 246, 255, 232}},
                              Transform2D{pos, tilt, Vector2f{flipX, ship.Scale}}, BlendMode::Alpha);
        }
    }

    // 12. Distant orbital shuttles cruising near the horizon / ring
    m_quadScratch.clear();
    for (size_t i = 0; i < m_speeders.size(); ++i)
    {
        if (i % 2 != 0) continue; // Sparser, calmer high-orbit shuttle traffic
        const auto& sp = m_speeders[i];
        const Vector2f pos{sp.Position.X - parallaxX * 0.045f, 120.0f + (sp.Position.Y - 120.0f) * 0.55f};
        const float dir = (sp.SpeedX >= 0.0f) ? 1.0f : -1.0f;
        const Vector2f tail{pos.X - dir * (sp.TrailLen * 0.85f), pos.Y};
        const float halfH = sp.Size * 0.55f;
        const Color col = WithAlpha(sp.TrailColor, static_cast<uint8_t>(sp.TrailColor.a * 0.65f));
        const Color tailCol = WithAlpha(col, 0);
        m_quadScratch.push_back(Vertex{tail.X, tail.Y - halfH * 0.35f, tailCol, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{pos.X,  pos.Y  - halfH, col, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{pos.X,  pos.Y  + halfH, col, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{tail.X, tail.Y - halfH * 0.35f, tailCol, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{pos.X,  pos.Y  + halfH, col, 0.0f, 0.0f});
        m_quadScratch.push_back(Vertex{tail.X, tail.Y + halfH * 0.35f, tailCol, 0.0f, 0.0f});
    }
    if (!m_quadScratch.empty())
    {
        render.DrawVertices(m_quadScratch, PrimitiveType::Triangles, 0, BlendMode::Add);
    }

    // 13. Subtle upward ascent velocity streaks (strongest during 1-4 elevator climb, calmer in 1-6 near-vacuum)
    const int streakCount = (clampedStage == 4) ? 14 : ((clampedStage == 5) ? 9 : 5);
    const float streakAlphaScale = (clampedStage == 4) ? 1.0f : ((clampedStage == 5) ? 0.68f : 0.42f);
    for (int i = 0; i < streakCount; ++i)
    {
        const float bx = std::fmod(static_cast<float>(i * 271 + 130), 2100.0f) - 1050.0f - parallaxX * 0.04f;
        const float by = std::fmod(static_cast<float>(i * 173) + m_time * (145.0f + (i % 3) * 52.0f), 1180.0f) - 590.0f;
        const uint8_t a = static_cast<uint8_t>(((i % 2 == 0) ? 44.0f : 36.0f) * streakAlphaScale);
        const Color beamCol = (i % 2 == 0) ? Color{85, 225, 255, a} : Color{185, 115, 255, a};
        render.DrawLine(Vector2f{bx, by - 46.0f}, Vector2f{bx, by + 46.0f}, beamCol, 1.8f);
    }
}

void Zone1EnvironmentRenderer::RenderDeepSpaceAct(Renderer& render, int stageInChapter,
                                                  const Vector2f& camPos, const Vector2f& paddlePos) const
{
    using StoryHelpers::WithAlpha;

    const float parallaxX = paddlePos.X + camPos.X * 0.35f;
    const int clampedStage = std::clamp(stageInChapter, 7, 9);
    const float progT = static_cast<float>(clampedStage - 7) * 0.5f; // 0.0 (1-7), 0.5 (1-8), 1.0 (1-9)

    // 1. Deep cosmos gradient spanning the full extended viewport (intensifies violet-magenta toward 1-9)
    m_quadScratch.clear();
    PushGradientQuad(m_quadScratch, -kBgHalfW, -kBgHalfH, kBgHalfW, kBgHalfH,
                     Color{6, 4, 18, 255},
                     Color{static_cast<uint8_t>(20 + progT * 14), 10, static_cast<uint8_t>(42 + progT * 18), 255});
    render.DrawVertices(m_quadScratch, PrimitiveType::Triangles);

    // 2. Drifting multi-layer plasma nebula clouds
    if (m_nebulaTexId != 0)
    {
        const Vector2f n1{-310.0f - parallaxX * 0.028f, -135.0f + std::sin(m_time * 0.3f) * 18.0f};
        const Vector2f n2{ 340.0f - parallaxX * 0.038f,  155.0f + std::cos(m_time * 0.25f) * 20.0f};
        const Vector2f n3{  40.0f - parallaxX * 0.020f, -310.0f + std::sin(m_time * 0.22f) * 14.0f};
        render.DrawSprite(SpriteComponent{m_nebulaTexId, Color{155, 65, 255, static_cast<uint8_t>(62 + progT * 18)}},
                          Transform2D{n1, m_time * 2.6f, Vector2f{1.32f, 1.32f}}, BlendMode::Add);
        render.DrawSprite(SpriteComponent{m_nebulaTexId, Color{65, 165, 255, 54}},
                          Transform2D{n2, -m_time * 2.2f, Vector2f{1.15f, 1.15f}}, BlendMode::Add);
        render.DrawSprite(SpriteComponent{m_nebulaTexId, Color{225, 65, 195, static_cast<uint8_t>(30 + progT * 22)}},
                          Transform2D{n3, m_time * 1.8f, Vector2f{1.45f, 1.05f}}, BlendMode::Add);
    }

    // 2b. Animated spiral galaxy spinning gracefully in upper-left cosmos
    const size_t galIdx = static_cast<size_t>(std::fmod(m_time * 10.0f, static_cast<float>(m_galaxyFrames.size())));
    if (m_galaxyFrames[galIdx] != 0)
    {
        const Vector2f galPos{-590.0f - parallaxX * 0.016f, -265.0f + std::sin(m_time * 0.2f) * 10.0f};
        const float galScale = 0.72f + progT * 0.16f;
        render.DrawSprite(SpriteComponent{m_galaxyFrames[galIdx], Color{225, 200, 255, 195}},
                          Transform2D{galPos, 0.0f, Vector2f{galScale, galScale}}, BlendMode::Add);
    }

    // 2c. Distant Plasma Sector Warp Outpost growing closer from 1-7 -> 1-9
    if (m_deepSpaceOutpostTexId != 0)
    {
        const float outBob = std::sin(m_time * 0.42f) * 9.0f;
        const Vector2f outPos{620.0f - progT * 95.0f - parallaxX * 0.026f, -210.0f + progT * 35.0f + outBob};
        const float outScale = 0.65f + progT * 0.35f;
        const uint8_t outAlpha = static_cast<uint8_t>(145.0f + progT * 75.0f);
        render.DrawSprite(SpriteComponent{m_deepSpaceOutpostTexId, Color{235, 225, 255, outAlpha}},
                          Transform2D{outPos, std::sin(m_time * 0.25f) * 2.5f, Vector2f{outScale, outScale}}, BlendMode::Alpha);
    }

    // 3. Fast multi-depth warp starfield
    for (const auto& st : m_stars)
    {
        const float twinkle = 0.50f + 0.50f * std::sin(m_time * st.TwinkleSpeed + st.TwinklePhase);
        const Vector2f pos{st.X - parallaxX * (0.04f * st.Depth), st.Y};
        const uint8_t alpha = static_cast<uint8_t>(105.0f + twinkle * 135.0f);
        if (st.Depth > 0.65f)
        {
            const float streak = 6.0f + st.Depth * 12.0f;
            render.DrawLine(pos - Vector2f{0.0f, streak}, pos, WithAlpha(st.Tint, static_cast<uint8_t>(alpha * 0.6f)), st.Size * 0.7f);
        }
        render.DrawCircle(st.Size * 0.85f, Transform2D{pos}, WithAlpha(st.Tint, alpha));
    }

    // 3b. Distant drifting space debris clusters for rich parallax depth
    if (m_spaceDebrisTexId != 0)
    {
        for (int i = 0; i < 3; ++i)
        {
            const float dx = std::fmod(static_cast<float>(i * 760 + 240) + m_time * (14.0f + i * 5.0f), 2200.0f) - 1100.0f - parallaxX * 0.032f;
            const float dy = -260.0f + static_cast<float>(i) * 245.0f + std::sin(m_time * 0.5f + i * 2.1f) * 18.0f;
            const float rot = m_time * ((i % 2 == 0) ? 7.5f : -6.0f) + static_cast<float>(i * 55);
            render.DrawSprite(SpriteComponent{m_spaceDebrisTexId, Color{195, 180, 235, 118}},
                              Transform2D{Vector2f{dx, dy}, rot, Vector2f{0.58f + i * 0.12f, 0.58f + i * 0.12f}}, BlendMode::Alpha);
        }
    }

    // 4. Distant background orbital bricks heralding the Plasma Boss sector
    for (int i = 0; i < 6; ++i)
    {
        const float bx = std::fmod(static_cast<float>(i * 283 + 120), 1440.0f) - 720.0f - parallaxX * 0.05f;
        const float by = std::fmod(static_cast<float>(i * 190) + m_time * (26.0f + (i % 3) * 10.0f), 940.0f) - 470.0f;
        const float rot = m_time * ((i % 2 == 0) ? 18.0f : -15.0f) + static_cast<float>(i * 40);
        render.DrawRectangle(54.0f, 20.0f, Transform2D{Vector2f{bx, by}, rot}, Color{30, 22, 62, 110});
        render.DrawRectangleOutline(54.0f, 20.0f, Transform2D{Vector2f{bx, by}, rot}, Color{190, 95, 255, 125}, 1.5f);
    }
}

void Zone1EnvironmentRenderer::RenderLights(Renderer& render, int subBiome, int stageInChapter,
                                            const Vector2f& camPos, const Vector2f& paddlePos) const
{
    const float parallaxX = paddlePos.X + camPos.X * 0.35f;

    if (subBiome == 0)
    {
        // 1. Dynamic sweeping rooftop searchlights illuminating the night sky & playfield bricks
        const size_t beamCount = (stageInChapter == 1) ? 2u : ((stageInChapter == 2) ? 3u : 4u);
        for (size_t i = 0; i < beamCount && i < m_searchlights.size(); ++i)
        {
            const auto& sl = m_searchlights[i];
            const float angleDeg = sl.CenterAngleDeg + std::sin(m_time * sl.SweepSpeed + sl.Phase) * sl.SweepAmpDeg;
            const Vector2f base{sl.BaseX - parallaxX * 0.032f, sl.BaseY};
            render.DrawConeLight(base, sl.Range * 0.92f, angleDeg, sl.ConeDeg * 1.15f, sl.Tint, 0.58f, BlendMode::Add);
        }

        // 2. Soft moonlight illumination pool in upper-right sky
        const float moonY = (stageInChapter >= 3) ? -322.0f : -292.0f;
        render.DrawPointLight(Vector2f{495.0f - parallaxX * 0.018f, moonY}, 340.0f,
                              Color{135, 215, 255, 255}, 0.52f, BlendMode::Add);

        // 3. Subtle warm/cyan neon horizon light bounce along the skyline
        const float pulse = 0.85f + 0.15f * std::sin(m_time * 1.8f);
        const Color rimA = (stageInChapter == 2) ? Color{225, 95, 230, 255} : Color{68, 205, 255, 255};
        const Color rimB = (stageInChapter == 2) ? Color{75, 210, 255, 255} : Color{255, 175, 95, 255};
        render.DrawPointLight(Vector2f{-360.0f, 345.0f}, 380.0f, rimA, 0.42f * pulse, BlendMode::Add);
        render.DrawPointLight(Vector2f{ 360.0f, 345.0f}, 380.0f, rimB, 0.36f * pulse, BlendMode::Add);

        // 4. Moving headlight point lights on mid-lane flying speeders
        for (const auto& sp : m_speeders)
        {
            if (sp.Depth < 0.5f) continue;
            const Vector2f pos{sp.Position.X - parallaxX * 0.075f, sp.Position.Y};
            render.DrawPointLight(pos, 95.0f, sp.TrailColor, 0.38f, BlendMode::Add);
        }
    }
    else if (subBiome == 1)
    {
        const int clampedStage = std::clamp(stageInChapter, 4, 6);
        const float altT = static_cast<float>(clampedStage - 4) * 0.5f;
        const float pulse = 0.86f + 0.14f * std::sin(m_time * 1.4f);

        // 1. Luminous planetary atmospheric limb glow spanning the lower horizon
        const float limbY = 345.0f + altT * 75.0f;
        render.DrawCapsuleLight(Vector2f{-920.0f, limbY}, Vector2f{920.0f, limbY}, 250.0f,
                                Color{65, 205, 255, 255}, (0.52f - altT * 0.08f) * pulse, BlendMode::Add);

        // 2. Shimmering upper-atmosphere Aurora illumination pool
        const float auroraX = std::sin(m_time * 0.22f) * 160.0f - parallaxX * 0.015f;
        const float auroraY = -275.0f - altT * 35.0f;
        render.DrawPointLight(Vector2f{auroraX, auroraY}, 520.0f,
                              Color{85, 235, 215, 255}, (clampedStage == 5 ? 0.52f : 0.40f), BlendMode::Add);
        render.DrawPointLight(Vector2f{auroraX + 210.0f, auroraY + 40.0f}, 420.0f,
                              Color{175, 105, 255, 255}, 0.34f, BlendMode::Add);

        // 3. Soft Orbital Moon & distant Relay Station illumination
        render.DrawPointLight(Vector2f{(710.0f - altT * 95.0f) - parallaxX * 0.012f, -345.0f - altT * 52.0f},
                              290.0f, Color{150, 215, 255, 255}, 0.42f, BlendMode::Add);
        const float statBob = std::sin(m_time * 0.45f) * 8.0f;
        render.DrawPointLight(Vector2f{(-725.0f + altT * 115.0f) - parallaxX * 0.024f, (-255.0f + altT * 28.0f) + statBob},
                              200.0f, Color{85, 220, 255, 255}, 0.32f, BlendMode::Add);

        // 4. Soft ambient energy glow on the Orbital Ring Gate (1-5 & 1-6, no harsh spotlight cones)
        if (clampedStage >= 5)
        {
            const bool isGateStage = (clampedStage >= 6);
            const float ringY = (isGateStage ? 235.0f : 185.0f) + std::sin(m_time * 0.42f) * 14.0f;
            const float ringX = std::sin(m_time * 0.22f) * 28.0f - parallaxX * (isGateStage ? 0.048f : 0.032f);
            render.DrawPointLight(Vector2f{ringX, ringY - 30.0f}, isGateStage ? 360.0f : 240.0f,
                                  Color{175, 115, 255, 255}, isGateStage ? 0.42f * pulse : 0.26f * pulse, BlendMode::Add);
        }

        // 5. Dynamic moving point lights emitted by drifting Orbital Satellites
        const size_t satCount = (clampedStage == 4) ? 2u : ((clampedStage == 5) ? 3u : m_satellites.size());
        for (size_t i = 0; i < satCount && i < m_satellites.size(); ++i)
        {
            const auto& sat = m_satellites[i];
            const float bobY = std::sin(m_time * 0.9f + sat.BobPhase) * 10.0f;
            const Vector2f pos{sat.Position.X - parallaxX * (0.042f * sat.Depth), sat.Position.Y + bobY};
            render.DrawPointLight(pos, 145.0f, Color{95, 225, 255, 255}, 0.42f, BlendMode::Add);
        }

        // 6. Dynamic moving engine & headlamp lights emitted by decorative Orbital Ships
        const size_t shipCount = (clampedStage == 4) ? 2u : ((clampedStage == 5) ? 3u : m_orbitalShips.size());
        for (size_t i = 0; i < shipCount && i < m_orbitalShips.size(); ++i)
        {
            const auto& ship = m_orbitalShips[i];
            const float bobY = std::sin(m_time * 1.15f + ship.BobPhase) * 7.5f;
            const Vector2f pos{ship.Position.X - parallaxX * (0.052f * ship.Depth), ship.Position.Y + bobY};
            const float dir = (ship.SpeedX >= 0.0f) ? 1.0f : -1.0f;
            // Rear ion engine glow + forward navigation headlamp pool
            render.DrawPointLight(Vector2f{pos.X - dir * (48.0f * ship.Scale), pos.Y},
                                  215.0f * ship.Scale, ship.LightColor, 0.56f, BlendMode::Add);
            render.DrawPointLight(Vector2f{pos.X + dir * (68.0f * ship.Scale), pos.Y},
                                  160.0f * ship.Scale, Color{195, 245, 255, 255}, 0.36f, BlendMode::Add);
        }
    }
    else
    {
        const int clampedStage = std::clamp(stageInChapter, 7, 9);
        const float progT = static_cast<float>(clampedStage - 7) * 0.5f;
        const float pulse = 0.85f + 0.15f * std::sin(m_time * 1.7f);

        render.DrawPointLight(Vector2f{-590.0f - parallaxX * 0.016f, -265.0f}, 380.0f,
                              Color{175, 105, 255, 255}, 0.45f * pulse, BlendMode::Add);
        render.DrawPointLight(Vector2f{620.0f - progT * 95.0f - parallaxX * 0.026f, -210.0f + progT * 35.0f}, 320.0f,
                              Color{85, 225, 255, 255}, (0.36f + progT * 0.14f) * pulse, BlendMode::Add);
        render.DrawPointLight(Vector2f{0.0f, -240.0f}, 560.0f, Color{195, 78, 255, 255}, 0.48f, BlendMode::Add);
        render.DrawPointLight(Vector2f{-390.0f, 160.0f}, 360.0f, Color{105, 145, 255, 255}, 0.34f, BlendMode::Add);
        render.DrawPointLight(Vector2f{ 390.0f, 160.0f}, 360.0f, Color{225, 85, 225, 255}, 0.36f, BlendMode::Add);
    }
}
