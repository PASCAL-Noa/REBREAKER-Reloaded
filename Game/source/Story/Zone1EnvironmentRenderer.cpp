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
    m_cityFarTexId     = resources.LoadResource("Resources/sprite/story/zone1/z1_city_far.png");
    m_cityMidTexId     = resources.LoadResource("Resources/sprite/story/zone1/z1_city_mid.png");
    m_cityNearTexId    = resources.LoadResource("Resources/sprite/story/zone1/z1_city_near.png");
    m_nightCloudTexId  = resources.LoadResource("Resources/sprite/story/zone1/z1_night_cloud.png");
    m_moonHaloTexId    = resources.LoadResource("Resources/sprite/story/zone1/z1_moon_halo.png");
    m_orbitalRingTexId = resources.LoadResource("Resources/sprite/story/zone1/z1_bg_orbital_ring.png");
    m_nebulaTexId      = resources.LoadResource("Resources/sprite/boss/space_nebula_cloud.png");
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

    // Aerial speeders (Act I cyber-city traffic)
    if (subBiome == 0)
    {
        const float trafficBoost = (stageInChapter == 2) ? 1.22f : 1.0f;
        for (auto& sp : m_speeders)
        {
            sp.Position.X += sp.SpeedX * trafficBoost * dt;
            if (sp.SpeedX > 0.0f && sp.Position.X > 1320.0f)
                sp.Position.X = -1320.0f;
            else if (sp.SpeedX < 0.0f && sp.Position.X < -1320.0f)
                sp.Position.X = 1320.0f;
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

void Zone1EnvironmentRenderer::RenderOrbitalAscentAct(Renderer& render, int /*stageInChapter*/,
                                                      const Vector2f& camPos, const Vector2f& paddlePos) const
{
    using StoryHelpers::kTvHalfWidth;
    using StoryHelpers::kTvHalfHeight;
    using StoryHelpers::WithAlpha;

    const float parallaxX = paddlePos.X + camPos.X * 0.35f;

    // 1. Upper-stratosphere gradient spanning the full extended viewport
    m_quadScratch.clear();
    PushGradientQuad(m_quadScratch, -kBgHalfW, -kBgHalfH, kBgHalfW, 100.0f,
                     Color{7, 10, 28, 255}, Color{15, 16, 46, 255});
    PushGradientQuad(m_quadScratch, -kBgHalfW, 100.0f, kBgHalfW, kBgHalfH,
                     Color{15, 16, 46, 255}, Color{26, 20, 66, 255});
    render.DrawVertices(m_quadScratch, PrimitiveType::Triangles);

    // 2. Scrolling starfield
    for (size_t i = 0; i < m_stars.size(); ++i)
    {
        const auto& st = m_stars[i];
        const float twinkle = 0.45f + 0.55f * std::sin(m_time * st.TwinkleSpeed + st.TwinklePhase);
        const uint8_t alpha = static_cast<uint8_t>(85.0f + twinkle * 145.0f);
        const Vector2f pos{st.X - parallaxX * (0.025f * st.Depth), st.Y};
        render.DrawCircle(st.Size * 0.85f, Transform2D{pos}, WithAlpha(st.Tint, alpha));
    }

    // 3. Ascending velocity streams (conveys rapid orbital climb)
    for (int i = 0; i < 14; ++i)
    {
        const float bx = std::fmod(static_cast<float>(i * 239 + 110), 1560.0f) - 780.0f - parallaxX * 0.04f;
        const float by = std::fmod(static_cast<float>(i * 157) + m_time * (115.0f + (i % 3) * 45.0f), 940.0f) - 470.0f;
        const Color beamCol = (i % 2 == 0) ? Color{85, 225, 255, 42} : Color{185, 115, 255, 38};
        render.DrawLine(Vector2f{bx, by - 50.0f}, Vector2f{bx, by + 50.0f}, beamCol, 2.2f);
    }

    // 4. Orbital megastructure ring hovering along lower horizon
    if (m_orbitalRingTexId != 0)
    {
        const float ringDriftY = 235.0f + std::sin(m_time * 0.45f) * 20.0f;
        const float ringDriftX = std::sin(m_time * 0.25f) * 40.0f - parallaxX * 0.05f;
        SpriteComponent sp{m_orbitalRingTexId, Color{255, 255, 255, 215}};
        render.DrawSprite(sp, Transform2D{Vector2f{ringDriftX, ringDriftY}, 0.0f, Vector2f{1.32f, 1.22f}}, BlendMode::Alpha);
    }

    // 5. High-altitude translucent stratocumulus wisps drifting below
    if (m_nightCloudTexId != 0)
    {
        for (size_t i = 0; i < 4 && i < m_clouds.size(); ++i)
        {
            const auto& c = m_clouds[i];
            const Vector2f cPos{c.Position.X - parallaxX * 0.06f, 290.0f + static_cast<float>(i) * 38.0f};
            SpriteComponent csp{m_nightCloudTexId, Color{150, 210, 255, 72}};
            render.DrawSprite(csp, Transform2D{cPos, 0.0f, Vector2f{c.ScaleX * 1.25f, c.ScaleY * 0.85f}}, BlendMode::Alpha);
        }
    }
}

void Zone1EnvironmentRenderer::RenderDeepSpaceAct(Renderer& render, int /*stageInChapter*/,
                                                  const Vector2f& camPos, const Vector2f& paddlePos) const
{
    using StoryHelpers::kTvHalfWidth;
    using StoryHelpers::kTvHalfHeight;
    using StoryHelpers::WithAlpha;

    const float parallaxX = paddlePos.X + camPos.X * 0.35f;

    // 1. Deep cosmos gradient spanning the full extended viewport
    m_quadScratch.clear();
    PushGradientQuad(m_quadScratch, -kBgHalfW, -kBgHalfH, kBgHalfW, kBgHalfH,
                     Color{7, 5, 20, 255}, Color{22, 10, 44, 255});
    render.DrawVertices(m_quadScratch, PrimitiveType::Triangles);

    // 2. Drifting plasma nebula clouds
    if (m_nebulaTexId != 0)
    {
        const Vector2f n1{-280.0f - parallaxX * 0.03f, -120.0f + std::sin(m_time * 0.3f) * 18.0f};
        const Vector2f n2{ 310.0f - parallaxX * 0.04f,  150.0f + std::cos(m_time * 0.25f) * 20.0f};
        render.DrawSprite(SpriteComponent{m_nebulaTexId, Color{155, 65, 255, 62}},
                          Transform2D{n1, m_time * 3.0f, Vector2f{1.25f, 1.25f}}, BlendMode::Add);
        render.DrawSprite(SpriteComponent{m_nebulaTexId, Color{65, 165, 255, 52}},
                          Transform2D{n2, -m_time * 2.5f, Vector2f{1.10f, 1.10f}}, BlendMode::Add);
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

    // 4. Drifting orbital bricks heralding the Plasma Boss sector
    for (int i = 0; i < 6; ++i)
    {
        const float bx = std::fmod(static_cast<float>(i * 283 + 120), 1440.0f) - 720.0f - parallaxX * 0.05f;
        const float by = std::fmod(static_cast<float>(i * 190) + m_time * (26.0f + (i % 3) * 10.0f), 940.0f) - 470.0f;
        const float rot = m_time * ((i % 2 == 0) ? 18.0f : -15.0f) + static_cast<float>(i * 40);
        render.DrawRectangle(54.0f, 20.0f, Transform2D{Vector2f{bx, by}, rot}, Color{30, 22, 62, 130});
        render.DrawRectangleOutline(54.0f, 20.0f, Transform2D{Vector2f{bx, by}, rot}, Color{190, 95, 255, 145}, 1.5f);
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
        render.DrawPointLight(Vector2f{0.0f, -240.0f}, 560.0f, Color{115, 155, 255, 255}, 0.48f, BlendMode::Add);
        render.DrawPointLight(Vector2f{0.0f,  260.0f}, 520.0f, Color{85, 205, 255, 255}, 0.42f, BlendMode::Add);
    }
    else
    {
        render.DrawPointLight(Vector2f{0.0f, -250.0f}, 560.0f, Color{185, 78, 255, 255}, 0.52f, BlendMode::Add);
        render.DrawPointLight(Vector2f{-390.0f, 140.0f}, 360.0f, Color{115, 130, 255, 255}, 0.35f, BlendMode::Add);
        render.DrawPointLight(Vector2f{ 390.0f, 140.0f}, 360.0f, Color{215, 85, 225, 255}, 0.35f, BlendMode::Add);
    }
}
