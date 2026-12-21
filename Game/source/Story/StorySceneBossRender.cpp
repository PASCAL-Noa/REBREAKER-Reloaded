#include "Scenes/StoryScene.h"
#include "Story/StoryRenderHelpers.h"
#include "Core/GameRules.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/SpriteComponent.h"
#include "Data/Vertex.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace StoryHelpers;

void StoryScene::RenderPlasmaAttackEffects(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (rt.DefeatCinematicComplete) return;

    const Vector2f shipPos = rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset};

    // 1. Attack 3 (Paddle Charge) — Clear telegraphed danger lane & downward directional chevrons!
    if (rt.ChargeTelegraphActive)
    {
        const float blink = 0.55f + 0.45f * std::sin(m_storyAnimTime * 22.0f);
        const float laneTop = shipPos.Y + 40.0f;
        const float laneBot = 365.0f;
        const float laneH = std::max(40.0f, laneBot - laneTop);
        const float laneCY = (laneTop + laneBot) * 0.5f;
        const uint8_t fillA = static_cast<uint8_t>((rt.IsChargingDive ? 58.0f : 34.0f) * blink);
        const uint8_t edgeA = static_cast<uint8_t>((rt.IsChargingDive ? 235.0f : 185.0f) * blink);

        context.Render.DrawRectangle(rt.ChargeLaneWidth, laneH,
                                     Transform2D{Vector2f{rt.ChargeLaneX, laneCY}},
                                     Color{255, 55, 165, fillA}, BlendMode::Add);
        const float halfW = rt.ChargeLaneWidth * 0.5f;
        context.Render.DrawLine(Vector2f{rt.ChargeLaneX - halfW, laneTop}, Vector2f{rt.ChargeLaneX - halfW, laneBot},
                                Color{255, 85, 185, edgeA}, 3.0f);
        context.Render.DrawLine(Vector2f{rt.ChargeLaneX + halfW, laneTop}, Vector2f{rt.ChargeLaneX + halfW, laneBot},
                                Color{255, 85, 185, edgeA}, 3.0f);

        // Scrolling warning chevrons sweeping down the attack corridor
        for (int i = 0; i < 4; ++i)
        {
            const float scroll = std::fmod(m_storyAnimTime * 290.0f + static_cast<float>(i) * 125.0f, laneH);
            const float cy = laneTop + scroll;
            const Color chevCol{255, 185, 235, static_cast<uint8_t>(160.0f * blink)};
            context.Render.DrawLine(Vector2f{rt.ChargeLaneX - 42.0f, cy - 16.0f}, Vector2f{rt.ChargeLaneX, cy + 12.0f}, chevCol, 3.0f);
            context.Render.DrawLine(Vector2f{rt.ChargeLaneX + 42.0f, cy - 16.0f}, Vector2f{rt.ChargeLaneX, cy + 12.0f}, chevCol, 3.0f);
        }
    }

    // 2. Attack 2 (Gravitational Field) — Swirling spatial distortion rings & energy pull arcs!
    if (rt.GravityFieldActive || rt.GravityFieldCharge > 0.05f)
    {
        const float charge = std::clamp(rt.GravityFieldCharge, 0.0f, 1.0f);
        const float maxR = rt.GravityFieldRadius * (0.45f + 0.55f * charge);

        // Translucent deep violet gravitational distortion field
        context.Render.DrawCircle(maxR, Transform2D{shipPos},
                                  Color{145, 55, 245, static_cast<uint8_t>(26.0f + charge * 42.0f)}, BlendMode::Add);
        context.Render.DrawCircleOutline(maxR, Transform2D{shipPos},
                                         Color{215, 105, 255, static_cast<uint8_t>(95.0f + charge * 135.0f)}, 3.0f);

        // Contracting suction rings visibly pulling inward toward the dreadnought!
        for (int ring = 0; ring < 3; ++ring)
        {
            const float phase = std::fmod(m_storyAnimTime * 1.45f + static_cast<float>(ring) * 0.333f, 1.0f);
            const float invPhase = 1.0f - phase; // Moves inward!
            const float r = 46.0f + invPhase * (maxR - 46.0f);
            const uint8_t a = static_cast<uint8_t>(std::sin(phase * kPi) * (150.0f + charge * 90.0f));
            const Color rCol = (ring % 2 == 0) ? Color{95, 232, 255, a} : Color{230, 95, 255, a};
            context.Render.DrawCircleOutline(r, Transform2D{shipPos}, rCol, 2.4f + charge * 1.6f);
        }

        // Swirling gravitational vortex filaments
        for (int arm = 0; arm < 6; ++arm)
        {
            const float baseAng = m_storyAnimTime * 2.8f + static_cast<float>(arm) * (kPi / 3.0f);
            const Vector2f pOuter = shipPos + Vector2f{std::cos(baseAng) * (maxR * 0.92f), std::sin(baseAng) * (maxR * 0.92f)};
            const Vector2f pMid = shipPos + Vector2f{std::cos(baseAng + 0.35f) * (maxR * 0.52f), std::sin(baseAng + 0.35f) * (maxR * 0.52f)};
            const Vector2f pInner = shipPos + Vector2f{std::cos(baseAng + 0.72f) * 58.0f, std::sin(baseAng + 0.72f) * 58.0f};
            const Color arcCol{175, 130, 255, static_cast<uint8_t>(75.0f + charge * 115.0f)};
            context.Render.DrawLine(pOuter, pMid, arcCol, 2.2f);
            context.Render.DrawLine(pMid, pInner, Color{110, 240, 255, static_cast<uint8_t>(110.0f + charge * 110.0f)}, 2.0f);
        }

        context.Render.DrawPointLight(shipPos, maxR * 1.25f, Color{190, 75, 255, 255}, 1.2f + charge * 0.9f, BlendMode::Add);

        // Visible crackling gravitational tether beams linking the boss directly to EVERY captured ball!
        if (rt.GravityFieldActive && !rt.GravityFieldExpelling && mp_ballSystem)
        {
            for (Entity b : mp_ballSystem->GetBalls())
            {
                if (!m_registry.IsAlive(b) || !m_registry.HasComponent<Transform2D>(b)) continue;
                const Vector2f bPos = m_registry.GetComponent<Transform2D>(b).Position;
                const Vector2f mid = (shipPos + bPos) * 0.5f +
                                     Vector2f{std::sin(m_storyAnimTime * 28.0f + bPos.Y * 0.05f) * 14.0f,
                                              std::cos(m_storyAnimTime * 24.0f + bPos.X * 0.05f) * 14.0f};
                const Color beamOuter{225, 85, 255, static_cast<uint8_t>(145 + charge * 100)};
                const Color beamCore{110, 242, 255, static_cast<uint8_t>(185 + charge * 65)};
                context.Render.DrawLine(shipPos, mid, beamOuter, 5.0f);
                context.Render.DrawLine(mid, bPos, beamOuter, 5.0f);
                context.Render.DrawLine(shipPos, mid, beamCore, 2.2f);
                context.Render.DrawLine(mid, bPos, beamCore, 2.2f);
                // Pulsing gravity-lock capture ring around each pulled ball
                context.Render.DrawCircleOutline(24.0f + std::sin(m_storyAnimTime * 18.0f) * 4.0f,
                                                 Transform2D{bPos}, beamCore, 2.6f);
            }
        }
    }

    // 3. Expanding Gravitational Expulsion Wave Ring
    if (rt.GravityExpelWaveTimer > 0.01f)
    {
        const float progress = 1.0f - std::clamp(rt.GravityExpelWaveTimer / 0.65f, 0.0f, 1.0f);
        const float r = 45.0f + progress * 540.0f;
        const uint8_t a = static_cast<uint8_t>((1.0f - progress) * 245.0f);
        context.Render.DrawCircleOutline(r, Transform2D{shipPos}, Color{240, 125, 255, a}, 7.0f * (1.0f - progress * 0.5f));
        context.Render.DrawCircleOutline(r * 0.82f, Transform2D{shipPos}, Color{110, 242, 255, a}, 4.0f);
    }
}

