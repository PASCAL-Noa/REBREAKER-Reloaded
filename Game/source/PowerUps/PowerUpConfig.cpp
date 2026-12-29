#include "PowerUps/PowerUpConfig.h"
#include "Core/PlayerPrefs.h"

PowerUpManager& PowerUpManager::Get()
{
    static PowerUpManager instance;
    return instance;
}

PowerUpManager::PowerUpManager()
{
    LoadFromPrefs();
}

int PowerUpManager::GetLevel(PowerUpType type) const
{
    switch (type)
    {
        case PowerUpType::MultiBall:    return m_multiBall.Level;
        case PowerUpType::ExpandPaddle: return m_expand.Level;
        case PowerUpType::ShrinkPaddle: return m_shrink.Level;
        case PowerUpType::Storm:        return m_storm.Level;
        case PowerUpType::TempoBall:    return m_tempo.Level;
        case PowerUpType::ExtraLife:    return m_life.Level;
        case PowerUpType::BigBall:      return m_big.Level;
        case PowerUpType::FireBall:     return m_fireBall.Level;
        case PowerUpType::StickyPaddle: return m_sticky.Level;
        case PowerUpType::BottomBarrier: return m_barrier.Level;
        case PowerUpType::MagnetPaddle: return m_magnet.Level;
        case PowerUpType::GhostBall:    return m_ghost.Level;
        case PowerUpType::ItemRegen:    return m_itemRegen.Level;
        case PowerUpType::ShieldBarrier: return m_paddleShield.Level;
        case PowerUpType::RepairKit:     return m_repairKit.Level;
        default:                        return 1;
    }
}

int PowerUpManager::GetPersistedLevel(PowerUpType type) const
{
    switch (type)
    {
        case PowerUpType::MultiBall:     return m_persistedMultiBallLevel;
        case PowerUpType::ExpandPaddle:  return m_persistedExpandLevel;
        case PowerUpType::ShrinkPaddle:  return m_persistedShrinkLevel;
        case PowerUpType::Storm:         return m_persistedStormLevel;
        case PowerUpType::TempoBall:     return m_persistedTempoLevel;
        case PowerUpType::ExtraLife:     return m_persistedLifeLevel;
        case PowerUpType::BigBall:       return m_persistedBigLevel;
        case PowerUpType::FireBall:      return m_persistedFireBallLevel;
        case PowerUpType::StickyPaddle:  return m_persistedStickyLevel;
        case PowerUpType::BottomBarrier: return m_persistedBarrierLevel;
        case PowerUpType::MagnetPaddle:  return m_persistedMagnetLevel;
        case PowerUpType::GhostBall:     return m_persistedGhostLevel;
        case PowerUpType::ItemRegen:     return m_persistedItemRegenLevel;
        case PowerUpType::ShieldBarrier: return m_persistedPaddleShieldLevel;
        case PowerUpType::RepairKit:     return m_persistedRepairKitLevel;
        default:                         return 1;
    }
}

void PowerUpManager::SetPersistedLevel(PowerUpType type, int level)
{
    int maxLvl = GetMaxLevel(type);
    int clamped = std::clamp(level, 1, maxLvl);
    switch (type)
    {
        case PowerUpType::MultiBall:     m_persistedMultiBallLevel = clamped; break;
        case PowerUpType::ExpandPaddle:  m_persistedExpandLevel = clamped; break;
        case PowerUpType::ShrinkPaddle:  m_persistedShrinkLevel = clamped; break;
        case PowerUpType::Storm:         m_persistedStormLevel = clamped; break;
        case PowerUpType::TempoBall:     m_persistedTempoLevel = clamped; break;
        case PowerUpType::ExtraLife:     m_persistedLifeLevel = clamped; break;
        case PowerUpType::BigBall:       m_persistedBigLevel = clamped; break;
        case PowerUpType::FireBall:      m_persistedFireBallLevel = clamped; break;
        case PowerUpType::StickyPaddle:  m_persistedStickyLevel = clamped; break;
        case PowerUpType::BottomBarrier: m_persistedBarrierLevel = clamped; break;
        case PowerUpType::MagnetPaddle:  m_persistedMagnetLevel = clamped; break;
        case PowerUpType::GhostBall:     m_persistedGhostLevel = clamped; break;
        case PowerUpType::ItemRegen:     m_persistedItemRegenLevel = clamped; break;
        case PowerUpType::ShieldBarrier: m_persistedPaddleShieldLevel = clamped; break;
        case PowerUpType::RepairKit:     m_persistedRepairKitLevel = clamped; break;
        default: break;
    }
}

void PowerUpManager::ClearTransientOverrides()
{
    m_multiBall.Level   = m_persistedMultiBallLevel;
    m_expand.Level      = m_persistedExpandLevel;
    m_shrink.Level      = m_persistedShrinkLevel;
    m_storm.Level       = m_persistedStormLevel;
    m_tempo.Level       = m_persistedTempoLevel;
    m_life.Level        = m_persistedLifeLevel;
    m_big.Level         = m_persistedBigLevel;
    m_fireBall.Level    = m_persistedFireBallLevel;
    m_sticky.Level      = m_persistedStickyLevel;
    m_barrier.Level     = m_persistedBarrierLevel;
    m_magnet.Level      = m_persistedMagnetLevel;
    m_ghost.Level       = m_persistedGhostLevel;
    m_itemRegen.Level   = m_persistedItemRegenLevel;
    m_paddleShield.Level = m_persistedPaddleShieldLevel;
    m_repairKit.Level    = m_persistedRepairKitLevel;
}

int PowerUpManager::GetMaxLevel(PowerUpType type) const
{
    switch (type)
    {
        case PowerUpType::MultiBall:    return m_multiBall.MaxLevel;
        case PowerUpType::ExpandPaddle: return m_expand.MaxLevel;
        case PowerUpType::ShrinkPaddle: return m_shrink.MaxLevel;
        case PowerUpType::Storm:        return m_storm.MaxLevel;
        case PowerUpType::TempoBall:    return m_tempo.MaxLevel;
        case PowerUpType::ExtraLife:    return m_life.MaxLevel;
        case PowerUpType::BigBall:      return m_big.MaxLevel;
        case PowerUpType::FireBall:     return m_fireBall.MaxLevel;
        case PowerUpType::StickyPaddle: return m_sticky.MaxLevel;
        case PowerUpType::BottomBarrier: return m_barrier.MaxLevel;
        case PowerUpType::MagnetPaddle: return m_magnet.MaxLevel;
        case PowerUpType::GhostBall:    return m_ghost.MaxLevel;
        case PowerUpType::ItemRegen:    return m_itemRegen.MaxLevel;
        case PowerUpType::ShieldBarrier: return m_paddleShield.MaxLevel;
        case PowerUpType::RepairKit:     return m_repairKit.MaxLevel;
        case PowerUpType::GlitchMalus:  return 1;
        default:                        return 5;
    }
}

void PowerUpManager::SetLevel(PowerUpType type, int level)
{
    int maxLvl = GetMaxLevel(type);
    int clamped = std::clamp(level, 1, maxLvl);
    SetPersistedLevel(type, clamped);
    SetLevelTransient(type, clamped);
    SyncAllStatsToLevel(type, clamped);
    SaveToPrefs();
}

void PowerUpManager::SetLevelTransient(PowerUpType type, int level)
{
    int maxLvl = GetMaxLevel(type);
    int clamped = std::clamp(level, 1, maxLvl);

    switch (type)
    {
        case PowerUpType::MultiBall:     m_multiBall.Level = clamped; break;
        case PowerUpType::ExpandPaddle:  m_expand.Level = clamped; break;
        case PowerUpType::ShrinkPaddle:  m_shrink.Level = clamped; break;
        case PowerUpType::Storm:         m_storm.Level = clamped; break;
        case PowerUpType::TempoBall:     m_tempo.Level = clamped; break;
        case PowerUpType::ExtraLife:     m_life.Level = clamped; break;
        case PowerUpType::BigBall:       m_big.Level = clamped; break;
        case PowerUpType::FireBall:      m_fireBall.Level = clamped; break;
        case PowerUpType::StickyPaddle:  m_sticky.Level = clamped; break;
        case PowerUpType::BottomBarrier: m_barrier.Level = clamped; break;
        case PowerUpType::MagnetPaddle:  m_magnet.Level = clamped; break;
        case PowerUpType::GhostBall:     m_ghost.Level = clamped; break;
        case PowerUpType::ItemRegen:     m_itemRegen.Level = clamped; break;
        case PowerUpType::ShieldBarrier: m_paddleShield.Level = clamped; break;
        case PowerUpType::RepairKit:     m_repairKit.Level = clamped; break;
        default: break;
    }
}

int PowerUpManager::GetUpgradeCost(PowerUpType type) const
{
    int level = GetPersistedLevel(type);
    switch (type)
    {
        case PowerUpType::MultiBall:    return 100 * level;
        case PowerUpType::ExpandPaddle: return 100 * level;
        case PowerUpType::ShrinkPaddle: return 100 * level;
        case PowerUpType::Storm:        return 150 * level;
        case PowerUpType::TempoBall:    return 120 * level;
        case PowerUpType::ExtraLife:    return 200 * level;
        case PowerUpType::BigBall:      return 150 * level;
        case PowerUpType::FireBall:     return 160 * level;
        case PowerUpType::StickyPaddle: return 140 * level;
        case PowerUpType::BottomBarrier: return 150 * level;
        case PowerUpType::MagnetPaddle: return 130 * level;
        case PowerUpType::GhostBall:    return 160 * level;
        case PowerUpType::ItemRegen:    return 120 * level;
        case PowerUpType::ShieldBarrier: return 130 * level;
        case PowerUpType::RepairKit:     return 125 * level;
        default:                        return 100 * level;
    }
}

