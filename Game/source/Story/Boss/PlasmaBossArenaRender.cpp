#include "Story/Boss/PlasmaBossArena.h"
#include "Story/StoryRenderHelpers.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include "Graphics/Renderer.h"
#include <algorithm>
#include <cmath>

using StoryHelpers::WithAlpha;

void PlasmaBossArena::RenderBackground(Renderer& render, const BossRuntime& bossRt,
                                       const Vector2f& camPos, const Vector2f& paddlePos)
{
    const Vector2f lateralBasis{paddlePos.X + camPos.X * 0.5f, paddlePos.Y * 0.35f + camPos.Y * 0.5f};

    // 1. Deep space vertical gradient backdrop
    const Color topDeep{5, 5, 18, 255};
    const Color midDeep{11, 8, 30, 255};
    const Color botDeep{18, 9, 40, 255};
    render.DrawRectangle(2600.0f, 1600.0f, Transform2D{Vector2f{0.0f, 0.0f}}, topDeep);

    m_vertexScratch.clear();
    m_vertexScratch.push_back(Vertex{-1300.0f, -800.0f, topDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{ 1300.0f, -800.0f, topDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{ 1300.0f,   40.0f, midDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{-1300.0f, -800.0f, topDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{ 1300.0f,   40.0f, midDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{-1300.0f,   40.0f, midDeep, 0.0f, 0.0f});

    m_vertexScratch.push_back(Vertex{-1300.0f,   40.0f, midDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{ 1300.0f,   40.0f, midDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{ 1300.0f,  800.0f, botDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{-1300.0f,   40.0f, midDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{ 1300.0f,  800.0f, botDeep, 0.0f, 0.0f});
    m_vertexScratch.push_back(Vertex{-1300.0f,  800.0f, botDeep, 0.0f, 0.0f});
    render.DrawVertices(m_vertexScratch, PrimitiveType::Triangles);

    // 2. Deepest Layer: Scrolling cosmic nebulae + distant spiral galaxy
    if (m_nebulaTexId != 0)
    {
        for (const auto& n : m_nebulae)
        {
            const Vector2f pos = n.Position - lateralBasis * (n.Depth * 0.10f);
            SpriteComponent sc{m_nebulaTexId, n.Tint};
            render.DrawSprite(sc, Transform2D{pos, n.Rotation, Vector2f{n.Scale, n.Scale}}, BlendMode::Add);
        }
    }

    auto drawCelestial = [&](const CelestialProp& c) {
        uint32_t texId = 0;
        BlendMode blend = BlendMode::Alpha;
        switch (c.PropKind)
        {
        case CelestialProp::Kind::Galaxy:
        {
            const size_t phaseOffset = (c.Depth > 0.12f) ? 12u : 0u;
            const size_t fIdx = (static_cast<size_t>(m_time * 36.0f) + phaseOffset) % m_galaxyFrames.size();
            texId = (m_galaxyFrames[fIdx] != 0) ? m_galaxyFrames[fIdx] : m_galaxyTexId;
            blend = BlendMode::Add;
            break;
        }
        case CelestialProp::Kind::RingedPlanet: texId = m_planetTexId;   blend = BlendMode::Alpha; break;
        case CelestialProp::Kind::PlasmaMoon:
        {
            const size_t fIdx = static_cast<size_t>(m_time * 3.8f) % m_moonFrames.size();
            texId = (m_moonFrames[fIdx] != 0) ? m_moonFrames[fIdx] : m_moonTexId;
            blend = BlendMode::Alpha;
            break;
        }
        case CelestialProp::Kind::SpaceStation:
        {
            const size_t fIdx = static_cast<size_t>(m_time * 3.2f) % m_stationFrames.size();
            texId = (m_stationFrames[fIdx] != 0) ? m_stationFrames[fIdx] : m_stationTexId;
            blend = BlendMode::Alpha;
            break;
        }
        case CelestialProp::Kind::Debris:       texId = m_debrisTexId;   blend = BlendMode::Alpha; break;
        case CelestialProp::Kind::WarpArch:     texId = m_warpArchTexId; blend = BlendMode::Add;   break;
        }
        if (texId == 0) return;

        // Living animation: subtle breathing scale on galaxies, zero-G bobbing on station/planets!
        float animScale = c.Scale;
        Vector2f bobOffset{0.0f, 0.0f};
        if (c.PropKind == CelestialProp::Kind::Galaxy)
        {
            animScale = c.Scale * (1.0f + 0.045f * std::sin(m_time * 1.2f + c.Depth * 10.0f));
        }
        else if (c.PropKind == CelestialProp::Kind::SpaceStation || c.PropKind == CelestialProp::Kind::RingedPlanet)
        {
            bobOffset.Y = std::sin(m_time * 1.1f + c.Depth * 8.0f) * 8.0f;
            bobOffset.X = std::cos(m_time * 0.7f + c.Depth * 6.0f) * 5.0f;
        }

        const Vector2f pos = c.Position + bobOffset - lateralBasis * (c.Depth * 0.14f);
        SpriteComponent sp{texId, c.Tint};
        render.DrawSprite(sp, Transform2D{pos, c.Rotation, Vector2f{animScale, animScale}}, blend);
    };

    // Draw far celestials first (Galaxy, RingedPlanet, PlasmaMoon)
    for (const auto& c : m_celestials)
    {
        if (c.Depth < 0.40f) drawCelestial(c);
    }

    // Draw decorative Orbiting Space Bricks floating & tumbling in zero-G parallax!
    for (const auto& ob : m_orbitingBricks)
    {
        const Vector2f pos = ob.Position - lateralBasis * (ob.Depth * 0.14f);
        const Transform2D bt{pos, ob.RotationDeg};
        render.DrawRectangle(ob.Width, ob.Height, bt, ob.FillColor);
        render.DrawRectangleOutline(ob.Width, ob.Height, bt, ob.BorderColor, 1.5f);
    }

    // 3. Far & Mid Stars
    for (const auto& st : m_stars)
    {
        if (st.Depth >= 0.70f) continue;
        const float twinkle = 0.45f + 0.55f * std::sin(m_time * st.TwinkleSpeed + st.TwinklePhase);
        const Vector2f pos = st.Position - lateralBasis * (st.Depth * 0.12f);
        const uint8_t alpha = static_cast<uint8_t>(std::clamp((0.35f + 0.65f * twinkle) * (110.0f + 140.0f * st.Depth), 0.0f, 255.0f));
        render.DrawCircle(st.Size, Transform2D{pos}, WithAlpha(st.Tint, alpha));
    }

    // Draw mid & near celestials (Orbital Citadel, Drifting Debris, Passing Warp Highway Arches!)
    for (const auto& c : m_celestials)
    {
        if (c.Depth >= 0.40f) drawCelestial(c);
    }

    // 4. Near Warp-Flight Star Streaks (elongate dynamically with ship speed -> unmistakable feeling of flying through space!)
    for (const auto& st : m_stars)
    {
        if (st.Depth < 0.70f) continue;
        const float twinkle = 0.55f + 0.45f * std::sin(m_time * st.TwinkleSpeed + st.TwinklePhase);
        const Vector2f pos = st.Position - lateralBasis * (st.Depth * 0.18f);
        const float streakLen = (6.0f + st.Depth * 16.0f) * m_flightSpeedMult;
        const uint8_t alpha = static_cast<uint8_t>(std::clamp(165.0f + twinkle * 85.0f, 0.0f, 255.0f));
        render.DrawLine(pos - Vector2f{0.0f, streakLen}, pos, WithAlpha(st.Tint, static_cast<uint8_t>(alpha * 0.65f)), st.Size * 0.85f);
        render.DrawCircle(st.Size * 0.85f, Transform2D{pos}, WithAlpha(Colors::White, alpha));
    }

    // 5. Dynamic arena event lighting wash (reacts to boss attacks, gravity shifts, meteor alerts & formation shifts)
    if (bossRt.ArenaLightFlash > 0.02f)
    {
        const uint8_t flashA = static_cast<uint8_t>(std::clamp(bossRt.ArenaLightFlash * 54.0f, 0.0f, 74.0f));
        render.DrawRectangle(1600.0f, 900.0f, Transform2D{Vector2f{0.0f, 0.0f}}, WithAlpha(bossRt.ArenaLightColor, flashA), BlendMode::Add);
    }

    // 7. Gravity Shift Full-Arena Directional Flow Lines
    if (bossRt.IsGravityShiftActive())
    {
        const Vector2f gDir = bossRt.ActiveGravityForce.Normalized();
        const Vector2f perp{-gDir.Y, gDir.X};
        const float shiftPulse = 0.55f + 0.45f * std::sin(m_time * 7.0f);
        const Color gCol{185, 110, 255, static_cast<uint8_t>(55 + shiftPulse * 50)};

        for (int col = -3; col <= 3; ++col)
        {
            for (int row = -1; row <= 1; ++row)
            {
                const float scroll = std::fmod(m_time * 150.0f + static_cast<float>((col + 4) * 40), 160.0f) - 80.0f;
                const Vector2f base{static_cast<float>(col) * 215.0f, static_cast<float>(row) * 200.0f};
                const Vector2f c = base + gDir * scroll;
                const Vector2f tip = c + gDir * 22.0f;
                const Vector2f wingL = c - gDir * 8.0f + perp * 18.0f;
                const Vector2f wingR = c - gDir * 8.0f - perp * 18.0f;
                render.DrawLine(wingL, tip, gCol, 2.6f);
                render.DrawLine(wingR, tip, gCol, 2.6f);
            }
        }
    }

    // 8. Meteor Shower Top-Edge Alert Bar
    if (bossRt.MeteorAlertActive)
    {
        const float warnPulse = 0.5f + 0.5f * std::sin(m_time * 16.0f);
        const Color warnCol{255, 95, 130, static_cast<uint8_t>(60 + warnPulse * 110)};
        render.DrawRectangle(1600.0f, 18.0f, Transform2D{Vector2f{0.0f, -440.0f}}, warnCol, BlendMode::Add);
    }

    // 9. Permanent Moving Space Dust Particles
    for (const auto& d : m_spaceDust)
    {
        const float sh = 0.5f + 0.5f * std::sin(m_time * 3.5f + d.Phase);
        const uint8_t a = static_cast<uint8_t>(75 + sh * 115);
        render.DrawCircle(d.Size, Transform2D{d.Position}, WithAlpha(d.Tint, a));
    }

    // 10. Dynamic Plasma Accelerator Relay Gates
    for (const auto& gate : m_relayGates)
    {
        const bool ready = (gate.RechargeTimer <= 0.0f);
        const float pulse = 0.5f + 0.5f * std::sin(m_time * 5.0f + gate.RotationDeg * 0.01f);
        const Color tint = (gate.FlashTimer > 0.0f)
                               ? Colors::White
                               : (ready ? Color{140, 235, 255, static_cast<uint8_t>(185 + pulse * 65)}
                                        : Color{95, 85, 140, 105});

        // Subtle relocation tether while gliding to a new formation
        if ((gate.TargetPosition - gate.Position).Length() > 24.0f)
        {
            render.DrawLine(gate.Position, gate.TargetPosition, Color{130, 225, 255, 65}, 1.8f);
        }

        if (m_relayTexId != 0)
        {
            const float scale = (gate.Radius * 2.25f) / 160.0f * (1.0f + gate.FlashTimer * 0.45f);
            SpriteComponent sc{m_relayTexId, tint};
            render.DrawSprite(sc, Transform2D{gate.Position, gate.RotationDeg, Vector2f{scale, scale}}, BlendMode::Add);
        }
        else
        {
            render.DrawCircleOutline(gate.Radius, Transform2D{gate.Position}, tint, 2.5f);
        }
        if (ready)
        {
            render.DrawPointLight(gate.Position, 95.0f, Color{150, 110, 255, 255}, 0.55f + pulse * 0.25f, BlendMode::Add);
        }
    }

    // 11. Interactive Dynamic Space Bumpers (glide smoothly between formations & recoil on bounce; turn hostile in Final Stand!)
    for (const auto& bumper : m_bumpers)
    {
        if (bumper.KamikazeExploded) continue;
        const Vector2f drawPos = bumper.Position + bumper.RecoilOffset;
        const float flash = std::clamp(bumper.HitFlashTimer / 0.28f, 0.0f, 1.0f);
        const float breathe = 1.0f + 0.04f * std::sin(bumper.PulsePhase) + flash * 0.24f;
        const float drawRadius = bumper.Radius * breathe;

        if (bumper.IsHostile && !bumper.KamikazeLaunched)
        {
            const bool chargingNow = (bumper.KamikazeTimer < 0.45f);
            const float laserW = chargingNow ? 4.2f : 2.0f;
            const uint8_t laserA = chargingNow ? 245 : 135;
            render.DrawLine(drawPos, bumper.KamikazeTarget, Color{255, 55, 85, laserA}, laserW);
            const float lockR = drawRadius + (chargingNow ? (4.0f + std::max(0.0f, bumper.KamikazeTimer) * 55.0f) : 12.0f);
            render.DrawCircleOutline(lockR, Transform2D{drawPos}, Color{255, 75, 105, 245}, chargingNow ? 3.8f : 2.4f);
        }

        // Subtle thruster guide line & node preview while morphing to a new formation
        const float moveDist = (bumper.TargetPosition - bumper.Position).Length();
        if (moveDist > 26.0f)
        {
            render.DrawLine(drawPos, bumper.TargetPosition, WithAlpha(bumper.AccentColor, 72), 1.8f);
            render.DrawCircleOutline(10.0f, Transform2D{bumper.TargetPosition}, WithAlpha(bumper.PrimaryColor, 85), 1.4f);
        }

        render.DrawCircle(drawRadius + 8.0f, Transform2D{drawPos},
                          WithAlpha(flash > 0.1f ? Colors::White : bumper.PrimaryColor, static_cast<uint8_t>(45 + flash * 120)),
                          BlendMode::Add);

        if (m_bumperTexId != 0)
        {
            const float scale = (drawRadius * 2.30f) / 160.0f;
            const Color spTint = (flash > 0.15f) ? Colors::White : Color{235, 242, 255, 250};
            SpriteComponent sc{m_bumperTexId, spTint};
            render.DrawSprite(sc, Transform2D{drawPos, bumper.OrientationDeg + m_time * 12.0f, Vector2f{scale, scale}}, BlendMode::Alpha);
        }
        else
        {
            render.DrawCircle(drawRadius, Transform2D{drawPos}, Color{24, 22, 52, 245});
            render.DrawCircleOutline(drawRadius, Transform2D{drawPos}, bumper.PrimaryColor, 3.2f);
            render.DrawCircle(drawRadius * 0.45f, Transform2D{drawPos}, bumper.AccentColor);
        }

        render.DrawPointLight(drawPos, 110.0f + flash * 115.0f,
                              flash > 0.1f ? bumper.AccentColor : bumper.PrimaryColor,
                              0.85f + flash * 1.45f, BlendMode::Add);
    }

    // Soft translucent focus veil outside the TV playfield so space extends seamlessly edge-to-edge while keeping the arena crisp
    StoryHelpers::DrawTvExteriorMask(render, Color{6, 6, 18, 118});
}

void PlasmaBossArena::RenderForeground(Renderer& render, const BossRuntime& /*bossRt*/)
{
    for (const auto& m : m_meteors)
    {
        if (!m.Alive) continue;

        const Vector2f dir = m.Velocity.Normalized();
        const Vector2f tail = m.Position - dir * (m.Radius * 2.2f);
        render.DrawLine(tail, m.Position, Color{255, 85, 195, 170}, m.Radius * 0.72f);
        render.DrawLine(m.Position - dir * (m.Radius * 1.1f), m.Position, Color{255, 195, 130, 220}, m.Radius * 0.35f);

        if (m_meteorTexId != 0)
        {
            const float scale = (m.Radius * 2.45f) / 160.0f;
            SpriteComponent sc{m_meteorTexId, Colors::White};
            render.DrawSprite(sc, Transform2D{m.Position, m.RotationDeg, Vector2f{scale, scale}}, BlendMode::Alpha);
        }
        else
        {
            render.DrawCircle(m.Radius, Transform2D{m.Position}, Color{70, 42, 85, 255});
            render.DrawCircleOutline(m.Radius, Transform2D{m.Position}, Color{255, 115, 200, 245}, 2.8f);
        }
        render.DrawPointLight(m.Position, m.Radius * 4.2f, Color{255, 95, 195, 255}, 1.05f, BlendMode::Add);
    }

    // Tumbling Falling Orbital Space Bricks (dislodged by Boss Charge Ground Slam!)
    for (const auto& fb : m_fallingBricks)
    {
        if (!fb.Alive) continue;
        const Transform2D bt{fb.Position, fb.RotationDeg};
        render.DrawRectangle(fb.Width, fb.Height, bt, fb.FillColor);
        render.DrawRectangleOutline(fb.Width, fb.Height, bt, fb.BorderColor, 2.4f);
        render.DrawRectangle(fb.Width * 0.65f, fb.Height * 0.28f, bt, WithAlpha(fb.BorderColor, 165), BlendMode::Add);
        render.DrawPointLight(fb.Position, fb.Width * 1.45f, fb.BorderColor, 0.72f, BlendMode::Add);
    }

    for (const auto& sw : m_shockwaves)
    {
        if (sw.Timer >= sw.Duration) continue;
        const float t = std::clamp(sw.Timer / sw.Duration, 0.0f, 1.0f);
        const float ease = 1.0f - (1.0f - t) * (1.0f - t);
        const float r = sw.StartRadius + (sw.EndRadius - sw.StartRadius) * ease;
        const uint8_t a = static_cast<uint8_t>((1.0f - t) * static_cast<float>(sw.Tint.a));
        render.DrawCircleOutline(r, Transform2D{sw.Position}, WithAlpha(sw.Tint, a), std::max(1.0f, sw.Thickness * (1.0f - t * 0.55f)));
    }

    for (const auto& p : m_burstParticles)
    {
        if (p.Life <= 0.0f) continue;
        const float ratio = std::clamp(p.Life / std::max(0.01f, p.MaxLife), 0.0f, 1.0f);
        const uint8_t a = static_cast<uint8_t>(ratio * 245.0f);
        render.DrawCircle(p.Size * (0.4f + 0.6f * ratio), Transform2D{p.Position}, WithAlpha(p.Tint, a), BlendMode::Add);
    }
}
