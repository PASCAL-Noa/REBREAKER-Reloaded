#pragma once
#include "Story/Boss/BossStateMachine.h"
#include "ECS/Components/PowerUpComponent.h"
#include "Math/Vector2.h"
#include "Data/Color.h"
#include "Data/Vertex.h"
#include <array>
#include <cstdint>
#include <random>
#include <vector>

class Renderer;
class ResourceManager;

struct PlasmaArenaConfig
{
    int   MaxSimultaneousBalls = 0; // 0 = no boss-specific ball limit
    float PlayfieldMinX = -800.0f;
    float PlayfieldMaxX = 800.0f;
    float PlayfieldMinY = -450.0f;
    float PlayfieldMaxY = 450.0f;
    float MinBallSpeed = 430.0f;
    float MaxBallSpeed = 840.0f;
    float PowerUpMinInterval = 4.6f;
    float PowerUpMaxInterval = 7.2f;
    float FormationShiftInterval = 11.5f;
};

struct SpaceBumper
{
    Vector2f Position{0.0f, 0.0f};
    Vector2f TargetPosition{0.0f, 0.0f};
    Vector2f RecoilOffset{0.0f, 0.0f};
    float    Radius = 32.0f;
    float    OrientationDeg = 0.0f;
    Vector2f DeflectBias{0.0f, 0.0f};
    float    BounceBoost = 1.12f;
    float    HitCooldown = 0.0f;
    float    HitFlashTimer = 0.0f;
    float    PulsePhase = 0.0f;
    float    HoverPhase = 0.0f;
    Color    PrimaryColor{80, 235, 255, 255};
    Color    AccentColor{225, 90, 255, 255};
    // Final Stand: Hostile Kamikaze Bumper state
    bool     IsHostile = false;
    bool     KamikazeLaunched = false;
    bool     KamikazeExploded = false;
    float    KamikazeTimer = 0.0f;
    Vector2f KamikazeVel{0.0f, 0.0f};
    Vector2f KamikazeTarget{0.0f, 300.0f};
};

struct SpaceRelayGate
{
    Vector2f Position{0.0f, 0.0f};
    Vector2f TargetPosition{0.0f, 0.0f};
    float    Radius = 34.0f;
    float    RechargeTimer = 0.0f;
    float    RechargeDuration = 2.2f;
    float    FlashTimer = 0.0f;
    float    RotationDeg = 0.0f;
    float    HoverPhase = 0.0f;
};

struct SpaceMeteor
{
    Vector2f Position{0.0f, -380.0f};
    Vector2f Velocity{0.0f, 250.0f};
    float    Radius = 22.0f;
    float    Damage = 20.0f;
    float    RotationDeg = 0.0f;
    float    SpinSpeed = 95.0f;
    float    TrailTimer = 0.0f;
    bool     Alive = true;
};

struct BallPhysicsProxy
{
    uint32_t Key = 0;
    Vector2f Position{0.0f, 0.0f};
    Vector2f Velocity{0.0f, 0.0f};
    float    Radius = 16.0f;
    bool     Modified = false;
};

struct PlasmaArenaStepResult
{
    bool        PlayBumperHitSfx = false;
    float       BumperHitPitch = 1.0f;
    bool        PlayRelayBoostSfx = false;
    bool        PlayMeteorShatterSfx = false;
    bool        PlayPowerUpSpawnSfx = false;
    bool        FormationShifted = false;

    bool        HasPowerUpSpawn = false;
    PowerUpType SpawnedPowerUpType = PowerUpType::MultiBall;
    Vector2f    SpawnedPowerUpPosition{0.0f, -350.0f};

    bool        HasBonusDrop = false;
    PowerUpType BonusDropType = PowerUpType::MultiBall;
    Vector2f    BonusDropPosition{0.0f, 0.0f};

    bool        PaddleHitByMeteor = false;
    float       MeteorPaddleDamage = 0.0f;
    Vector2f    MeteorPaddleHitPos{0.0f, 300.0f};

    int         BonusScore = 0;
    int         ShatteredMeteors = 0;
};

class PlasmaBossArena
{
public:
    PlasmaBossArena();

    void Initialize(const PlasmaArenaConfig& config = PlasmaArenaConfig{}, uint32_t seed = 1337u);
    void LoadAssets(ResourceManager& resources);
    void ResetCombatTransientState();

    void SetMaxSimultaneousBalls(int maxBalls) noexcept { m_config.MaxSimultaneousBalls = std::max(1, maxBalls); }
    [[nodiscard]] int GetMaxSimultaneousBalls() const noexcept { return m_config.MaxSimultaneousBalls; }
    [[nodiscard]] const PlasmaArenaConfig& GetConfig() const noexcept { return m_config; }

