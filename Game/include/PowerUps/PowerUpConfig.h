#pragma once
#include "ECS/Components/PowerUpComponent.h"
#include <string>
#include <vector>
#include <array>
#include <algorithm>

struct PowerUpStatInfo
{
    std::string Name;
    int         Level = 1;
    int         MaxLevel = 5;
    int         UpgradeCost = 100;
    std::string CurrentValue;
    std::string NextValue;
};

// Configuration for MultiBall
struct MultiBallConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   ExtraBallsLevel = 1;      // Stat 0: +2, +3, +4, +5, +6
    int   MaxCapLevel = 1;          // Stat 1: 12, 13, 14, 15, 20
    int   BaseExtraBalls = 2;       // Extra balls spawned per split
    int   MaxTotalBalls = 12;       // Cap on active balls
    float SplitAngleDeg = 30.0f;    // Ejection angle offset

    int GetBallsToSpawn() const {
        static constexpr std::array<int, 5> kVals = {2, 3, 4, 5, 6};
        return kVals[static_cast<size_t>(std::clamp(ExtraBallsLevel, 1, 5) - 1)];
    }
    int GetEffectiveMaxCap() const {
        static constexpr std::array<int, 5> kVals = {12, 13, 14, 15, 20};
        return kVals[static_cast<size_t>(std::clamp(MaxCapLevel, 1, 5) - 1)];
    }
    int GetUpgradeCost() const { return 100 * Level; }
};

// Configuration for Expand Paddle
struct ExpandPaddleConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   DurationLevel = 1;        // Stat 0: 10s, 12s, 15s, 17s, 20s
    int   SizeLevel = 1;            // Stat 1: +20%, +40%, +60%, +80%, +100%
    int   DropLevel = 1;            // Stat 2: 10%(1), 20%(1), 30%(2), 40%(2), 50%(3)
    float BaseDuration = 10.0f;
    float DurationPerLevel = 2.0f;
    float BaseScale = 1.20f;
    float ScaleStepPerLevel = 0.20f;
    float BaseDropChance = 0.10f;
    float DropChanceStepPerLevel = 0.10f;

    float GetEffectiveDuration() const {
        static constexpr std::array<float, 5> kVals = {10.0f, 12.0f, 15.0f, 17.0f, 20.0f};
        return kVals[static_cast<size_t>(std::clamp(DurationLevel, 1, 5) - 1)];
    }
    float GetEffectiveScale() const {
        static constexpr std::array<float, 5> kVals = {1.20f, 1.40f, 1.60f, 1.80f, 2.00f};
        return kVals[static_cast<size_t>(std::clamp(SizeLevel, 1, 5) - 1)];
    }
    float GetEffectiveDropChance() const {
        static constexpr std::array<float, 5> kVals = {0.10f, 0.20f, 0.30f, 0.40f, 0.50f};
        return kVals[static_cast<size_t>(std::clamp(DropLevel, 1, 5) - 1)];
    }
    int GetEffectiveDropCount() const {
        static constexpr std::array<int, 5> kVals = {1, 1, 2, 2, 3};
        return kVals[static_cast<size_t>(std::clamp(DropLevel, 1, 5) - 1)];
    }
    int GetUpgradeCost() const { return 100 * Level; }
};