void StoryScene::RenderPlasmaSpaceship(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (!rt.MainBodyVisible || rt.DefeatCinematicComplete) return;

    const float hpRatio = rt.GetHealthRatio();
    const bool critDamage = (hpRatio < 0.25f);
    const bool heavyDamage = (hpRatio < 0.50f);
    const bool lightDamage = (hpRatio < 0.75f);

    // Critical hull instability micro-shudder below 25% HP
    Vector2f critJitter{0.0f, 0.0f};
    if (critDamage && !rt.IsDefeated())
    {
        critJitter.X = std::sin(m_storyAnimTime * 67.0f) * 3.2f;
        critJitter.Y = std::cos(m_storyAnimTime * 53.0f) * 2.4f;
    }

    const Vector2f pos = rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset} + critJitter;
    const bool hitFlash = rt.DamageFlashTimer > 0.0f;
    const bool coreFlash = rt.CoreHitFlashTimer > 0.0f;
    const bool invFlash = rt.InvincibleFlashTimer > 0.0f;
    const bool isInvincible = m_bossFsm.IsInvincible();
    const bool isVulnerable = m_bossFsm.IsVulnerableWindow();

    // 1. Speed Afterimages during Attack 3 (Paddle Charge) high-velocity dive!
    if (rt.IsChargingDive && m_plasmaShipHullTexId != 0)
    {
        for (int g = 1; g <= 3; ++g)
        {
            const Vector2f ghostPos = pos - Vector2f{0.0f, static_cast<float>(g) * 34.0f};
            const uint8_t ghostA = static_cast<uint8_t>(115 - g * 30);
            SpriteComponent ghostSp{m_plasmaShipHullTexId, Color{230, 85, 255, ghostA}};
            context.Render.DrawSprite(ghostSp, Transform2D{ghostPos, rt.ShipTiltDeg, Vector2f{0.62f, 0.62f}}, BlendMode::Add);
        }
    }

    // 2. Dynamic ambient ship halo light
    const Color haloCol = isVulnerable ? Color{255, 224, 78, 255}
                          : (isInvincible ? Color{115, 228, 255, 255}
                             : (rt.IsChargingDive ? Color{255, 75, 185, 255} : rt.AccentColor));
    context.Render.DrawPointLight(pos, isVulnerable ? 360.0f : 290.0f, haloCol, isVulnerable ? 1.35f : 1.05f, BlendMode::Add);

    // 3. Twin Animated Rear Reactor Thruster Plumes (left thruster sputters under heavy damage < 50% HP!)
    const float flameFlicker = 0.82f + 0.18f * std::sin(m_storyAnimTime * 38.0f);
    const float basePlumeLen = (40.0f + 36.0f * rt.ThrusterFlare) * flameFlicker;
    for (int sign : {-1, 1})
    {
        float thrusterHealth = 1.0f;
        if (heavyDamage && sign < 0)
        {
            const float sputter = std::sin(m_storyAnimTime * 29.0f) * std::cos(m_storyAnimTime * 13.0f);
            thrusterHealth = (sputter > 0.15f) ? 0.30f : 0.85f;
        }
        const float plumeLen = basePlumeLen * thrusterHealth;
        const Vector2f nozzle = pos + Vector2f{static_cast<float>(sign) * 52.0f, -54.0f};
        const Vector2f tip = nozzle + Vector2f{static_cast<float>(sign) * 4.0f, -plumeLen};
        context.Render.DrawLine(nozzle, tip, Color{155, 75, 255, static_cast<uint8_t>(175 * thrusterHealth)}, 18.0f * (0.7f + 0.3f * rt.ThrusterFlare));
        context.Render.DrawLine(nozzle, nozzle + Vector2f{0.0f, -plumeLen * 0.78f}, Color{85, 235, 255, static_cast<uint8_t>(225 * thrusterHealth)}, 10.0f);
        context.Render.DrawLine(nozzle, nozzle + Vector2f{0.0f, -plumeLen * 0.45f}, Color{240, 252, 255, static_cast<uint8_t>(245 * thrusterHealth)}, 5.0f);
        context.Render.DrawPointLight(nozzle + Vector2f{0.0f, -14.0f}, 95.0f * rt.ThrusterFlare * thrusterHealth, Color{85, 225, 255, 255}, 0.9f * thrusterHealth, BlendMode::Add);
    }

    const Color shipTint = hitFlash ? Color{255, 220, 225, 255}
                           : (invFlash ? Color{175, 238, 255, 255} : Colors::White);

    // 4. Articulated Mechanical Scythe Wings (animated spread/tuck + Phase 3 Arm-Deploy Swipe + Defeated detach!)
    const float armDeploy = rt.ArmSwipeDeploy;
    const float wingAngleDeg = rt.WingSpread * 24.0f + armDeploy * 28.0f;
    const float wingXOffset = 148.0f + rt.WingSpread * 18.0f + armDeploy * 74.0f;
    const float wingYOffset = 8.0f - rt.WingSpread * 10.0f + armDeploy * 48.0f;

    if (m_plasmaShipWingLeftTexId != 0)
    {
        const Vector2f leftPos = pos + Vector2f{-wingXOffset - rt.LeftWingDetachOffset, wingYOffset + rt.LeftWingDetachOffset * 0.25f};
        SpriteComponent wingL{m_plasmaShipWingLeftTexId, shipTint};
        context.Render.DrawSprite(wingL, Transform2D{leftPos, rt.ShipTiltDeg + wingAngleDeg - rt.LeftWingDetachOffset * 0.35f, Vector2f{0.58f + armDeploy * 0.14f, 0.58f + armDeploy * 0.14f}}, BlendMode::Alpha);
    }
    if (m_plasmaShipWingRightTexId != 0)
    {
        const Vector2f rightPos = pos + Vector2f{wingXOffset + rt.RightWingDetachOffset, wingYOffset + rt.RightWingDetachOffset * 0.25f};
        SpriteComponent wingR{m_plasmaShipWingRightTexId, shipTint};
        context.Render.DrawSprite(wingR, Transform2D{rightPos, rt.ShipTiltDeg - wingAngleDeg + rt.RightWingDetachOffset * 0.35f, Vector2f{0.58f + armDeploy * 0.14f, 0.58f + armDeploy * 0.14f}}, BlendMode::Alpha);
    }

    // Phase 3 Deployed Mechanical Arm Plasma Scythe Blades!
    if (armDeploy > 0.08f)
    {
        for (int sign : {-1, 1})
        {
            const Vector2f armBase = pos + Vector2f{static_cast<float>(sign) * (wingXOffset - 22.0f), wingYOffset + 12.0f};
            const Vector2f bladeTip = pos + Vector2f{static_cast<float>(sign) * (wingXOffset + 96.0f * armDeploy), wingYOffset + 74.0f * armDeploy};
            context.Render.DrawLine(armBase, bladeTip, Color{255, 65, 195, static_cast<uint8_t>(215 * armDeploy)}, 16.0f * armDeploy);
            context.Render.DrawLine(armBase, bladeTip, Color{110, 242, 255, static_cast<uint8_t>(240 * armDeploy)}, 7.0f * armDeploy);
            context.Render.DrawLine(armBase, bladeTip, Color{255, 255, 255, static_cast<uint8_t>(245 * armDeploy)}, 3.0f * armDeploy);
            context.Render.DrawPointLight(bladeTip, 130.0f * armDeploy, Color{255, 75, 200, 255}, 1.35f * armDeploy, BlendMode::Add);
        }
    }

    // 5. Underslung Articulated Main Plasma Cannon (recoils on shot & glows brightly during charge!)
    const Vector2f cannonPos = pos + Vector2f{0.0f, 52.0f - rt.CannonRecoil * 14.0f};
    if (m_plasmaShipCannonTexId != 0)
    {
        const Color cannonTint = (rt.CannonCharge > 0.1f) ? Color{220, 245, 255, 255} : shipTint;
        SpriteComponent cannonSp{m_plasmaShipCannonTexId, cannonTint};
        context.Render.DrawSprite(cannonSp, Transform2D{cannonPos, rt.ShipTiltDeg, Vector2f{0.52f, 0.52f}}, BlendMode::Alpha);
    }

    // 6. Main Hostile Dreadnought Armored Chassis
    if (m_plasmaShipHullTexId != 0)
    {
        SpriteComponent hullSp{m_plasmaShipHullTexId, shipTint};
        context.Render.DrawSprite(hullSp, Transform2D{pos, rt.ShipTiltDeg, Vector2f{0.64f, 0.64f}}, BlendMode::Alpha);
    }
    else
    {
        RenderBossHull(context);
    }

    // 6b. Progressive Visual Hull Deterioration (cracks, electrical short-circuits & critical reactor meltdown!)
    if (lightDamage)
    {
        const float arcBlink = std::sin(m_storyAnimTime * 27.0f) * std::cos(m_storyAnimTime * 11.0f);
        if (arcBlink > 0.25f)
        {
            // Crackling electrical short-circuit arcs on damaged armor plates (< 75% HP)
            const Vector2f a0 = pos + Vector2f{-68.0f, -18.0f};
            const Vector2f a1 = pos + Vector2f{-44.0f, -6.0f + std::sin(m_storyAnimTime * 45.0f) * 8.0f};
            const Vector2f a2 = pos + Vector2f{-24.0f, -22.0f};
            context.Render.DrawLine(a0, a1, Color{105, 240, 255, 235}, 2.4f);
            context.Render.DrawLine(a1, a2, Color{235, 165, 255, 235}, 2.0f);
        }
    }
    if (heavyDamage)
    {
        // Glowing jagged hull fracture cracks across armor & right wing (< 50% HP)
        const float crackGlow = 0.65f + 0.35f * std::sin(m_storyAnimTime * 12.0f);
        const Color crackOuter{255, 95, 65, static_cast<uint8_t>(185 * crackGlow)};
        const Color crackInner{255, 230, 145, static_cast<uint8_t>(225 * crackGlow)};
        const Vector2f c1 = pos + Vector2f{-78.0f, -10.0f};
        const Vector2f c2 = pos + Vector2f{-46.0f,  14.0f};
        const Vector2f c3 = pos + Vector2f{-18.0f,   4.0f};
        const Vector2f c4 = pos + Vector2f{ 32.0f, -24.0f};
        const Vector2f c5 = pos + Vector2f{ 64.0f,  -4.0f};
        const Vector2f c6 = pos + Vector2f{ 88.0f,  18.0f};
        context.Render.DrawLine(c1, c2, crackOuter, 5.0f);
        context.Render.DrawLine(c2, c3, crackOuter, 4.5f);
        context.Render.DrawLine(c1, c2, crackInner, 2.0f);
        context.Render.DrawLine(c2, c3, crackInner, 1.8f);
        context.Render.DrawLine(c4, c5, crackOuter, 5.0f);
        context.Render.DrawLine(c5, c6, crackOuter, 4.5f);
        context.Render.DrawLine(c4, c5, crackInner, 2.0f);
        context.Render.DrawLine(c5, c6, crackInner, 1.8f);
    }
    if (critDamage)
    {
        // Critical core instability fissures + red-white overheat pulse (< 25% HP)
        const float critPulse = 0.5f + 0.5f * std::sin(m_storyAnimTime * 22.0f);
        const Color critCol{255, 55, 95, static_cast<uint8_t>(145 + 100 * critPulse)};
        context.Render.DrawLine(pos + Vector2f{0.0f, -44.0f}, pos + Vector2f{-14.0f, -12.0f}, critCol, 4.2f);
        context.Render.DrawLine(pos + Vector2f{-14.0f, -12.0f}, pos + Vector2f{16.0f, 22.0f}, critCol, 3.8f);
        context.Render.DrawLine(pos + Vector2f{16.0f, 22.0f}, pos + Vector2f{-10.0f, 42.0f}, Color{255, 240, 210, static_cast<uint8_t>(200 * critPulse)}, 2.2f);
        context.Render.DrawPointLight(pos, 180.0f + 50.0f * critPulse, Color{255, 65, 85, 255}, 0.85f * critPulse, BlendMode::Add);
    }

    // 7. Visible Central Energy Core (the iconic state & vulnerability indicator!)
    const Vector2f corePos = pos + rt.WeakPointOffset;
    const float corePulse = 1.0f + (isVulnerable ? 0.20f : 0.08f) * std::sin(m_storyAnimTime * (isVulnerable ? 10.0f : 4.8f));
    const float coreScale = (0.44f + 0.16f * rt.CoreExposure) * corePulse;

    Color coreTint = isInvincible ? Color{135, 225, 255, 200}
                     : (isVulnerable ? Color{255, 224, 92, 255}
                        : (coreFlash ? Colors::White : Color{235, 130, 255, 255}));

    if (m_plasmaShipCoreTexId != 0)
    {
        SpriteComponent coreSp{m_plasmaShipCoreTexId, coreTint};
        context.Render.DrawSprite(coreSp, Transform2D{corePos, m_storyAnimTime * (isVulnerable ? 85.0f : 32.0f), Vector2f{coreScale, coreScale}}, BlendMode::Add);
    }
    else
    {
        context.Render.DrawCircle(rt.WeakPointRadius * corePulse, Transform2D{corePos}, coreTint);
    }
    context.Render.DrawPointLight(corePos, isVulnerable ? 210.0f : 135.0f, coreTint, isVulnerable ? 1.65f : 1.15f, BlendMode::Add);

    if (rt.RegenFlashTimer > 0.01f)
    {
        // Emerald-green Boss Regeneration VFX ring & aura!
        const float rT = std::clamp(rt.RegenFlashTimer / 1.2f, 0.0f, 1.0f);
        const float rRad = 88.0f + (1.0f - rT) * 75.0f;
        const Color regenCol{72, 255, 165, static_cast<uint8_t>(235 * rT)};
        context.Render.DrawCircleOutline(rRad, Transform2D{pos}, regenCol, 5.0f);
        context.Render.DrawPointLight(pos, 260.0f, Color{72, 255, 165, 255}, 1.35f * rT, BlendMode::Add);
    }

    // Clear target reticle around the energy core during Vulnerable windows!
    if (isVulnerable)
    {
        const float retR = rt.WeakPointRadius + 16.0f + std::sin(m_storyAnimTime * 11.0f) * 4.5f;
        const Color retCol{255, 236, 115, 240};
        context.Render.DrawCircleOutline(retR, Transform2D{corePos}, retCol, 2.8f);
        context.Render.DrawLine(corePos + Vector2f{-retR - 12.0f, 0.0f}, corePos + Vector2f{-retR + 6.0f, 0.0f}, retCol, 2.6f);
        context.Render.DrawLine(corePos + Vector2f{ retR - 6.0f, 0.0f}, corePos + Vector2f{ retR + 12.0f, 0.0f}, retCol, 2.6f);
        context.Render.DrawLine(corePos + Vector2f{0.0f, -retR - 12.0f}, corePos + Vector2f{0.0f, -retR + 6.0f}, retCol, 2.6f);
        context.Render.DrawLine(corePos + Vector2f{0.0f,  retR - 6.0f}, corePos + Vector2f{0.0f,  retR + 12.0f}, retCol, 2.6f);
    }

    // 8. Plasma Cannon ULTIMATE Muzzle Overcharge, Wingtip Lightning Arcs & Discharge Blast!
    if (rt.CannonCharge > 0.04f || rt.PlasmaUltimateBeamTimer > 0.01f)
    {
        const Vector2f muzzle = cannonPos + Vector2f{0.0f, 46.0f};
        const float ch = std::clamp(rt.CannonCharge, 0.0f, 1.0f);

        // Converging jagged plasma lightning arcs channeling from BOTH wing emitters into the cannon barrel!
        if (ch > 0.08f)
        {
            for (int sign : {-1, 1})
            {
                const Vector2f wingTip = pos + Vector2f{static_cast<float>(sign) * (wingXOffset + 42.0f), wingYOffset + 42.0f};
                const Vector2f mid1 = Vector2f{
                    wingTip.X * 0.65f + muzzle.X * 0.35f + std::sin(m_storyAnimTime * 42.0f + static_cast<float>(sign)) * 16.0f,
                    wingTip.Y * 0.65f + muzzle.Y * 0.35f + std::cos(m_storyAnimTime * 37.0f) * 14.0f
                };
                const Vector2f mid2 = Vector2f{
                    wingTip.X * 0.30f + muzzle.X * 0.70f + std::cos(m_storyAnimTime * 48.0f - static_cast<float>(sign)) * 12.0f,
                    wingTip.Y * 0.30f + muzzle.Y * 0.70f + std::sin(m_storyAnimTime * 44.0f) * 12.0f
                };
                const Color outerArc{235, 85, 255, static_cast<uint8_t>(110 + ch * 140)};
                const Color innerArc{135, 245, 255, static_cast<uint8_t>(145 + ch * 110)};
                context.Render.DrawLine(wingTip, mid1, outerArc, 5.5f * ch);
                context.Render.DrawLine(mid1, mid2, outerArc, 5.5f * ch);
                context.Render.DrawLine(mid2, muzzle, outerArc, 5.5f * ch);
                context.Render.DrawLine(wingTip, mid1, innerArc, 2.2f);
                context.Render.DrawLine(mid1, mid2, innerArc, 2.2f);
                context.Render.DrawLine(mid2, muzzle, innerArc, 2.2f);
            }

            // Pulsing Ultimate Plasma sightline & dual counter-rotating charge rings
            const float sightAlpha = static_cast<uint8_t>(40 + ch * 120);
            context.Render.DrawLine(muzzle, Vector2f{muzzle.X, 340.0f}, Color{195, 95, 255, static_cast<uint8_t>(sightAlpha)}, 2.5f + ch * 3.5f);
            context.Render.DrawLine(muzzle, Vector2f{muzzle.X, 340.0f}, Color{165, 248, 255, static_cast<uint8_t>(sightAlpha * 0.85f)}, 1.4f);

            const float chargeR = 14.0f + 34.0f * ch;
            if (m_plasmaBossOrbTexId != 0)
            {
                const float s = (chargeR * 3.1f) / 160.0f;
                SpriteComponent orbSp{m_plasmaBossOrbTexId, Color{255, 255, 255, static_cast<uint8_t>(195 + ch * 60)}};
                context.Render.DrawSprite(orbSp, Transform2D{muzzle, -m_storyAnimTime * 240.0f, Vector2f{s, s}}, BlendMode::Add);
            }
            else
            {
                context.Render.DrawCircle(chargeR, Transform2D{muzzle}, Color{95, 238, 255, 240}, BlendMode::Add);
            }

            const float outerRingR = 96.0f * (1.0f - ch * 0.58f);
            const float innerRingR = 54.0f + 16.0f * std::sin(m_storyAnimTime * 18.0f);
            context.Render.DrawCircleOutline(outerRingR, Transform2D{muzzle}, Color{235, 95, 255, static_cast<uint8_t>(120 + ch * 130)}, 3.4f);
            context.Render.DrawCircleOutline(innerRingR, Transform2D{muzzle}, Color{110, 242, 255, static_cast<uint8_t>(130 + ch * 120)}, 2.4f);
            context.Render.DrawPointLight(muzzle, 210.0f + ch * 165.0f, Color{165, 115, 255, 255}, 1.85f + ch * 0.8f, BlendMode::Add);
        }

        // Blinding Ultimate Cannon Muzzle Discharge Blast Cone on firing!
        if (rt.PlasmaUltimateBeamTimer > 0.01f)
        {
            const float blastT = std::clamp(rt.PlasmaUltimateBeamTimer / 0.30f, 0.0f, 1.0f);
            const float blastLen = 195.0f * blastT;
            const Vector2f blastEnd = muzzle + Vector2f{0.0f, blastLen};
            context.Render.DrawLine(muzzle, blastEnd, Color{230, 80, 255, static_cast<uint8_t>(185 * blastT)}, 44.0f * blastT);
            context.Render.DrawLine(muzzle, blastEnd, Color{95, 240, 255, static_cast<uint8_t>(225 * blastT)}, 22.0f * blastT);
            context.Render.DrawLine(muzzle, blastEnd, Color{255, 255, 255, static_cast<uint8_t>(250 * blastT)}, 9.0f * blastT);
            // Cross star flare at muzzle
            const float flareR = 72.0f * blastT;
            context.Render.DrawLine(muzzle - Vector2f{flareR, 0.0f}, muzzle + Vector2f{flareR, 0.0f}, Color{240, 250, 255, static_cast<uint8_t>(240 * blastT)}, 4.5f * blastT);
            context.Render.DrawLine(muzzle - Vector2f{0.0f, flareR}, muzzle + Vector2f{0.0f, flareR}, Color{240, 250, 255, static_cast<uint8_t>(240 * blastT)}, 4.5f * blastT);
            context.Render.DrawPointLight(muzzle, 340.0f * blastT, Color{180, 235, 255, 255}, 2.4f * blastT, BlendMode::Add);
        }
    }

    // 9. Invincibility Hexagonal Energy Barrier Dome (true mechanical immunity indicator!)
    if (isInvincible)
    {
        const float shieldPulse = 0.6f + 0.4f * std::sin(m_storyAnimTime * 9.0f);
        const float domeR = 178.0f + (invFlash ? 8.0f : 0.0f);
        const Color domeCol = invFlash
                                  ? Color{235, 250, 255, 245}
                                  : Color{110, 232, 255, static_cast<uint8_t>(140 + shieldPulse * 95)};
        context.Render.DrawCircle(domeR, Transform2D{pos}, Color{95, 205, 255, static_cast<uint8_t>(24 + (invFlash ? 40 : 14))}, BlendMode::Add);
        context.Render.DrawCircleOutline(domeR, Transform2D{pos}, domeCol, invFlash ? 4.8f : 3.4f);

        // Rotating hexagonal containment segments around shield rim
        for (int k = 0; k < 6; ++k)
        {
            const float a1 = m_storyAnimTime * 1.1f + static_cast<float>(k) * (kPi / 3.0f);
            const float a2 = a1 + (kPi / 3.0f);
            const Vector2f p1 = pos + Vector2f{std::cos(a1) * (domeR - 10.0f), std::sin(a1) * (domeR - 10.0f)};
            const Vector2f p2 = pos + Vector2f{std::cos(a2) * (domeR - 10.0f), std::sin(a2) * (domeR - 10.0f)};
            context.Render.DrawLine(p1, p2, WithAlpha(rt.AccentColor, static_cast<uint8_t>(115 + shieldPulse * 95)), 2.2f);
        }
    }
}

