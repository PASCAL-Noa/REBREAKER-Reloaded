#include "Story/Boss/PlasmaBossArena.h"
#include "Graphics/Renderer.h"
#include "Resources/ResourceManager.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr float kPi = 3.14159265359f;

Color WithAlpha(const Color& c, uint8_t a) noexcept
{
    return Color{c.r, c.g, c.b, a};
}

float RandRange(std::mt19937& rng, float minV, float maxV)
{
    std::uniform_real_distribution<float> dist(minV, maxV);
    return dist(rng);
}
} // namespace

PlasmaBossArena::PlasmaBossArena()
{
    m_bumpers.reserve(8);
    m_relayGates.reserve(4);
    m_meteors.reserve(32);
    m_vertexScratch.reserve(128);
    Initialize(PlasmaArenaConfig{}, 1337u);
}

void PlasmaBossArena::Initialize(const PlasmaArenaConfig& config, uint32_t seed)
{
    m_config = config;
    m_rng.seed(seed);
    m_time = 0.0f;
    m_travelDistance = 0.0f;
    m_flightSpeedMult = 1.0f;
    m_powerUpTimer = 3.0f; // Fast initial drop so player immediately enjoys tactical power-ups & extra balls
    m_formationIndex = 0;
    m_formationTimer = m_config.FormationShiftInterval;
    m_formationTransitionFlash = 0.0f;
    m_lastDroppedPowerUp = PowerUpType::ShrinkPaddle;

    // 1. True 4-depth scrolling space-flight starfield (far stars -> mid stars -> fast near warp streaks!)
    const Color starPalette[4] = {
        Color{235, 245, 255, 255},
        Color{115, 230, 255, 255},
        Color{205, 145, 255, 255},
        Color{255, 155, 235, 255}
    };
    for (size_t i = 0; i < m_stars.size(); ++i)
    {
        auto& st = m_stars[i];
        st.Position = Vector2f{RandRange(m_rng, -1100.0f, 1100.0f), RandRange(m_rng, -620.0f, 620.0f)};
        const size_t band = i % 4;
        st.Depth = (band == 0) ? 0.18f : ((band == 1) ? 0.42f : ((band == 2) ? 0.72f : 1.0f));
        st.Size = 1.1f + st.Depth * 2.1f;
        st.TwinklePhase = RandRange(m_rng, 0.0f, 2.0f * kPi);
        st.TwinkleSpeed = RandRange(m_rng, 1.4f, 4.4f);
        st.Tint = starPalette[i % 4];
    }

    // 2. Layered cosmic nebulae scrolling slowly forward through deep space
    const Vector2f nebulaPos[7] = {
        {-640.0f, -340.0f}, {580.0f, -240.0f}, {-320.0f, 80.0f},
        {420.0f, 210.0f},   {0.0f, -120.0f},   {-720.0f, 320.0f}, {660.0f, -520.0f}
    };
    const Color nebulaTints[7] = {
        Color{135, 55, 245, 92},
        Color{50, 155, 255, 88},
        Color{205, 55, 225, 76},
        Color{85, 95, 255, 84},
        Color{155, 65, 255, 70},
        Color{65, 200, 255, 74},
        Color{180, 70, 245, 82}
    };
    for (size_t i = 0; i < m_nebulae.size(); ++i)
    {
        m_nebulae[i].Position = nebulaPos[i];
        m_nebulae[i].Depth = 0.14f + static_cast<float>(i % 3) * 0.08f;
        m_nebulae[i].ScrollSpeed = 12.0f + m_nebulae[i].Depth * 42.0f;
        m_nebulae[i].Scale = 1.15f + static_cast<float>(i % 3) * 0.38f;
        m_nebulae[i].Rotation = RandRange(m_rng, 0.0f, 360.0f);
        m_nebulae[i].Tint = nebulaTints[i];
    }

    // 3. Multi-depth animated celestial & architectural space-travel landmarks (true frame-by-frame animations!)
    m_celestials = {{
        // Far backdrop spiral galaxy (6-frame animated swirling arms & star-birth clusters)
        {CelestialProp::Kind::Galaxy,       Vector2f{ 240.0f,  -260.0f}, 0.11f,  9.5f, 1.45f, -14.0f,  0.00f, Color{225, 205, 255, 165}},
        // Far ringed violet gas giant (gentle orbital sway)
        {CelestialProp::Kind::RingedPlanet, Vector2f{-660.0f,  -190.0f}, 0.22f, 19.0f, 0.92f,  -9.0f,  0.80f, Color{235, 225, 255, 215}},
        // Distant plasma-rifted moon (4-frame animated surging magma rifts)
        {CelestialProp::Kind::PlasmaMoon,   Vector2f{ 640.0f, -1080.0f}, 0.32f, 29.0f, 0.78f,   8.0f,  0.00f, Color{220, 225, 255, 205}},
        // Mid-distance orbital space citadel (4-frame animated reactor dome, energy sweeps & blinking beacons)
        {CelestialProp::Kind::SpaceStation, Vector2f{ 580.0f,  -560.0f}, 0.44f, 40.0f, 0.74f,  -4.0f,  0.00f, Color{200, 218, 255, 175}},
        // Sparse drifting asteroid & hull wreckage belts (tumbling continuously in zero-G)
        {CelestialProp::Kind::Debris,       Vector2f{-520.0f,   260.0f}, 0.60f, 62.0f, 0.84f, -14.0f,  8.50f, Color{200, 210, 255, 185}},
        {CelestialProp::Kind::Debris,       Vector2f{ 480.0f, -1120.0f}, 0.66f, 68.0f, 0.68f,  24.0f, -7.80f, Color{190, 205, 255, 178}},
        // Rare distant tilted orbital gate ring
        {CelestialProp::Kind::WarpArch,     Vector2f{-210.0f,  -880.0f}, 0.56f, 54.0f, 1.35f, -11.0f,  2.20f, Color{150, 205, 255,  64}},
        // Second distant spiral nebula-galaxy far ahead in the sector (6-frame animated)
        {CelestialProp::Kind::Galaxy,       Vector2f{-440.0f, -1480.0f}, 0.14f, 12.0f, 1.10f,  26.0f,  0.00f, Color{150, 200, 255, 145}}
    }};

    // 3b. Decorative Orbiting Space Bricks floating & tumbling in zero-G parallax!
    const Color brickBorders[3] = {
        Color{85, 230, 255, 155},
        Color{215, 90, 255, 150},
        Color{120, 150, 255, 150}
    };
    for (size_t i = 0; i < m_orbitingBricks.size(); ++i)
    {
        auto& ob = m_orbitingBricks[i];
        ob.Depth = 0.28f + static_cast<float>(i % 4) * 0.11f;
        ob.Position = Vector2f{RandRange(m_rng, -880.0f, 880.0f), RandRange(m_rng, -620.0f, 620.0f)};
        ob.ScrollSpeed = 24.0f + ob.Depth * 58.0f;
        ob.Width = 42.0f + ob.Depth * 44.0f;
        ob.Height = 14.0f + ob.Depth * 14.0f;
        ob.RotationDeg = RandRange(m_rng, 0.0f, 360.0f);
        ob.SpinSpeed = (i % 2 == 0 ? 1.0f : -1.0f) * RandRange(m_rng, 10.0f, 26.0f);
        ob.BobPhase = RandRange(m_rng, 0.0f, 2.0f * kPi);
        ob.FillColor = Color{24, 20, 52, static_cast<uint8_t>(85 + ob.Depth * 75)};
        ob.BorderColor = brickBorders[i % 3];
    }

    // 4. Permanent moving space dust particles (stream with space flight & react to gravity!)
    for (size_t i = 0; i < m_spaceDust.size(); ++i)
    {
        auto& d = m_spaceDust[i];
        d.Position = Vector2f{RandRange(m_rng, -780.0f, 780.0f), RandRange(m_rng, -440.0f, 440.0f)};
        d.Velocity = Vector2f{RandRange(m_rng, -14.0f, 14.0f), RandRange(m_rng, 45.0f, 95.0f)};
        d.Size = RandRange(m_rng, 1.8f, 3.6f);
        d.Phase = RandRange(m_rng, 0.0f, 2.0f * kPi);
        d.Tint = (i % 2 == 0) ? Color{105, 232, 255, 175} : Color{220, 115, 255, 160};
    }

    // 5. Interactive Space Bumpers (6 dynamic hexagonal bumpers that shift formations & recoil on impact!)
    m_bumpers.clear();
    for (int i = 0; i < 6; ++i)
    {
        SpaceBumper b{};
        b.Radius = (i < 2) ? 35.0f : ((i < 4) ? 32.0f : 30.0f);
        b.BounceBoost = (i < 4) ? 1.13f : 1.10f;
        b.PulsePhase = static_cast<float>(i) * 1.1f;
        b.HoverPhase = static_cast<float>(i) * 1.35f;
        b.PrimaryColor = (i % 2 == 0) ? Color{75, 235, 255, 255} : Color{198, 95, 255, 255};
        b.AccentColor = (i % 2 == 0) ? Color{225, 85, 255, 255} : Color{85, 235, 255, 255};
        m_bumpers.push_back(b);
    }

    // 6. Relay Gates removed (keep the 6 signature hexagonal space bumpers clean and unobstructed)
    m_relayGates.clear();

    ApplyFormationTargets(0, true);
    ResetCombatTransientState();
}

