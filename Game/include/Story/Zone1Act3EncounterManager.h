#pragma once
#include "Story/Boss/PlasmaBossArena.h"
#include "ECS/Components/PowerUpComponent.h"
#include "Math/Vector2.h"
#include "Data/Color.h"
#include <cstdint>
#include <random>
#include <vector>

class Renderer;
class ResourceManager;

enum class Act3MobKind : uint8_t
{
    PlasmaSkirmisher = 0, // Mobile mini-boss ship that patrols & fires plasma projectiles
    PlasmaDasher     = 1, // Spearhead interceptor that telegraphs & dashes toward the paddle
    TopWeakDeflector = 2  // Armored deflector: bounces ball VERY hard on bottom/sides, defeated ONLY from above
};

struct Act3OrbitalBrick
{
    Vector2f Position{0.0f, -490.0f};
    Vector2f Velocity{0.0f, 165.0f};
    float    HalfW = 46.0f;
    float    HalfH = 17.0f;
    float    RotationDeg = 0.0f;
    float    SpinSpeed = 95.0f;
    bool     Alive = true;
};

struct Act3Mob
{
    Act3MobKind Kind = Act3MobKind::PlasmaSkirmisher;
    Vector2f    Position{0.0f, -120.0f};
    Vector2f    HomePosition{0.0f, -120.0f};
    Vector2f    Velocity{0.0f, 0.0f};
    Vector2f    DashTarget{0.0f, 320.0f};
    float       HalfW = 48.0f;
    float       HalfH = 34.0f;
    float       PatrolAmpX = 160.0f;
    float       PatrolSpeed = 1.4f;
    float       Phase = 0.0f;

    int         HitPoints = 2;
    int         MaxHitPoints = 2;
    float       HitFlashTimer = 0.0f;
    float       ShieldFlashTimer = 0.0f;
    float       HitCooldown = 0.0f;

    // Attack / Dash state machine
    // Skirmisher: 0 = patrol, 1 = charging shot
    // Dasher:     0 = patrol, 1 = telegraphing lock-on, 2 = dashing, 3 = returning/respawn
    int         ActionState = 0;
    float       ActionTimer = 2.5f;
    float       AttackCooldown = 2.8f;
    float       AttackSpeed = 340.0f;
    float       AttackDamage = 22.0f;
    float       BounceBoost = 1.48f;
    bool        Alive = true;
};

struct Act3PlasmaProjectile
{
    Vector2f Position{0.0f, 0.0f};
    Vector2f Velocity{0.0f, 340.0f};
    float    Radius = 11.0f;
    float    Damage = 22.0f;
    bool     Alive = true;
};

struct Act3ShockwaveRing
{
    Vector2f Position{0.0f, 0.0f};
    float    Radius = 24.0f;
    float    MaxRadius = 130.0f;
    float    Timer = 0.0f;
    float    Duration = 0.28f;
    Color    Tint{85, 235, 255, 255};
};

struct Act3ParticleBurst
{
    Vector2f Position{0.0f, 0.0f};
    Color    Tint{225, 95, 255, 255};
    int      Count = 12;
};

struct Act3PowerUpDrop
{
    Vector2f    Position{0.0f, 0.0f};
    PowerUpType Type = PowerUpType::MultiBall;
};

struct Act3SfxTrigger
{
    uint32_t SfxId = 0;
    float    Volume = 75.0f;
    float    Pitch = 1.0f;
};

struct Act3StepResult
{
    int                            BonusScore = 0;
    float                          PaddleDamage = 0.0f;
    Vector2f                       PaddleHitPos{0.0f, 330.0f};
    float                          ScreenShakeIntensity = 0.0f;
    std::vector<Act3ParticleBurst> Particles;
    std::vector<Act3PowerUpDrop>   PowerUpDrops;
    std::vector<Act3SfxTrigger>    SfxTriggers;
};

class Zone1Act3EncounterManager
{
public:
    Zone1Act3EncounterManager();

    void LoadAssets(ResourceManager& resources);
    void Reset(int stageInChapter, bool active);
    void ResetTransientOnLifeLost();
    void ClearAll();

    void SpawnWaveEntities(int stageInChapter, int waveIndex);
    void SpawnCustomMob(Act3MobKind kind, const Vector2f& homePos, float ampX, float speed, float phase,
                        int hp, float attackCooldown, float attackSpeed, float damage, float bounceBoost);
    // Called when a Patrol Drone is destroyed: emits distress wave + spawns zone-filtered reinforcement mob!
    uint32_t TriggerDroneReinforcement(const Vector2f& pos, int spawnMode, int spawnZone, int specificMob);
    void ConfigureOrbitalWaves(bool enabled, float intervalSec, int countPerWave);
    void TriggerOrbitalBrickWave(int count);

    [[nodiscard]] bool IsActive() const noexcept { return m_active; }
    [[nodiscard]] bool AreOrbitalWavesEnabled() const noexcept { return m_orbitalWavesEnabled; }
    [[nodiscard]] const std::vector<Act3Mob>& GetMobs() const noexcept { return m_mobs; }
    [[nodiscard]] const std::vector<Act3ShockwaveRing>& GetShockwaves() const noexcept { return m_shockwaves; }

    Act3StepResult Step(float dt, bool allowCombat,
                        const Vector2f& paddlePos, const Vector2f& paddleHalfSize,
                        std::vector<BallPhysicsProxy>& balls);

    // Power-up & Ultimate vulnerability hooks (Lasers, Storm Lightning, Plasma Orbs, FireBall, Bomb blasts)
    Act3StepResult ApplyAreaDamage(const Vector2f& center, float radius, int damage, bool respectCooldown = false);
    Act3StepResult ApplySegmentDamage(const std::vector<Vector2f>& nodes, float radius, int damage);
    Act3StepResult CheckLaserHits(const std::vector<std::pair<uint32_t, Vector2f>>& lasers, std::vector<uint32_t>& outConsumedLasers);

    void Render(Renderer& render) const;
    void RenderLights(Renderer& render) const;

private:
    PowerUpType RollRandomPowerUp();

    bool  m_active = false;
    bool  m_orbitalWavesEnabled = true;
    int   m_stageInChapter = 7;
    int   m_orbitalWaveCount = 5;
    float m_time = 0.0f;
    float m_orbitalWaveTimer = 6.5f;
    float m_orbitalWaveInterval = 10.0f;
    float m_orbitalAlertTimer = 0.0f;

    std::mt19937 m_rng;

    std::vector<Act3OrbitalBrick>     m_orbitalBricks;
    std::vector<Act3Mob>              m_mobs;
    std::vector<Act3PlasmaProjectile> m_projectiles;
    std::vector<Act3ShockwaveRing>    m_shockwaves;

    // Bespoke Act III Gameplay Sprites
    uint32_t m_skirmisherTexId = 0;
    uint32_t m_dasherTexId = 0;
    uint32_t m_deflectorTexId = 0;
    uint32_t m_orbitalBrickTexId = 0;

    // Bespoke Act III SFX
    uint32_t m_orbitalWaveSfxId = 0;
    uint32_t m_skirmisherFireSfxId = 0;
    uint32_t m_dasherChargeSfxId = 0;
    uint32_t m_dasherLaunchSfxId = 0;
    uint32_t m_deflectorBounceSfxId = 0;
    uint32_t m_mobDestroySfxId = 0;
    uint32_t m_droneReinforceSfxId = 0;
};