void StoryScene::RenderBossHull(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (!rt.MainBodyVisible || rt.DefeatCinematicComplete) return;

    const float hpRatio = rt.GetHealthRatio();
    const bool critDamage = (hpRatio < 0.25f);

    // Critical hull instability micro-shudder below 25% HP
    Vector2f critJitter{0.0f, 0.0f};
    if (critDamage && !rt.IsDefeated())
    {
        critJitter.X = std::sin(m_storyAnimTime * 67.0f) * 3.2f;
        critJitter.Y = std::cos(m_storyAnimTime * 53.0f) * 2.4f;
    }

    const Vector2f pos = rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset} + critJitter;
    const bool hitFlash = rt.DamageFlashTimer > 0.0f;
    const bool invFlash = rt.InvincibleFlashTimer > 0.0f;
    const bool isInvincible = m_bossFsm.IsInvincible();
    const bool isVulnerable = m_bossFsm.IsVulnerableWindow();

    const Color hullFill = hitFlash ? Color{255, 232, 232, 248}
                           : (invFlash ? Color{170, 225, 255, 245} : Color{22, 26, 42, 246});
    const Color plateFill = hitFlash ? Color{255, 212, 212, 250} : Color{36, 44, 66, 246};
    const Color primary = hitFlash ? Colors::White : rt.PrimaryColor;
    const Color accent = isVulnerable ? Color{255, 224, 72, 255} : rt.AccentColor;

    context.Render.DrawPointLight(pos, isVulnerable ? 310.0f : 250.0f, isVulnerable ? accent : primary, 0.95f, BlendMode::Add);

    if (rt.Archetype == BossArchetype::PlasmaCore)
    {
        // Articulated Plasma Core Vessel with crackling plasma wings & emitter rings
        const float wingPulse = std::sin(m_storyAnimTime * 5.0f) * 5.0f;
        context.Render.DrawRectangle(254.0f, 56.0f, Transform2D{pos + Vector2f{0.0f, -8.0f}}, hullFill);
        context.Render.DrawRectangleOutline(254.0f, 56.0f, Transform2D{pos + Vector2f{0.0f, -8.0f}}, primary, 2.8f);

        // Twin Plasma Conduit Pods
        context.Render.DrawRectangle(58.0f, 82.0f, Transform2D{pos + Vector2f{-112.0f, 2.0f + wingPulse}}, plateFill);
        context.Render.DrawRectangleOutline(58.0f, 82.0f, Transform2D{pos + Vector2f{-112.0f, 2.0f + wingPulse}}, accent, 2.4f);
        context.Render.DrawRectangle(58.0f, 82.0f, Transform2D{pos + Vector2f{112.0f, 2.0f - wingPulse}}, plateFill);
        context.Render.DrawRectangleOutline(58.0f, 82.0f, Transform2D{pos + Vector2f{112.0f, 2.0f - wingPulse}}, accent, 2.4f);

        // Energy arcs linking pods to central core
        context.Render.DrawLine(pos + Vector2f{-82.0f, -8.0f}, pos + Vector2f{82.0f, -8.0f},
                                WithAlpha(accent, 195), 3.0f);
    }
    else if (rt.Archetype == BossArchetype::PyroCore)
    {
        context.Render.DrawRectangle(270.0f, 76.0f, Transform2D{pos + Vector2f{0.0f, -4.0f}}, hullFill);
        context.Render.DrawRectangleOutline(270.0f, 76.0f, Transform2D{pos + Vector2f{0.0f, -4.0f}}, primary, 3.0f);

        context.Render.DrawRectangle(54.0f, 94.0f, Transform2D{pos + Vector2f{-132.0f, 10.0f}}, plateFill);
        context.Render.DrawRectangleOutline(54.0f, 94.0f, Transform2D{pos + Vector2f{-132.0f, 10.0f}}, primary, 2.4f);
        context.Render.DrawRectangle(54.0f, 94.0f, Transform2D{pos + Vector2f{132.0f, 10.0f}}, plateFill);
        context.Render.DrawRectangleOutline(54.0f, 94.0f, Transform2D{pos + Vector2f{132.0f, 10.0f}}, primary, 2.4f);

        for (int i = -1; i <= 1; ++i)
        {
            context.Render.DrawRectangle(52.0f, 10.0f, Transform2D{pos + Vector2f{static_cast<float>(i) * 68.0f, -24.0f}}, accent);
        }
    }
    else
    {
        const float wingFloat = std::sin(m_storyAnimTime * 3.2f) * 6.0f;
        context.Render.DrawRectangle(210.0f, 84.0f, Transform2D{pos + Vector2f{0.0f, -4.0f}}, hullFill);
        context.Render.DrawRectangleOutline(210.0f, 84.0f, Transform2D{pos + Vector2f{0.0f, -4.0f}}, primary, 2.8f);

        std::vector<Vertex> leftWing = {
            Vertex{pos.X - 115.0f, pos.Y - 40.0f + wingFloat, plateFill, 0.0f, 0.0f},
            Vertex{pos.X - 178.0f, pos.Y + 4.0f + wingFloat, primary, 0.0f, 0.0f},
            Vertex{pos.X - 115.0f, pos.Y + 42.0f + wingFloat, plateFill, 0.0f, 0.0f}
        };
        std::vector<Vertex> rightWing = {
            Vertex{pos.X + 115.0f, pos.Y - 40.0f + wingFloat, plateFill, 0.0f, 0.0f},
            Vertex{pos.X + 178.0f, pos.Y + 4.0f + wingFloat, primary, 0.0f, 0.0f},
            Vertex{pos.X + 115.0f, pos.Y + 42.0f + wingFloat, plateFill, 0.0f, 0.0f}
        };
        context.Render.DrawVertices(leftWing, PrimitiveType::Triangles);
        context.Render.DrawVertices(rightWing, PrimitiveType::Triangles);
        context.Render.DrawCircleOutline(46.0f, Transform2D{pos + Vector2f{0.0f, -6.0f}}, WithAlpha(accent, 195), 2.2f);
    }

    // Invincibility Shield Dome (real visual cue for immune states!)
    if (isInvincible || rt.ShieldBarrierActive)
    {
        const float shieldPulse = 0.55f + 0.45f * std::sin(m_storyAnimTime * 8.0f);
        const Color domeCol = isInvincible
                                  ? Color{170, 232, 255, static_cast<uint8_t>(145 + shieldPulse * 95)}
                                  : Color{primary.r, primary.g, primary.b, static_cast<uint8_t>(110 + shieldPulse * 85)};
        context.Render.DrawCircleOutline(isInvincible ? 156.0f : (rt.WeakPointRadius + 16.0f),
                                         Transform2D{isInvincible ? pos : (pos + rt.WeakPointOffset)},
                                         domeCol, isInvincible ? 3.5f : 2.8f);
    }

    // Telegraph Converging Charge Ring
    if (rt.TelegraphRatio > 0.01f)
    {
        const Vector2f corePos = pos + rt.WeakPointOffset;
        const float ringR = 72.0f * (1.0f - rt.TelegraphRatio * 0.65f);
        const uint8_t ringA = static_cast<uint8_t>(95.0f + rt.TelegraphRatio * 155.0f);
        context.Render.DrawCircleOutline(ringR, Transform2D{corePos}, Color{255, 255, 255, ringA}, 3.0f);
        context.Render.DrawPointLight(corePos, 150.0f + rt.TelegraphRatio * 90.0f, accent, 1.45f, BlendMode::Add);
    }
}