void PlasmaBossArena::LoadAssets(ResourceManager& resources)
{
    m_bumperTexId = resources.LoadResource("Resources/sprite/boss/space_bumper_hex.png");
    m_relayTexId = resources.LoadResource("Resources/sprite/boss/space_relay_ring.png");
    m_planetTexId = resources.LoadResource("Resources/sprite/boss/space_planet_ringed.png");
    m_stationTexId = resources.LoadResource("Resources/sprite/boss/space_station_silhouette.png");
    m_nebulaTexId = resources.LoadResource("Resources/sprite/boss/space_nebula_cloud.png");
    m_meteorTexId = resources.LoadResource("Resources/sprite/boss/space_meteor.png");
    m_galaxyTexId = resources.LoadResource("Resources/sprite/boss/space_galaxy_spiral.png");
    m_moonTexId = resources.LoadResource("Resources/sprite/boss/space_moon_plasma.png");
    m_debrisTexId = resources.LoadResource("Resources/sprite/boss/space_debris_cluster.png");
    m_warpArchTexId = resources.LoadResource("Resources/sprite/boss/space_warp_arch.png");

    // Load true frame-by-frame animated celestial sequences
    for (size_t i = 0; i < m_galaxyFrames.size(); ++i)
    {
        m_galaxyFrames[i] = resources.LoadResource("Resources/sprite/boss/space_galaxy_f" + std::to_string(i) + ".png");
    }
    for (size_t i = 0; i < m_moonFrames.size(); ++i)
    {
        m_moonFrames[i] = resources.LoadResource("Resources/sprite/boss/space_moon_f" + std::to_string(i) + ".png");
    }
    for (size_t i = 0; i < m_stationFrames.size(); ++i)
    {
        m_stationFrames[i] = resources.LoadResource("Resources/sprite/boss/space_station_f" + std::to_string(i) + ".png");
    }
}

void PlasmaBossArena::ResetCombatTransientState()
{
    m_meteors.clear();
    m_fallingBricks.clear();
    for (auto& p : m_burstParticles) p.Life = 0.0f;
    for (auto& sw : m_shockwaves) sw.Timer = sw.Duration;
    for (auto& b : m_bumpers)
    {
        b.HitCooldown = 0.0f;
        b.HitFlashTimer = 0.0f;
        b.RecoilOffset = Vector2f{0.0f, 0.0f};
        b.IsHostile = false;
        b.KamikazeLaunched = false;
        b.KamikazeExploded = false;
        b.KamikazeTimer = 0.0f;
        b.KamikazeVel = Vector2f{0.0f, 0.0f};
    }
    for (auto& g : m_relayGates)
    {
        g.RechargeTimer = 0.0f;
        g.FlashTimer = 0.0f;
    }
}

void PlasmaBossArena::ApplyFormationTargets(int formationIndex, bool snapImmediately)
{
    m_formationIndex = ((formationIndex % 4) + 4) % 4;

    struct FormationLayout
    {
        std::array<Vector2f, 6> BumperPos;
        std::array<float, 6>    BumperAngles;
        std::array<Vector2f, 6> BumperBias;
        std::array<Vector2f, 2> RelayPos;
    };

    static const std::array<FormationLayout, 4> kFormations = {{
        // 0: Orbital Diamond — classic wide bank corridors + central relays
        {
            {{{-485.0f, 82.0f}, {485.0f, 82.0f}, {-320.0f, -52.0f}, {320.0f, -52.0f}, {-595.0f, -195.0f}, {595.0f, -195.0f}}},
            {28.0f, -28.0f, 18.0f, -18.0f, 42.0f, -42.0f},
            {{{0.26f, -0.35f}, {-0.26f, -0.35f}, {0.20f, -0.25f}, {-0.20f, -0.25f}, {0.34f, 0.05f}, {-0.34f, 0.05f}}},
            {{{-155.0f, 24.0f}, {155.0f, 24.0f}}}
        },
        // 1: Plasma Funnel — bumpers tighten inward into an angled bank funnel aimed straight at boss core!
        {
            {{{-335.0f, 110.0f}, {335.0f, 110.0f}, {-465.0f, -28.0f}, {465.0f, -28.0f}, {-245.0f, -92.0f}, {245.0f, -92.0f}}},
            {36.0f, -36.0f, 24.0f, -24.0f, 14.0f, -14.0f},
            {{{0.32f, -0.38f}, {-0.32f, -0.38f}, {0.28f, -0.28f}, {-0.28f, -0.28f}, {0.16f, -0.30f}, {-0.16f, -0.30f}}},
            {{{-370.0f, -155.0f}, {370.0f, -155.0f}}}
        },
        // 2: Pinball Crescent — sweeping semicircular bounce arc across mid-arena
        {
            {{{-545.0f, 38.0f}, {545.0f, 38.0f}, {-285.0f, 92.0f}, {285.0f, 92.0f}, {-425.0f, -160.0f}, {425.0f, -160.0f}}},
            {32.0f, -32.0f, 12.0f, -12.0f, 40.0f, -40.0f},
            {{{0.30f, -0.32f}, {-0.30f, -0.32f}, {0.14f, -0.40f}, {-0.14f, -0.40f}, {0.28f, 0.08f}, {-0.28f, 0.08f}}},
            {{{0.0f, 52.0f}, {0.0f, -72.0f}}}
        },
        // 3: Asymmetric Cross-Guard — diagonal staggered ricochet lanes
        {
            {{{-520.0f, 108.0f}, {380.0f, 44.0f}, {-355.0f, -32.0f}, {535.0f, -125.0f}, {-560.0f, -175.0f}, {225.0f, 115.0f}}},
            {25.0f, -34.0f, 22.0f, -40.0f, 38.0f, -22.0f},
            {{{0.28f, -0.36f}, {-0.28f, -0.34f}, {0.24f, -0.28f}, {-0.32f, 0.04f}, {0.32f, 0.06f}, {-0.18f, -0.38f}}},
            {{{-185.0f, 68.0f}, {195.0f, -44.0f}}}
        }
    }};

    const auto& layout = kFormations[static_cast<size_t>(m_formationIndex)];
    for (size_t i = 0; i < m_bumpers.size() && i < layout.BumperPos.size(); ++i)
    {
        m_bumpers[i].TargetPosition = layout.BumperPos[i];
        m_bumpers[i].OrientationDeg = layout.BumperAngles[i];
        m_bumpers[i].DeflectBias = layout.BumperBias[i];
        if (snapImmediately)
        {
            m_bumpers[i].Position = layout.BumperPos[i];
        }
    }
    for (size_t i = 0; i < m_relayGates.size() && i < layout.RelayPos.size(); ++i)
    {
        m_relayGates[i].TargetPosition = layout.RelayPos[i];
        if (snapImmediately)
        {
            m_relayGates[i].Position = layout.RelayPos[i];
        }
    }
}