    // Dynamic arena formation shifts (triggered periodically or on Boss Phase Transitions)
    void TriggerFormationShift(int explicitFormation = -1);
    [[nodiscard]] int GetCurrentFormationIndex() const noexcept { return m_formationIndex; }

    // Per-frame environment & dynamic arena update (space flight parallax + moving bumpers/relays)
    void UpdateVisuals(float dt, const BossRuntime& bossRt);

    // Real physics & gameplay ticks (fully testable headlessly!)
    void SpawnMeteors(const std::vector<BossMeteorSpawn>& spawns);
    void SpawnFallingSpaceBricks(int count);
    void SpawnFallingSpaceBricksRadial(const Vector2f& origin, int count);
    void UpdateHostileBumpers(float dt, const Vector2f& paddlePos, const Vector2f& paddleHalfSize,
                              bool paddleCanTakeHit, PlasmaArenaStepResult& outResult);
    void ApplyBossGravityToBalls(float dt, const BossRuntime& bossRt, bool triggerExpel, float expelSpeed,
                                 std::vector<BallPhysicsProxy>& balls);
    void ResolveBallBumperCollisions(std::vector<BallPhysicsProxy>& balls, PlasmaArenaStepResult& outResult);
    void ResolveBallRelayGates(std::vector<BallPhysicsProxy>& balls, const Vector2f& bossPos, PlasmaArenaStepResult& outResult);
    void UpdateMeteorsAndCollisions(float dt, std::vector<BallPhysicsProxy>& balls,
                                    const Vector2f& paddlePos, const Vector2f& paddleHalfSize,
                                    bool paddleCanTakeHit, int activeBallCount, float paddleDurabilityRatio,
                                    BossPhase phase, PlasmaArenaStepResult& outResult);
    void UpdatePowerUpSpawner(float dt, BossPhase phase, int activeBallCount,
                              float paddleDurabilityRatio, PlasmaArenaStepResult& outResult);

    // Visual bursts & shockwave triggers
    void EmitBurst(const Vector2f& pos, const Color& tint, int count, float minSpeed = 75.0f, float maxSpeed = 240.0f);
    void EmitShockwave(const Vector2f& pos, float startRadius, float endRadius, float duration, const Color& tint, float thickness = 4.0f);

    // Rendering passes (deep space parallax behind gameplay, meteors & shockwaves on top)
    void RenderBackground(Renderer& render, const BossRuntime& bossRt, const Vector2f& camPos, const Vector2f& paddlePos);
    void RenderForeground(Renderer& render, const BossRuntime& bossRt);

    // Read-only queries for gameplay & unit testing
    [[nodiscard]] const std::vector<SpaceBumper>&    GetBumpers() const noexcept { return m_bumpers; }
    [[nodiscard]] const std::vector<SpaceRelayGate>& GetRelayGates() const noexcept { return m_relayGates; }
    [[nodiscard]] const std::vector<SpaceMeteor>&    GetMeteors() const noexcept { return m_meteors; }
    [[nodiscard]] size_t                             GetActiveMeteorCount() const noexcept;
    [[nodiscard]] float                              GetNextPowerUpTimer() const noexcept { return m_powerUpTimer; }
    [[nodiscard]] float                              GetParallaxTravelDistance() const noexcept { return m_travelDistance; }

private:
    struct SpaceStar
    {
        Vector2f Position{0.0f, 0.0f};
        float    Depth = 0.5f; // 0.2 = far, 1.0 = near warp streak
        float    Size = 2.0f;
        float    TwinklePhase = 0.0f;
        float    TwinkleSpeed = 2.0f;
        Color    Tint{220, 235, 255, 255};
    };

    struct NebulaCloud
    {
        Vector2f Position{0.0f, 0.0f};
        float    ScrollSpeed = 16.0f;
        float    Depth = 0.2f;
        float    Scale = 1.0f;
        float    Rotation = 0.0f;
        Color    Tint{155, 75, 255, 110};
    };

    struct CelestialProp
    {
        enum class Kind : uint8_t { Galaxy, RingedPlanet, PlasmaMoon, SpaceStation, Debris, WarpArch };
        Kind     PropKind = Kind::RingedPlanet;
        Vector2f Position{0.0f, 0.0f};
        float    Depth = 0.3f;
        float    ScrollSpeed = 24.0f;
        float    Scale = 0.8f;
        float    Rotation = 0.0f;
        float    SpinSpeed = 0.0f;
        Color    Tint{230, 225, 255, 210};
    };

