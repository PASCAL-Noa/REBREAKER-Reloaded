#include "Scenes/StoryScene.h"
#include "Story/StoryRenderHelpers.h"
#include "Story/Boss/BossArchetypes.h"
#include "Core/AchievementManager.h"
#include "Core/GameRules.h"
#include "Math/Physics.h"
#include "TweenEffects/TweenEffects.h"
#include "ECS/Systems/BallSystem.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/BallComponent.h"
#include "ECS/Components/BoxCollider.h"
#include "ECS/Components/CircleCollider.h"
#include "ECS/Components/RigidBody.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/BrickComponent.h"
#include "Factories/BrickFactory.h"
#include "AudioMixer.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

using namespace StoryHelpers;

Entity StoryScene::SpawnBoss(const Vector2f& position, BossArchetype archetype, float maxHealth)
{
    BossCombatContext initCtx{};
    initCtx.CombatActive = false;
    BossArchetypeFactory::BuildBoss(m_bossFsm, archetype, position, maxHealth, initCtx);
    const auto& rt = m_bossFsm.GetRuntime();

    m_bossEntity = m_registry.CreateEntity();
    m_registry.AddComponent<Transform2D>(m_bossEntity, Transform2D{rt.CurrentPosition, 0.0f, Vector2f{1.0f, 1.0f}});
    // Keep boss collider as trigger so PhysicsSystem doesn't double-bounce before our impact resolver separates it
    m_registry.AddComponent<BoxCollider>(m_bossEntity, BoxCollider{rt.HullSize, Vector2f{0.0f, 0.0f}, true, true});
    m_registry.AddComponent<RigidBody>(m_bossEntity, RigidBody{Vector2f{0.0f, 0.0f}, 1.0f, 1.0f, true});

    BossComponent boss{};
    boss.Archetype = rt.Archetype;
    boss.Name = rt.Name;
    boss.Title = rt.Title;
    boss.PrimaryColor = rt.PrimaryColor;
    boss.AccentColor = rt.AccentColor;
    boss.BasePosition = rt.BasePosition;
    boss.CurrentPosition = rt.CurrentPosition;
    boss.MaxHealth = rt.MaxHealth;
    boss.CurrentHealth = rt.CurrentHealth;
    boss.Phase = rt.Phase;
    boss.WeakPoint.RelativeOffset = rt.WeakPointOffset;
    boss.WeakPoint.Radius = rt.WeakPointRadius;
    m_registry.AddComponent<BossComponent>(m_bossEntity, boss);

    if (mp_context)
    {
        ProcessBossCombatOutput(initCtx, *mp_context);
    }
    return m_bossEntity;
}

void StoryScene::SyncBossEntityFromRuntime()
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    const auto& rt = m_bossFsm.GetRuntime();

    if (m_registry.HasComponent<Transform2D>(m_bossEntity))
    {
        m_registry.GetComponent<Transform2D>(m_bossEntity).Position =
            rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset};
    }
    if (m_registry.HasComponent<BossComponent>(m_bossEntity))
    {
        auto& bc = m_registry.GetComponent<BossComponent>(m_bossEntity);
        bc.CurrentPosition = rt.CurrentPosition;
        bc.MaxHealth = rt.MaxHealth;
        bc.CurrentHealth = rt.CurrentHealth;
        bc.Phase = rt.Phase;
        bc.DamageFlashTimer = rt.DamageFlashTimer;
        bc.ShieldBarrierActive = rt.ShieldBarrierActive;
        bc.ActiveShieldBricks = rt.ActiveShieldBricks;
        bc.PhaseBannerTimer = rt.PhaseBannerTimer;
        bc.PhaseBannerText = rt.PhaseBannerText;
        bc.DefeatTimer = rt.DefeatTimer;
        bc.DefeatCinematicComplete = rt.DefeatCinematicComplete;
    }
}

void StoryScene::SpawnBossShieldBricks(int count, float yPos, uint8_t armorTier)
{
    m_bossShieldBricks.clear();
    const auto& theme = StoryData::GetThemeForChapter(m_currentChapterIndex);
    const float brickW = 78.0f;
    const float spacing = 14.0f;
    const float startX = -((count - 1) * (brickW + spacing)) * 0.5f;

    for (int i = 0; i < count; ++i)
    {
        const Vector2f pos{startX + static_cast<float>(i) * (brickW + spacing), yPos};
        Entity b = BrickFactory::Create(m_registry, pos.X, pos.Y, BrickType::Hard, false, m_brickTexId, armorTier);
        if (m_registry.HasComponent<SpriteComponent>(b))
        {
            m_registry.GetComponent<SpriteComponent>(b).Tint = theme.PrimaryAccent;
        }
        BeginBrickDescent(b, pos.Y, 240.0f, 380.0f);
        m_bossShieldBricks.push_back(b);
        m_brickCount++;
    }

    auto& rt = m_bossFsm.GetRuntime();
    rt.ActiveShieldBricks = count;
    rt.ShieldBarrierActive = (count > 0);
}

void StoryScene::SpawnBossBullet(const Vector2f& pos, const Vector2f& vel, float damage, const Color& tint, float radius)
{
    Entity bullet = m_registry.CreateEntity();
    m_registry.AddComponent<Transform2D>(bullet, Transform2D{pos, 0.0f, Vector2f{1.0f, 1.0f}});
    m_registry.AddComponent<CircleCollider>(bullet, CircleCollider{radius, Vector2f{0.0f, 0.0f}, true, true});
    m_registry.AddComponent<RigidBody>(bullet, RigidBody{vel, 1.0f, 1.0f, true});

    BossProjectileComponent bpc{};
    bpc.Damage = damage;
    bpc.Radius = radius;
    bpc.Velocity = vel;
    bpc.IsDeflected = false;
    bpc.Lifetime = 6.0f;
    bpc.ColorTint = tint;

    m_registry.AddComponent<BossProjectileComponent>(bullet, bpc);
    m_bossBullets.push_back(bullet);
}

void StoryScene::TriggerBossLaser(float startX, float chargeDuration, float fireDuration, const Color& beamColor)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    if (!m_registry.HasComponent<BossComponent>(m_bossEntity)) return;

    auto& boss = m_registry.GetComponent<BossComponent>(m_bossEntity);
    BossLaserBeam beam{};
    beam.StartX = std::clamp(startX, -540.0f, 540.0f);
    beam.Width = 28.0f;
    beam.ChargeDuration = chargeDuration;
    beam.ChargeTimer = chargeDuration;
    beam.FireDuration = fireDuration;
    beam.FireTimer = 0.0f;
    beam.IsCharging = true;
    beam.IsFiring = false;
    beam.DamagePerSecond = 44.0f;
    beam.BeamColor = beamColor;

    boss.LaserBeams.push_back(beam);
}


// =============================================================================
// Boss State Machine Driver, Command Execution & True Impact Collision Resolver
// =============================================================================