void PlasmaBossArena::TriggerFormationShift(int explicitFormation)
{
    const int nextIndex = (explicitFormation >= 0) ? (explicitFormation % 4) : ((m_formationIndex + 1) % 4);
    ApplyFormationTargets(nextIndex, false);
    m_formationTimer = m_config.FormationShiftInterval;
    m_formationTransitionFlash = 1.0f;

    for (const auto& b : m_bumpers)
    {
        EmitShockwave(b.Position, b.Radius * 0.8f, b.Radius * 1.9f, 0.38f, b.AccentColor, 2.5f);
    }
}

void PlasmaBossArena::ClampBallVelocity(Vector2f& vel) const noexcept
{
    if (!std::isfinite(vel.X) || !std::isfinite(vel.Y))
    {
        vel = Vector2f{180.0f, -520.0f};
        return;
    }
    if (std::abs(vel.Y) < 125.0f)
    {
        vel.Y = (vel.Y >= 0.0f) ? 145.0f : -145.0f;
    }
    const float speed = vel.Length();
    if (speed < m_config.MinBallSpeed)
    {
        const float safe = std::max(speed, 1.0f);
        vel = (vel / safe) * m_config.MinBallSpeed;
    }
    else if (speed > m_config.MaxBallSpeed)
    {
        vel = (vel / speed) * m_config.MaxBallSpeed;
    }
}

void PlasmaBossArena::EmitBurst(const Vector2f& pos, const Color& tint, int count, float minSpeed, float maxSpeed)
{
    const int clampedCount = std::clamp(count, 1, 42);
    for (int i = 0; i < clampedCount; ++i)
    {
        auto& p = m_burstParticles[m_nextBurstIndex];
        m_nextBurstIndex = (m_nextBurstIndex + 1) % m_burstParticles.size();

        const float angle = RandRange(m_rng, 0.0f, 2.0f * kPi);
        const float speed = RandRange(m_rng, minSpeed, maxSpeed);
        p.Position = pos;
        p.Velocity = Vector2f{std::cos(angle) * speed, std::sin(angle) * speed};
        p.MaxLife = RandRange(m_rng, 0.25f, 0.65f);
        p.Life = p.MaxLife;
        p.Size = RandRange(m_rng, 2.5f, 5.8f);
        p.Tint = (i % 4 == 0) ? Colors::White : tint;
    }
}

void PlasmaBossArena::EmitShockwave(const Vector2f& pos, float startRadius, float endRadius, float duration,
                                    const Color& tint, float thickness)
{
    auto& sw = m_shockwaves[m_nextShockwaveIndex];
    m_nextShockwaveIndex = (m_nextShockwaveIndex + 1) % m_shockwaves.size();
    sw.Position = pos;
    sw.StartRadius = startRadius;
    sw.EndRadius = endRadius;
    sw.Timer = 0.0f;
    sw.Duration = std::max(0.08f, duration);
    sw.Thickness = thickness;
    sw.Tint = tint;
}