// Configuration for Shrink Paddle
struct ShrinkPaddleConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   DurationLevel = 1;        // Stat 0: 10s, 12s, 15s, 17s, 20s
    int   DropLevel = 1;            // Stat 1: 10%(1), 20%(1), 30%(2), 40%(2), 50%(3)
    int   SpeedLevel = 1;           // Stat 2: +20%, +40%, +60%, +80%, +100%
    float BaseDuration = 10.0f;
    float DurationPerLevel = 2.0f;
    float BaseScale = 0.65f;
    float BaseSpeedBonusPercent = 0.20f;
    float SpeedBonusStepPerLevel = 0.20f;
    float BaseDropChance = 0.10f;
    float DropChanceStepPerLevel = 0.10f;

    float GetEffectiveDuration() const {
        static constexpr std::array<float, 5> kVals = {10.0f, 12.0f, 15.0f, 17.0f, 20.0f};
        return kVals[static_cast<size_t>(std::clamp(DurationLevel, 1, 5) - 1)];
    }
    float GetEffectiveScale() const { return BaseScale; }
    float GetEffectivePaddleSpeedBonusPercent() const {
        static constexpr std::array<float, 5> kVals = {20.0f, 40.0f, 60.0f, 80.0f, 100.0f};
        return kVals[static_cast<size_t>(std::clamp(SpeedLevel, 1, 5) - 1)];
    }
    float GetEffectivePaddleSpeed() const {
        constexpr float kBasePaddleSpeed = 700.0f;
        return kBasePaddleSpeed * (1.0f + GetEffectivePaddleSpeedBonusPercent() / 100.0f);
    }
    float GetEffectiveDropChance() const {
        static constexpr std::array<float, 5> kVals = {0.10f, 0.20f, 0.30f, 0.40f, 0.50f};
        return kVals[static_cast<size_t>(std::clamp(DropLevel, 1, 5) - 1)];
    }
    int GetEffectiveDropCount() const {
        static constexpr std::array<int, 5> kVals = {1, 1, 2, 2, 3};
        return kVals[static_cast<size_t>(std::clamp(DropLevel, 1, 5) - 1)];
    }
    int GetUpgradeCost() const { return 100 * Level; }
};

using PaddleSizeConfig = ExpandPaddleConfig;

// Configuration for Storm / Thunderstorm
struct StormConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   StrikesLevel = 1;         // Stat 0: 1, 2, 3, 4, 5 strikes
    int   DamageLevel = 1;          // Stat 1: 2, 3, 4, 5, 6 damage
    int   PassiveLevel = 1;         // Stat 2: Overcharge proc 15..27% & duration 5..15s
    float StrikeRadius = 55.0f;
    float ProjectileSpeed = 800.0f;

    int GetEffectiveStrikes() const {
        static constexpr std::array<int, 5> kVals = {1, 2, 3, 4, 5};
        return kVals[static_cast<size_t>(std::clamp(StrikesLevel, 1, 5) - 1)];
    }
    int GetEffectiveDamage() const {
        static constexpr std::array<int, 5> kVals = {2, 3, 4, 5, 6};
        return kVals[static_cast<size_t>(std::clamp(DamageLevel, 1, 5) - 1)];
    }
    float GetEffectiveProcChance() const {
        static constexpr std::array<float, 5> kVals = {0.15f, 0.18f, 0.21f, 0.24f, 0.27f};
        return kVals[static_cast<size_t>(std::clamp(PassiveLevel, 1, 5) - 1)];
    }
    float GetEffectivePassiveDuration() const {
        static constexpr std::array<float, 5> kVals = {5.0f, 7.0f, 10.0f, 12.0f, 15.0f};
        return kVals[static_cast<size_t>(std::clamp(PassiveLevel, 1, 5) - 1)];
    }
    bool IsTempest() const { return false; }
    float GetTempestDuration() const { return GetEffectivePassiveDuration(); }
    float GetEffectiveCooldown() const { return 0.45f; }
    int GetUpgradeCost() const { return 150 * Level; }
    float GetEffectiveDuration() const { return GetEffectivePassiveDuration(); }
};

using LaserConfig = StormConfig;