bool PowerUpManager::CanUpgrade(PowerUpType type) const
{
    int curLevel = GetPersistedLevel(type);
    int maxLevel = GetMaxLevel(type);
    if (curLevel >= maxLevel) return false;
    return m_coins >= GetUpgradeCost(type);
}

bool PowerUpManager::Upgrade(PowerUpType type)
{
    if (!CanUpgrade(type)) return false;
    int cost = GetUpgradeCost(type);
    m_coins -= cost;
    SetLevel(type, GetPersistedLevel(type) + 1);
    return true;
}

void PowerUpManager::AddCoins(int amount)
{
    if (amount <= 0) return;
    m_coins += amount;
    PlayerPrefs::SetInt("Economy_Coins", m_coins);
    PlayerPrefs::Save();
}

bool PowerUpManager::SpendCoins(int amount)
{
    if (amount <= 0 || m_coins < amount) return false;
    m_coins -= amount;
    PlayerPrefs::SetInt("Economy_Coins", m_coins);
    PlayerPrefs::Save();
    return true;
}

void PowerUpManager::LoadFromPrefs()
{
    // Preferences are preloaded by main() into memory. Read values directly.
    m_coins = PlayerPrefs::GetInt("Economy_Coins", 0);

    // MultiBall
    m_persistedMultiBallLevel  = std::clamp(PlayerPrefs::GetInt("PowerUp_MultiBall_Level", 1), 1, 5);
    m_multiBall.Level          = m_persistedMultiBallLevel;
    m_multiBall.BaseExtraBalls = PlayerPrefs::GetInt("PowerUp_MultiBall_BaseExtra", m_multiBall.BaseExtraBalls);
    m_multiBall.MaxTotalBalls  = PlayerPrefs::GetInt("PowerUp_MultiBall_MaxTotal", m_multiBall.MaxTotalBalls);
    m_multiBall.SplitAngleDeg  = PlayerPrefs::GetFloat("PowerUp_MultiBall_SplitAngle", m_multiBall.SplitAngleDeg);

    // Expand Paddle
    m_persistedExpandLevel     = std::clamp(PlayerPrefs::GetInt("PowerUp_Expand_Level", 1), 1, 5);
    m_expand.Level             = m_persistedExpandLevel;
    m_expand.BaseDuration      = 10.0f;
    m_expand.DurationPerLevel  = 2.0f;
    m_expand.BaseScale         = 1.20f;
    m_expand.ScaleStepPerLevel = 0.20f;
    m_expand.BaseDropChance    = 0.10f;
    m_expand.DropChanceStepPerLevel = 0.10f;

    // Shrink Paddle
    m_persistedShrinkLevel     = std::clamp(PlayerPrefs::GetInt("PowerUp_Shrink_Level", 1), 1, 5);
    m_shrink.Level             = m_persistedShrinkLevel;
    m_shrink.BaseDuration      = 10.0f;
    m_shrink.DurationPerLevel  = 2.0f;
    m_shrink.BaseScale         = 0.65f;
    m_shrink.BaseSpeedBonusPercent = 0.20f;
    m_shrink.SpeedBonusStepPerLevel = 0.20f;
    m_shrink.BaseDropChance    = 0.10f;
    m_shrink.DropChanceStepPerLevel = 0.10f;

    // Storm (Thunderstorm)
    m_persistedStormLevel = std::clamp(PlayerPrefs::GetInt("PowerUp_Storm_Level", PlayerPrefs::GetInt("PowerUp_Laser_Level", 1)), 1, 5);
    m_storm.Level        = m_persistedStormLevel;
    m_storm.StrikeRadius = PlayerPrefs::GetFloat("PowerUp_Storm_StrikeRadius", m_storm.StrikeRadius);

    // Tempo Ball
    m_persistedTempoLevel      = std::clamp(PlayerPrefs::GetInt("PowerUp_Tempo_Level", 1), 1, 5);
    m_tempo.Level              = m_persistedTempoLevel;
    m_tempo.BaseDuration       = 10.0f;
    m_tempo.DurationPerLevel   = 1.0f;
    m_tempo.BaseSpeedMultiplier = 0.60f;
    m_tempo.SpeedMultiplierPerLevel = 0.20f;
    m_tempo.FastSpeed          = m_tempo.GetEffectiveFastSpeed();
    m_tempo.SpeedBonusPerLevel = 120.0f;
    m_tempo.SlowSpeed          = PlayerPrefs::GetFloat("PowerUp_Tempo_SlowSpeed", m_tempo.SlowSpeed);
    m_tempo.SlowZoneTopY       = PlayerPrefs::GetFloat("PowerUp_Tempo_SlowZoneTopY", m_tempo.SlowZoneTopY);
    m_tempo.SlowZoneBottomY    = PlayerPrefs::GetFloat("PowerUp_Tempo_SlowZoneBottomY", m_tempo.SlowZoneBottomY);

    // Extra Life
    m_persistedLifeLevel= std::clamp(PlayerPrefs::GetInt("PowerUp_Life_Level", 1), 1, 5);
    m_life.Level        = m_persistedLifeLevel;
    m_life.LivesGranted = PlayerPrefs::GetInt("PowerUp_Life_Granted", m_life.LivesGranted);
    m_life.MaxLivesCap  = PlayerPrefs::GetInt("PowerUp_Life_Cap", m_life.MaxLivesCap);

    // Big Ball
    m_persistedBigLevel      = std::clamp(PlayerPrefs::GetInt("PowerUp_Big_Level", 1), 1, 5);
    m_big.Level              = m_persistedBigLevel;
    m_big.BaseDuration       = PlayerPrefs::GetFloat("PowerUp_Big_BaseDuration", m_big.BaseDuration);
    m_big.DurationPerLevel   = PlayerPrefs::GetFloat("PowerUp_Big_DurationPerLvl", m_big.DurationPerLevel);
    m_big.BaseScale          = PlayerPrefs::GetFloat("PowerUp_Big_BaseScale", m_big.BaseScale);
    m_big.ScaleBonusPerLevel = PlayerPrefs::GetFloat("PowerUp_Big_ScaleBonus", m_big.ScaleBonusPerLevel);
    m_big.PiercesBricks      = PlayerPrefs::GetBool("PowerUp_Big_PiercesBricks", m_big.PiercesBricks);
    m_big.OneHitKill         = PlayerPrefs::GetBool("PowerUp_Big_OneHitKill", m_big.OneHitKill);

    // Fire Ball
    m_persistedFireBallLevel      = std::clamp(PlayerPrefs::GetInt("PowerUp_Fire_Level", 1), 1, 5);
    m_fireBall.Level              = m_persistedFireBallLevel;
    m_fireBall.BaseScale          = PlayerPrefs::GetFloat("PowerUp_Fire_BaseScale", m_fireBall.BaseScale);
    m_fireBall.ScaleBonusPerLevel = PlayerPrefs::GetFloat("PowerUp_Fire_ScaleBonus", m_fireBall.ScaleBonusPerLevel);
    m_fireBall.BaseAoERadius      = PlayerPrefs::GetFloat("PowerUp_Fire_BaseAoE", m_fireBall.BaseAoERadius);
    m_fireBall.AoERadiusPerLevel  = PlayerPrefs::GetFloat("PowerUp_Fire_AoEBonus", m_fireBall.AoERadiusPerLevel);
    m_fireBall.FuseDuration       = PlayerPrefs::GetFloat("PowerUp_Fire_FuseDuration", m_fireBall.FuseDuration);

    // Sticky Paddle
    m_persistedStickyLevel     = std::clamp(PlayerPrefs::GetInt("PowerUp_Sticky_Level", 1), 1, 5);
    m_sticky.Level             = m_persistedStickyLevel;
    m_sticky.BaseDuration      = 12.0f;
    m_sticky.DurationPerLevel  = 2.0f;
    m_sticky.AutoLaunchDelay   = 3.0f;
    m_sticky.BaseBoostPercent  = 25.0f;
    m_sticky.BoostPercentPerLevel = 15.0f;

    // Bottom Barrier
    m_persistedBarrierLevel    = std::clamp(PlayerPrefs::GetInt("PowerUp_Barrier_Level", 1), 1, 5);
    m_barrier.Level            = m_persistedBarrierLevel;
    m_barrier.BaseDuration     = PlayerPrefs::GetFloat("PowerUp_Barrier_BaseDuration", m_barrier.BaseDuration);
    m_barrier.DurationPerLevel = PlayerPrefs::GetFloat("PowerUp_Barrier_DurationPerLvl", m_barrier.DurationPerLevel);
    m_barrier.BaseCharges      = PlayerPrefs::GetInt("PowerUp_Barrier_BaseCharges", m_barrier.BaseCharges);
    m_barrier.ChargesPerLevel  = PlayerPrefs::GetInt("PowerUp_Barrier_ChargesPerLvl", m_barrier.ChargesPerLevel);

    // Magnet Paddle
    m_persistedMagnetLevel     = std::clamp(PlayerPrefs::GetInt("PowerUp_Magnet_Level", 1), 1, 5);
    m_magnet.Level             = m_persistedMagnetLevel;
    m_magnet.BaseDuration      = 10.0f;
    m_magnet.DurationPerLevel  = 2.5f;
    m_magnet.MagnetRadius      = 850.0f;
    m_magnet.BasePullSpeed     = 380.0f;
    m_magnet.PullSpeedPerLevel = 70.0f;
    m_magnet.BaseBallPullForce = 240.0f;
    m_magnet.BallPullForcePerLevel = 80.0f;

    // Ghost Ball
    m_persistedGhostLevel      = std::clamp(PlayerPrefs::GetInt("PowerUp_Ghost_Level", 1), 1, 5);
    m_ghost.Level              = m_persistedGhostLevel;
    m_ghost.BaseDuration       = 5.0f;
    m_ghost.DurationPerLevel   = 1.0f;
    m_ghost.Alpha              = PlayerPrefs::GetFloat("PowerUp_Ghost_Alpha", m_ghost.Alpha);

    // Item Brick Regen
    m_persistedItemRegenLevel  = std::clamp(PlayerPrefs::GetInt("PowerUp_ItemRegen_Level", 1), 1, 5);
    m_itemRegen.Level          = m_persistedItemRegenLevel;
    m_itemRegen.BaseCooldown   = PlayerPrefs::GetFloat("PowerUp_ItemRegen_BaseCooldown", m_itemRegen.BaseCooldown);
    m_itemRegen.CooldownReductionPerLevel = PlayerPrefs::GetFloat("PowerUp_ItemRegen_CooldownReduction", m_itemRegen.CooldownReductionPerLevel);

    // Paddle Shield
    m_persistedPaddleShieldLevel = std::clamp(PlayerPrefs::GetInt("PowerUp_PaddleShield_Level", 1), 1, 5);
    m_paddleShield.Level         = m_persistedPaddleShieldLevel;

    // Load per-stat levels (defaulting to legacy overall level for seamless migration)
    auto loadStat = [](const char* key, int fallback, int maxLvl) {
        return std::clamp(PlayerPrefs::GetInt(key, fallback), 1, maxLvl);
    };
    m_multiBall.ExtraBallsLevel     = loadStat("PowerUp_MultiBall_S0", m_persistedMultiBallLevel, 5);
    m_multiBall.MaxCapLevel         = loadStat("PowerUp_MultiBall_S1", m_persistedMultiBallLevel, 5);
    m_expand.DurationLevel          = loadStat("PowerUp_Expand_S0", m_persistedExpandLevel, 5);
    m_expand.SizeLevel              = loadStat("PowerUp_Expand_S1", m_persistedExpandLevel, 5);
    m_expand.DropLevel              = loadStat("PowerUp_Expand_S2", m_persistedExpandLevel, 5);
    m_shrink.DurationLevel          = loadStat("PowerUp_Shrink_S0", m_persistedShrinkLevel, 5);
    m_shrink.DropLevel              = loadStat("PowerUp_Shrink_S1", m_persistedShrinkLevel, 5);
    m_shrink.SpeedLevel             = loadStat("PowerUp_Shrink_S2", m_persistedShrinkLevel, 5);
    m_storm.StrikesLevel            = loadStat("PowerUp_Storm_S0", m_persistedStormLevel, 5);
    m_storm.DamageLevel             = loadStat("PowerUp_Storm_S1", m_persistedStormLevel, 5);
    m_storm.PassiveLevel            = loadStat("PowerUp_Storm_S2", m_persistedStormLevel, 5);
    m_tempo.DurationLevel           = loadStat("PowerUp_Tempo_S0", m_persistedTempoLevel, 5);
    m_tempo.BallSpeedLevel          = loadStat("PowerUp_Tempo_S1", m_persistedTempoLevel, 5);
    m_tempo.PaddleSpeedLevel        = loadStat("PowerUp_Tempo_S2", m_persistedTempoLevel, 5);
    m_life.CapLevel                 = loadStat("PowerUp_Life_S0", m_persistedLifeLevel, 6);
    m_life.LivesGrantedLevel        = loadStat("PowerUp_Life_S1", m_persistedLifeLevel, 5);
    m_big.RadiusLevel               = loadStat("PowerUp_Big_S0", m_persistedBigLevel, 5);
    m_big.DurationLevel             = loadStat("PowerUp_Big_S1", m_persistedBigLevel, 6);
    m_fireBall.AoELevel             = loadStat("PowerUp_Fire_S0", m_persistedFireBallLevel, 5);
    m_fireBall.DamageLevel          = loadStat("PowerUp_Fire_S1", m_persistedFireBallLevel, 5);
    m_fireBall.DurationLevel        = loadStat("PowerUp_Fire_S2", m_persistedFireBallLevel, 5);
    m_sticky.DurationLevel          = loadStat("PowerUp_Sticky_S0", m_persistedStickyLevel, 5);
    m_sticky.BoostLevel             = loadStat("PowerUp_Sticky_S1", m_persistedStickyLevel, 5);
    m_sticky.PerforationLevel       = loadStat("PowerUp_Sticky_S2", m_persistedStickyLevel, 5);
    m_barrier.DurationLevel         = loadStat("PowerUp_Barrier_S0", m_persistedBarrierLevel, 5);
    m_barrier.ChargesLevel          = loadStat("PowerUp_Barrier_S1", m_persistedBarrierLevel, 5);
    m_magnet.DurationLevel          = loadStat("PowerUp_Magnet_S0", m_persistedMagnetLevel, 5);
    m_magnet.ItemPullLevel          = loadStat("PowerUp_Magnet_S1", m_persistedMagnetLevel, 5);
    m_magnet.BallPullLevel          = loadStat("PowerUp_Magnet_S2", m_persistedMagnetLevel, 5);
    m_ghost.BallDurationLevel       = loadStat("PowerUp_Ghost_S0", m_persistedGhostLevel, 5);
    m_ghost.PaddleDurationLevel     = loadStat("PowerUp_Ghost_S1", m_persistedGhostLevel, 5);
    m_ghost.PerforationLevel        = loadStat("PowerUp_Ghost_S2", m_persistedGhostLevel, 6);
    m_itemRegen.CooldownLevel       = loadStat("PowerUp_ItemRegen_S0", m_persistedItemRegenLevel, 5);
    m_paddleShield.DurationLevel    = loadStat("PowerUp_PaddleShield_S0", m_persistedPaddleShieldLevel, 5);
    m_persistedRepairKitLevel       = std::clamp(PlayerPrefs::GetInt("PowerUp_RepairKit_Level", 1), 1, 5);
    m_repairKit.Level               = m_persistedRepairKitLevel;
    m_repairKit.HealLevel           = loadStat("PowerUp_RepairKit_S0", m_persistedRepairKitLevel, 5);
    m_repairKit.BonusShieldLevel    = loadStat("PowerUp_RepairKit_S1", m_persistedRepairKitLevel, 5);
}