void StoryScene::RenderBossWeakPoint(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (!rt.MainBodyVisible || rt.DefeatCinematicComplete) return;

    const Vector2f corePos = rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset} + rt.WeakPointOffset;
    const bool isVuln = m_bossFsm.IsVulnerableWindow();
    const bool isInv = m_bossFsm.IsInvincible();

    const float pulse = 1.0f + (isVuln ? 0.18f : 0.10f) * std::sin(rt.AnimTime * (isVuln ? 9.0f : 4.5f));
    const float coreRadius = rt.WeakPointRadius * pulse;

    const Color coreCol = isInv ? Color{140, 195, 230, 190}
                          : (isVuln ? Color{255, 224, 68, 245} : rt.AccentColor);
    context.Render.DrawCircle(coreRadius, Transform2D{corePos}, coreCol);
    context.Render.DrawCircle(coreRadius * 0.52f, Transform2D{corePos}, Color{255, 255, 255, 250});

    // Clear pulsing target reticle during Vulnerable Windows!
    if (isVuln)
    {
        const float retR = coreRadius + 14.0f + std::sin(rt.AnimTime * 10.0f) * 4.0f;
        context.Render.DrawCircleOutline(retR, Transform2D{corePos}, Color{255, 235, 110, 235}, 2.6f);
        context.Render.DrawLine(corePos + Vector2f{-retR - 10.0f, 0.0f}, corePos + Vector2f{-retR + 6.0f, 0.0f}, Color{255, 235, 110, 240}, 2.4f);
        context.Render.DrawLine(corePos + Vector2f{retR - 6.0f, 0.0f}, corePos + Vector2f{retR + 10.0f, 0.0f}, Color{255, 235, 110, 240}, 2.4f);
        context.Render.DrawLine(corePos + Vector2f{0.0f, -retR - 10.0f}, corePos + Vector2f{0.0f, -retR + 6.0f}, Color{255, 235, 110, 240}, 2.4f);
        context.Render.DrawLine(corePos + Vector2f{0.0f, retR - 6.0f}, corePos + Vector2f{0.0f, retR + 10.0f}, Color{255, 235, 110, 240}, 2.4f);
    }

    context.Render.DrawPointLight(corePos, isVuln ? 175.0f : 125.0f, coreCol, isVuln ? 1.45f : 1.1f, BlendMode::Add);
}