// Configuration for Tempo Ball
struct TempoBallConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   DurationLevel = 1;        // Stat 0: 10s, 11s, 13s, 14s, 16s
    int   BallSpeedLevel = 1;       // Stat 1: +60%, +80%, +100%, +120%, +140%
    int   PaddleSpeedLevel = 1;     // Stat 2: +10%, +20%, +30%, +40%, +50%
    float BaseDuration = 10.0f;
    float DurationPerLevel = 1.0f;
    float BaseSpeedMultiplier = 0.60f;
    float SpeedMultiplierPerLevel = 0.20f;
    float FastSpeed = 960.0f;
    float SpeedBonusPerLevel = 120.0f;
    float PaddleSpeedBonusPerLevel = 0.10f;
    float SlowSpeed = 280.0f;
    float SlowZoneTopY = 60.0f;
    float SlowZoneBottomY = 280.0f;

    float GetEffectiveDuration() const {
        static constexpr std::array<float, 5> kVals = {10.0f, 11.0f, 13.0f, 14.0f, 16.0f};
        return kVals[static_cast<size_t>(std::clamp(DurationLevel, 1, 5) - 1)];
    }
    float GetEffectiveBonusPercent() const {
        static constexpr std::array<float, 5> kVals = {60.0f, 80.0f, 100.0f, 120.0f, 140.0f};
        return kVals[static_cast<size_t>(std::clamp(BallSpeedLevel, 1, 5) - 1)];
    }
    float GetEffectiveFastSpeed() const {
        constexpr float kBaseSpeed = 600.0f;
        return kBaseSpeed * (1.0f + GetEffectiveBonusPercent() / 100.0f);
    }
    float GetEffectivePaddleSpeedBonusPercent() const {
        static constexpr std::array<float, 5> kVals = {10.0f, 20.0f, 30.0f, 40.0f, 50.0f};
        return kVals[static_cast<size_t>(std::clamp(PaddleSpeedLevel, 1, 5) - 1)];
    }
    float GetEffectivePaddleSpeed() const {
        constexpr float kBasePaddleSpeed = 700.0f;
        return kBasePaddleSpeed * (1.0f + GetEffectivePaddleSpeedBonusPercent() / 100.0f);
    }
    int GetUpgradeCost() const { return 120 * Level; }
};

// Configuration for Extra Life
struct ExtraLifeConfig
{
    int Level = 1;
    int MaxLevel = 5;
    int CapLevel = 1;               // Stat 0: 4, 5, 6, 7, 8, 9 (max 6)
    int LivesGrantedLevel = 1;      // Stat 1: +1, +2, +3, +4, +6 (max 5)
    int LivesGranted = 1;
    int MaxLivesCap = 9;

    int GetEffectiveCap() const {
        static constexpr std::array<int, 6> kVals = {4, 5, 6, 7, 8, 9};
        return kVals[static_cast<size_t>(std::clamp(CapLevel, 1, 6) - 1)];
    }
    int GetEffectiveLivesGranted() const {
        static constexpr std::array<int, 5> kVals = {1, 2, 3, 4, 6};
        return kVals[static_cast<size_t>(std::clamp(LivesGrantedLevel, 1, 5) - 1)];
    }
    int ComputeNextLives(int currentLives) const {
        int cap = GetEffectiveCap();
        if (currentLives >= cap) return currentLives;
        return std::min(currentLives + GetEffectiveLivesGranted(), cap);
    }
    int GetUpgradeCost() const { return 200 * Level; }
};

// Configuration for Big Ball
struct BigBallConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   RadiusLevel = 1;          // Stat 0: +100%, +125%, +150%, +175%, +200% (max 5)
    int   DurationLevel = 1;        // Stat 1: 10s, 12s, 15s, 17s, 19s, 24s (max 6)
    float BaseDuration = 10.0f;
    float DurationPerLevel = 2.0f;
    float BaseScale = 2.0f;
    float ScaleBonusPerLevel = 0.25f;
    bool  PiercesBricks = true;
    bool  OneHitKill = true;

    float GetEffectiveDuration() const {
        static constexpr std::array<float, 6> kVals = {10.0f, 12.0f, 15.0f, 17.0f, 19.0f, 24.0f};
        return kVals[static_cast<size_t>(std::clamp(DurationLevel, 1, 6) - 1)];
    }
    float GetEffectiveScale() const {
        static constexpr std::array<float, 5> kVals = {2.00f, 2.25f, 2.50f, 2.75f, 3.00f};
        return kVals[static_cast<size_t>(std::clamp(RadiusLevel, 1, 5) - 1)];
    }
    int GetUpgradeCost() const { return 150 * Level; }
};