void StoryScene::ProcessBossCombatOutput(const BossCombatContext& combatCtx, GameContext& context)
{
    for (const auto& proj : combatCtx.ProjectilesToSpawn)
    {
        SpawnBossBullet(proj.Position, proj.Velocity, proj.Damage, proj.ColorTint, proj.Radius);
    }
    for (const auto& ultOrb : combatCtx.UltimatePlasmaOrbsToSpawn)
    {
        SpawnBossUltimatePlasmaOrb(ultOrb);
    }
    if (!combatCtx.MeteorsToSpawn.empty() && IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.SpawnMeteors(combatCtx.MeteorsToSpawn);
    }
    for (const auto& beam : combatCtx.LasersToSpawn)
    {
        TriggerBossLaser(beam.StartX, beam.ChargeDuration, beam.FireDuration, beam.BeamColor);
    }
    for (const auto& hz : combatCtx.HazardsToSpawn)
    {
        SpawnHazardZone(hz.Position, hz.Size, hz.Effect, hz.Duration);
    }
    if (combatCtx.RequestShieldDeploy && combatCtx.ShieldCount > 0)
    {
        SpawnBossShieldBricks(combatCtx.ShieldCount, -135.0f, combatCtx.ShieldArmor);
    }
    if (combatCtx.RequestRepairDrop)
    {
        SpawnPowerUpCapsule(combatCtx.RepairDropPosition, PowerUpType::RepairKit);
    }
    if (combatCtx.RequestBonusMultiBallDrop)
    {
        const int liveBalls = mp_ballSystem ? static_cast<int>(mp_ballSystem->GetActiveBallCount()) : 1;
        const int cap = GetMaxSimultaneousBalls();
        const PowerUpType bonusType = (cap <= 0 || liveBalls < cap) ? PowerUpType::MultiBall : PowerUpType::FireBall;
        SpawnPowerUpCapsule(combatCtx.BonusDropPosition, bonusType);
        if (IsPlasmaDreadnoughtEncounter())
        {
            m_plasmaArena.EmitShockwave(combatCtx.BonusDropPosition, 12.0f, 84.0f, 0.40f, Color{110, 240, 255, 240}, 3.2f);
        }
    }
    if (combatCtx.RequestFormationShift && IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.TriggerFormationShift(-1);
    }
    if (combatCtx.TriggerChargeGroundSlam && IsPlasmaDreadnoughtEncounter())
    {
        const Vector2f slamPos = combatCtx.ChargeGroundSlamPos;
        // 1. Heavy screen shake + dual expanding ground-slam shockwaves + impact burst
        TweenEffects::Shake(m_registry, m_camera, 0.45f, 22.0f);
        TriggerPostProcessFlash(0.028f, 0.46f, Color{255, 75, 185, 255}, 0.20f, Color{95, 235, 255, 255});
        m_plasmaArena.EmitShockwave(slamPos, 24.0f, 420.0f, 0.52f, Color{255, 85, 195, 250}, 6.5f);
        m_plasmaArena.EmitShockwave(slamPos, 16.0f, 280.0f, 0.38f, Color{95, 240, 255, 245}, 4.5f);
        m_plasmaArena.EmitBurst(slamPos, Color{255, 110, 215, 255}, 36, 150.0f, 430.0f);

        // 2. Shake loose 4 tactical power-ups from the ceiling (5-item Plasma Boss pool!)
        static const PowerUpType kSlamDrops[5] = {
            PowerUpType::MultiBall, PowerUpType::ExpandPaddle, PowerUpType::BottomBarrier,
            PowerUpType::ExtraLife, PowerUpType::BigBall
        };
        const size_t baseIdx = static_cast<size_t>(std::abs(static_cast<int>(m_storyAnimTime * 7.0f))) % 5;
        const float dropXs[4] = {-440.0f, -155.0f, 155.0f, 440.0f};
        const float dropYs[4] = {-365.0f, -405.0f, -380.0f, -420.0f};
        SpawnPowerUpCapsule(Vector2f{dropXs[0], dropYs[0]}, PowerUpType::MultiBall);
        SpawnPowerUpCapsule(Vector2f{dropXs[1], dropYs[1]}, kSlamDrops[baseIdx]);
        SpawnPowerUpCapsule(Vector2f{dropXs[2], dropYs[2]}, PowerUpType::BigBall);
        SpawnPowerUpCapsule(Vector2f{dropXs[3], dropYs[3]}, kSlamDrops[(baseIdx + 2) % 5]);

        // 3. Dislodge 6 tumbling orbiting space bricks from the ceiling (explode on ball, paddle, or floor!)
        m_plasmaArena.SpawnFallingSpaceBricks(6);
    }
    if (combatCtx.TriggerPlasmaUltimateFlash && IsPlasmaDreadnoughtEncounter())
    {
        const Vector2f muzzle = m_bossFsm.GetRuntime().CurrentPosition + Vector2f{0.0f, 66.0f};
        m_plasmaArena.EmitShockwave(muzzle, 18.0f, 265.0f, 0.45f, Color{235, 85, 255, 250}, 6.0f);
        m_plasmaArena.EmitShockwave(muzzle, 12.0f, 185.0f, 0.34f, Color{95, 242, 255, 250}, 4.5f);
        m_plasmaArena.EmitShockwave(muzzle, 8.0f, 110.0f, 0.24f, Colors::White, 3.5f);
        m_plasmaArena.EmitBurst(muzzle, Color{105, 240, 255, 255}, 32, 160.0f, 410.0f);
        TweenEffects::Shake(m_registry, m_camera, 0.28f, 12.5f);
        TriggerPostProcessFlash(0.030f, 0.52f, Color{175, 55, 255, 255}, 0.22f, Color{95, 235, 255, 255});
    }
    if (combatCtx.HasMusicPitchChange)
    {
        m_activeMusicPitch = combatCtx.MusicPitchTarget;
        if (m_musicEnabled)
        {
            context.Audio.FadeMusicPitch(m_activeMusicPitch, 0.75f);
        }
    }
    for (const auto& vf : combatCtx.VisualFeedbacks)
    {
        SpawnExplosionParticles(vf.Position, vf.Tint, vf.ParticleCount);
        SpawnLightFlash(vf.Position, vf.Radius, vf.Tint, 2.1f, 0.35f);
        if (IsPlasmaDreadnoughtEncounter())
        {
            m_plasmaArena.EmitBurst(vf.Position, vf.Tint, std::min(22, vf.ParticleCount), 80.0f, 260.0f);
        }
        if (vf.CameraPulse)
        {
            TriggerCameraZoomPulse(0.35f, 3.8f, 0.055f);
        }
    }

    if (!m_audioEnabled)
    {
        return;
    }

    const BossArchetype arch = m_bossFsm.GetRuntime().Archetype;
    const bool isPlasma = (arch == BossArchetype::PlasmaCore);
    for (const auto& cue : combatCtx.AudioCues)
    {
        uint32_t sfxId = 0;
        switch (cue.Type)
        {
        case BossAudioCueType::IntroAppear:
            sfxId = (isPlasma && m_sfxGravityActivate != 0) ? m_sfxGravityActivate
                    : ((isPlasma && m_bossConductionSfxId != 0) ? m_bossConductionSfxId : m_bossWarningSfxId);
            break;
        case BossAudioCueType::PhaseShift:
            sfxId = (isPlasma && m_sfxPhaseShift != 0) ? m_sfxPhaseShift
                    : ((isPlasma && m_bossLightningSfxId != 0) ? m_bossLightningSfxId : m_bossWarningSfxId);
            break;
        case BossAudioCueType::TelegraphCharge:
        case BossAudioCueType::CannonCharge:
            sfxId = (isPlasma && m_sfxCannonCharge != 0) ? m_sfxCannonCharge
                    : ((isPlasma && m_bossConductionSfxId != 0) ? m_bossConductionSfxId : m_bossWarningSfxId);
            break;
        case BossAudioCueType::PlasmaShot:
            if (isPlasma && m_sfxPlasmaFire != 0) sfxId = m_sfxPlasmaFire;
            else if (isPlasma && m_bossPlasmaLaunchSfxId != 0) sfxId = m_bossPlasmaLaunchSfxId;
            else if (arch == BossArchetype::PyroCore && m_bossFireBurnSfxId != 0) sfxId = m_bossFireBurnSfxId;
            else sfxId = m_bossLaserSfxId;
            break;
        case BossAudioCueType::GravityFieldActivate:
            sfxId = (m_sfxGravityActivate != 0) ? m_sfxGravityActivate : m_bossConductionSfxId;
            break;
        case BossAudioCueType::GravityAttract:
            sfxId = (m_sfxGravityAttract != 0) ? m_sfxGravityAttract : m_bossConductionSfxId;
            break;
        case BossAudioCueType::GravityExpel:
            sfxId = (m_sfxGravityExpel != 0) ? m_sfxGravityExpel : m_bossHitSfxId;
            break;
        case BossAudioCueType::ShipCharge:
            sfxId = (m_sfxShipCharge != 0) ? m_sfxShipCharge : m_bossPlasmaLaunchSfxId;
            break;
        case BossAudioCueType::PaddleImpact:
            sfxId = (m_sfxPaddleImpact != 0) ? m_sfxPaddleImpact : m_bossHitSfxId;
            break;
        case BossAudioCueType::MeteorTrigger:
            sfxId = (m_sfxMeteorTrigger != 0) ? m_sfxMeteorTrigger : m_bossWarningSfxId;
            break;
        case BossAudioCueType::GravityShift:
            sfxId = (m_sfxGravityShift != 0) ? m_sfxGravityShift : m_bossConductionSfxId;
            break;
        case BossAudioCueType::LaserWarn:
            sfxId = m_bossWarningSfxId;
            break;
        case BossAudioCueType::SplitBurst:
            sfxId = (m_bossLightningSfxId != 0) ? m_bossLightningSfxId : m_bossHitSfxId;
            break;
        case BossAudioCueType::VulnerableOpen:
            sfxId = (m_repairSfxId != 0) ? m_repairSfxId : m_bossWarningSfxId;
            break;
        case BossAudioCueType::HitNormal:
            sfxId = (isPlasma && m_sfxHullHit != 0) ? m_sfxHullHit
                    : ((m_bounceSfxId != 0) ? m_bounceSfxId : m_bossHitSfxId);
            break;
        case BossAudioCueType::HitCritical:
            sfxId = (isPlasma && m_sfxCoreHit != 0) ? m_sfxCoreHit
                    : ((m_bossHitSfxId != 0) ? m_bossHitSfxId : m_explosionSfxId);
            break;
        case BossAudioCueType::HitInvincible:
            sfxId = (isPlasma && m_sfxInvincibleHit != 0) ? m_sfxInvincibleHit
                    : ((m_shieldAbsorbSfxId != 0) ? m_shieldAbsorbSfxId : m_bounceSfxId);
            break;
        case BossAudioCueType::SurvivalTick:
            sfxId = m_bossWarningSfxId;
            break;
        case BossAudioCueType::SelfDestructBoom:
            sfxId = (isPlasma && m_bossHitSfxId != 0) ? m_bossHitSfxId : m_bossDefeatSfxId;
            break;
        case BossAudioCueType::ShipDestruction:
        case BossAudioCueType::DefeatClimax:
            sfxId = (isPlasma && m_sfxShipDestroy != 0) ? m_sfxShipDestroy
                    : ((m_bossDefeatSfxId != 0) ? m_bossDefeatSfxId : m_explosionSfxId);
            break;
        case BossAudioCueType::BumperHit:
            sfxId = (m_sfxBumperHit != 0) ? m_sfxBumperHit : m_bounceSfxId;
            break;
        case BossAudioCueType::PowerUpSpawn:
            sfxId = (m_sfxPowerUpSpawn != 0) ? m_sfxPowerUpSpawn : m_repairSfxId;
            break;
        case BossAudioCueType::PowerUpPickup:
            sfxId = (m_repairSfxId != 0) ? m_repairSfxId : m_sfxPowerUpSpawn;
            break;
        case BossAudioCueType::None:
        default:
            break;
        }
        if (sfxId != 0)
        {
            context.Audio.PlaySfx(sfxId, cue.Volume, cue.Pitch);
        }
    }
}