void StoryScene::RenderBossSubEntities(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (rt.SubEntities.empty()) return;

    const bool isVuln = m_bossFsm.IsVulnerableWindow();
    const bool isInv = m_bossFsm.IsInvincible();
    const bool hitFlash = rt.DamageFlashTimer > 0.0f;

    // Phase 2 Split Clones: draw crackling plasma energy tether linking the 3 clones
    if (rt.SubEntities.size() == 3 && !rt.SubEntities[0].IsSurvivalFragment)
    {
        const Color arcCol = isVuln ? Color{255, 224, 90, 150} : Color{80, 225, 255, 130};
        context.Render.DrawLine(rt.SubEntities[0].Position, rt.SubEntities[1].Position, arcCol, 3.0f);
        context.Render.DrawLine(rt.SubEntities[1].Position, rt.SubEntities[2].Position, arcCol, 3.0f);
    }

    for (const auto& sub : rt.SubEntities)
    {
        const float pulse = 1.0f + 0.12f * std::sin(sub.PulseTimer);
        const float r = sub.Radius * pulse;

        const Color outerCol = hitFlash ? Colors::White
                               : (sub.IsSurvivalFragment
                                      ? ((rt.SurvivalTimer < 4.0f && std::sin(rt.AnimTime * 24.0f) > 0.0f) ? Colors::White : sub.PrimaryColor)
                                      : (isVuln ? Color{255, 220, 72, 245} : sub.PrimaryColor));

        // Outer plasma halo
        context.Render.DrawCircle(r + 8.0f, Transform2D{sub.Position}, WithAlpha(outerCol, 72));
        // Main energy shell
        context.Render.DrawCircle(r, Transform2D{sub.Position}, Color{18, 24, 42, 242});
        context.Render.DrawCircleOutline(r, Transform2D{sub.Position}, outerCol, 3.2f);
        // Inner hot plasma nucleus
        context.Render.DrawCircle(r * 0.56f, Transform2D{sub.Position}, outerCol);
        context.Render.DrawCircle(r * 0.28f, Transform2D{sub.Position}, Colors::White);

        // Orbiting energy node pips
        for (int k = 0; k < 2; ++k)
        {
            const float a = sub.Rotation + static_cast<float>(k) * kPi;
            const Vector2f orbPos = sub.Position + Vector2f{std::cos(a) * (r + 9.0f), std::sin(a) * (r + 9.0f)};
            context.Render.DrawCircle(4.5f, Transform2D{orbPos}, sub.AccentColor);
        }

        // Exposed vulnerable reticle on Phase 2 split cores
        if (isVuln && sub.IsTargetable)
        {
            context.Render.DrawCircleOutline(r + 14.0f, Transform2D{sub.Position}, Color{255, 234, 105, 235}, 2.4f);
        }
        // Immune barrier rim on Phase 3 survival fragments
        else if (isInv && sub.IsSurvivalFragment)
        {
            context.Render.DrawCircleOutline(r + 6.0f, Transform2D{sub.Position}, Color{185, 238, 255, 165}, 2.0f);
        }

        context.Render.DrawPointLight(sub.Position, sub.IsSurvivalFragment ? 105.0f : 145.0f, outerCol, 1.15f, BlendMode::Add);
    }
}