void PlasmaBossArena::UpdateVisuals(float dt, const BossRuntime& bossRt)
{
    m_time += dt;

    // Space-flight warp speed surges dynamically with combat intensity!
    float targetFlightMult = (bossRt.Phase == BossPhase::Phase3) ? 1.55f : ((bossRt.Phase == BossPhase::Phase2) ? 1.25f : 1.0f);
    if (bossRt.IsChargingDive) targetFlightMult = 2.45f;
    else if (bossRt.CannonCharge > 0.25f) targetFlightMult = 1.75f;
    m_flightSpeedMult += (targetFlightMult - m_flightSpeedMult) * std::min(1.0f, dt * 3.5f);
    m_travelDistance += dt * 100.0f * m_flightSpeedMult;

    if (m_formationTransitionFlash > 0.0f)
    {
        m_formationTransitionFlash = std::max(0.0f, m_formationTransitionFlash - dt * 1.4f);
    }

    // Periodic dynamic arena reconfiguration (bumpers & relay gates morph smoothly to fresh positions!)
    if (!bossRt.IsDefeated())
    {
        m_formationTimer -= dt;
        if (m_formationTimer <= 0.0f)
        {
            TriggerFormationShift(-1);
        }
    }

    // 1. Scroll 4-depth starfield downward to create genuine deep-space travel sensation
    for (auto& st : m_stars)
    {
        const float starSpeed = (18.0f + st.Depth * st.Depth * 165.0f) * m_flightSpeedMult;
        st.Position.Y += starSpeed * dt;
        if (st.Position.Y > 640.0f)
        {
            st.Position.Y = -640.0f;
            st.Position.X = RandRange(m_rng, -1100.0f, 1100.0f);
        }
    }

    // 2. Scroll nebulae smoothly forward
    for (auto& n : m_nebulae)
    {
        n.Position.Y += n.ScrollSpeed * m_flightSpeedMult * dt;
        n.Rotation += dt * 1.0f;
        if (n.Position.Y > 680.0f)
        {
            n.Position.Y = -680.0f;
            n.Position.X = RandRange(m_rng, -850.0f, 850.0f);
        }
    }

    // 3. Scroll celestial landmarks with wide randomized respawn offsets, scale & cosmic tint shifts (non-repetitive!)
    static const Color kCosmicTints[4] = {
        Color{235, 220, 255, 210},
        Color{195, 225, 255, 200},
        Color{245, 195, 255, 195},
        Color{175, 210, 255, 190}
    };
    for (auto& c : m_celestials)
    {
        c.Position.Y += c.ScrollSpeed * m_flightSpeedMult * dt;
        c.Rotation += c.SpinSpeed * dt;

        if (c.Position.Y > 780.0f)
        {
            // Respawn far above the viewport with fresh scale, angle, flank & cosmic tint so no two passes repeat!
            c.Position.Y = -RandRange(m_rng, 920.0f, 1780.0f);
            const float side = (c.Position.X >= 0.0f) ? -1.0f : 1.0f;
            if (c.PropKind == CelestialProp::Kind::WarpArch)
            {
                c.Position.X = RandRange(m_rng, -340.0f, 340.0f);
                c.Rotation = RandRange(m_rng, -18.0f, 18.0f);
                c.Scale = RandRange(m_rng, 1.05f, 1.55f);
            }
            else if (c.PropKind == CelestialProp::Kind::Galaxy)
            {
                c.Position.X = RandRange(m_rng, -580.0f, 580.0f);
                c.Scale = RandRange(m_rng, 0.95f, 1.60f);
                c.Rotation = RandRange(m_rng, -35.0f, 35.0f);
                const Color base = kCosmicTints[static_cast<size_t>(std::abs(static_cast<int>(c.Position.X))) % 4];
                c.Tint = WithAlpha(base, 150);
            }
            else
            {
                c.Position.X = side * RandRange(m_rng, 360.0f, 760.0f);
                c.Scale = RandRange(m_rng, 0.56f, 1.04f);
                c.Rotation = RandRange(m_rng, -24.0f, 24.0f);
                const Color base = kCosmicTints[static_cast<size_t>(std::abs(static_cast<int>(c.Position.Y))) % 4];
                c.Tint = WithAlpha(base, c.Tint.a);
            }
        }
    }

    // 3b. Scroll & tumble decorative orbiting bricks in zero-G
    for (auto& ob : m_orbitingBricks)
    {
        ob.Position.Y += ob.ScrollSpeed * m_flightSpeedMult * dt;
        ob.Position.X += std::sin(m_time * 1.2f + ob.BobPhase) * 14.0f * dt;
        ob.RotationDeg += ob.SpinSpeed * dt;
        if (ob.Position.Y > 640.0f)
        {
            ob.Position.Y = -RandRange(m_rng, 620.0f, 920.0f);
            ob.Position.X = RandRange(m_rng, -880.0f, 880.0f);
        }
    }

    // 4. Update dynamic Space Bumpers (smooth relocation + zero-G hover + elastic impact recoil + boss reactivity!)
    const Vector2f gravNudge = bossRt.IsGravityShiftActive() ? (bossRt.ActiveGravityForce.Normalized() * 14.0f) : Vector2f{0.0f, 0.0f};
    for (auto& b : m_bumpers)
    {
        if (b.IsHostile) continue;
        if (b.HitCooldown > 0.0f) b.HitCooldown = std::max(0.0f, b.HitCooldown - dt);
        if (b.HitFlashTimer > 0.0f) b.HitFlashTimer = std::max(0.0f, b.HitFlashTimer - dt);
        b.PulsePhase += dt * 3.6f;
        b.HoverPhase += dt * 2.1f;

        const Vector2f hoverOffset{
            std::cos(b.HoverPhase) * 10.0f,
            std::sin(b.HoverPhase * 1.35f) * 8.0f
        };
        Vector2f desired = b.TargetPosition + hoverOffset + gravNudge;
        if (bossRt.GravityFieldActive && !bossRt.GravityFieldExpelling)
        {
            // Bumpers visibly tremble & lean slightly toward the boss's gravity well!
            const Vector2f toBoss = (bossRt.CurrentPosition - b.Position).Normalized();
            desired += toBoss * (10.0f * bossRt.GravityFieldCharge);
            desired.X += std::sin(m_time * 36.0f + b.HoverPhase) * 2.5f * bossRt.GravityFieldCharge;
        }
        b.Position += (desired - b.Position) * std::min(1.0f, dt * 2.6f);
        b.RecoilOffset *= std::max(0.0f, 1.0f - dt * 11.0f);
    }

    // 5. Update dynamic Relay Gates
    for (auto& g : m_relayGates)
    {
        if (g.RechargeTimer > 0.0f) g.RechargeTimer = std::max(0.0f, g.RechargeTimer - dt);
        if (g.FlashTimer > 0.0f) g.FlashTimer = std::max(0.0f, g.FlashTimer - dt);
        g.RotationDeg += dt * (g.RechargeTimer > 0.0f ? 24.0f : 72.0f);
        g.HoverPhase += dt * 1.8f;

        const Vector2f desired = g.TargetPosition + Vector2f{std::sin(g.HoverPhase) * 12.0f, std::cos(g.HoverPhase * 1.2f) * 7.0f};
        g.Position += (desired - g.Position) * std::min(1.0f, dt * 2.4f);
    }

    // 6. Permanent moving space dust reacting visibly to space travel, GravityField & GravityShift!
    for (auto& d : m_spaceDust)
    {
        Vector2f vel = d.Velocity * m_flightSpeedMult;
        if (bossRt.GravityFieldActive && !bossRt.GravityFieldExpelling)
        {
            const Vector2f toBoss = bossRt.CurrentPosition - d.Position;
            const float dist = std::max(24.0f, toBoss.Length());
            const Vector2f dir = toBoss / dist;
            const Vector2f tangent{-dir.Y, dir.X};
            const float pull = 300.0f * (0.4f + bossRt.GravityFieldCharge);
            vel = dir * pull + tangent * (pull * 0.45f);
            if (dist < 42.0f)
            {
                const float a = RandRange(m_rng, 0.0f, 2.0f * kPi);
                const float r = RandRange(m_rng, 320.0f, 540.0f);
                d.Position = bossRt.CurrentPosition + Vector2f{std::cos(a) * r, std::sin(a) * r};
            }
        }
        else if (bossRt.IsGravityShiftActive())
        {
            vel += bossRt.ActiveGravityForce * 0.55f;
        }

        d.Position += vel * dt;
        if (d.Position.X < -810.0f) d.Position.X = 810.0f;
        if (d.Position.X > 810.0f) d.Position.X = -810.0f;
        if (d.Position.Y < -460.0f) d.Position.Y = 460.0f;
        if (d.Position.Y > 460.0f) d.Position.Y = -460.0f;
    }

    // 7. Update burst particle ring buffer
    for (auto& p : m_burstParticles)
    {
        if (p.Life <= 0.0f) continue;
        p.Life -= dt;
        p.Position += p.Velocity * dt;
        p.Velocity *= std::max(0.0f, 1.0f - dt * 3.1f);
    }

    // 8. Update shockwave rings
    for (auto& sw : m_shockwaves)
    {
        if (sw.Timer < sw.Duration)
        {
            sw.Timer = std::min(sw.Duration, sw.Timer + dt);
        }
    }
}

void PlasmaBossArena::SpawnMeteors(const std::vector<BossMeteorSpawn>& spawns)
{
    for (const auto& s : spawns)
    {
        if (m_meteors.size() >= 24) break;
        SpaceMeteor m{};
        m.Position = s.Position;
        m.Velocity = s.Velocity;
        m.Radius = s.Radius;
        m.Damage = s.Damage;
        m.RotationDeg = RandRange(m_rng, 0.0f, 360.0f);
        m.SpinSpeed = RandRange(m_rng, -155.0f, 155.0f);
        m.TrailTimer = 0.0f;
        m.Alive = true;
        m_meteors.push_back(m);
        EmitShockwave(s.Position, 8.0f, 52.0f, 0.35f, Color{255, 110, 210, 220}, 2.6f);
    }
}