void StoryScene::UpdateBoss(float dt, GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;

    // Update live shield brick tracking before ticking the State Machine
    int liveShields = 0;
    for (Entity sb : m_bossShieldBricks)
    {
        if (m_registry.IsAlive(sb) && m_registry.HasComponent<BrickComponent>(sb) &&
            m_registry.GetComponent<BrickComponent>(sb).HitPoints > 0)
        {
            liveShields++;
        }
    }
    auto& rt = m_bossFsm.GetRuntime();
    const bool hadBarrier = rt.ShieldBarrierActive;
    rt.ActiveShieldBricks = liveShields;
    rt.ShieldBarrierActive = (liveShields > 0);
    if (hadBarrier && !rt.ShieldBarrierActive)
    {
        SpawnExplosionParticles(rt.CurrentPosition + rt.WeakPointOffset, rt.PrimaryColor, 34);
        SpawnLightFlash(rt.CurrentPosition, 420.0f, rt.AccentColor, 2.0f, 0.3f);
        if (m_audioEnabled && m_bossHitSfxId != 0)
        {
            context.Audio.PlaySfx(m_bossHitSfxId, 78.0f, 1.3f);
        }
    }

    m_bossCombatScratch.ResetFrameCommands();
    m_bossCombatScratch.Dt = dt;
    m_bossCombatScratch.CombatActive = !IsCountdownActive() && !IsBallAttached() && !IsPaddleExploding() && !IsBallDying();
    if (m_registry.IsAlive(m_paddle) && m_registry.HasComponent<Transform2D>(m_paddle))
    {
        m_bossCombatScratch.PaddlePosition = m_registry.GetComponent<Transform2D>(m_paddle).Position;
    }

    m_bossFsm.Update(m_bossCombatScratch);
    const bool triggerExpel = m_bossCombatScratch.TriggerGravityExpel;
    auto& bossRt = m_bossFsm.GetRuntime();

    // Rising edge of Gravity Field Grab: IMMEDIATELY pull in 6 off-screen orbital bricks + 3 power-ups toward the boss!
    // Players can break the orbiting bricks or intercept Heart power-ups BEFORE the boss expels or absorbs them!
    static bool s_wasGravityAttracting = false;
    const bool isGravityAttracting = IsPlasmaDreadnoughtEncounter() && bossRt.GravityFieldActive && !bossRt.GravityFieldExpelling;
    if (isGravityAttracting && !s_wasGravityAttracting)
    {
        const Vector2f origin = bossRt.CurrentPosition;
        m_plasmaArena.SpawnFallingSpaceBricksRadial(origin, 6);
        static const PowerUpType kGrabDrops[5] = {
            PowerUpType::MultiBall, PowerUpType::ExpandPaddle, PowerUpType::BottomBarrier,
            PowerUpType::ExtraLife, PowerUpType::BigBall
        };
        const size_t idx = static_cast<size_t>(std::abs(static_cast<int>(m_storyAnimTime * 5.0f))) % 5;
        SpawnPowerUpCapsule(Vector2f{-760.0f, -260.0f}, PowerUpType::MultiBall);
        SpawnPowerUpCapsule(Vector2f{   0.0f, -490.0f}, PowerUpType::ExtraLife);
        SpawnPowerUpCapsule(Vector2f{ 760.0f, -260.0f}, kGrabDrops[idx]);
    }
    s_wasGravityAttracting = isGravityAttracting;

    // During Gravity Field attraction: pull active power-up capsules toward the boss!
    // If an ExtraLife (Heart) power-up reaches the boss, the boss absorbs it and REGENERATES HP with emerald VFX!
    if (isGravityAttracting)
    {
        const Vector2f bossPos = bossRt.CurrentPosition;
        m_registry.View<PowerUpComponent, Transform2D>([&](Entity e, PowerUpComponent& puc, Transform2D& tr) {
            if (!m_registry.IsAlive(e) || m_registry.IsPendingDestroy(e)) return;
            const Vector2f toBoss = bossPos - tr.Position;
            const float dist = toBoss.Length();
            if (dist > 1.0f)
            {
                tr.Position += (toBoss / dist) * (390.0f * dt);
            }
            if (dist < 68.0f && (puc.Type == PowerUpType::ExtraLife || puc.Type == PowerUpType::RepairKit))
            {
                m_registry.DestroyEntityDeferred(e);
                bossRt.CurrentHealth = std::min(bossRt.MaxHealth, bossRt.CurrentHealth + 25.0f);
                bossRt.RegenFlashTimer = 1.2f;
                bossRt.ArenaLightColor = Color{72, 255, 165, 255};
                bossRt.ArenaLightFlash = 0.75f;
                m_plasmaArena.EmitBurst(bossPos, Color{85, 255, 175, 255}, 28, 90.0f, 260.0f);
                m_plasmaArena.EmitShockwave(bossPos, 24.0f, 220.0f, 0.48f, Color{72, 255, 165, 245}, 5.0f);
                if (m_audioEnabled && m_repairSfxId != 0)
                {
                    context.Audio.PlaySfx(m_repairSfxId, 86.0f, 0.92f);
                }
            }
        });
    }
    const float expelSpeed = m_bossCombatScratch.GravityExpelSpeed;
    const bool checkShipCharge = m_bossCombatScratch.CheckShipChargePaddleHit;
    const float shipChargeDmg = m_bossCombatScratch.ShipChargeDamage;

    ProcessBossCombatOutput(m_bossCombatScratch, context);
    SyncBossEntityFromRuntime();

    if (IsPlasmaDreadnoughtEncounter() && !m_bossFsm.GetRuntime().IsDefeated())
    {
        UpdatePlasmaArenaCombat(dt, context, triggerExpel, expelSpeed, checkShipCharge, shipChargeDmg);
    }

    if (m_bossFsm.GetRuntime().DefeatCinematicComplete && !m_bossDefeated)
    {
        TriggerBossDefeat(context);
    }
}