void PowerUpManager::SaveToPrefs()
{
    PlayerPrefs::SetInt("Economy_Coins", m_coins);

    // MultiBall
    PlayerPrefs::SetInt("PowerUp_MultiBall_Level", GetPersistedLevel(PowerUpType::MultiBall));
    PlayerPrefs::SetInt("PowerUp_MultiBall_BaseExtra", m_multiBall.BaseExtraBalls);
    PlayerPrefs::SetInt("PowerUp_MultiBall_MaxTotal", m_multiBall.MaxTotalBalls);
    PlayerPrefs::SetFloat("PowerUp_MultiBall_SplitAngle", m_multiBall.SplitAngleDeg);

    // Expand
    PlayerPrefs::SetInt("PowerUp_Expand_Level", GetPersistedLevel(PowerUpType::ExpandPaddle));
    PlayerPrefs::SetFloat("PowerUp_Expand_BaseDuration", m_expand.BaseDuration);
    PlayerPrefs::SetFloat("PowerUp_Expand_DurationPerLvl", m_expand.DurationPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Expand_BaseScale", m_expand.BaseScale);
    PlayerPrefs::SetFloat("PowerUp_Expand_ScaleStep", m_expand.ScaleStepPerLevel);

    // Shrink
    PlayerPrefs::SetInt("PowerUp_Shrink_Level", GetPersistedLevel(PowerUpType::ShrinkPaddle));
    PlayerPrefs::SetFloat("PowerUp_Shrink_BaseDuration", m_shrink.BaseDuration);
    PlayerPrefs::SetFloat("PowerUp_Shrink_DurationPerLvl", m_shrink.DurationPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Shrink_BaseScale", m_shrink.BaseScale);
    PlayerPrefs::SetFloat("PowerUp_Shrink_SpeedBonus", m_shrink.BaseSpeedBonusPercent);
    PlayerPrefs::SetFloat("PowerUp_Shrink_SpeedStep", m_shrink.SpeedBonusStepPerLevel);

    // Storm (Thunderstorm)
    int stormPersisted = GetPersistedLevel(PowerUpType::Storm);
    PlayerPrefs::SetInt("PowerUp_Storm_Level", stormPersisted);
    PlayerPrefs::SetFloat("PowerUp_Storm_StrikeRadius", m_storm.StrikeRadius);
    // Backward compatibility sync
    PlayerPrefs::SetInt("PowerUp_Laser_Level", stormPersisted);
    PlayerPrefs::SetFloat("PowerUp_Laser_BaseDuration", static_cast<float>(m_storm.GetEffectiveStrikes()));
    PlayerPrefs::SetFloat("PowerUp_Laser_BaseCooldown", m_storm.GetEffectiveCooldown());
    PlayerPrefs::SetFloat("PowerUp_Laser_ProjSpeed", m_storm.ProjectileSpeed);

    // Tempo
    PlayerPrefs::SetInt("PowerUp_Tempo_Level", GetPersistedLevel(PowerUpType::TempoBall));
    PlayerPrefs::SetFloat("PowerUp_Tempo_BaseDuration", m_tempo.BaseDuration);
    PlayerPrefs::SetFloat("PowerUp_Tempo_DurationPerLvl", m_tempo.DurationPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Tempo_FastSpeed", m_tempo.FastSpeed);
    PlayerPrefs::SetFloat("PowerUp_Tempo_SpeedBonus", m_tempo.SpeedBonusPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Tempo_SlowSpeed", m_tempo.SlowSpeed);
    PlayerPrefs::SetFloat("PowerUp_Tempo_SlowZoneTopY", m_tempo.SlowZoneTopY);
    PlayerPrefs::SetFloat("PowerUp_Tempo_SlowZoneBottomY", m_tempo.SlowZoneBottomY);

    // Extra Life
    PlayerPrefs::SetInt("PowerUp_Life_Level", GetPersistedLevel(PowerUpType::ExtraLife));
    PlayerPrefs::SetInt("PowerUp_Life_Granted", m_life.LivesGranted);
    PlayerPrefs::SetInt("PowerUp_Life_Cap", m_life.MaxLivesCap);

    // Big Ball
    PlayerPrefs::SetInt("PowerUp_Big_Level", GetPersistedLevel(PowerUpType::BigBall));
    PlayerPrefs::SetFloat("PowerUp_Big_BaseDuration", m_big.BaseDuration);
    PlayerPrefs::SetFloat("PowerUp_Big_DurationPerLvl", m_big.DurationPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Big_BaseScale", m_big.BaseScale);
    PlayerPrefs::SetFloat("PowerUp_Big_ScaleBonus", m_big.ScaleBonusPerLevel);
    PlayerPrefs::SetBool("PowerUp_Big_PiercesBricks", m_big.PiercesBricks);
    PlayerPrefs::SetBool("PowerUp_Big_OneHitKill", m_big.OneHitKill);

    // Fire Ball
    PlayerPrefs::SetInt("PowerUp_Fire_Level", GetPersistedLevel(PowerUpType::FireBall));
    PlayerPrefs::SetFloat("PowerUp_Fire_BaseScale", m_fireBall.BaseScale);
    PlayerPrefs::SetFloat("PowerUp_Fire_ScaleBonus", m_fireBall.ScaleBonusPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Fire_BaseAoE", m_fireBall.BaseAoERadius);
    PlayerPrefs::SetFloat("PowerUp_Fire_AoEBonus", m_fireBall.AoERadiusPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Fire_FuseDuration", m_fireBall.FuseDuration);

    // Sticky Paddle
    PlayerPrefs::SetInt("PowerUp_Sticky_Level", GetPersistedLevel(PowerUpType::StickyPaddle));
    PlayerPrefs::SetFloat("PowerUp_Sticky_BaseDuration", m_sticky.BaseDuration);
    PlayerPrefs::SetFloat("PowerUp_Sticky_DurationPerLvl", m_sticky.DurationPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Sticky_AutoLaunch", m_sticky.AutoLaunchDelay);

    // Bottom Barrier
    PlayerPrefs::SetInt("PowerUp_Barrier_Level", GetPersistedLevel(PowerUpType::BottomBarrier));
    PlayerPrefs::SetFloat("PowerUp_Barrier_BaseDuration", m_barrier.BaseDuration);
    PlayerPrefs::SetFloat("PowerUp_Barrier_DurationPerLvl", m_barrier.DurationPerLevel);
    PlayerPrefs::SetInt("PowerUp_Barrier_BaseCharges", m_barrier.BaseCharges);
    PlayerPrefs::SetInt("PowerUp_Barrier_ChargesPerLvl", m_barrier.ChargesPerLevel);

    // Magnet Paddle
    PlayerPrefs::SetInt("PowerUp_Magnet_Level", GetPersistedLevel(PowerUpType::MagnetPaddle));
    PlayerPrefs::SetFloat("PowerUp_Magnet_BaseDuration", m_magnet.BaseDuration);
    PlayerPrefs::SetFloat("PowerUp_Magnet_DurationPerLvl", m_magnet.DurationPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Magnet_Radius", m_magnet.MagnetRadius);
    PlayerPrefs::SetFloat("PowerUp_Magnet_BasePull", m_magnet.BasePullSpeed);
    PlayerPrefs::SetFloat("PowerUp_Magnet_PullBonus", m_magnet.PullSpeedPerLevel);

    // Ghost Ball
    PlayerPrefs::SetInt("PowerUp_Ghost_Level", GetPersistedLevel(PowerUpType::GhostBall));
    PlayerPrefs::SetFloat("PowerUp_Ghost_BaseDuration", m_ghost.BaseDuration);
    PlayerPrefs::SetFloat("PowerUp_Ghost_DurationPerLvl", m_ghost.DurationPerLevel);
    PlayerPrefs::SetFloat("PowerUp_Ghost_Alpha", m_ghost.Alpha);

    // Item Brick Regen
    PlayerPrefs::SetInt("PowerUp_ItemRegen_Level", GetPersistedLevel(PowerUpType::ItemRegen));
    PlayerPrefs::SetFloat("PowerUp_ItemRegen_BaseCooldown", m_itemRegen.BaseCooldown);
    PlayerPrefs::SetFloat("PowerUp_ItemRegen_CooldownReduction", m_itemRegen.CooldownReductionPerLevel);

    // Paddle Shield
    PlayerPrefs::SetInt("PowerUp_PaddleShield_Level", GetPersistedLevel(PowerUpType::ShieldBarrier));

    // Paddle Repair Kit
    PlayerPrefs::SetInt("PowerUp_RepairKit_Level", GetPersistedLevel(PowerUpType::RepairKit));

    // Persist per-stat levels
    PlayerPrefs::SetInt("PowerUp_MultiBall_S0", m_multiBall.ExtraBallsLevel);
    PlayerPrefs::SetInt("PowerUp_MultiBall_S1", m_multiBall.MaxCapLevel);
    PlayerPrefs::SetInt("PowerUp_Expand_S0", m_expand.DurationLevel);
    PlayerPrefs::SetInt("PowerUp_Expand_S1", m_expand.SizeLevel);
    PlayerPrefs::SetInt("PowerUp_Expand_S2", m_expand.DropLevel);
    PlayerPrefs::SetInt("PowerUp_Shrink_S0", m_shrink.DurationLevel);
    PlayerPrefs::SetInt("PowerUp_Shrink_S1", m_shrink.DropLevel);
    PlayerPrefs::SetInt("PowerUp_Shrink_S2", m_shrink.SpeedLevel);
    PlayerPrefs::SetInt("PowerUp_Storm_S0", m_storm.StrikesLevel);
    PlayerPrefs::SetInt("PowerUp_Storm_S1", m_storm.DamageLevel);
    PlayerPrefs::SetInt("PowerUp_Storm_S2", m_storm.PassiveLevel);
    PlayerPrefs::SetInt("PowerUp_Tempo_S0", m_tempo.DurationLevel);
    PlayerPrefs::SetInt("PowerUp_Tempo_S1", m_tempo.BallSpeedLevel);
    PlayerPrefs::SetInt("PowerUp_Tempo_S2", m_tempo.PaddleSpeedLevel);
    PlayerPrefs::SetInt("PowerUp_Life_S0", m_life.CapLevel);
    PlayerPrefs::SetInt("PowerUp_Life_S1", m_life.LivesGrantedLevel);
    PlayerPrefs::SetInt("PowerUp_Big_S0", m_big.RadiusLevel);
    PlayerPrefs::SetInt("PowerUp_Big_S1", m_big.DurationLevel);
    PlayerPrefs::SetInt("PowerUp_Fire_S0", m_fireBall.AoELevel);
    PlayerPrefs::SetInt("PowerUp_Fire_S1", m_fireBall.DamageLevel);
    PlayerPrefs::SetInt("PowerUp_Fire_S2", m_fireBall.DurationLevel);
    PlayerPrefs::SetInt("PowerUp_Sticky_S0", m_sticky.DurationLevel);
    PlayerPrefs::SetInt("PowerUp_Sticky_S1", m_sticky.BoostLevel);
    PlayerPrefs::SetInt("PowerUp_Sticky_S2", m_sticky.PerforationLevel);
    PlayerPrefs::SetInt("PowerUp_Barrier_S0", m_barrier.DurationLevel);
    PlayerPrefs::SetInt("PowerUp_Barrier_S1", m_barrier.ChargesLevel);
    PlayerPrefs::SetInt("PowerUp_Magnet_S0", m_magnet.DurationLevel);
    PlayerPrefs::SetInt("PowerUp_Magnet_S1", m_magnet.ItemPullLevel);
    PlayerPrefs::SetInt("PowerUp_Magnet_S2", m_magnet.BallPullLevel);
    PlayerPrefs::SetInt("PowerUp_Ghost_S0", m_ghost.BallDurationLevel);
    PlayerPrefs::SetInt("PowerUp_Ghost_S1", m_ghost.PaddleDurationLevel);
    PlayerPrefs::SetInt("PowerUp_Ghost_S2", m_ghost.PerforationLevel);
    PlayerPrefs::SetInt("PowerUp_ItemRegen_S0", m_itemRegen.CooldownLevel);
    PlayerPrefs::SetInt("PowerUp_PaddleShield_S0", m_paddleShield.DurationLevel);
    PlayerPrefs::SetInt("PowerUp_RepairKit_S0", m_repairKit.HealLevel);
    PlayerPrefs::SetInt("PowerUp_RepairKit_S1", m_repairKit.BonusShieldLevel);

    PlayerPrefs::Save();
}

void PowerUpManager::ResetToDefaults()
{
    m_multiBall = MultiBallConfig{};
    m_expand    = ExpandPaddleConfig{};
    m_shrink    = ShrinkPaddleConfig{};
    m_storm     = StormConfig{};
    m_tempo     = TempoBallConfig{};
    m_life      = ExtraLifeConfig{};
    m_big       = BigBallConfig{};
    m_fireBall  = FireBallConfig{};
    m_sticky    = StickyPaddleConfig{};
    m_barrier   = BottomBarrierConfig{};
    m_magnet    = MagnetConfig{};
    m_ghost     = GhostBallConfig{};
    m_itemRegen = ItemBrickRegenConfig{};
    m_paddleShield = PaddleShieldConfig{};
    m_repairKit    = RepairKitConfig{};
    m_coins     = 0;

    m_persistedMultiBallLevel = 1;
    m_persistedExpandLevel    = 1;
    m_persistedShrinkLevel    = 1;
    m_persistedStormLevel     = 1;
    m_persistedTempoLevel     = 1;
    m_persistedLifeLevel      = 1;
    m_persistedBigLevel       = 1;
    m_persistedFireBallLevel  = 1;
    m_persistedStickyLevel    = 1;
    m_persistedBarrierLevel   = 1;
    m_persistedMagnetLevel    = 1;
    m_persistedGhostLevel     = 1;
    m_persistedItemRegenLevel = 1;
    m_persistedPaddleShieldLevel = 1;
    m_persistedRepairKitLevel = 1;

    SaveToPrefs();
}

std::string PowerUpManager::GetName(PowerUpType type) const
{
    switch (type)
    {
        case PowerUpType::MultiBall:    return "MULTI-BALL";
        case PowerUpType::ExpandPaddle: return "EXPAND PADDLE";
        case PowerUpType::ShrinkPaddle: return "SHRINK PADDLE";
        case PowerUpType::Storm:        return "STORM";
        case PowerUpType::TempoBall:    return "TEMPO BALL";
        case PowerUpType::ExtraLife:    return "EXTRA LIFE";
        case PowerUpType::BigBall:      return "BIG BALL";
        case PowerUpType::FireBall:     return "FIRE BALL";
        case PowerUpType::StickyPaddle: return "STICKY";
        case PowerUpType::BottomBarrier:return "BOTTOM FORCEFIELD";
        case PowerUpType::MagnetPaddle: return "MAGNET PADDLE";
        case PowerUpType::GhostBall:    return "GHOST BALL";
        case PowerUpType::ItemRegen:    return "ITEM BRICK REGEN";
        case PowerUpType::ShieldBarrier:return "PADDLE SHIELD";
        case PowerUpType::RepairKit:    return "PADDLE REPAIR";
        default:                        return "UNKNOWN";
    }
}

std::string PowerUpManager::GetDescription(PowerUpType type) const
{
    switch (type)
    {
        case PowerUpType::MultiBall:
            return "Splits active balls into multiple secondary balls.";
        case PowerUpType::ExpandPaddle:
            return "Expands paddle width and catch zone. Lucky trigger: chance to spawn bonus capsules.";
        case PowerUpType::ShrinkPaddle:
            return "Shrinks paddle width while granting bonus speed. Lucky trigger: chance to spawn bonus capsules.";
        case PowerUpType::Storm:
            return "Strikes thunderbolts damaging bricks & conducting through metal circuits.";
        case PowerUpType::TempoBall:
            return "Dynamic pacing: accelerates ball and paddle, with smooth slowdown near the paddle.";
        case PowerUpType::ExtraLife:
            return "Restores and reinforces hearts: Green (Tier 3 max), Yellow (Tier 2), and Red (Base).";
        case PowerUpType::BigBall:
            return "Massive kinetic sphere piercing and shattering regular bricks on contact.";
        case PowerUpType::FireBall:
            return "Incendiary blast dealing explosive area-of-effect damage to adjacent bricks.";
        case PowerUpType::StickyPaddle:
            return "Catches ball on paddle contact. Rhythm launch: timed release grants a speed boost.";
        case PowerUpType::BottomBarrier:
            return "Deploys a reflective laser bottom forcefield saving balls from draining.";
        case PowerUpType::MagnetPaddle:
            return "Gravitational field pulling bonus capsules and curving ball trajectories towards paddle.";
        case PowerUpType::GhostBall:
            return "Phases through tough and metal bricks safely while damaging regular bricks.";
        case PowerUpType::ItemRegen:
            return "Reduces the respawn cooldown of item capsule bricks on the field.";
        case PowerUpType::RepairKit:
            return "Restores paddle hull durability and grants an optional overcharge shield.";
        default:
            return "";
    }
}

std::string PowerUpManager::GetTierInfoForLevel(PowerUpType type, int level) const
{
    level = std::clamp(level, 1, GetMaxLevel(type));
    switch (type)
    {
        case PowerUpType::MultiBall:
        {
            int extraBalls = m_multiBall.BaseExtraBalls + (level - 1);
            return "+" + std::to_string(extraBalls) + " extra balls per split (cap 12)";
        }
        case PowerUpType::ExpandPaddle:
        {
            float scale = m_expand.BaseScale + (level - 1) * m_expand.ScaleStepPerLevel;
            float duration = m_expand.BaseDuration + (level - 1) * m_expand.DurationPerLevel;
            float dropChance = (m_expand.BaseDropChance + (level - 1) * m_expand.DropChanceStepPerLevel) * 100.0f;
            int dropCount = 1 + (level >= 3 ? 1 : 0) + (level >= 5 ? 1 : 0);
            char buf[128];
            snprintf(buf, sizeof(buf), "Width: +%d%% (x%.2f), Duration: %.0fs, Lucky Drop: %.0f%% (%d capsule%s)",
                     static_cast<int>((scale - 1.0f) * 100.0f + 0.5f),
                     scale,
                     duration,
                     dropChance,
                     dropCount,
                     dropCount > 1 ? "s" : "");
            return std::string(buf);
        }
        case PowerUpType::ShrinkPaddle:
        {
            float speedBonus = (m_shrink.BaseSpeedBonusPercent + (level - 1) * m_shrink.SpeedBonusStepPerLevel) * 100.0f;
            float speed = 700.0f * (1.0f + speedBonus / 100.0f);
            float duration = m_shrink.BaseDuration + (level - 1) * m_shrink.DurationPerLevel;
            float dropChance = (m_shrink.BaseDropChance + (level - 1) * m_shrink.DropChanceStepPerLevel) * 100.0f;
            int dropCount = 1 + (level >= 3 ? 1 : 0) + (level >= 5 ? 1 : 0);
            char buf[128];
            snprintf(buf, sizeof(buf), "Scale: 65%%, Speed: +%d%% (%.0f px/s), Duration: %.0fs, Lucky Drop: %.0f%% (%d capsule%s)",
                     static_cast<int>(speedBonus),
                     speed,
                     duration,
                     dropChance,
                     dropCount,
                     dropCount > 1 ? "s" : "");
            return std::string(buf);
        }
        case PowerUpType::Storm:
        {
            if (level >= 5) return "Tempest Mode: 10s continuous barrage (60 strikes)";
            int strikes = (level <= 1 ? 1 : (level == 2 ? 2 : 3));
            int dmg = (level >= 4 ? 3 : 2);
            return std::to_string(strikes) + " strikes, " + std::to_string(dmg) + " dmg/hit";
        }
        case PowerUpType::TempoBall:
        {
            float ballBonus = (m_tempo.BaseSpeedMultiplier + (level - 1) * m_tempo.SpeedMultiplierPerLevel) * 100.0f;
            float fastSpeed = 600.0f * (1.0f + m_tempo.BaseSpeedMultiplier + (level - 1) * m_tempo.SpeedMultiplierPerLevel);
            float paddleBonus = (static_cast<float>(level) * m_tempo.PaddleSpeedBonusPerLevel) * 100.0f;
            float duration = m_tempo.BaseDuration + (level - 1) * m_tempo.DurationPerLevel;
            return "Ball: +" + std::to_string(static_cast<int>(ballBonus)) + "% (" + std::to_string(static_cast<int>(fastSpeed)) + " px/s), Paddle: +" + std::to_string(static_cast<int>(paddleBonus)) + "%, Duration: " + std::to_string(static_cast<int>(duration)) + "s";
        }
        case PowerUpType::ExtraLife:
            switch (level)
            {
                case 1: return "+1 Life | Cap: 4 lives (Unlocks 1st Yellow heart)";
                case 2: return "+2 Lives | Cap: 5 lives (Up to 2 Yellow hearts)";
                case 3: return "+3 Lives | Cap: 6 lives (3 Yellow hearts)";
                case 4: return "+4 Lives | Cap: 7 lives (Unlocks 1st Green heart)";
                case 5: return "+6 Lives | Cap: 9 lives (3 Green hearts max)";
                default: return "+1 Life | Cap: 4 lives";
            }
        case PowerUpType::BigBall:
        {
            float scale = (m_big.BaseScale + (level - 1) * m_big.ScaleBonusPerLevel) * 100.0f;
            float duration = m_big.BaseDuration + (level - 1) * m_big.DurationPerLevel;
            return "Scale: " + std::to_string(static_cast<int>(scale)) + "%, Duration: " + std::to_string(static_cast<int>(duration)) + "s (Crushes metal & 1-hit kills)";
        }
        case PowerUpType::FireBall:
        {
            float radius = m_fireBall.BaseAoERadius + (level - 1) * m_fireBall.AoERadiusPerLevel;
            float scale = (m_fireBall.BaseScale + (level - 1) * m_fireBall.ScaleBonusPerLevel) * 100.0f;
            return "AoE Radius: " + std::to_string(static_cast<int>(radius)) + " px, Scale: " + std::to_string(static_cast<int>(scale)) + "%";
        }
        case PowerUpType::StickyPaddle:
        {
            float duration = m_sticky.BaseDuration + (level - 1) * m_sticky.DurationPerLevel;
            float boost = m_sticky.BaseBoostPercent + (level - 1) * m_sticky.BoostPercentPerLevel;
            return "Duration: " + std::to_string(static_cast<int>(duration)) + "s, Rhythm Boost: +" + std::to_string(static_cast<int>(boost)) + "% speed (3s hold)";
        }
        case PowerUpType::BottomBarrier:
        {
            int charges = m_barrier.BaseCharges + (level - 1) * m_barrier.ChargesPerLevel;
            float duration = m_barrier.BaseDuration + (level - 1) * m_barrier.DurationPerLevel;
            return "Charges: " + std::to_string(charges) + " saves, Duration: " + std::to_string(static_cast<int>(duration)) + "s";
        }
        case PowerUpType::MagnetPaddle:
        {
            float duration = m_magnet.BaseDuration + (level - 1) * m_magnet.DurationPerLevel;
            float ballPull = m_magnet.BaseBallPullForce + (level - 1) * m_magnet.BallPullForcePerLevel;
            float capsulePull = m_magnet.BasePullSpeed + (level - 1) * m_magnet.PullSpeedPerLevel;
            return "Duration: " + std::to_string(static_cast<int>(duration)) + "s, Ball Pull: " + std::to_string(static_cast<int>(ballPull)) + " px/s^2, Capsule: " + std::to_string(static_cast<int>(capsulePull)) + " px/s";
        }
        case PowerUpType::GhostBall:
        {
            float duration = m_ghost.BaseDuration + (level - 1) * m_ghost.DurationPerLevel;
            int dmg = (level >= 5 ? 3 : (level >= 3 ? 2 : 1));
            return "Duration: " + std::to_string(static_cast<int>(duration)) + "s, Damage: " + std::to_string(dmg) + " dmg (Immortal & Selective Phase)";
        }
        case PowerUpType::ItemRegen:
        {
            float cd = m_itemRegen.BaseCooldown - (level - 1) * m_itemRegen.CooldownReductionPerLevel;
            return "Cooldown: " + std::to_string(static_cast<int>(cd)) + "s";
        }
        default:
            return "";
    }
}

std::string PowerUpManager::GetCurrentTierInfo(PowerUpType type) const
{
    return GetTierInfoForLevel(type, GetLevel(type));
}

std::string PowerUpManager::GetNextTierInfo(PowerUpType type) const
{
    int lvl = GetLevel(type);
    int maxLvl = GetMaxLevel(type);
    if (lvl >= maxLvl)
    {
        return "MAX LEVEL REACHED";
    }

    switch (type)
    {
        case PowerUpType::MultiBall:
            return "Next: +" + std::to_string(m_multiBall.GetBallsToSpawn() + 1) + " balls per split";
        case PowerUpType::ExpandPaddle:
        {
            int nextLvl = lvl + 1;
            std::string extra = (nextLvl == 3 || nextLvl == 5) ? ", +1 lucky drop count" : "";
            return "Next: +20% width, +2s duration, +10% drop chance" + extra;
        }
        case PowerUpType::ShrinkPaddle:
        {
            int nextLvl = lvl + 1;
            std::string extra = (nextLvl == 3 || nextLvl == 5) ? ", +1 lucky drop count" : "";
            return "Next: +20% paddle speed, +2s duration, +10% drop chance" + extra;
        }
        case PowerUpType::Storm:
            if (lvl == 1) return "Next: +1 strike (2 total)";
            if (lvl == 2) return "Next: +1 strike (3 total)";
            if (lvl == 3) return "Next: upgraded damage (3 hits/strike)";
            return "Next: Tempest Mode (10s continuous lightning barrage)";
        case PowerUpType::TempoBall:
            return "Next: +" + std::to_string(static_cast<int>(m_tempo.SpeedMultiplierPerLevel * 100.0f)) + "% ball speed, +" + std::to_string(static_cast<int>(m_tempo.PaddleSpeedBonusPerLevel * 100.0f)) + "% paddle speed, +" + std::to_string(static_cast<int>(m_tempo.DurationPerLevel)) + "s duration";
        case PowerUpType::ExtraLife:
            if (lvl == 1) return "Next: +2 lives per capsule, Cap 5 lives";
            if (lvl == 2) return "Next: +3 lives per capsule, Cap 6 lives (3 Yellow hearts)";
            if (lvl == 3) return "Next: +4 lives per capsule, Cap 7 lives (1st Green heart)";
            return "Next: +6 lives per capsule, Cap 9 lives (3 Green hearts)";
        case PowerUpType::BigBall:
            return "Next: +" + std::to_string(static_cast<int>(m_big.DurationPerLevel)) + "s duration, +" + std::to_string(static_cast<int>(m_big.ScaleBonusPerLevel * 100.0f)) + "% size";
        case PowerUpType::FireBall:
            return "Next: +" + std::to_string(static_cast<int>(m_fireBall.AoERadiusPerLevel)) + " px radius, +" + std::to_string(static_cast<int>(m_fireBall.ScaleBonusPerLevel * 100.0f)) + "% size";
        case PowerUpType::StickyPaddle:
            return "Next: +15% rhythm launch boost, +2s duration";
        case PowerUpType::BottomBarrier:
            return "Next: +1 charge save, +" + std::to_string(static_cast<int>(m_barrier.DurationPerLevel)) + "s duration";
        case PowerUpType::MagnetPaddle:
            return "Next: +80 px/s^2 ball pull force, +70 px/s capsule pull, +2.5s duration";
        case PowerUpType::GhostBall:
            if (lvl == 2) return "Next: +1 damage (2 dmg total), +1s duration";
            if (lvl == 4) return "Next: +1 damage (3 dmg total), +1s duration";
            return "Next: +" + std::to_string(static_cast<int>(m_ghost.DurationPerLevel)) + "s duration";
        case PowerUpType::ItemRegen:
            return "Next: -" + std::to_string(static_cast<int>(m_itemRegen.CooldownReductionPerLevel)) + "s cooldown reduction";
        default:
            return "";
    }
}

void PowerUpManager::SyncAllStatsToLevel(PowerUpType type, int level)
{
    const int l5 = std::clamp(level, 1, 5);
    const int l6 = std::clamp(level, 1, 6);
    switch (type)
    {
        case PowerUpType::MultiBall:
            m_multiBall.ExtraBallsLevel = l5;
            m_multiBall.MaxCapLevel = l5;
            break;
        case PowerUpType::ExpandPaddle:
            m_expand.DurationLevel = l5;
            m_expand.SizeLevel = l5;
            m_expand.DropLevel = l5;
            break;
        case PowerUpType::ShrinkPaddle:
            m_shrink.DurationLevel = l5;
            m_shrink.DropLevel = l5;
            m_shrink.SpeedLevel = l5;
            break;
        case PowerUpType::Storm:
            m_storm.StrikesLevel = l5;
            m_storm.DamageLevel = l5;
            m_storm.PassiveLevel = l5;
            break;
        case PowerUpType::TempoBall:
            m_tempo.DurationLevel = l5;
            m_tempo.BallSpeedLevel = l5;
            m_tempo.PaddleSpeedLevel = l5;
            break;
        case PowerUpType::ExtraLife:
            m_life.CapLevel = (l5 >= 5) ? 6 : l5;
            m_life.LivesGrantedLevel = l5;
            break;
        case PowerUpType::BigBall:
            m_big.RadiusLevel = l5;
            m_big.DurationLevel = l6;
            break;
        case PowerUpType::FireBall:
            m_fireBall.AoELevel = l5;
            m_fireBall.DamageLevel = l5;
            m_fireBall.DurationLevel = l5;
            break;
        case PowerUpType::StickyPaddle:
            m_sticky.DurationLevel = l5;
            m_sticky.BoostLevel = l5;
            m_sticky.PerforationLevel = l5;
            break;
        case PowerUpType::BottomBarrier:
            m_barrier.DurationLevel = l5;
            m_barrier.ChargesLevel = l5;
            break;
        case PowerUpType::MagnetPaddle:
            m_magnet.DurationLevel = l5;
            m_magnet.ItemPullLevel = l5;
            m_magnet.BallPullLevel = l5;
            break;
        case PowerUpType::GhostBall:
            m_ghost.BallDurationLevel = l5;
            m_ghost.PaddleDurationLevel = l5;
            m_ghost.PerforationLevel = l6;
            break;
        case PowerUpType::ItemRegen:
            m_itemRegen.CooldownLevel = l5;
            break;
        case PowerUpType::ShieldBarrier:
            m_paddleShield.DurationLevel = l5;
            break;
        case PowerUpType::RepairKit:
            m_repairKit.HealLevel = l5;
            m_repairKit.BonusShieldLevel = l5;
            break;
        default:
            break;
    }
}

void PowerUpManager::RecomputeOverallLevel(PowerUpType type)
{
    const int count = GetStatCount(type);
    if (count <= 0) return;
    int sum = 0;
    for (int i = 0; i < count; ++i)
    {
        sum += std::min(5, GetStatLevel(type, i));
    }
    const int avg = std::clamp((sum + count / 2) / count, 1, 5);
    SetPersistedLevel(type, avg);
    switch (type)
    {
        case PowerUpType::MultiBall:     m_multiBall.Level = avg; break;
        case PowerUpType::ExpandPaddle:  m_expand.Level = avg; break;
        case PowerUpType::ShrinkPaddle:  m_shrink.Level = avg; break;
        case PowerUpType::Storm:         m_storm.Level = avg; break;
        case PowerUpType::TempoBall:     m_tempo.Level = avg; break;
        case PowerUpType::ExtraLife:     m_life.Level = avg; break;
        case PowerUpType::BigBall:       m_big.Level = avg; break;
        case PowerUpType::FireBall:      m_fireBall.Level = avg; break;
        case PowerUpType::StickyPaddle:  m_sticky.Level = avg; break;
        case PowerUpType::BottomBarrier: m_barrier.Level = avg; break;
        case PowerUpType::MagnetPaddle:  m_magnet.Level = avg; break;
        case PowerUpType::GhostBall:     m_ghost.Level = avg; break;
        case PowerUpType::ItemRegen:     m_itemRegen.Level = avg; break;
        case PowerUpType::ShieldBarrier: m_paddleShield.Level = avg; break;
        case PowerUpType::RepairKit:     m_repairKit.Level = avg; break;
        default: break;
    }
}

int PowerUpManager::GetStatCount(PowerUpType type) const
{
    switch (type)
    {
        case PowerUpType::Storm:
        case PowerUpType::FireBall:
        case PowerUpType::StickyPaddle:
        case PowerUpType::MagnetPaddle:
        case PowerUpType::GhostBall:
        case PowerUpType::TempoBall:
        case PowerUpType::ExpandPaddle:
        case PowerUpType::ShrinkPaddle:
            return 3;
        case PowerUpType::BigBall:
        case PowerUpType::MultiBall:
        case PowerUpType::BottomBarrier:
        case PowerUpType::ExtraLife:
        case PowerUpType::RepairKit:
            return 2;
        case PowerUpType::ItemRegen:
        case PowerUpType::ShieldBarrier:
            return 1;
        default:
            return 0;
    }
}

int PowerUpManager::GetStatMaxLevel(PowerUpType type, int statIndex) const
{
    if (type == PowerUpType::BigBall && statIndex == 1) return 6;
    if (type == PowerUpType::GhostBall && statIndex == 2) return 6;
    if (type == PowerUpType::ExtraLife && statIndex == 0) return 6;
    return 5;
}

int PowerUpManager::GetStatLevel(PowerUpType type, int statIndex) const
{
    switch (type)
    {
        case PowerUpType::Storm:
            return (statIndex == 0) ? m_storm.StrikesLevel : (statIndex == 1 ? m_storm.DamageLevel : m_storm.PassiveLevel);
        case PowerUpType::FireBall:
            return (statIndex == 0) ? m_fireBall.AoELevel : (statIndex == 1 ? m_fireBall.DamageLevel : m_fireBall.DurationLevel);
        case PowerUpType::BigBall:
            return (statIndex == 0) ? m_big.RadiusLevel : m_big.DurationLevel;
        case PowerUpType::MultiBall:
            return (statIndex == 0) ? m_multiBall.ExtraBallsLevel : m_multiBall.MaxCapLevel;
        case PowerUpType::StickyPaddle:
            return (statIndex == 0) ? m_sticky.DurationLevel : (statIndex == 1 ? m_sticky.BoostLevel : m_sticky.PerforationLevel);
        case PowerUpType::BottomBarrier:
            return (statIndex == 0) ? m_barrier.DurationLevel : m_barrier.ChargesLevel;
        case PowerUpType::MagnetPaddle:
            return (statIndex == 0) ? m_magnet.DurationLevel : (statIndex == 1 ? m_magnet.ItemPullLevel : m_magnet.BallPullLevel);
        case PowerUpType::GhostBall:
            return (statIndex == 0) ? m_ghost.BallDurationLevel : (statIndex == 1 ? m_ghost.PaddleDurationLevel : m_ghost.PerforationLevel);
        case PowerUpType::TempoBall:
            return (statIndex == 0) ? m_tempo.DurationLevel : (statIndex == 1 ? m_tempo.BallSpeedLevel : m_tempo.PaddleSpeedLevel);
        case PowerUpType::ExpandPaddle:
            return (statIndex == 0) ? m_expand.DurationLevel : (statIndex == 1 ? m_expand.SizeLevel : m_expand.DropLevel);
        case PowerUpType::ShrinkPaddle:
            return (statIndex == 0) ? m_shrink.DurationLevel : (statIndex == 1 ? m_shrink.DropLevel : m_shrink.SpeedLevel);
        case PowerUpType::ExtraLife:
            return (statIndex == 0) ? m_life.CapLevel : m_life.LivesGrantedLevel;
        case PowerUpType::ItemRegen:
            return m_itemRegen.CooldownLevel;
        case PowerUpType::ShieldBarrier:
            return m_paddleShield.DurationLevel;
        case PowerUpType::RepairKit:
            return (statIndex == 0) ? m_repairKit.HealLevel : m_repairKit.BonusShieldLevel;
        default:
            return 1;
    }
}

void PowerUpManager::SetStatLevel(PowerUpType type, int statIndex, int level)
{
    if (statIndex < 0 || statIndex >= GetStatCount(type)) return;
    const int clamped = std::clamp(level, 1, GetStatMaxLevel(type, statIndex));
    switch (type)
    {
        case PowerUpType::Storm:
            if (statIndex == 0) m_storm.StrikesLevel = clamped;
            else if (statIndex == 1) m_storm.DamageLevel = clamped;
            else m_storm.PassiveLevel = clamped;
            break;
        case PowerUpType::FireBall:
            if (statIndex == 0) m_fireBall.AoELevel = clamped;
            else if (statIndex == 1) m_fireBall.DamageLevel = clamped;
            else m_fireBall.DurationLevel = clamped;
            break;
        case PowerUpType::BigBall:
            if (statIndex == 0) m_big.RadiusLevel = clamped;
            else m_big.DurationLevel = clamped;
            break;
        case PowerUpType::MultiBall:
            if (statIndex == 0) m_multiBall.ExtraBallsLevel = clamped;
            else m_multiBall.MaxCapLevel = clamped;
            break;
        case PowerUpType::StickyPaddle:
            if (statIndex == 0) m_sticky.DurationLevel = clamped;
            else if (statIndex == 1) m_sticky.BoostLevel = clamped;
            else m_sticky.PerforationLevel = clamped;
            break;
        case PowerUpType::BottomBarrier:
            if (statIndex == 0) m_barrier.DurationLevel = clamped;
            else m_barrier.ChargesLevel = clamped;
            break;
        case PowerUpType::MagnetPaddle:
            if (statIndex == 0) m_magnet.DurationLevel = clamped;
            else if (statIndex == 1) m_magnet.ItemPullLevel = clamped;
            else m_magnet.BallPullLevel = clamped;
            break;
        case PowerUpType::GhostBall:
            if (statIndex == 0) m_ghost.BallDurationLevel = clamped;
            else if (statIndex == 1) m_ghost.PaddleDurationLevel = clamped;
            else m_ghost.PerforationLevel = clamped;
            break;
        case PowerUpType::TempoBall:
            if (statIndex == 0) m_tempo.DurationLevel = clamped;
            else if (statIndex == 1) m_tempo.BallSpeedLevel = clamped;
            else m_tempo.PaddleSpeedLevel = clamped;
            break;
        case PowerUpType::ExpandPaddle:
            if (statIndex == 0) m_expand.DurationLevel = clamped;
            else if (statIndex == 1) m_expand.SizeLevel = clamped;
            else m_expand.DropLevel = clamped;
            break;
        case PowerUpType::ShrinkPaddle:
            if (statIndex == 0) m_shrink.DurationLevel = clamped;
            else if (statIndex == 1) m_shrink.DropLevel = clamped;
            else m_shrink.SpeedLevel = clamped;
            break;
        case PowerUpType::ExtraLife:
            if (statIndex == 0) m_life.CapLevel = clamped;
            else m_life.LivesGrantedLevel = clamped;
            break;
        case PowerUpType::ItemRegen:
            m_itemRegen.CooldownLevel = clamped;
            break;
        case PowerUpType::ShieldBarrier:
            m_paddleShield.DurationLevel = clamped;
            break;
        case PowerUpType::RepairKit:
            if (statIndex == 0) m_repairKit.HealLevel = clamped;
            else m_repairKit.BonusShieldLevel = clamped;
            break;
        default:
            break;
    }
    RecomputeOverallLevel(type);
    SaveToPrefs();
}

int PowerUpManager::GetStatUpgradeCost(PowerUpType type, int statIndex) const
{
    const int curLvl = GetStatLevel(type, statIndex);
    int base = 75;
    switch (type)
    {
        case PowerUpType::ExtraLife:     base = 120; break;
        case PowerUpType::FireBall:
        case PowerUpType::GhostBall:     base = 95;  break;
        case PowerUpType::Storm:
        case PowerUpType::BigBall:
        case PowerUpType::BottomBarrier: base = 90;  break;
        case PowerUpType::StickyPaddle:  base = 85;  break;
        default:                         base = 75;  break;
    }
    return base * curLvl;
}

bool PowerUpManager::CanUpgradeStat(PowerUpType type, int statIndex) const
{
    if (statIndex < 0 || statIndex >= GetStatCount(type)) return false;
    if (GetStatLevel(type, statIndex) >= GetStatMaxLevel(type, statIndex)) return false;
    return m_coins >= GetStatUpgradeCost(type, statIndex);
}

bool PowerUpManager::UpgradeStat(PowerUpType type, int statIndex)
{
    if (!CanUpgradeStat(type, statIndex)) return false;
    m_coins -= GetStatUpgradeCost(type, statIndex);
    SetStatLevel(type, statIndex, GetStatLevel(type, statIndex) + 1);
    return true;
}

PowerUpStatInfo PowerUpManager::GetStatInfo(PowerUpType type, int statIndex) const
{
    PowerUpStatInfo info;
    info.Level = GetStatLevel(type, statIndex);
    info.MaxLevel = GetStatMaxLevel(type, statIndex);
    info.UpgradeCost = GetStatUpgradeCost(type, statIndex);

    auto fmtFor = [&](int lvl) -> std::string {
        const int i5 = std::clamp(lvl, 1, 5) - 1;
        const int i6 = std::clamp(lvl, 1, 6) - 1;
        switch (type)
        {
            case PowerUpType::Storm:
                if (statIndex == 0) { static constexpr int v[5]={1,2,3,4,5}; return std::to_string(v[i5]) + " strikes"; }
                if (statIndex == 1) { static constexpr int v[5]={2,3,4,5,6}; return std::to_string(v[i5]) + " dmg"; }
                { static constexpr int c[5]={15,18,21,24,27}; static constexpr int d[5]={5,7,10,12,15}; return std::to_string(c[i5]) + "% / " + std::to_string(d[i5]) + "s"; }
            case PowerUpType::FireBall:
                if (statIndex == 0) { static constexpr int v[5]={110,135,160,185,210}; return std::to_string(v[i5]) + " px"; }
                if (statIndex == 1) { static constexpr int v[5]={2,3,4,5,6}; return std::to_string(v[i5]) + " dmg"; }
                { static constexpr int v[5]={6,8,12,14,20}; return std::to_string(v[i5]) + "s"; }
            case PowerUpType::BigBall:
                if (statIndex == 0) { static constexpr int v[5]={100,125,150,175,200}; return "+" + std::to_string(v[i5]) + "%"; }
                { static constexpr int v[6]={10,12,15,17,19,24}; return std::to_string(v[i6]) + "s"; }
            case PowerUpType::MultiBall:
                if (statIndex == 0) { static constexpr int v[5]={2,3,4,5,6}; return "+" + std::to_string(v[i5]) + " balls"; }
                { static constexpr int v[5]={12,13,14,15,20}; return "Cap " + std::to_string(v[i5]); }
            case PowerUpType::StickyPaddle:
                if (statIndex == 0) { static constexpr int v[5]={12,14,16,18,20}; return std::to_string(v[i5]) + "s"; }
                if (statIndex == 1) { static constexpr int v[5]={25,40,55,70,85}; return "+" + std::to_string(v[i5]) + "%"; }
                return "<= " + std::to_string(i5 + 1) + " HP";
            case PowerUpType::BottomBarrier:
                if (statIndex == 0) { if (i5 >= 4) return "INFINITE"; static constexpr int v[4]={15,20,25,30}; return std::to_string(v[i5]) + "s"; }
                return std::to_string(i5 + 1) + " charges";
            case PowerUpType::MagnetPaddle:
                if (statIndex == 0) { static constexpr int v[5]={10,12,15,17,20}; return std::to_string(v[i5]) + "s"; }
                if (statIndex == 1) { static constexpr int v[5]={380,480,580,700,840}; return std::to_string(v[i5]) + " px/s"; }
                { static constexpr int v[5]={240,360,500,680,920}; return std::to_string(v[i5]) + " force"; }
            case PowerUpType::GhostBall:
                if (statIndex == 0) { static constexpr int v[5]={5,6,7,8,10}; return std::to_string(v[i5]) + "s"; }
                if (statIndex == 1) { static constexpr int v[5]={5,6,7,8,10}; return std::to_string(v[i5]) + "s"; }
                { static constexpr int v[6]={2,3,5,6,7,9}; return std::to_string(v[i6]) + " pierce"; }
            case PowerUpType::TempoBall:
                if (statIndex == 0) { static constexpr int v[5]={10,11,13,14,16}; return std::to_string(v[i5]) + "s"; }
                if (statIndex == 1) { static constexpr int v[5]={60,80,100,120,140}; return "+" + std::to_string(v[i5]) + "%"; }
                { static constexpr int v[5]={10,20,30,40,50}; return "+" + std::to_string(v[i5]) + "%"; }
            case PowerUpType::ExpandPaddle:
                if (statIndex == 0) { static constexpr int v[5]={10,12,15,17,20}; return std::to_string(v[i5]) + "s"; }
                if (statIndex == 1) { static constexpr int v[5]={20,40,60,80,100}; return "+" + std::to_string(v[i5]) + "%"; }
                { static constexpr int p[5]={10,20,30,40,50}; static constexpr int c[5]={1,1,2,2,3}; return std::to_string(p[i5]) + "% (cap " + std::to_string(c[i5]) + ")"; }
            case PowerUpType::ShrinkPaddle:
                if (statIndex == 0) { static constexpr int v[5]={10,12,15,17,20}; return std::to_string(v[i5]) + "s"; }
                if (statIndex == 1) { static constexpr int p[5]={10,20,30,40,50}; static constexpr int c[5]={1,1,2,2,3}; return std::to_string(p[i5]) + "% (cap " + std::to_string(c[i5]) + ")"; }
                { static constexpr int v[5]={20,40,60,80,100}; return "+" + std::to_string(v[i5]) + "%"; }
            case PowerUpType::ExtraLife:
                if (statIndex == 0) { static constexpr int v[6]={4,5,6,7,8,9}; return "Cap " + std::to_string(v[i6]); }
                { static constexpr int v[5]={1,2,3,4,6}; return "+" + std::to_string(v[i5]) + " lives"; }
            case PowerUpType::ItemRegen:
                { static constexpr int v[5]={30,26,23,19,15}; return std::to_string(v[i5]) + "s"; }
            case PowerUpType::ShieldBarrier:
                { static constexpr int v[5]={10,12,15,17,20}; return std::to_string(v[i5]) + "s"; }
            case PowerUpType::RepairKit:
                if (statIndex == 0) { static constexpr int v[5]={30,40,55,70,100}; return "+" + std::to_string(v[i5]) + " HP"; }
                { static constexpr int v[5]={0,10,20,30,45}; return "+" + std::to_string(v[i5]) + " SHD"; }
            default:
                return "";
        }
    };

    switch (type)
    {
        case PowerUpType::Storm:
            info.Name = (statIndex == 0) ? "STRIKES" : (statIndex == 1 ? "DAMAGE" : "OVERCHARGE"); break;
        case PowerUpType::FireBall:
            info.Name = (statIndex == 0) ? "AOE RADIUS" : (statIndex == 1 ? "EXPLOSION DMG" : "IGNITE DURATION"); break;
        case PowerUpType::BigBall:
            info.Name = (statIndex == 0) ? "RADIUS" : "DURATION"; break;
        case PowerUpType::MultiBall:
            info.Name = (statIndex == 0) ? "EXTRA BALLS" : "MAX BALL CAP"; break;
        case PowerUpType::StickyPaddle:
            info.Name = (statIndex == 0) ? "DURATION" : (statIndex == 1 ? "RHYTHM BOOST" : "BOOST PIERCE"); break;
        case PowerUpType::BottomBarrier:
            info.Name = (statIndex == 0) ? "DURATION" : "CHARGES"; break;
        case PowerUpType::MagnetPaddle:
            info.Name = (statIndex == 0) ? "DURATION" : (statIndex == 1 ? "ITEM PULL" : "BALL PULL"); break;
        case PowerUpType::GhostBall:
            info.Name = (statIndex == 0) ? "BALL DURATION" : (statIndex == 1 ? "PADDLE DURATION" : "PERFORATION"); break;
        case PowerUpType::TempoBall:
            info.Name = (statIndex == 0) ? "DURATION" : (statIndex == 1 ? "BALL SPEED" : "PADDLE SPEED"); break;
        case PowerUpType::ExpandPaddle:
            info.Name = (statIndex == 0) ? "DURATION" : (statIndex == 1 ? "SIZE" : "DROP BONUS"); break;
        case PowerUpType::ShrinkPaddle:
            info.Name = (statIndex == 0) ? "DURATION" : (statIndex == 1 ? "DROP BONUS" : "PADDLE SPEED"); break;
        case PowerUpType::ExtraLife:
            info.Name = (statIndex == 0) ? "LIFE CAP" : "LIVES GRANTED"; break;
        case PowerUpType::ItemRegen:
            info.Name = "COOLDOWN"; break;
        case PowerUpType::ShieldBarrier:
            info.Name = "DURATION"; break;
        case PowerUpType::RepairKit:
            info.Name = (statIndex == 0) ? "HULL REPAIR" : "BONUS SHIELD"; break;
        default:
            info.Name = "STAT"; break;
    }

    info.CurrentValue = fmtFor(info.Level);
    info.NextValue = (info.Level < info.MaxLevel) ? fmtFor(info.Level + 1) : "MAX";
    return info;
}

std::vector<PowerUpStatInfo> PowerUpManager::GetAllStatInfo(PowerUpType type) const
{
    std::vector<PowerUpStatInfo> result;
    const int count = GetStatCount(type);
    result.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
    {
        result.push_back(GetStatInfo(type, i));
    }
    return result;
}