// Configuration for Fire Ball
struct FireBallConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   AoELevel = 1;             // Stat 0: 110, 135, 160, 185, 210 px
    int   DamageLevel = 1;          // Stat 1: 2, 3, 4, 5, 6 explosion damage
    int   DurationLevel = 1;        // Stat 2: 6s, 8s, 12s, 14s, 20s
    float BaseScale = 1.3f;
    float ScaleBonusPerLevel = 0.15f;
    float BaseAoERadius = 110.0f;
    float AoERadiusPerLevel = 25.0f;
    float FuseDuration = 1.0f;

    float GetEffectiveScale() const {
        return BaseScale + static_cast<float>(std::clamp(AoELevel, 1, 5) - 1) * ScaleBonusPerLevel;
    }
    float GetEffectiveAoERadius() const {
        static constexpr std::array<float, 5> kVals = {110.0f, 135.0f, 160.0f, 185.0f, 210.0f};
        return kVals[static_cast<size_t>(std::clamp(AoELevel, 1, 5) - 1)];
    }
    int GetEffectiveExplosionDamage() const {
        static constexpr std::array<int, 5> kVals = {2, 3, 4, 5, 6};
        return kVals[static_cast<size_t>(std::clamp(DamageLevel, 1, 5) - 1)];
    }
    float GetEffectiveDuration() const {
        static constexpr std::array<float, 5> kVals = {6.0f, 8.0f, 12.0f, 14.0f, 20.0f};
        return kVals[static_cast<size_t>(std::clamp(DurationLevel, 1, 5) - 1)];
    }
    int GetUpgradeCost() const { return 160 * Level; }
};

// Configuration for Sticky / Catch Paddle
struct StickyPaddleConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   DurationLevel = 1;        // Stat 0: 12s, 14s, 16s, 18s, 20s
    int   BoostLevel = 1;           // Stat 1: +25%, +40%, +55%, +70%, +85%
    int   PerforationLevel = 1;     // Stat 2: pierces bricks with remaining HP <= 1, 2, 3, 4, 5
    float BaseDuration = 12.0f;
    float DurationPerLevel = 2.0f;
    float AutoLaunchDelay = 3.0f;
    float BaseBoostPercent = 25.0f;
    float BoostPercentPerLevel = 15.0f;

    float GetEffectiveDuration() const {
        static constexpr std::array<float, 5> kVals = {12.0f, 14.0f, 16.0f, 18.0f, 20.0f};
        return kVals[static_cast<size_t>(std::clamp(DurationLevel, 1, 5) - 1)];
    }
    float GetEffectiveBoostPercent() const {
        static constexpr std::array<float, 5> kVals = {25.0f, 40.0f, 55.0f, 70.0f, 85.0f};
        return kVals[static_cast<size_t>(std::clamp(BoostLevel, 1, 5) - 1)];
    }
    float GetEffectiveBoostMultiplier() const {
        return 1.0f + (GetEffectiveBoostPercent() / 100.0f);
    }
    int GetEffectivePerforationHpThreshold() const {
        return std::clamp(PerforationLevel, 1, 5);
    }
    int GetUpgradeCost() const { return 140 * Level; }
};

// Configuration for Bottom Barrier / Safety Forcefield
struct BottomBarrierConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   DurationLevel = 1;        // Stat 0: 15s, 20s, 25s, 30s, Infinite (-1.0f)
    int   ChargesLevel = 1;         // Stat 1: 1, 2, 3, 4, 5
    float BaseDuration = 15.0f;
    float DurationPerLevel = 5.0f;
    int   BaseCharges = 1;
    int   ChargesPerLevel = 1;

    bool IsInfiniteDuration() const { return DurationLevel >= 5; }
    float GetEffectiveDuration() const {
        static constexpr std::array<float, 5> kVals = {15.0f, 20.0f, 25.0f, 30.0f, 99999.0f};
        return kVals[static_cast<size_t>(std::clamp(DurationLevel, 1, 5) - 1)];
    }
    int GetEffectiveCharges() const {
        return std::clamp(ChargesLevel, 1, 5);
    }
    int GetUpgradeCost() const { return 150 * Level; }
};