void StoryScene::UpdatePlasmaArenaCombat(float dt, GameContext& context, bool triggerExpel, float expelSpeed,
                                         bool checkShipChargeHit, float shipChargeDamage)
{
    auto& rt = m_bossFsm.GetRuntime();
    const bool combatLive = !IsCountdownActive() && !IsBallAttached() && !IsPaddleExploding() && !IsBallDying();

    Vector2f paddlePos{0.0f, 300.0f};
    Vector2f paddleHalf{60.0f, 12.0f};
    float durabilityRatio = 1.0f;
    const bool hasPaddle = m_registry.IsAlive(m_paddle) &&
                           m_registry.HasComponent<Transform2D>(m_paddle) &&
                           m_registry.HasComponent<BoxCollider>(m_paddle);
    if (hasPaddle)
    {
        const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
        const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
        paddlePos = pTrans.Position;
        paddleHalf = pCol.GetEffectiveSize(pTrans.Scale) * 0.5f;
        if (m_registry.HasComponent<PaddleDurabilityComponent>(m_paddle))
        {
            durabilityRatio = m_registry.GetComponent<PaddleDurabilityComponent>(m_paddle).GetDurabilityRatio();
        }
    }

    // 1. Attack 3 (Paddle Charge + Phase 3 Deployed Mechanical Arm Swipe!) direct collision with paddle
    if (checkShipChargeHit && !rt.ChargeHitThisDive && hasPaddle && !IsPaddleExploding())
    {
        const Vector2f shipHitCenter = rt.CurrentPosition + Vector2f{0.0f, 12.0f};
        const float widthMult = (rt.ArmSwipeActive && rt.ArmSwipeDeploy > 0.35f) ? 0.88f : 0.50f;
        const Vector2f halfShip{rt.HullSize.X * widthMult, rt.HullSize.Y * 0.56f};
        const float dx = std::abs(shipHitCenter.X - paddlePos.X);
        const float dy = std::abs(shipHitCenter.Y - paddlePos.Y);
        if (dx <= (halfShip.X + paddleHalf.X) && dy <= (halfShip.Y + paddleHalf.Y))
        {
            rt.ChargeHitThisDive = true;
            m_plasmaArena.EmitBurst(paddlePos, Color{255, 85, 195, 255}, 36, 130.0f, 360.0f);
            m_plasmaArena.EmitShockwave(paddlePos, 18.0f, 165.0f, 0.40f, Color{255, 95, 195, 250}, 5.5f);
            TweenEffects::Shake(m_registry, m_camera, 0.36f, 17.0f);
            TriggerPostProcessFlash(0.032f, 0.58f, Color{255, 50, 145, 255}, 0.26f, Color{255, 180, 225, 255});
            if (m_audioEnabled && m_sfxPaddleImpact != 0)
            {
                context.Audio.PlaySfx(m_sfxPaddleImpact, 92.0f, 0.92f);
            }
            DamagePaddle(shipChargeDamage, paddlePos, context);
        }
    }

    // 2. Gather active free-flying balls into pre-reserved scratch buffer (zero allocations!)
    m_ballPhysicsScratch.clear();
    int activeBallCount = 0;
    if (mp_ballSystem)
    {
        for (Entity b : mp_ballSystem->GetBalls())
        {
            if (!m_registry.IsAlive(b) || m_registry.IsPendingDestroy(b)) continue;
            if (!m_registry.HasComponent<Transform2D>(b) || !m_registry.HasComponent<RigidBody>(b) ||
                !m_registry.HasComponent<CircleCollider>(b))
                continue;

            activeBallCount++;
            const auto& rb = m_registry.GetComponent<RigidBody>(b);
            if (rb.IsKinematic) continue; // Skip balls attached to paddle

            const auto& tr = m_registry.GetComponent<Transform2D>(b);
            const auto& cc = m_registry.GetComponent<CircleCollider>(b);
            m_ballPhysicsScratch.push_back(BallPhysicsProxy{
                static_cast<uint32_t>(b),
                tr.Position,
                rb.Velocity,
                cc.GetEffectiveRadius(tr.Scale),
                false
            });
        }
    }

    // 3. Apply real boss physics: Gravitational Field (Attract + Expel) & Gravity Shift
    if (combatLive)
    {
        m_plasmaArena.ApplyBossGravityToBalls(dt, rt, triggerExpel, expelSpeed, m_ballPhysicsScratch);
    }

    // 4. Resolve Space Bumpers, Relay Gates, Boss-Controlled Meteors & Strategic Power-Up Drops
    PlasmaArenaStepResult arenaRes{};
    if (combatLive)
    {
        m_plasmaArena.ResolveBallBumperCollisions(m_ballPhysicsScratch, arenaRes);
        m_plasmaArena.ResolveBallRelayGates(m_ballPhysicsScratch, rt.CurrentPosition + rt.WeakPointOffset, arenaRes);
        m_plasmaArena.UpdateMeteorsAndCollisions(dt, m_ballPhysicsScratch, paddlePos, paddleHalf,
                                                 hasPaddle && !IsPaddleExploding(), activeBallCount, durabilityRatio,
                                                 rt.Phase, arenaRes);
        if (rt.HostileBumpersActive && m_ballState == BallState::Active)
        {
            m_plasmaArena.UpdateHostileBumpers(dt, paddlePos, paddleHalf, hasPaddle && !IsPaddleExploding(), arenaRes);
        }
        m_plasmaArena.UpdatePowerUpSpawner(dt, rt.Phase, activeBallCount, durabilityRatio, arenaRes);
    }

    // 5. Commit modified ball positions & velocities back to ECS
    for (const auto& proxy : m_ballPhysicsScratch)
    {
        if (!proxy.Modified) continue;
        const Entity e = static_cast<Entity>(proxy.Key);
        if (!m_registry.IsAlive(e)) continue;
        if (m_registry.HasComponent<Transform2D>(e))
            m_registry.GetComponent<Transform2D>(e).Position = proxy.Position;
        if (m_registry.HasComponent<RigidBody>(e))
            m_registry.GetComponent<RigidBody>(e).Velocity = proxy.Velocity;
    }

    // 6. Execute arena feedback events (SFX, power-up spawn, meteor damage, bonus score)
    if (arenaRes.BonusScore > 0)
    {
        m_scoreManager.AddScore(static_cast<uint32_t>(arenaRes.BonusScore));
    }

    if (arenaRes.HasPowerUpSpawn)
    {
        SpawnPowerUpCapsule(arenaRes.SpawnedPowerUpPosition, arenaRes.SpawnedPowerUpType);
    }
    if (arenaRes.HasBonusDrop)
    {
        SpawnPowerUpCapsule(arenaRes.BonusDropPosition, arenaRes.BonusDropType);
    }

    if (arenaRes.PaddleHitByMeteor && !IsPaddleExploding())
    {
        TweenEffects::Shake(m_registry, m_camera, 0.28f, 12.0f);
        if (m_audioEnabled && m_sfxPaddleImpact != 0)
        {
            context.Audio.PlaySfx(m_sfxPaddleImpact, 84.0f, 1.04f);
        }
        DamagePaddle(arenaRes.MeteorPaddleDamage, arenaRes.MeteorPaddleHitPos, context);
    }

    if (m_audioEnabled)
    {
        m_bossCombatScratch.ResetFrameCommands();
        if (arenaRes.PlayBumperHitSfx)
        {
            m_bossFsm.EmitAudioCue(m_bossCombatScratch, BossAudioCueType::BumperHit, 74.0f, arenaRes.BumperHitPitch, 0.055f);
        }
        if (arenaRes.PlayRelayBoostSfx)
        {
            m_bossFsm.EmitAudioCue(m_bossCombatScratch, BossAudioCueType::PowerUpSpawn, 58.0f, 1.32f, 0.08f);
        }
        if (arenaRes.PlayMeteorShatterSfx)
        {
            m_bossFsm.EmitAudioCue(m_bossCombatScratch, BossAudioCueType::HitNormal, 72.0f, 0.78f, 0.07f);
        }
        if (arenaRes.PlayPowerUpSpawnSfx)
        {
            m_bossFsm.EmitAudioCue(m_bossCombatScratch, BossAudioCueType::PowerUpSpawn, 66.0f, 1.0f, 0.15f);
        }
        ProcessBossCombatOutput(m_bossCombatScratch, context);
    }

    // 7. Progressive Hull Deterioration Smoke & Sparks as Boss HP Drops (< 75%, < 50%, < 25%)
    if (IsPlasmaDreadnoughtEncounter() && !rt.DefeatCinematicComplete)
    {
        const float hpRatio = rt.GetHealthRatio();
        if (hpRatio < 0.75f)
        {
            static float s_damageVfxAccum = 0.0f;
            const float emitInterval = (hpRatio < 0.25f) ? 0.14f : ((hpRatio < 0.50f) ? 0.28f : 0.48f);
            s_damageVfxAccum += dt;
            if (s_damageVfxAccum >= emitInterval)
            {
                s_damageVfxAccum = 0.0f;
                const float side = (std::sin(m_storyAnimTime * 19.3f) >= 0.0f) ? 1.0f : -1.0f;
                const Vector2f damageOrigin = rt.CurrentPosition + Vector2f{
                    side * (34.0f + 56.0f * std::abs(std::cos(m_storyAnimTime * 11.7f))),
                    -22.0f + 42.0f * std::sin(m_storyAnimTime * 15.1f)
                };
                // Dark smoke puff from breached hull vents
                m_plasmaArena.EmitBurst(damageOrigin, Color{65, 58, 82, 185}, (hpRatio < 0.25f) ? 5 : 3, 28.0f, 88.0f);
                // Crackling plasma/electrical sparks
                const Color sparkCol = (hpRatio < 0.25f) ? Color{255, 115, 75, 255}
                                       : ((hpRatio < 0.50f) ? Color{255, 195, 85, 255} : Color{115, 235, 255, 255});
                m_plasmaArena.EmitBurst(damageOrigin, sparkCol, (hpRatio < 0.25f) ? 6 : 3, 95.0f, 220.0f);
            }
        }
    }
}

