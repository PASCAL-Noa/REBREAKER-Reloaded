#pragma once
#include "Math/Vector2.h"
#include "Data/Color.h"
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>

enum class BossArchetype : uint8_t
{
    PlasmaCore = 0,     // Chapter 1: PLASMA BOSS (3-Phase Plasma Split & Survival Overload)
    SentinelWarden = 0, // Compatibility alias for Chapter 1 Boss
    PyroCore = 1,       // Chapter 2: PYRO-CORE V2 (Thermal Crusher)
    OmegaArchitect = 2  // Chapter 3: OMEGA-01 (Nexus Architect)
};

enum class BossPhase : uint8_t
{
    Intro = 0,
    Phase1 = 1,
    Phase2 = 2,
    Phase3 = 3,      // Enrage
    Defeated = 4
};

enum class BossAttackType : uint8_t
{
    None = 0,
    BulletHellVolley = 1,
    LaserBeamSweep = 2,
    BrickShieldDeploy = 3,
    HazardSurge = 4
};

struct BossWeakPoint
{
    Vector2f RelativeOffset{0.0f, 25.0f}; // Offset from boss center
    float    Radius = 30.0f;
    bool     IsExposed = true;
    float    DamageMultiplier = 2.5f;
    float    PulseTimer = 0.0f;
};

struct BossLaserBeam
{
    float StartX = 0.0f;
    float Width = 26.0f;
    float ChargeTimer = 0.0f;
    float ChargeDuration = 1.0f;
    float FireTimer = 0.0f;
    float FireDuration = 1.2f;
    bool  IsFiring = false;
    bool  IsCharging = false;
    float DamagePerSecond = 45.0f;
    Color BeamColor{255, 70, 70, 225};
};

struct BossComponent
{
    BossArchetype Archetype = BossArchetype::OmegaArchitect;
    std::string   Name = "OMEGA-01";
    std::string   Title = "NEXUS ARCHITECT";
    Color         PrimaryColor{230, 50, 75, 255};
    Color         AccentColor{255, 200, 60, 255};

    float         MaxHealth = 360.0f;
    float         CurrentHealth = 360.0f;
    BossPhase     Phase = BossPhase::Phase1;
    BossWeakPoint WeakPoint;

    // Movement
    Vector2f BasePosition{0.0f, -230.0f};
    Vector2f CurrentPosition{0.0f, -230.0f};
    float    SwayTimer = 0.0f;
    float    SwayAmplitude = 180.0f;
    float    SwayFrequency = 0.8f;

    // Attacks & Telegraphs
    BossAttackType CurrentAttack = BossAttackType::None;
    float          AttackCooldownTimer = 1.5f;
    float          AttackInterval = 2.8f;
    float          AttackTelegraphTimer = 0.0f;
    float          AttackTelegraphDuration = 0.55f;
    bool           AttackPendingFire = false;
    float          VolleyTimer = 0.0f;
    int            AttackPatternStep = 0;

    // Laser attack tracking
    std::vector<BossLaserBeam> LaserBeams;

    // Brick Shields & Phase Feedback
    bool        ShieldDeployed = false;
    bool        ShieldBarrierActive = false;
    int         ActiveShieldBricks = 0;
    bool        PhaseTransitionPending = false;
    float       PhaseBannerTimer = 0.0f;
    std::string PhaseBannerText;

    // Hit feedback & Defeat
    float DamageFlashTimer = 0.0f;
    float FlinchOffset = 0.0f;
    float DefeatTimer = 0.0f;
    float DefeatDuration = 3.5f;
    bool  DefeatCinematicComplete = false;

    [[nodiscard]] float GetHealthRatio() const noexcept
    {
        return MaxHealth > 0.0f ? std::clamp(CurrentHealth / MaxHealth, 0.0f, 1.0f) : 0.0f;
    }

    [[nodiscard]] bool IsDefeated() const noexcept
    {
        return Phase == BossPhase::Defeated || CurrentHealth <= 0.0f;
    }

    // Weak point hits deal critical damage; armored hull hits deal reduced damage.
    // While ShieldBarrierActive is true (shield bricks still alive), weak point bonus is damped.
    bool TakeDamage(float amount, bool isWeakPointHit)
    {
        if (IsDefeated()) return false;

        const float wpMultiplier = ShieldBarrierActive ? 1.15f : WeakPoint.DamageMultiplier;
        const float finalDamage = isWeakPointHit ? (amount * wpMultiplier) : (amount * 0.35f);
        CurrentHealth = std::max(0.0f, CurrentHealth - finalDamage);
        DamageFlashTimer = 0.18f;

        // Phase transitions based on HP thresholds
        const float ratio = GetHealthRatio();
        if (CurrentHealth <= 0.0f)
        {
            Phase = BossPhase::Defeated;
            DefeatTimer = 0.0f;
        }
        else if (ratio <= 0.33f && Phase != BossPhase::Phase3)
        {
            Phase = BossPhase::Phase3;
            AttackInterval = 1.6f;
            SwayFrequency = 1.4f;
            SwayAmplitude = 240.0f;
            PhaseTransitionPending = true;
            PhaseBannerTimer = 2.2f;
            PhaseBannerText = "PHASE 3 - OVERDRIVE";
        }
        else if (ratio <= 0.66f && Phase != BossPhase::Phase2 && Phase != BossPhase::Phase3)
        {
            Phase = BossPhase::Phase2;
            AttackInterval = 2.2f;
            SwayFrequency = 1.1f;
            PhaseTransitionPending = true;
            PhaseBannerTimer = 2.0f;
            PhaseBannerText = "PHASE 2 - ESCALATION";
        }
        return true;
    }
};