void StoryScene::RenderBossUltimatePlasmaOrbs(GameContext& context)
{
    // 1. Fullscreen High-Voltage Plasma Storm Shader Overlay (exact Workshop Plasma Ultimate shader!)
    if (m_bossPlasmaOverlayTimer > 0.0f && m_plasmaShaderId != 0 && context.Rules.GetRule(Rule::Graphics::EnableShader))
    {
        const Vector2f viewSize = context.Render.GetLogicalViewSize();
        const uint8_t shaderAlpha = static_cast<uint8_t>(std::clamp(m_bossPlasmaOverlayTimer * 65.0f, 0.0f, 165.0f));
        Color plasmaColor{190, 90, 255, shaderAlpha};
        context.Render.DrawScannerEffect(viewSize.X, viewSize.Y, Transform2D{Vector2f{0.0f, 0.0f}},
                                         plasmaColor, m_bossPlasmaAnimTime, m_plasmaShaderId);
    }

    // 2. Exact Workshop Plasma Ball Visuals (glowing ribbon trail, violet aura, electric blue ring, white-cyan core)
    for (const auto& orb : m_bossUltimatePlasmaOrbs)
    {
        for (size_t ti = 0; ti < orb.Trail.size(); ++ti)
        {
            const auto& pt = orb.Trail[ti];
            const float ratio = std::clamp(pt.Lifetime / pt.MaxLifetime, 0.0f, 1.0f);
            const float trailR = (orb.Radius * 0.65f) * ratio;
            const uint8_t trailAlpha = static_cast<uint8_t>(ratio * 165.0f);

            Transform2D tt{pt.Position};
            if (ti % 2 == 0)
            {
                context.Render.DrawCircle(trailR, tt, Color{40, 180, 255, trailAlpha});
                context.Render.DrawCircle(trailR * 0.4f, tt, Color{220, 245, 255, trailAlpha});
            }
            if (ti + 1 < orb.Trail.size())
            {
                context.Render.DrawLine(pt.Position, orb.Trail[ti + 1].Position,
                                        Color{110, 140, 255, trailAlpha}, 3.2f * ratio);
            }
        }

        const Transform2D ot{orb.Position};
        const float wPulse = std::sin(orb.AnimTime * 14.0f) * 3.0f;

        // Outer Violet / Indigo Plasma Aura
        context.Render.DrawCircleOutline(orb.Radius + 6.0f + wPulse, ot, Color{130, 40, 255, 185}, -4.0f);
        // Electric Blue Swirling Ring
        context.Render.DrawCircleOutline(orb.Radius + wPulse * 0.5f, ot, Color{0, 220, 255, 235}, -3.0f);
        // Core White-Cyan Energy Sphere
        context.Render.DrawCircle(std::max(4.0f, orb.Radius * 0.55f), ot, Color{225, 245, 255, 255});
        // Dynamic point light glow
        context.Render.DrawPointLight(orb.Position, 165.0f * orb.Scale, Color{140, 90, 255, 255}, 1.55f, BlendMode::Add);
    }
}