void StoryScene::UpdateBossLasers(float dt, GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    if (!m_registry.HasComponent<BossComponent>(m_bossEntity)) return;

    auto& boss = m_registry.GetComponent<BossComponent>(m_bossEntity);
    if (m_bossFsm.GetRuntime().IsDefeated())
    {
        boss.LaserBeams.clear();
        return;
    }

    for (auto it = boss.LaserBeams.begin(); it != boss.LaserBeams.end(); )
    {
        if (it->IsCharging)
        {
            it->ChargeTimer -= dt;
            if (it->ChargeTimer <= 0.0f)
            {
                it->IsCharging = false;
                it->IsFiring = true;
                it->FireTimer = it->FireDuration;
                if (m_audioEnabled && m_bossLaserSfxId != 0)
                {
                    context.Audio.PlaySfx(m_bossLaserSfxId, 82.0f, 0.88f);
                }
            }
            ++it;
        }
        else if (it->IsFiring)
        {
            it->FireTimer -= dt;
            if (!IsPaddleExploding() && m_registry.IsAlive(m_paddle) && m_registry.HasComponent<Transform2D>(m_paddle))
            {
                const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
                const float halfBeam = it->Width * 0.5f;
                if (pTrans.Position.X >= (it->StartX - halfBeam - 40.0f) &&
                    pTrans.Position.X <= (it->StartX + halfBeam + 40.0f))
                {
                    DamagePaddle(it->DamagePerSecond * dt, Vector2f{it->StartX, pTrans.Position.Y}, context, true);
                }
            }

            if (it->FireTimer <= 0.0f) it = boss.LaserBeams.erase(it);
            else ++it;
        }
        else
        {
            it = boss.LaserBeams.erase(it);
        }
    }
}

void StoryScene::UpdateBossProjectiles(float dt, GameContext& context)
{
    std::erase_if(m_bossBullets, [this](Entity e) { return !m_registry.IsAlive(e); });

    BossCombatContext combatCtx{};
    combatCtx.Dt = dt;
    combatCtx.CombatActive = true;

    for (Entity b : m_bossBullets)
    {
        if (!m_registry.IsAlive(b)) continue;
        if (!m_registry.HasComponent<Transform2D>(b) || !m_registry.HasComponent<BossProjectileComponent>(b)) continue;

        auto& bTrans = m_registry.GetComponent<Transform2D>(b);
        auto& bpc = m_registry.GetComponent<BossProjectileComponent>(b);

        bTrans.Position += bpc.Velocity * dt;
        bpc.Lifetime -= dt;

        if (bTrans.Position.Y > 500.0f || bTrans.Position.Y < -500.0f || bpc.Lifetime <= 0.0f)
        {
            m_registry.DestroyEntityDeferred(b);
            continue;
        }

        // Bullet vs Paddle Collision
        if (!IsPaddleExploding() && m_registry.IsAlive(m_paddle) && m_registry.HasComponent<Transform2D>(m_paddle) &&
            m_registry.HasComponent<BoxCollider>(m_paddle))
        {
            const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
            const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);

            CircleCollider bCol{bpc.Radius, Vector2f{0.0f, 0.0f}, true, true};
            if (!bpc.IsDeflected && bpc.Velocity.Y > 0.0f && Physics::IntersectCircleAABB(bCol, bTrans, pCol, pTrans).IsColliding)
            {
                if (IsPlasmaDreadnoughtEncounter())
                {
                    // Plasma Boss Cannon orbs are a genuine direct hazard to the paddle!
                    m_plasmaArena.EmitBurst(bTrans.Position, bpc.ColorTint, 22, 110.0f, 290.0f);
                    m_plasmaArena.EmitShockwave(bTrans.Position, 10.0f, 82.0f, 0.34f, bpc.ColorTint, 3.8f);
                    SpawnExplosionParticles(bTrans.Position, bpc.ColorTint, 16);
                    TweenEffects::Shake(m_registry, m_camera, 0.22f, 10.0f);
                    if (m_audioEnabled && m_sfxPaddleImpact != 0)
                    {
                        context.Audio.PlaySfx(m_sfxPaddleImpact, 82.0f, 1.06f);
                    }
                    DamagePaddle(bpc.Damage, bTrans.Position, context);
                    m_registry.DestroyEntityDeferred(b);
                    continue;
                }

                const float hitOffset = (bTrans.Position.X - pTrans.Position.X) / 60.0f;
                if (std::abs(hitOffset) <= 0.88f)
                {
                    bpc.IsDeflected = true;
                    bpc.Velocity.Y = -std::abs(bpc.Velocity.Y) * 1.25f;
                    bpc.Velocity.X += hitOffset * 150.0f;
                    bpc.ColorTint = Color{110, 245, 255, 255};
                    SpawnExplosionParticles(bTrans.Position, Color{120, 245, 255, 255}, 12);
                    if (m_audioEnabled && m_bounceSfxId != 0)
                    {
                        context.Audio.PlaySfx(m_bounceSfxId, 65.0f, 1.3f);
                    }
                }
                else
                {
                    DamagePaddle(bpc.Damage, bTrans.Position, context);
                    m_registry.DestroyEntityDeferred(b);
                    continue;
                }
            }
        }

        // Deflected bullet vs Boss (Main body or Split Clones)
        if (bpc.IsDeflected && !m_bossFsm.GetRuntime().IsDefeated())
        {
            const auto& rt = m_bossFsm.GetRuntime();
            bool hitBoss = false;

            if (rt.MainBodyVisible)
            {
                const Vector2f corePos = rt.CurrentPosition + rt.WeakPointOffset;
                if ((bTrans.Position - corePos).Length() <= (rt.WeakPointRadius + bpc.Radius + 10.0f))
                {
                    hitBoss = true;
                }
            }
            else
            {
                for (const auto& sub : rt.SubEntities)
                {
                    if ((bTrans.Position - sub.Position).Length() <= (sub.Radius + bpc.Radius))
                    {
                        hitBoss = true;
                        break;
                    }
                }
            }

            if (hitBoss)
            {
                const BossDamageResult res = m_bossFsm.ApplyBallImpact(0u, true, bpc.Damage, combatCtx, 0.05f);
                if (res.Accepted)
                {
                    m_scoreManager.AddScore(250);
                }
                m_registry.DestroyEntityDeferred(b);
            }
        }
    }

    ProcessBossCombatOutput(combatCtx, context);
    SyncBossEntityFromRuntime();
}