    struct OrbitingBrick
    {
        Vector2f Position{0.0f, 0.0f};
        float    Depth = 0.45f;
        float    ScrollSpeed = 36.0f;
        float    Width = 64.0f;
        float    Height = 22.0f;
        float    RotationDeg = 0.0f;
        float    SpinSpeed = 16.0f;
        float    BobPhase = 0.0f;
        Color    FillColor{28, 24, 62, 135};
        Color    BorderColor{95, 225, 255, 165};
    };

    struct FallingSpaceBrick
    {
        Vector2f Position{0.0f, -460.0f};
        Vector2f Velocity{0.0f, 260.0f};
        float    Width = 68.0f;
        float    Height = 26.0f;
        float    CollisionRadius = 26.0f;
        float    RotationDeg = 0.0f;
        float    SpinSpeed = 95.0f;
        float    Damage = 14.0f;
        Color    FillColor{34, 26, 76, 232};
        Color    BorderColor{95, 235, 255, 248};
        bool     Alive = true;
    };

    struct SpaceDustParticle
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 40.0f};
        float    Size = 2.2f;
        float    Phase = 0.0f;
        Color    Tint{135, 215, 255, 165};
    };

    struct ArenaBurstParticle
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        float    Life = 0.0f;
        float    MaxLife = 0.5f;
        float    Size = 4.0f;
        Color    Tint{120, 235, 255, 255};
    };

    struct ShockwaveRing
    {
        Vector2f Position{0.0f, 0.0f};
        float    StartRadius = 20.0f;
        float    EndRadius = 180.0f;
        float    Timer = 0.0f;
        float    Duration = 0.5f;
        float    Thickness = 4.0f;
        Color    Tint{150, 230, 255, 235};
    };

    void ApplyFormationTargets(int formationIndex, bool snapImmediately);
    void ClampBallVelocity(Vector2f& vel) const noexcept;
    PowerUpType RollStrategicPowerUp(BossPhase phase, int activeBallCount, float paddleDurabilityRatio);

    PlasmaArenaConfig m_config{};
    std::mt19937      m_rng{1337u};
    float             m_time = 0.0f;
    float             m_travelDistance = 0.0f;
    float             m_flightSpeedMult = 1.0f;
    float             m_powerUpTimer = 3.2f;
    float             m_formationTimer = 11.5f;
    int               m_formationIndex = 0;
    float             m_formationTransitionFlash = 0.0f;
    PowerUpType       m_lastDroppedPowerUp = PowerUpType::ShrinkPaddle;

    // Pre-allocated fixed visual arrays (zero per-frame heap allocations!)
    std::array<SpaceStar, 120>          m_stars{};
    std::array<NebulaCloud, 7>          m_nebulae{};
    std::array<CelestialProp, 8>        m_celestials{};
    std::array<OrbitingBrick, 12>       m_orbitingBricks{};
    std::array<SpaceDustParticle, 56>   m_spaceDust{};
    std::array<ArenaBurstParticle, 180> m_burstParticles{};
    size_t                              m_nextBurstIndex = 0;
    std::array<ShockwaveRing, 18>       m_shockwaves{};
    size_t                              m_nextShockwaveIndex = 0;

    // Interactive arena elements & boss-controlled meteors / falling orbital bricks
    std::vector<SpaceBumper>       m_bumpers;
    std::vector<SpaceRelayGate>    m_relayGates;
    std::vector<SpaceMeteor>       m_meteors;
    std::vector<FallingSpaceBrick> m_fallingBricks;

    // Reusable vertex scratch buffer (zero per-frame allocations)
    std::vector<Vertex> m_vertexScratch;

    // Texture IDs loaded from Resources/sprite/boss/
    uint32_t m_bumperTexId = 0;
    uint32_t m_relayTexId = 0;
    uint32_t m_planetTexId = 0;
    uint32_t m_stationTexId = 0;
    uint32_t m_nebulaTexId = 0;
    uint32_t m_meteorTexId = 0;
    uint32_t m_galaxyTexId = 0;
    uint32_t m_moonTexId = 0;
    uint32_t m_debrisTexId = 0;
    uint32_t m_warpArchTexId = 0;

    // Multi-frame sprite animation sequences for living parallax landmarks
    std::array<uint32_t, 24> m_galaxyFrames{};
    std::array<uint32_t, 4>  m_moonFrames{};
    std::array<uint32_t, 4>  m_stationFrames{};
};