// Configuration for Magnet Paddle
struct MagnetConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   DurationLevel = 1;        // Stat 0: 10s, 12s, 15s, 17s, 20s
    int   ItemPullLevel = 1;        // Stat 1: item pull strength
    int   BallPullLevel = 1;        // Stat 2: ball pull strength (max level reliably returns balls)
    float BaseDuration = 10.0f;
    float DurationPerLevel = 2.5f;
    float MagnetRadius = 850.0f;
    float BasePullSpeed = 380.0f;
    float PullSpeedPerLevel = 70.0f;
    float BaseBallPullForce = 240.0f;
    float BallPullForcePerLevel = 80.0f;

    float GetEffectiveDuration() const {
        static constexpr std::array<float, 5> kVals = {10.0f, 12.0f, 15.0f, 17.0f, 20.0f};
        return kVals[static_cast<size_t>(std::clamp(DurationLevel, 1, 5) - 1)];
    }
    float GetEffectivePullSpeed() const {
        static constexpr std::array<float, 5> kVals = {380.0f, 480.0f, 580.0f, 700.0f, 840.0f};
        return kVals[static_cast<size_t>(std::clamp(ItemPullLevel, 1, 5) - 1)];
    }
    float GetEffectiveBallPullForce() const {
        static constexpr std::array<float, 5> kVals = {240.0f, 360.0f, 500.0f, 680.0f, 920.0f};
        return kVals[static_cast<size_t>(std::clamp(BallPullLevel, 1, 5) - 1)];
    }
    int GetUpgradeCost() const { return 130 * Level; }
};

// Configuration for Ghost / Phase Ball
struct GhostBallConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   BallDurationLevel = 1;    // Stat 0: 5s, 6s, 7s, 8s, 10s
    int   PaddleDurationLevel = 1;  // Stat 1: 5s, 6s, 7s, 8s, 10s
    int   PerforationLevel = 1;     // Stat 2: 2, 3, 5, 6, 7, 9 (max 6)
    float BaseDuration = 5.0f;
    float DurationPerLevel = 1.0f;
    float Alpha = 120.0f;

    float GetEffectiveDuration() const {
        static constexpr std::array<float, 5> kVals = {5.0f, 6.0f, 7.0f, 8.0f, 10.0f};
        return kVals[static_cast<size_t>(std::clamp(BallDurationLevel, 1, 5) - 1)];
    }
    float GetEffectivePaddleDuration() const {
        static constexpr std::array<float, 5> kVals = {5.0f, 6.0f, 7.0f, 8.0f, 10.0f};
        return kVals[static_cast<size_t>(std::clamp(PaddleDurationLevel, 1, 5) - 1)];
    }
    int GetEffectivePerforationCount() const {
        static constexpr std::array<int, 6> kVals = {2, 3, 5, 6, 7, 9};
        return kVals[static_cast<size_t>(std::clamp(PerforationLevel, 1, 6) - 1)];
    }
    int GetEffectiveDamage() const {
        int dmg = 1;
        if (PerforationLevel >= 3) dmg++;
        if (PerforationLevel >= 5) dmg++;
        return dmg;
    }
    int GetUpgradeCost() const { return 160 * Level; }
};