void StoryScene::SpawnBossUltimatePlasmaOrb(const BossUltimatePlasmaOrbSpawn& spawn)
{
    BossUltimatePlasmaOrb orb{};
    orb.Position = spawn.Position;
    orb.Velocity = spawn.Velocity;
    orb.Scale = spawn.Scale;
    orb.Radius = spawn.Radius;
    orb.Lifetime = spawn.Lifetime;
    orb.Generation = spawn.Generation;
    orb.ChildCount = spawn.ChildCount;
    orb.Damage = spawn.Damage;
    orb.AnimTime = 0.0f;
    orb.Trail.reserve(20);
    m_bossUltimatePlasmaOrbs.push_back(std::move(orb));

    m_bossPlasmaOverlayTimer = std::max(m_bossPlasmaOverlayTimer, 2.6f);
    if (mp_context && m_audioEnabled && m_bossPlasmaLaunchSfxId != 0)
    {
        mp_context->Audio.PlaySfx(m_bossPlasmaLaunchSfxId, 92.0f, 0.94f);
    }
}

void StoryScene::UpdateBossUltimatePlasmaOrbs(float dt, GameContext& context)
{
    if (m_bossPlasmaOverlayTimer > 0.0f)
    {
        m_bossPlasmaOverlayTimer = std::max(0.0f, m_bossPlasmaOverlayTimer - dt);
        m_bossPlasmaAnimTime += dt;
    }

    if (m_bossUltimatePlasmaOrbs.empty())
    {
        return;
    }

    const bool hasPaddle = !IsPaddleExploding() && m_registry.IsAlive(m_paddle) &&
                           m_registry.HasComponent<Transform2D>(m_paddle) &&
                           m_registry.HasComponent<BoxCollider>(m_paddle);
    Vector2f paddlePos{0.0f, 300.0f};
    Vector2f paddleHalf{60.0f, 12.0f};
    if (hasPaddle)
    {
        const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
        const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
        paddlePos = pTrans.Position;
        paddleHalf = pCol.GetEffectiveSize(pTrans.Scale) * 0.5f;
    }

    constexpr size_t kMaxBossOrbs = 32;
    std::vector<BossUltimatePlasmaOrb> spawnedChildren;

    for (auto it = m_bossUltimatePlasmaOrbs.begin(); it != m_bossUltimatePlasmaOrbs.end(); )
    {
        it->Position += it->Velocity * dt;
        it->AnimTime += dt;
        it->Lifetime -= dt;

        // Update trailing plasma ribbon history (identical to Workshop Plasma Ultimate!)
        for (auto& pt : it->Trail)
        {
            pt.Lifetime -= dt;
        }
        std::erase_if(it->Trail, [](const BossOrbTrailPoint& pt) { return pt.Lifetime <= 0.0f; });
        it->Trail.push_back(BossOrbTrailPoint{it->Position, 0.24f, 0.24f});

        // Trailing plasma spark particles
        if (m_particleSystem && context.Rules.GetRule(Rule::Graphics::EnableParticles))
        {
            const float jx = static_cast<float>((std::rand() % 13) - 6);
            const float jy = static_cast<float>((std::rand() % 13) - 6);
            const Vector2f pVel{-it->Velocity.X * 0.12f, -it->Velocity.Y * 0.12f};
            const Color pCol = (std::rand() % 2 == 0) ? Color{160, 60, 255, 225} : Color{80, 210, 255, 235};
            m_particleSystem->Spawn(it->Position + Vector2f{jx, jy}, pVel, 0.22f, 7.5f * it->Scale, pCol);
        }

        // Wall reflections (left, right, top)
        const float minX = -800.0f + it->Radius;
        const float maxX = 800.0f - it->Radius;
        const float minY = -450.0f + it->Radius;
        bool bounced = false;
        if (it->Position.X < minX) { it->Position.X = minX; it->Velocity.X = std::abs(it->Velocity.X); bounced = true; }
        else if (it->Position.X > maxX) { it->Position.X = maxX; it->Velocity.X = -std::abs(it->Velocity.X); bounced = true; }
        if (it->Position.Y < minY) { it->Position.Y = minY; it->Velocity.Y = std::abs(it->Velocity.Y); bounced = true; }

        if (bounced)
        {
            SpawnPlasmaExplosionParticles(it->Position, it->Radius * 1.5f, 10);
            if (m_audioEnabled && m_bounceSfxId != 0)
            {
                context.Audio.PlaySfx(m_bounceSfxId, 52.0f, 1.32f);
            }
        }

        // Direct hit against the player's paddle!
        if (hasPaddle && !IsPaddleExploding())
        {
            const float closestX = std::clamp(it->Position.X, paddlePos.X - paddleHalf.X, paddlePos.X + paddleHalf.X);
            const float closestY = std::clamp(it->Position.Y, paddlePos.Y - paddleHalf.Y, paddlePos.Y + paddleHalf.Y);
            const float dx = it->Position.X - closestX;
            const float dy = it->Position.Y - closestY;
            if (dx * dx + dy * dy <= it->Radius * it->Radius)
            {
                SpawnPlasmaExplosionParticles(it->Position, 95.0f, 26);
                SpawnLightFlash(it->Position, 340.0f, Color{120, 195, 255, 255}, 2.1f, 0.38f);
                m_plasmaArena.EmitShockwave(it->Position, 14.0f, 128.0f, 0.36f, Color{110, 230, 255, 250}, 4.8f);
                TweenEffects::Shake(m_registry, m_camera, 0.30f, 13.0f);
                TriggerPostProcessFlash(0.032f, 0.56f, Color{150, 45, 255, 255}, 0.25f, Color{80, 225, 255, 255});
                if (m_audioEnabled)
                {
                    if (m_bossHitSfxId != 0) context.Audio.PlaySfx(m_bossHitSfxId, 86.0f, 1.0f);
                    if (m_sfxPaddleImpact != 0) context.Audio.PlaySfx(m_sfxPaddleImpact, 84.0f, 1.0f);
                }
                const float dmg = it->Damage;
                const Vector2f impactPos = it->Position;
                it = m_bossUltimatePlasmaOrbs.erase(it);
                DamagePaddle(dmg, impactPos, context);
                if (IsPaddleExploding())
                {
                    return;
                }
                continue;
            }
        }

        // Exit bottom of screen or lifetime expire -> SPLIT into child Workshop Plasma Orbs or DETONATE!
        const bool offBottom = (it->Position.Y > 460.0f);
        if (offBottom)
        {
            it = m_bossUltimatePlasmaOrbs.erase(it);
            continue;
        }

        if (it->Lifetime <= 0.0f)
        {
            const bool canDivide = (it->Generation > 0 && it->ChildCount > 0 && it->Position.Y < 320.0f &&
                                    (m_bossUltimatePlasmaOrbs.size() + spawnedChildren.size() < kMaxBossOrbs));
            if (canDivide)
            {
                const int nextGen = it->Generation - 1;
                const float nextScale = it->Scale * 0.72f;
                const float nextRadius = std::max(12.0f, it->Radius * 0.72f);
                const float baseSpeed = 365.0f;
                const Vector2f toPaddle = paddlePos - it->Position;
                const float centerAng = (toPaddle.Length() > 1.0f) ? std::atan2(toPaddle.Y, toPaddle.X) : (kPi * 0.5f);

                for (int c = 0; c < it->ChildCount; ++c)
                {
                    const float offset = (static_cast<float>(c) - static_cast<float>(it->ChildCount - 1) * 0.5f) * 0.52f;
                    const float a = centerAng + offset;
                    BossUltimatePlasmaOrb child{};
                    child.Position = it->Position;
                    child.Velocity = Vector2f{std::cos(a) * baseSpeed, std::sin(a) * baseSpeed};
                    child.Scale = nextScale;
                    child.Radius = nextRadius;
                    child.Lifetime = (nextGen >= 1) ? 1.05f : 1.15f;
                    child.Generation = nextGen;
                    child.ChildCount = (nextGen >= 1) ? 2 : 0; // Level 4 splits twice (Gen 2 -> Gen 1 -> Gen 0)!
                    child.Damage = std::max(14.0f, it->Damage * 0.78f);
                    child.Trail.reserve(16);
                    spawnedChildren.push_back(std::move(child));
                }

                SpawnPlasmaExplosionParticles(it->Position, 52.0f, 14);
                m_plasmaArena.EmitShockwave(it->Position, 12.0f, 92.0f, 0.30f, Color{150, 90, 255, 240}, 3.6f);
                if (m_audioEnabled && m_bossPlasmaLaunchSfxId != 0)
                {
                    context.Audio.PlaySfx(m_bossPlasmaLaunchSfxId, 76.0f, 1.35f);
                }
            }
            else
            {
                SpawnPlasmaExplosionParticles(it->Position, 80.0f, 20);
                SpawnLightFlash(it->Position, 310.0f, Color{80, 180, 255, 255}, 1.9f, 0.35f);
                m_plasmaArena.EmitShockwave(it->Position, 14.0f, 118.0f, 0.34f, Color{90, 225, 255, 245}, 4.2f);
                if (m_audioEnabled && m_bossHitSfxId != 0)
                {
                    context.Audio.PlaySfx(m_bossHitSfxId, 78.0f, 1.05f);
                }
            }

            it = m_bossUltimatePlasmaOrbs.erase(it);
        }
        else
        {
            ++it;
        }
    }

    for (auto& c : spawnedChildren)
    {
        m_bossUltimatePlasmaOrbs.push_back(std::move(c));
    }
}