void StoryScene::RenderBossBullets(GameContext& context)
{
    const bool usePlasmaOrbSprite = IsPlasmaDreadnoughtEncounter() && (m_plasmaBossOrbTexId != 0);
    for (Entity b : m_bossBullets)
    {
        if (!m_registry.IsAlive(b) || !m_registry.HasComponent<Transform2D>(b) ||
            !m_registry.HasComponent<BossProjectileComponent>(b))
        {
            continue;
        }

        const auto& bTrans = m_registry.GetComponent<Transform2D>(b);
        const auto& bpc = m_registry.GetComponent<BossProjectileComponent>(b);

        if (usePlasmaOrbSprite)
        {
            // Spectacular Ultimate Plasma Orb: multi-layer ribbon trail, orbiting energy sparks & crackling corona!
            const Vector2f dir = bpc.Velocity.Normalized();
            context.Render.DrawLine(bTrans.Position - dir * (bpc.Radius * 3.4f), bTrans.Position,
                                    WithAlpha(bpc.ColorTint, 120), bpc.Radius * 1.15f);
            context.Render.DrawLine(bTrans.Position - dir * (bpc.Radius * 2.0f), bTrans.Position,
                                    Color{215, 248, 255, 210}, bpc.Radius * 0.45f);

            const float pulse = 1.0f + 0.14f * std::sin(m_storyAnimTime * 20.0f + bTrans.Position.X * 0.05f);
            const float scale = (bpc.Radius * 3.35f * pulse) / 160.0f;
            SpriteComponent orbSp{m_plasmaBossOrbTexId, Colors::White};
            context.Render.DrawSprite(orbSp, Transform2D{bTrans.Position, m_storyAnimTime * 210.0f, Vector2f{scale, scale}}, BlendMode::Add);

            // Crackling pulsing outer plasma ring + twin orbiting energy motes
            context.Render.DrawCircleOutline(bpc.Radius * (1.18f + 0.12f * std::sin(m_storyAnimTime * 16.0f)),
                                             Transform2D{bTrans.Position}, WithAlpha(bpc.ColorTint, 185), 2.2f);
            for (int k = 0; k < 2; ++k)
            {
                const float a = m_storyAnimTime * 9.5f + static_cast<float>(k) * kPi + bTrans.Position.Y * 0.03f;
                const Vector2f mote = bTrans.Position + Vector2f{std::cos(a) * (bpc.Radius * 1.35f), std::sin(a) * (bpc.Radius * 1.35f)};
                context.Render.DrawCircle(3.8f, Transform2D{mote}, (k == 0) ? Colors::White : bpc.ColorTint, BlendMode::Add);
            }

            context.Render.DrawPointLight(bTrans.Position, bpc.Radius * 6.0f, bpc.ColorTint, 1.45f, BlendMode::Add);
        }
        else
        {
            context.Render.DrawCircle(bpc.Radius + 4.0f, Transform2D{bTrans.Position},
                                      Color{bpc.ColorTint.r, bpc.ColorTint.g, bpc.ColorTint.b, 95});
            context.Render.DrawCircle(bpc.Radius, Transform2D{bTrans.Position}, bpc.ColorTint);
            context.Render.DrawCircle(bpc.Radius * 0.45f, Transform2D{bTrans.Position}, Colors::White);
            context.Render.DrawPointLight(bTrans.Position, 62.0f, bpc.ColorTint, 0.95f, BlendMode::Add);
        }
    }
}