void PlasmaBossArena::ApplyBossGravityToBalls(float dt, const BossRuntime& bossRt, bool triggerExpel, float expelSpeed,
                                              std::vector<BallPhysicsProxy>& balls)
{
    const Vector2f bossCenter = bossRt.CurrentPosition + Vector2f{0.0f, 10.0f};

    // 1. Violent Gravitational Expulsion Impulse (Attack 2 climax!)
    if (triggerExpel)
    {
        EmitShockwave(bossCenter, 36.0f, bossRt.GravityFieldRadius * 1.15f, 0.62f, Color{235, 115, 255, 250}, 7.0f);
        EmitShockwave(bossCenter, 22.0f, bossRt.GravityFieldRadius * 0.85f, 0.48f, Color{105, 240, 255, 240}, 4.5f);
        EmitBurst(bossCenter, Color{225, 100, 255, 255}, 34, 180.0f, 420.0f);

        for (auto& ball : balls)
        {
            Vector2f away = ball.Position - bossCenter;
            float dist = away.Length();
            if (dist < 1.0f)
            {
                away = Vector2f{0.25f, 1.0f};
                dist = away.Length();
            }
            Vector2f dir = away / dist;
            if (std::abs(dir.Y) < 0.32f)
            {
                dir.Y = (dir.Y >= 0.0f) ? 0.45f : -0.45f;
                dir = dir.Normalized();
            }
            const float proximityBoost = (dist < bossRt.GravityFieldRadius) ? 1.0f : 0.72f;
            const float finalSpeed = std::clamp(expelSpeed * proximityBoost, m_config.MinBallSpeed, m_config.MaxBallSpeed);
            ball.Velocity = dir * finalSpeed;
            ClampBallVelocity(ball.Velocity);
            ball.Modified = true;
            EmitBurst(ball.Position, Color{105, 240, 255, 255}, 8, 90.0f, 210.0f);
        }

        // Violently expel all surviving captured orbital bricks outward across the arena!
        for (auto& fb : m_fallingBricks)
        {
            if (!fb.Alive) continue;
            Vector2f away = fb.Position - bossCenter;
            float dist = away.Length();
            if (dist < 10.0f)
            {
                away = Vector2f{RandRange(m_rng, -1.0f, 1.0f), 1.0f};
                dist = away.Length();
            }
            Vector2f dir = away / dist;
            dir.Y = std::abs(dir.Y) + 0.45f;
            fb.Velocity = dir.Normalized() * RandRange(m_rng, 380.0f, 520.0f);
            EmitBurst(fb.Position, fb.BorderColor, 8, 90.0f, 200.0f);
        }
    }

    // 2. Continuous Gravitational Field Attraction (visibly captures & swirls balls toward the boss!)
    if (bossRt.GravityFieldActive && !bossRt.GravityFieldExpelling && bossRt.GravityFieldStrength > 1.0f)
    {
        const float maxR = std::max(260.0f, bossRt.GravityFieldRadius);
        for (auto& ball : balls)
        {
            const Vector2f toBoss = bossCenter - ball.Position;
            const float dist = toBoss.Length();
            if (dist < 22.0f) continue;

            const Vector2f dir = toBoss / dist;
            const Vector2f tangent{-dir.Y, dir.X};
            const float falloff = (dist <= maxR) ? 1.0f : std::clamp(maxR / dist, 0.45f, 1.0f);
            const float accel = bossRt.GravityFieldStrength * falloff;

            // Gently damp existing outward velocity & pull balls into a visible swirling capture orbit around the ship!
            ball.Velocity *= std::max(0.0f, 1.0f - dt * 1.65f);
            if (dist > 115.0f)
            {
                ball.Velocity += (dir * accel + tangent * (accel * 0.34f)) * dt;
            }
            else
            {
                // Hold captured balls swirling tightly around the dreadnought until the violent expulsion!
                ball.Velocity += (tangent * 620.0f + dir * 180.0f) * dt;
            }

            const float curSpd = ball.Velocity.Length();
            if (curSpd > m_config.MaxBallSpeed)
            {
                ball.Velocity = (ball.Velocity / curSpd) * m_config.MaxBallSpeed;
            }
            else if (curSpd < 180.0f)
            {
                ball.Velocity = (dir * 0.75f + tangent * 0.25f).Normalized() * 210.0f;
            }
            ball.Modified = true;
        }

        // Pull all off-screen / active orbital bricks INTO the boss's swirling gravity field!
        for (auto& fb : m_fallingBricks)
        {
            if (!fb.Alive) continue;
            const Vector2f toBoss = bossCenter - fb.Position;
            const float dist = toBoss.Length();
            if (dist > 10.0f)
            {
                const Vector2f dir = toBoss / dist;
                const Vector2f tangent{-dir.Y, dir.X};
                fb.Velocity *= std::max(0.0f, 1.0f - dt * 2.4f);
                if (dist > 130.0f)
                {
                    fb.Velocity += (dir * 920.0f + tangent * 220.0f) * dt;
                }
                else
                {
                    // Swirl tightly around the boss so the player can break them before expulsion!
                    fb.Velocity += (tangent * 540.0f + dir * 160.0f) * dt;
                }
            }
        }
    }

    // 3. Boss-Controlled Arena Gravity Shift (Environmental Event)
    if (bossRt.IsGravityShiftActive())
    {
        const Vector2f gForce = bossRt.ActiveGravityForce;
        if (std::abs(gForce.X) > 0.1f || std::abs(gForce.Y) > 0.1f)
        {
            for (auto& ball : balls)
            {
                ball.Velocity += gForce * dt;
                ClampBallVelocity(ball.Velocity);
                ball.Modified = true;
            }
        }
    }
}

void PlasmaBossArena::ResolveBallBumperCollisions(std::vector<BallPhysicsProxy>& balls, PlasmaArenaStepResult& outResult)
{
    for (auto& bumper : m_bumpers)
    {
        if (bumper.HitCooldown > 0.0f) continue;

        for (auto& ball : balls)
        {
            const Vector2f bumperCenter = bumper.Position + bumper.RecoilOffset;
            const Vector2f delta = ball.Position - bumperCenter;
            const float distSq = delta.X * delta.X + delta.Y * delta.Y;
            const float minDist = bumper.Radius + ball.Radius;

            if (distSq <= minDist * minDist)
            {
                const float dist = std::sqrt(distSq);
                Vector2f normal = (dist > 0.001f) ? (delta / dist) : Vector2f{0.0f, -1.0f};

                ball.Position = bumperCenter + normal * (minDist + 2.5f);

                const float dot = ball.Velocity.X * normal.X + ball.Velocity.Y * normal.Y;
                if (dot < 0.0f)
                {
                    ball.Velocity.X -= 2.0f * dot * normal.X;
                    ball.Velocity.Y -= 2.0f * dot * normal.Y;
                }
                else
                {
                    const float spd = std::max(m_config.MinBallSpeed, ball.Velocity.Length());
                    ball.Velocity = normal * spd;
                }

                const float currentSpeed = std::max(m_config.MinBallSpeed, ball.Velocity.Length());
                Vector2f outDir = (ball.Velocity.Normalized() + bumper.DeflectBias).Normalized();
                ball.Velocity = outDir * (currentSpeed * bumper.BounceBoost);
                ClampBallVelocity(ball.Velocity);
                ball.Modified = true;

                // Reactive elastic bumper knockback opposite the ball impact normal!
                bumper.RecoilOffset = Vector2f{-normal.X * 14.0f, -normal.Y * 14.0f};
                bumper.HitCooldown = 0.085f;
                bumper.HitFlashTimer = 0.28f;

                EmitBurst(bumperCenter + normal * bumper.Radius, bumper.PrimaryColor, 14, 100.0f, 260.0f);
                EmitShockwave(bumperCenter, bumper.Radius * 0.9f, bumper.Radius * 2.25f, 0.28f, bumper.AccentColor, 3.2f);

                outResult.PlayBumperHitSfx = true;
                outResult.BumperHitPitch = 0.96f + std::clamp((currentSpeed - 420.0f) / 800.0f, 0.0f, 0.28f);
                outResult.BonusScore += 35;
                break;
            }
        }
    }
}