void StoryScene::CheckBossCollisions(GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    auto& rt = m_bossFsm.GetRuntime();
    if (rt.IsDefeated()) return;

    BossCombatContext combatCtx{};
    combatCtx.Dt = 0.0f;
    combatCtx.CombatActive = true;

    const auto& balls = mp_ballSystem ? mp_ballSystem->GetBalls() : std::vector<Entity>{};
    for (Entity b : balls)
    {
        if (!m_registry.IsAlive(b)) continue;
        if (!m_registry.HasComponent<Transform2D>(b) || !m_registry.HasComponent<RigidBody>(b) ||
            !m_registry.HasComponent<CircleCollider>(b))
            continue;

        auto& bTrans = m_registry.GetComponent<Transform2D>(b);
        auto& bRb = m_registry.GetComponent<RigidBody>(b);
        const auto& bCol = m_registry.GetComponent<CircleCollider>(b);
        const float ballRadius = bCol.GetEffectiveRadius(bTrans.Scale);
        const uint32_t ballKey = static_cast<uint32_t>(b) + 1u;

        // Case A: Main Boss Body visible (Phase 1 / Standard Bosses)
        if (rt.MainBodyVisible)
        {
            const Vector2f weakPointWorld = rt.CurrentPosition + rt.WeakPointOffset;
            const Vector2f deltaCore = bTrans.Position - weakPointWorld;
            const float distToCore = deltaCore.Length();
            const float minCoreDist = rt.WeakPointRadius + ballRadius;

            if (distToCore <= minCoreDist)
            {
                // True collision separation + normal reflection
                Vector2f normal = (distToCore > 0.001f) ? (deltaCore / distToCore) : Vector2f{0.0f, 1.0f};
                bTrans.Position = weakPointWorld + normal * (minCoreDist + 3.0f);
                ReflectVelocityAlongNormal(bRb.Velocity, normal);

                const float baseBallDmg = (m_bigBallDuration > 0.0f) ? 30.0f : 26.0f;
                const BossDamageResult res = m_bossFsm.ApplyBallImpact(ballKey, true, baseBallDmg, combatCtx);
                if (res.Accepted)
                {
                    m_scoreManager.AddScore(m_bossFsm.IsVulnerableWindow() ? 500 : 250);
                    if (IsPlasmaDreadnoughtEncounter())
                    {
                        m_plasmaArena.EmitShockwave(weakPointWorld, 18.0f, 95.0f, 0.32f,
                                                    m_bossFsm.IsVulnerableWindow() ? Color{255, 224, 80, 245} : rt.AccentColor, 3.6f);
                    }
                }
                // FireBall power-up detonates on boss impact for capped tactical AoE bonus!
                if (m_registry.HasComponent<BallComponent>(b) && m_registry.GetComponent<BallComponent>(b).IsFireBall)
                {
                    ExplodeFireBall(b, weakPointWorld);
                }
                continue;
            }

            // Armored Hull AABB collision with exact separation along minimum penetration axis
            const Vector2f halfHull = rt.HullSize * 0.5f;
            const float closestX = std::clamp(bTrans.Position.X, rt.CurrentPosition.X - halfHull.X, rt.CurrentPosition.X + halfHull.X);
            const float closestY = std::clamp(bTrans.Position.Y, rt.CurrentPosition.Y - halfHull.Y, rt.CurrentPosition.Y + halfHull.Y);
            const Vector2f diff{bTrans.Position.X - closestX, bTrans.Position.Y - closestY};
            const float distSq = diff.X * diff.X + diff.Y * diff.Y;

            if (distSq <= ballRadius * ballRadius)
            {
                Vector2f normal{0.0f, 1.0f};
                if (distSq > 0.0001f)
                {
                    const float dist = std::sqrt(distSq);
                    normal = diff / dist;
                    bTrans.Position = Vector2f{closestX, closestY} + normal * (ballRadius + 3.0f);
                }
                else
                {
                    // Ball center inside AABB: push cleanly out along nearest face
                    const float penLeft = std::abs(bTrans.Position.X - (rt.CurrentPosition.X - halfHull.X));
                    const float penRight = std::abs((rt.CurrentPosition.X + halfHull.X) - bTrans.Position.X);
                    const float penTop = std::abs(bTrans.Position.Y - (rt.CurrentPosition.Y - halfHull.Y));
                    const float penBottom = std::abs((rt.CurrentPosition.Y + halfHull.Y) - bTrans.Position.Y);
                    const float minPen = std::min({penLeft, penRight, penTop, penBottom});
                    if (minPen == penBottom)      { normal = Vector2f{0.0f, 1.0f};  bTrans.Position.Y = rt.CurrentPosition.Y + halfHull.Y + ballRadius + 3.0f; }
                    else if (minPen == penTop)    { normal = Vector2f{0.0f, -1.0f}; bTrans.Position.Y = rt.CurrentPosition.Y - halfHull.Y - ballRadius - 3.0f; }
                    else if (minPen == penLeft)   { normal = Vector2f{-1.0f, 0.0f}; bTrans.Position.X = rt.CurrentPosition.X - halfHull.X - ballRadius - 3.0f; }
                    else                          { normal = Vector2f{1.0f, 0.0f};  bTrans.Position.X = rt.CurrentPosition.X + halfHull.X + ballRadius + 3.0f; }
                }

                ReflectVelocityAlongNormal(bRb.Velocity, normal);
                const float hullDmg = (m_bigBallDuration > 0.0f) ? 20.0f : 16.0f;
                const BossDamageResult res = m_bossFsm.ApplyBallImpact(ballKey, false, hullDmg, combatCtx);
                if (res.Accepted)
                {
                    m_scoreManager.AddScore(120);
                }
                if (m_registry.HasComponent<BallComponent>(b) && m_registry.GetComponent<BallComponent>(b).IsFireBall)
                {
                    ExplodeFireBall(b, Vector2f{closestX, closestY});
                }
            }
        }
        else if (!rt.SubEntities.empty())
        {
            // Case B: Split Clones (Phase 2) or Dispersed Survival Fragments (Phase 3)
            for (const auto& sub : rt.SubEntities)
            {
                const Vector2f delta = bTrans.Position - sub.Position;
                const float dist = delta.Length();
                const float minDist = sub.Radius + ballRadius;
                if (dist <= minDist)
                {
                    Vector2f normal = (dist > 0.001f) ? (delta / dist) : Vector2f{0.0f, 1.0f};
                    bTrans.Position = sub.Position + normal * (minDist + 3.0f);
                    ReflectVelocityAlongNormal(bRb.Velocity, normal);

                    const BossDamageResult res = m_bossFsm.ApplyBallImpact(ballKey, sub.IsTargetable, 22.0f, combatCtx);
                    if (res.Accepted)
                    {
                        m_scoreManager.AddScore(m_bossFsm.IsVulnerableWindow() ? 500 : 250);
                    }
                    break; // At most one sub-entity hit per ball per frame
                }
            }
        }
    }

    // Check Paddle vs Hazardous Boss SubEntities (Phase 2 Dive Clones & Phase 3 Survival Fragments)
    if (!IsPaddleExploding() && m_registry.IsAlive(m_paddle) &&
        m_registry.HasComponent<Transform2D>(m_paddle) && m_registry.HasComponent<BoxCollider>(m_paddle))
    {
        const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
        const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
        for (auto& sub : rt.SubEntities)
        {
            if (!sub.IsHazard || IsPaddleExploding()) continue;
            CircleCollider sCol{sub.Radius * 0.85f, Vector2f{0.0f, 0.0f}, true, true};
            Transform2D sTrans{sub.Position, 0.0f, Vector2f{1.0f, 1.0f}};
            if (Physics::IntersectCircleAABB(sCol, sTrans, pCol, pTrans).IsColliding)
            {
                // Bounce survival fragment upward so it never pins the paddle
                if (sub.IsSurvivalFragment)
                {
                    sub.Velocity.Y = -std::abs(sub.Velocity.Y);
                    sub.Position.Y = pTrans.Position.Y - 46.0f;
                }
                DamagePaddle(24.0f, sub.Position, context);
                break;
            }
        }
    }

    // Check Player Ultimate Plasma Orbs vs Boss (strictly capped so no ultimate can one-shot or skip a phase!)
    if (!m_plasmaOrbs.empty() && rt.MainBodyVisible && !rt.IsDefeated())
    {
        const Vector2f halfHull = rt.HullSize * 0.5f;
        for (size_t i = 0; i < m_plasmaOrbs.size(); ++i)
        {
            const auto& orb = m_plasmaOrbs[i];
            const float dx = std::abs(orb.Position.X - rt.CurrentPosition.X);
            const float dy = std::abs(orb.Position.Y - rt.CurrentPosition.Y);
            if (dx <= (halfHull.X + orb.Radius) && dy <= (halfHull.Y + orb.Radius))
            {
                const BossDamageResult res = m_bossFsm.ApplyPowerUpDamage(300u, 18.0f, orb.Position, combatCtx, 0.45f);
                if (res.Accepted)
                {
                    m_scoreManager.AddScore(220);
                }
                break;
            }
        }
    }

    ProcessBossCombatOutput(combatCtx, context);
    SyncBossEntityFromRuntime();
}