// Configuration for Item Brick Regeneration
struct ItemBrickRegenConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   CooldownLevel = 1;        // Stat 0: 30s, 26s, 23s, 19s, 15s
    float BaseCooldown = 30.0f;
    float CooldownReductionPerLevel = 3.5f;

    float GetEffectiveCooldown() const {
        static constexpr std::array<float, 5> kVals = {30.0f, 26.0f, 23.0f, 19.0f, 15.0f};
        return kVals[static_cast<size_t>(std::clamp(CooldownLevel, 1, 5) - 1)];
    }
    int GetUpgradeCost() const { return 120 * Level; }
};

// Configuration for Paddle Shield (PowerUpType::ShieldBarrier)
struct PaddleShieldConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   DurationLevel = 1;        // Stat 0: 10s, 12s, 15s, 17s, 20s

    float GetEffectiveDuration() const {
        static constexpr std::array<float, 5> kVals = {10.0f, 12.0f, 15.0f, 17.0f, 20.0f};
        return kVals[static_cast<size_t>(std::clamp(DurationLevel, 1, 5) - 1)];
    }
    int GetUpgradeCost() const { return 130 * Level; }
};

// Configuration for Paddle Repair Kit (PowerUpType::RepairKit)
struct RepairKitConfig
{
    int   Level = 1;
    int   MaxLevel = 5;
    int   HealLevel = 1;            // Stat 0: +30, +40, +55, +70, +100 hull HP
    int   BonusShieldLevel = 1;     // Stat 1: +0, +10, +20, +30, +45 bonus shield

    float GetEffectiveRepairAmount() const {
        static constexpr std::array<float, 5> kVals = {30.0f, 40.0f, 55.0f, 70.0f, 100.0f};
        return kVals[static_cast<size_t>(std::clamp(HealLevel, 1, 5) - 1)];
    }
    float GetEffectiveBonusShield() const {
        static constexpr std::array<float, 5> kVals = {0.0f, 10.0f, 20.0f, 30.0f, 45.0f};
        return kVals[static_cast<size_t>(std::clamp(BonusShieldLevel, 1, 5) - 1)];
    }
    int GetUpgradeCost() const { return 125 * Level; }
};

class PowerUpManager
{
public:
    static PowerUpManager& Get();

    // Config accessors
    MultiBallConfig&      MultiBall()    { return m_multiBall; }
    ExpandPaddleConfig&   Expand()       { return m_expand; }
    ShrinkPaddleConfig&   Shrink()       { return m_shrink; }
    StormConfig&          Storm()        { return m_storm; }
    StormConfig&          Laser()        { return m_storm; }
    TempoBallConfig&      Tempo()        { return m_tempo; }
    ExtraLifeConfig&      Life()         { return m_life; }
    BigBallConfig&        Big()          { return m_big; }
    FireBallConfig&       FireBall()     { return m_fireBall; }
    StickyPaddleConfig&   Sticky()       { return m_sticky; }
    BottomBarrierConfig&  Barrier()      { return m_barrier; }
    MagnetConfig&         Magnet()       { return m_magnet; }
    GhostBallConfig&      Ghost()        { return m_ghost; }
    ItemBrickRegenConfig& ItemRegen()    { return m_itemRegen; }
    PaddleShieldConfig&   PaddleShield() { return m_paddleShield; }
    RepairKitConfig&      RepairKit()    { return m_repairKit; }

    const MultiBallConfig&      MultiBall()    const { return m_multiBall; }
    const ExpandPaddleConfig&   Expand()       const { return m_expand; }
    const ShrinkPaddleConfig&   Shrink()       const { return m_shrink; }
    const StormConfig&          Storm()        const { return m_storm; }
    const StormConfig&          Laser()        const { return m_storm; }
    const TempoBallConfig&      Tempo()        const { return m_tempo; }
    const ExtraLifeConfig&      Life()         const { return m_life; }
    const BigBallConfig&        Big()          const { return m_big; }
    const FireBallConfig&       FireBall()     const { return m_fireBall; }
    const StickyPaddleConfig&   Sticky()       const { return m_sticky; }
    const BottomBarrierConfig&  Barrier()      const { return m_barrier; }
    const MagnetConfig&         Magnet()       const { return m_magnet; }
    const GhostBallConfig&      Ghost()        const { return m_ghost; }
    const ItemBrickRegenConfig& ItemRegen()    const { return m_itemRegen; }
    const PaddleShieldConfig&   PaddleShield() const { return m_paddleShield; }
    const RepairKitConfig&      RepairKit()    const { return m_repairKit; }