void PlasmaBossArena::ResolveBallRelayGates(std::vector<BallPhysicsProxy>& balls, const Vector2f& bossPos,
                                            PlasmaArenaStepResult& outResult)
{
    for (auto& gate : m_relayGates)
    {
        if (gate.RechargeTimer > 0.0f) continue;

        for (auto& ball : balls)
        {
            const Vector2f delta = ball.Position - gate.Position;
            const float dist = delta.Length();
            if (dist <= (gate.Radius + ball.Radius * 0.5f))
            {
                const float spd = std::max(m_config.MinBallSpeed, ball.Velocity.Length());
                Vector2f dir = ball.Velocity.Normalized();
                if (dir.Y < -0.1f)
                {
                    const Vector2f toBoss = (bossPos - ball.Position).Normalized();
                    dir = (dir * 0.68f + toBoss * 0.32f).Normalized();
                }
                ball.Velocity = dir * (spd * 1.12f);
                ClampBallVelocity(ball.Velocity);
                ball.Modified = true;

                gate.RechargeTimer = gate.RechargeDuration;
                gate.FlashTimer = 0.35f;

                EmitBurst(gate.Position, Color{110, 240, 255, 255}, 12, 95.0f, 220.0f);
                EmitShockwave(gate.Position, gate.Radius * 0.6f, gate.Radius * 2.1f, 0.32f, Color{220, 105, 255, 240}, 3.0f);

                outResult.PlayRelayBoostSfx = true;
                outResult.BonusScore += 50;
                break;
            }
        }
    }
}

void PlasmaBossArena::UpdateMeteorsAndCollisions(float dt, std::vector<BallPhysicsProxy>& balls,
                                                 const Vector2f& paddlePos, const Vector2f& paddleHalfSize,
                                                 bool paddleCanTakeHit, int activeBallCount, float paddleDurabilityRatio,
                                                 BossPhase phase, PlasmaArenaStepResult& outResult)
{
    for (auto& meteor : m_meteors)
    {
        if (!meteor.Alive) continue;

        meteor.Position += meteor.Velocity * dt;
        meteor.RotationDeg += meteor.SpinSpeed * dt;
        meteor.TrailTimer -= dt;
        if (meteor.TrailTimer <= 0.0f)
        {
            meteor.TrailTimer = 0.055f;
            EmitBurst(meteor.Position - meteor.Velocity.Normalized() * (meteor.Radius * 0.6f),
                      Color{255, 115, 210, 225}, 2, 20.0f, 65.0f);
        }

        if (meteor.Position.Y > 490.0f || meteor.Position.X < -820.0f || meteor.Position.X > 820.0f)
        {
            meteor.Alive = false;
            continue;
        }

        // 1. Ball vs Meteor: deflects ball, shatters meteor, and has a generous 40% chance to drop a bonus Power-Up!
        bool shattered = false;
        for (auto& ball : balls)
        {
            const Vector2f delta = ball.Position - meteor.Position;
            const float distSq = delta.X * delta.X + delta.Y * delta.Y;
            const float minDist = meteor.Radius + ball.Radius;
            if (distSq <= minDist * minDist)
            {
                const float dist = std::sqrt(distSq);
                const Vector2f normal = (dist > 0.001f) ? (delta / dist) : Vector2f{0.0f, -1.0f};
                ball.Position = meteor.Position + normal * (minDist + 2.0f);
                const float dot = ball.Velocity.X * normal.X + ball.Velocity.Y * normal.Y;
                if (dot < 0.0f)
                {
                    ball.Velocity.X -= 2.0f * dot * normal.X;
                    ball.Velocity.Y -= 2.0f * dot * normal.Y;
                }
                else
                {
                    ball.Velocity = normal * std::max(m_config.MinBallSpeed, ball.Velocity.Length());
                }
                ClampBallVelocity(ball.Velocity);
                ball.Modified = true;

                meteor.Alive = false;
                shattered = true;
                outResult.PlayMeteorShatterSfx = true;
                outResult.ShatteredMeteors++;
                outResult.BonusScore += 120;
                EmitBurst(meteor.Position, Color{255, 135, 95, 255}, 18, 110.0f, 290.0f);
                EmitShockwave(meteor.Position, 10.0f, 68.0f, 0.30f, Color{255, 120, 210, 240}, 3.5f);

                if (!outResult.HasBonusDrop && RandRange(m_rng, 0.0f, 1.0f) < 0.42f)
                {
                    outResult.HasBonusDrop = true;
                    outResult.BonusDropType = RollStrategicPowerUp(phase, activeBallCount, paddleDurabilityRatio);
                    outResult.BonusDropPosition = meteor.Position;
                    outResult.PlayPowerUpSpawnSfx = true;
                }
                break;
            }
        }
        if (shattered) continue;

        // 2. Meteor vs Paddle collision (circle-AABB)
        if (paddleCanTakeHit)
        {
            const float closestX = std::clamp(meteor.Position.X, paddlePos.X - paddleHalfSize.X, paddlePos.X + paddleHalfSize.X);
            const float closestY = std::clamp(meteor.Position.Y, paddlePos.Y - paddleHalfSize.Y, paddlePos.Y + paddleHalfSize.Y);
            const float dx = meteor.Position.X - closestX;
            const float dy = meteor.Position.Y - closestY;
            if (dx * dx + dy * dy <= meteor.Radius * meteor.Radius)
            {
                meteor.Alive = false;
                outResult.PaddleHitByMeteor = true;
                outResult.MeteorPaddleDamage += meteor.Damage;
                outResult.MeteorPaddleHitPos = meteor.Position;
                EmitBurst(meteor.Position, Color{255, 95, 70, 255}, 24, 120.0f, 310.0f);
                EmitShockwave(meteor.Position, 12.0f, 88.0f, 0.36f, Color{255, 110, 85, 245}, 4.0f);
            }
        }
    }

    std::erase_if(m_meteors, [](const SpaceMeteor& m) { return !m.Alive; });

    // Update tumbling falling orbital space bricks (obstacles dislodged by boss ground slam!)
    for (auto& fb : m_fallingBricks)
    {
        if (!fb.Alive) continue;

        fb.Position += fb.Velocity * dt;
        fb.RotationDeg += fb.SpinSpeed * dt;

        // Explode on contact with the floor!
        if (fb.Position.Y >= 425.0f)
        {
            fb.Alive = false;
            EmitBurst(Vector2f{fb.Position.X, 425.0f}, fb.BorderColor, 18, 85.0f, 240.0f);
            EmitShockwave(Vector2f{fb.Position.X, 425.0f}, 8.0f, 64.0f, 0.30f, fb.BorderColor, 3.0f);
            continue;
        }

        // Explode & bounce on contact with any active ball!
        bool hitBall = false;
        for (auto& ball : balls)
        {
            const Vector2f diff = ball.Position - fb.Position;
            const float distSq = diff.X * diff.X + diff.Y * diff.Y;
            const float hitR = fb.CollisionRadius + ball.Radius;
            if (distSq <= hitR * hitR)
            {
                const float dist = std::max(std::sqrt(distSq), 0.001f);
                const Vector2f n = diff / dist;
                const float speed = std::max(ball.Velocity.Length(), m_config.MinBallSpeed);
                ball.Position = fb.Position + n * (hitR + 2.0f);
                const float vn = ball.Velocity.X * n.X + ball.Velocity.Y * n.Y;
                if (vn < 0.0f)
                {
                    ball.Velocity = (ball.Velocity - n * (2.0f * vn)).Normalized() * speed;
                }
                ClampBallVelocity(ball.Velocity);
                ball.Modified = true;

                fb.Alive = false;
                hitBall = true;
                outResult.PlayMeteorShatterSfx = true;
                outResult.BonusScore += 90;
                EmitBurst(fb.Position, fb.BorderColor, 20, 100.0f, 260.0f);
                EmitShockwave(fb.Position, 10.0f, 72.0f, 0.32f, fb.BorderColor, 3.4f);
                break;
            }
        }
        if (hitBall || !fb.Alive) continue;

        // Explode & damage paddle on contact!
        if (paddleCanTakeHit)
        {
            const float closestX = std::clamp(fb.Position.X, paddlePos.X - paddleHalfSize.X, paddlePos.X + paddleHalfSize.X);
            const float closestY = std::clamp(fb.Position.Y, paddlePos.Y - paddleHalfSize.Y, paddlePos.Y + paddleHalfSize.Y);
            const float dx = fb.Position.X - closestX;
            const float dy = fb.Position.Y - closestY;
            if (dx * dx + dy * dy <= fb.CollisionRadius * fb.CollisionRadius)
            {
                fb.Alive = false;
                outResult.PaddleHitByMeteor = true;
                outResult.MeteorPaddleDamage += fb.Damage;
                outResult.MeteorPaddleHitPos = fb.Position;
                EmitBurst(fb.Position, Color{255, 110, 190, 255}, 22, 110.0f, 280.0f);
                EmitShockwave(fb.Position, 12.0f, 84.0f, 0.34f, fb.BorderColor, 3.8f);
            }
        }
    }
    std::erase_if(m_fallingBricks, [](const FallingSpaceBrick& fb) { return !fb.Alive; });
}