void StoryScene::OnFireBallExploded(const Vector2f& center, float radius)
{
    if (!IsBossEncounter() || !mp_context) return;
    const auto& rt = m_bossFsm.GetRuntime();
    if (rt.IsDefeated() || !rt.MainBodyVisible) return;

    const float dist = (center - rt.CurrentPosition).Length();
    if (dist <= (radius + rt.HullSize.X * 0.5f))
    {
        m_bossCombatScratch.ResetFrameCommands();
        const BossDamageResult res = m_bossFsm.ApplyPowerUpDamage(101u, 22.0f, center, m_bossCombatScratch, 0.35f);
        if (res.Accepted)
        {
            m_scoreManager.AddScore(260);
            if (IsPlasmaDreadnoughtEncounter())
            {
                m_plasmaArena.EmitShockwave(center, 16.0f, 125.0f, 0.34f, Color{255, 165, 65, 240}, 4.2f);
            }
        }
        ProcessBossCombatOutput(m_bossCombatScratch, *mp_context);
        SyncBossEntityFromRuntime();
    }
}

void StoryScene::OnStormStrikePath(const std::vector<Vector2f>& nodes, float strikeRadius, int damage)
{
    if (!mp_context || nodes.empty()) return;

    // 1. Damage all Zone 1 Act III mobs & orbital bricks struck by Storm Lightning!
    if (m_act3Encounter.IsActive())
    {
        const Act3StepResult mobRes = m_act3Encounter.ApplySegmentDamage(nodes, strikeRadius + 12.0f, std::max(2, damage));
        if (mobRes.BonusScore > 0) m_scoreManager.AddScore(mobRes.BonusScore);
        for (const auto& p : mobRes.Particles) SpawnExplosionParticles(p.Position, p.Tint, p.Count);
        for (const auto& drop : mobRes.PowerUpDrops) SpawnPowerUpCapsule(drop.Position, drop.Type);
        if (m_audioEnabled)
        {
            for (const auto& sfx : mobRes.SfxTriggers)
                if (sfx.SfxId != 0) mp_context->Audio.PlaySfx(sfx.SfxId, sfx.Volume, sfx.Pitch);
        }
        if (mobRes.ScreenShakeIntensity > 0.1f) TweenEffects::Shake(m_registry, m_camera, 0.20f, mobRes.ScreenShakeIntensity);
    }

    if (!IsBossEncounter()) return;
    const auto& rt = m_bossFsm.GetRuntime();
    if (rt.IsDefeated() || !rt.MainBodyVisible) return;

    const Vector2f halfHull = rt.HullSize * 0.5f;
    for (const Vector2f& pt : nodes)
    {
        const float dx = std::abs(pt.X - rt.CurrentPosition.X);
        const float dy = std::abs(pt.Y - rt.CurrentPosition.Y);
        if (dx <= (halfHull.X + strikeRadius + 24.0f) && dy <= (halfHull.Y + strikeRadius + 24.0f))
        {
            m_bossCombatScratch.ResetFrameCommands();
            const float rawDmg = std::clamp(16.0f + static_cast<float>(damage) * 3.0f, 16.0f, 26.0f);
            const BossDamageResult res = m_bossFsm.ApplyPowerUpDamage(102u, rawDmg, pt, m_bossCombatScratch, 0.35f);
            if (res.Accepted)
            {
                m_scoreManager.AddScore(280);
                if (IsPlasmaDreadnoughtEncounter())
                {
                    m_plasmaArena.EmitShockwave(rt.CurrentPosition, 20.0f, 140.0f, 0.34f, Color{255, 240, 110, 240}, 4.0f);
                }
            }
            ProcessBossCombatOutput(m_bossCombatScratch, *mp_context);
            SyncBossEntityFromRuntime();
            break;
        }
    }
}

void StoryScene::OnAreaDamagePulse(const Vector2f& center, float radius, int damage, bool continuous)
{
    if (!mp_context || !m_act3Encounter.IsActive()) return;
    const Act3StepResult mobRes = m_act3Encounter.ApplyAreaDamage(center, radius, damage, continuous);
    if (mobRes.BonusScore > 0) m_scoreManager.AddScore(mobRes.BonusScore);
    for (const auto& p : mobRes.Particles) SpawnExplosionParticles(p.Position, p.Tint, p.Count);
    for (const auto& drop : mobRes.PowerUpDrops) SpawnPowerUpCapsule(drop.Position, drop.Type);
    if (m_audioEnabled)
    {
        for (const auto& sfx : mobRes.SfxTriggers)
            if (sfx.SfxId != 0) mp_context->Audio.PlaySfx(sfx.SfxId, sfx.Volume, sfx.Pitch);
    }
    if (mobRes.ScreenShakeIntensity > 0.1f) TweenEffects::Shake(m_registry, m_camera, 0.20f, mobRes.ScreenShakeIntensity);
}

void StoryScene::OnPowerUpCollected(PowerUpType type)
{
    if (!IsPlasmaDreadnoughtEncounter() || !mp_context) return;
    if (m_registry.IsAlive(m_paddle) && m_registry.HasComponent<Transform2D>(m_paddle))
    {
        const Vector2f pPos = m_registry.GetComponent<Transform2D>(m_paddle).Position;
        m_plasmaArena.EmitShockwave(pPos, 16.0f, 92.0f, 0.32f, GetPowerUpColor(type), 3.4f);
        m_plasmaArena.EmitBurst(pPos, GetPowerUpColor(type), 14, 70.0f, 195.0f);
    }
}

void StoryScene::TriggerBossDefeat(GameContext& /*context*/)
{
    m_bossDefeated = true;
    AchievementManager::Get().NotifyBossDefeated();
}