    // Legacy Overall Leveling API (kept for compatibility & preview overrides)
    int  GetLevel(PowerUpType type) const;
    int  GetPersistedLevel(PowerUpType type) const;
    void SetLevel(PowerUpType type, int level);
    void SetLevelTransient(PowerUpType type, int level);
    void ClearTransientOverrides();
    bool CanUpgrade(PowerUpType type) const;
    bool Upgrade(PowerUpType type);
    int  GetUpgradeCost(PowerUpType type) const;
    int  GetMaxLevel(PowerUpType type) const;

    // Multi-Stat Independent Upgrade API (v1.1.0 Workshop Overhaul)
    int  GetStatCount(PowerUpType type) const;
    int  GetStatLevel(PowerUpType type, int statIndex) const;
    int  GetStatMaxLevel(PowerUpType type, int statIndex) const;
    int  GetStatUpgradeCost(PowerUpType type, int statIndex) const;
    bool CanUpgradeStat(PowerUpType type, int statIndex) const;
    bool UpgradeStat(PowerUpType type, int statIndex);
    void SetStatLevel(PowerUpType type, int statIndex, int level);
    PowerUpStatInfo GetStatInfo(PowerUpType type, int statIndex) const;
    std::vector<PowerUpStatInfo> GetAllStatInfo(PowerUpType type) const;

    // Descriptive Metadata API for Shop & Workshop UI
    std::string GetName(PowerUpType type) const;
    std::string GetDescription(PowerUpType type) const;
    std::string GetCurrentTierInfo(PowerUpType type) const;
    std::string GetNextTierInfo(PowerUpType type) const;
    std::string GetTierInfoForLevel(PowerUpType type, int level) const;

    // Currency API
    int  GetCoins() const { return m_coins; }
    void AddCoins(int amount);
    bool SpendCoins(int amount);

    // Persistence with PlayerPrefs
    void LoadFromPrefs();
    void SaveToPrefs();
    void ResetToDefaults();

private:
    PowerUpManager();

    void SetPersistedLevel(PowerUpType type, int level);
    void SyncAllStatsToLevel(PowerUpType type, int level);
    void RecomputeOverallLevel(PowerUpType type);

    int m_persistedMultiBallLevel = 1;
    int m_persistedExpandLevel = 1;
    int m_persistedShrinkLevel = 1;
    int m_persistedStormLevel = 1;
    int m_persistedTempoLevel = 1;
    int m_persistedLifeLevel = 1;
    int m_persistedBigLevel = 1;
    int m_persistedFireBallLevel = 1;
    int m_persistedStickyLevel = 1;
    int m_persistedBarrierLevel = 1;
    int m_persistedMagnetLevel = 1;
    int m_persistedGhostLevel = 1;
    int m_persistedItemRegenLevel = 1;
    int m_persistedPaddleShieldLevel = 1;
    int m_persistedRepairKitLevel = 1;

    MultiBallConfig      m_multiBall;
    ExpandPaddleConfig   m_expand;
    ShrinkPaddleConfig   m_shrink;
    StormConfig          m_storm;
    TempoBallConfig      m_tempo;
    ExtraLifeConfig      m_life;
    BigBallConfig        m_big;
    FireBallConfig       m_fireBall;
    StickyPaddleConfig   m_sticky;
    BottomBarrierConfig  m_barrier;
    MagnetConfig         m_magnet;
    GhostBallConfig      m_ghost;
    ItemBrickRegenConfig m_itemRegen;
    PaddleShieldConfig   m_paddleShield;
    RepairKitConfig      m_repairKit;

    int m_coins = 0;
};