void PlasmaBossArena::SpawnFallingSpaceBricks(int count)
{
    const int clamped = std::clamp(count, 1, 10);
    const Color borderPalette[3] = {
        Color{95, 235, 255, 248},
        Color{225, 100, 255, 248},
        Color{135, 175, 255, 248}
    };
    const Color fillPalette[3] = {
        Color{26, 28, 72, 232},
        Color{46, 22, 76, 232},
        Color{24, 34, 78, 232}
    };

    for (int i = 0; i < clamped; ++i)
    {
        FallingSpaceBrick fb{};
        const float laneBase = -580.0f + (1160.0f / static_cast<float>(std::max(1, clamped - 1))) * static_cast<float>(i);
        fb.Position = Vector2f{
            std::clamp(laneBase + RandRange(m_rng, -55.0f, 55.0f), -640.0f, 640.0f),
            -445.0f - RandRange(m_rng, 0.0f, 125.0f)
        };
        fb.Velocity = Vector2f{RandRange(m_rng, -42.0f, 42.0f), RandRange(m_rng, 205.0f, 325.0f)};
        fb.Width = RandRange(m_rng, 56.0f, 76.0f);
        fb.Height = RandRange(m_rng, 22.0f, 30.0f);
        fb.CollisionRadius = fb.Width * 0.40f;
        fb.RotationDeg = RandRange(m_rng, 0.0f, 360.0f);
        const float spinMag = RandRange(m_rng, 55.0f, 195.0f);
        fb.SpinSpeed = (i % 2 == 0) ? spinMag : -spinMag;
        fb.FillColor = fillPalette[static_cast<size_t>(i) % 3];
        fb.BorderColor = borderPalette[static_cast<size_t>(i) % 3];
        fb.Alive = true;
        m_fallingBricks.push_back(fb);
    }
}

void PlasmaBossArena::SpawnFallingSpaceBricksRadial(const Vector2f& origin, int count)
{
    const int clamped = std::clamp(count, 1, 10);
    const Color borderPalette[3] = {
        Color{95, 235, 255, 248},
        Color{225, 100, 255, 248},
        Color{135, 175, 255, 248}
    };
    const Color fillPalette[3] = {
        Color{26, 28, 72, 232},
        Color{46, 22, 76, 232},
        Color{24, 34, 78, 232}
    };

    for (int i = 0; i < clamped; ++i)
    {
        FallingSpaceBrick fb{};
        // Spawn from OUTSIDE the screen edges (left, top, right) and sling them across the arena!
        const int edge = i % 3;
        if (edge == 0)
        {
            fb.Position = Vector2f{-880.0f - RandRange(m_rng, 0.0f, 80.0f), RandRange(m_rng, -360.0f, -60.0f)};
        }
        else if (edge == 1)
        {
            fb.Position = Vector2f{RandRange(m_rng, -620.0f, 620.0f), -510.0f - RandRange(m_rng, 0.0f, 80.0f)};
        }
        else
        {
            fb.Position = Vector2f{880.0f + RandRange(m_rng, 0.0f, 80.0f), RandRange(m_rng, -360.0f, -60.0f)};
        }
        const Vector2f target{
            std::clamp(origin.X + RandRange(m_rng, -480.0f, 480.0f), -580.0f, 580.0f),
            RandRange(m_rng, 180.0f, 380.0f)
        };
        const Vector2f dir = (target - fb.Position).Normalized();
        const float speed = RandRange(m_rng, 340.0f, 470.0f);
        fb.Velocity = dir * speed;
        fb.Width = RandRange(m_rng, 54.0f, 72.0f);
        fb.Height = RandRange(m_rng, 22.0f, 28.0f);
        fb.CollisionRadius = fb.Width * 0.40f;
        fb.RotationDeg = RandRange(m_rng, 0.0f, 360.0f);
        const float spinMag = RandRange(m_rng, 110.0f, 240.0f);
        fb.SpinSpeed = (i % 2 == 0) ? spinMag : -spinMag;
        fb.FillColor = fillPalette[static_cast<size_t>(i) % 3];
        fb.BorderColor = borderPalette[static_cast<size_t>(i) % 3];
        fb.Alive = true;
        m_fallingBricks.push_back(fb);
    }
}