void StoryScene::RenderBossHUD(GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;

    const auto& rt = m_bossFsm.GetRuntime();
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const bool isVuln = m_bossFsm.IsVulnerableWindow();
    const bool isInv = m_bossFsm.IsInvincible();
    const float pulse = 0.5f + 0.5f * std::sin(m_storyAnimTime * 9.0f);

    // Sleek, icon-driven Boss Health Bar aligned on Y = 130.0f with Score & Hearts!
    const float barW = std::min(720.0f, viewSize.X - 1120.0f);
    const float barH = 18.0f;
    const Vector2f barPos{viewSize.X * 0.5f, 130.0f};
    const float plateW = barW + 24.0f;
    const float plateH = barH + 16.0f;

    const Color borderCol = isVuln ? Color{255, 224, 72, static_cast<uint8_t>(200 + 55 * pulse)}
                            : (isInv ? Color{140, 220, 255, 235} : WithAlpha(rt.PrimaryColor, 215));

    // Translucent dark frame + glowing highlight when Vulnerable or taking damage
    if (isVuln)
    {
        context.Render.DrawRectangle(plateW + 14.0f, plateH + 10.0f, Transform2D{barPos},
                                     Color{255, 215, 65, static_cast<uint8_t>(24 + 28 * pulse)}, BlendMode::Add);
    }
    context.Render.DrawRectangle(plateW, plateH, Transform2D{barPos}, Color{9, 13, 24, 228});
    context.Render.DrawRectangleOutline(plateW, plateH, Transform2D{barPos}, borderCol, isVuln ? 2.6f : 1.8f);

    // Inner track
    context.Render.DrawRectangle(barW, barH, Transform2D{barPos}, Color{18, 22, 38, 242});

    // Health fill with crisp top specular sheen
    const float hpRatio = rt.GetHealthRatio();
    const Color fillCol = (rt.DamageFlashTimer > 0.0f)
                              ? Color{255, 245, 245, 255}
                              : (isInv ? Color{115, 185, 235, 240}
                                 : (isVuln ? Color{255, 215, 65, 255}
                                    : (rt.Phase == BossPhase::Phase3 ? Color{255, 55, 115, 255}
                                       : (rt.Phase == BossPhase::Phase2 ? rt.AccentColor : rt.PrimaryColor))));
    if (hpRatio > 0.001f)
    {
        const float fillW = barW * hpRatio;
        const Vector2f fillPos{barPos.X - barW * 0.5f + fillW * 0.5f, barPos.Y};
        context.Render.DrawRectangle(fillW, barH, Transform2D{fillPos}, fillCol);
        context.Render.DrawRectangle(fillW, 3.5f, Transform2D{Vector2f{fillPos.X, fillPos.Y - barH * 0.28f}},
                                     Color{255, 255, 255, 115});
    }

    // Phase threshold dividers (33% & 66%)
    const float left = barPos.X - barW * 0.5f;
    const float top = barPos.Y - barH * 0.5f;
    const float bottom = barPos.Y + barH * 0.5f;
    context.Render.DrawLine(Vector2f{left + barW * 0.33f, top}, Vector2f{left + barW * 0.33f, bottom}, Color{255, 255, 255, 200}, 2.0f);
    context.Render.DrawLine(Vector2f{left + barW * 0.66f, top}, Vector2f{left + barW * 0.66f, bottom}, Color{255, 255, 255, 200}, 2.0f);

    // 3 Visual Phase Diamonds (left of bar: lit = remaining phases, dim = broken phases)
    const int remainingPhases = (rt.Phase == BossPhase::Phase1) ? 3 : ((rt.Phase == BossPhase::Phase2) ? 2 : ((rt.Phase == BossPhase::Phase3) ? 1 : 0));
    for (int p = 0; p < 3; ++p)
    {
        const Vector2f pipPos{barPos.X - plateW * 0.5f - 24.0f - static_cast<float>(p) * 20.0f, barPos.Y};
        const bool lit = (p < remainingPhases);
        const Color pipCol = lit ? (isVuln ? Color{255, 224, 72, 255} : rt.AccentColor) : Color{52, 62, 88, 170};
        context.Render.DrawRectangle(9.0f, 9.0f, Transform2D{pipPos, 45.0f}, lit ? pipCol : Color{16, 20, 34, 210});
        context.Render.DrawRectangleOutline(9.0f, 9.0f, Transform2D{pipPos, 45.0f}, pipCol, 1.6f);
    }

    // Pure-visual Gravity Shift Directional Arrow Icon (when active)
    if (IsPlasmaDreadnoughtEncounter() && rt.IsGravityShiftActive())
    {
        const Vector2f iconPos{barPos.X + plateW * 0.5f + 30.0f, barPos.Y};
        const Vector2f gDir = rt.ActiveGravityForce.Normalized();
        const Vector2f perp{-gDir.Y, gDir.X};
        context.Render.DrawCircle(15.0f, Transform2D{iconPos}, Color{24, 14, 44, 225});
        context.Render.DrawCircleOutline(15.0f, Transform2D{iconPos}, Color{220, 105, 255, 245}, 2.2f);
        const Vector2f tail = iconPos - gDir * 7.0f;
        const Vector2f tip = iconPos + gDir * 8.0f;
        context.Render.DrawLine(tail, tip, Color{245, 225, 255, 255}, 2.8f);
        context.Render.DrawLine(tip - gDir * 5.0f + perp * 5.5f, tip, Color{245, 225, 255, 255}, 2.4f);
        context.Render.DrawLine(tip - gDir * 5.0f - perp * 5.5f, tip, Color{245, 225, 255, 255}, 2.4f);
    }
}

void StoryScene::RenderBossLasers(GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    if (!m_registry.HasComponent<BossComponent>(m_bossEntity)) return;

    const auto& boss = m_registry.GetComponent<BossComponent>(m_bossEntity);

    for (const auto& beam : boss.LaserBeams)
    {
        if (beam.IsCharging)
        {
            const float progress = 1.0f - std::clamp(beam.ChargeTimer / std::max(0.01f, beam.ChargeDuration), 0.0f, 1.0f);
            const float blink = 0.55f + 0.45f * std::sin(progress * 28.0f);
            const uint8_t alpha = static_cast<uint8_t>((70.0f + progress * 175.0f) * blink);
            const Color warnCol{beam.BeamColor.r, beam.BeamColor.g, beam.BeamColor.b, alpha};

            const float spread = (1.0f - progress) * 26.0f;
            context.Render.DrawLine(Vector2f{beam.StartX - spread, -220.0f}, Vector2f{beam.StartX - spread, 450.0f}, warnCol, 1.8f);
            context.Render.DrawLine(Vector2f{beam.StartX + spread, -220.0f}, Vector2f{beam.StartX + spread, 450.0f}, warnCol, 1.8f);
            context.Render.DrawLine(Vector2f{beam.StartX, -220.0f}, Vector2f{beam.StartX, 450.0f}, Color{255, 255, 255, static_cast<uint8_t>(alpha * 0.7f)}, 1.2f);
            context.Render.DrawCircleOutline(18.0f + (1.0f - progress) * 20.0f, Transform2D{Vector2f{beam.StartX, 345.0f}}, warnCol, 2.2f);
        }
        else if (beam.IsFiring)
        {
            const Vector2f beamCenter{beam.StartX, 125.0f};
            context.Render.DrawRectangle(beam.Width * 1.45f, 650.0f, Transform2D{beamCenter},
                                         Color{beam.BeamColor.r, beam.BeamColor.g, beam.BeamColor.b, 95});
            context.Render.DrawRectangle(beam.Width, 650.0f, Transform2D{beamCenter}, beam.BeamColor);
            context.Render.DrawRectangle(beam.Width * 0.4f, 650.0f, Transform2D{beamCenter}, Color{255, 255, 255, 250});
            context.Render.DrawPointLight(Vector2f{beam.StartX, 340.0f}, 110.0f, beam.BeamColor, 1.25f, BlendMode::Add);
        }
    }
}