void PlasmaBossArena::UpdateHostileBumpers(float dt, const Vector2f& paddlePos, const Vector2f& paddleHalfSize,
                                           bool paddleCanTakeHit, PlasmaArenaStepResult& outResult)
{
    for (size_t i = 0; i < m_bumpers.size(); ++i)
    {
        auto& b = m_bumpers[i];
        if (b.KamikazeExploded) continue;

        if (!b.IsHostile)
        {
            b.IsHostile = true;
            b.KamikazeLaunched = false;
            // Fast 1-by-1 stagger (0.36s apart) so all 6 dive & explode within ~2.6s!
            b.KamikazeTimer = 0.40f + static_cast<float>(i) * 0.34f;
            b.PrimaryColor = Color{255, 58, 88, 255};
            b.AccentColor = Color{255, 195, 78, 255};
            const float topX = -520.0f + static_cast<float>(i) * 208.0f;
            b.TargetPosition = Vector2f{topX, -305.0f};
        }

        b.KamikazeTimer -= dt;
        if (!b.KamikazeLaunched)
        {
            // Rise quickly to top formation, shudder intensely & spin faster as launch approaches!
            b.Position += (b.TargetPosition - b.Position) * std::min(1.0f, dt * 8.5f);
            b.KamikazeTarget = paddlePos;
            b.HitFlashTimer = 0.24f;
            if (b.KamikazeTimer < 0.45f)
            {
                b.RecoilOffset = Vector2f{std::sin(m_time * 68.0f + static_cast<float>(i)) * 5.0f,
                                          std::cos(m_time * 54.0f) * 4.0f};
                b.OrientationDeg += 260.0f * dt;
            }
            if (b.KamikazeTimer <= 0.0f)
            {
                b.RecoilOffset = Vector2f{0.0f, 0.0f};
                b.KamikazeLaunched = true;
                Vector2f dir = (paddlePos - b.Position).Normalized();
                if (dir.Y < 0.62f)
                {
                    dir.Y = 0.62f;
                    dir = dir.Normalized();
                }
                b.KamikazeVel = dir * 1020.0f;
                EmitShockwave(b.Position, 10.0f, 88.0f, 0.26f, Color{255, 65, 95, 250}, 4.0f);
            }
        }
        else
        {
            b.Position += b.KamikazeVel * dt;
            b.OrientationDeg += 420.0f * dt;

            // Bounce cleanly off left/right arena walls so kamikaze bumpers always reach the real floor!
            if (b.Position.X - b.Radius < -785.0f)
            {
                b.Position.X = -785.0f + b.Radius;
                b.KamikazeVel.X = std::abs(b.KamikazeVel.X);
            }
            else if (b.Position.X + b.Radius > 785.0f)
            {
                b.Position.X = 785.0f - b.Radius;
                b.KamikazeVel.X = -std::abs(b.KamikazeVel.X);
            }

            // Hit paddle -> explode & damage!
            if (paddleCanTakeHit)
            {
                const float closestX = std::clamp(b.Position.X, paddlePos.X - paddleHalfSize.X, paddlePos.X + paddleHalfSize.X);
                const float closestY = std::clamp(b.Position.Y, paddlePos.Y - paddleHalfSize.Y, paddlePos.Y + paddleHalfSize.Y);
                const float dx = b.Position.X - closestX;
                const float dy = b.Position.Y - closestY;
                if (dx * dx + dy * dy <= b.Radius * b.Radius)
                {
                    b.KamikazeExploded = true;
                    outResult.PaddleHitByMeteor = true;
                    outResult.MeteorPaddleDamage += 20.0f;
                    outResult.MeteorPaddleHitPos = b.Position;
                    EmitBurst(b.Position, Color{255, 75, 95, 255}, 28, 130.0f, 340.0f);
                    EmitShockwave(b.Position, 14.0f, 115.0f, 0.36f, Color{255, 85, 110, 250}, 4.5f);
                    continue;
                }
            }
            // Hit TRUE arena bottom floor (Y = 450)!
            if (b.Position.Y + b.Radius >= 445.0f)
            {
                b.KamikazeExploded = true;
                EmitBurst(Vector2f{b.Position.X, 445.0f}, Color{255, 95, 110, 255}, 26, 110.0f, 320.0f);
                EmitShockwave(Vector2f{b.Position.X, 445.0f}, 12.0f, 105.0f, 0.36f, Color{255, 85, 110, 245}, 4.2f);
            }
        }
    }
}

PowerUpType PlasmaBossArena::RollStrategicPowerUp(BossPhase phase, int activeBallCount, float paddleDurabilityRatio)
{
    struct Candidate
    {
        PowerUpType Type;
        int         Weight;
    };

    const bool canAddBalls = (m_config.MaxSimultaneousBalls <= 0) || (activeBallCount < m_config.MaxSimultaneousBalls);
    const bool lowBalls = (activeBallCount <= 1);
    const bool needsRepair = (paddleDurabilityRatio < 0.72f);
    const int phaseBoost = (phase == BossPhase::Phase3) ? 4 : ((phase == BossPhase::Phase2) ? 2 : 0);

    // Exact 5-item Plasma Boss power-up pool: MultiBall, ExpandPaddle, BottomBarrier, ExtraLife (Heart), BigBall!
    const int multiBallWeight = !canAddBalls ? 0 : (lowBalls ? 34 : ((activeBallCount < 3) ? 26 : 16));
    const std::array<Candidate, 5> pool = {{
        {PowerUpType::MultiBall,     multiBallWeight},
        {PowerUpType::ExpandPaddle,  18},
        {PowerUpType::BottomBarrier, 18},
        {PowerUpType::ExtraLife,     needsRepair ? 22 : 12},
        {PowerUpType::BigBall,       16 + phaseBoost}
    }};

    int totalWeight = 0;
    for (const auto& c : pool)
    {
        if (c.Weight > 0 && c.Type != m_lastDroppedPowerUp)
        {
            totalWeight += c.Weight;
        }
    }

    if (totalWeight <= 0)
    {
        return canAddBalls ? PowerUpType::MultiBall : PowerUpType::FireBall;
    }

    std::uniform_int_distribution<int> dist(0, totalWeight - 1);
    int roll = dist(m_rng);
    for (const auto& c : pool)
    {
        if (c.Weight <= 0 || c.Type == m_lastDroppedPowerUp) continue;
        if (roll < c.Weight)
        {
            m_lastDroppedPowerUp = c.Type;
            return c.Type;
        }
        roll -= c.Weight;
    }

    m_lastDroppedPowerUp = PowerUpType::FireBall;
    return PowerUpType::FireBall;
}

void PlasmaBossArena::UpdatePowerUpSpawner(float dt, BossPhase phase, int activeBallCount,
                                           float paddleDurabilityRatio, PlasmaArenaStepResult& outResult)
{
    m_powerUpTimer -= dt;
    if (m_powerUpTimer > 0.0f)
    {
        return;
    }

    // Generous cadence that speeds up slightly when player is down to 1 ball so the fight stays exciting & fair!
    const float phaseSpeedup = (phase == BossPhase::Phase3) ? 0.8f : ((phase == BossPhase::Phase2) ? 0.4f : 0.0f);
    const float lowBallBonus = (activeBallCount <= 1) ? 0.9f : 0.0f;
    const float minInt = std::max(3.2f, m_config.PowerUpMinInterval - phaseSpeedup - lowBallBonus);
    const float maxInt = std::max(minInt + 1.4f, m_config.PowerUpMaxInterval - phaseSpeedup - lowBallBonus);
    m_powerUpTimer = RandRange(m_rng, minInt, maxInt);

    const float spawnX = RandRange(m_rng, -520.0f, 520.0f);
    const Vector2f spawnPos{spawnX, -355.0f};
    const PowerUpType chosen = RollStrategicPowerUp(phase, activeBallCount, paddleDurabilityRatio);

    outResult.HasPowerUpSpawn = true;
    outResult.SpawnedPowerUpType = chosen;
    outResult.SpawnedPowerUpPosition = spawnPos;
    outResult.PlayPowerUpSpawnSfx = true;

    EmitShockwave(spawnPos, 8.0f, 68.0f, 0.42f, Color{120, 240, 255, 240}, 3.2f);
    EmitBurst(spawnPos, Color{235, 195, 255, 255}, 14, 55.0f, 155.0f);
}

size_t PlasmaBossArena::GetActiveMeteorCount() const noexcept
{
    return m_meteors.size();
}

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
