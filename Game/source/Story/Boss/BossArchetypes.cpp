#include "Story/Boss/BossArchetypes.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr float kPi = 3.14159265359f;

float SmoothStep(float t) noexcept
{
    const float c = std::clamp(t, 0.0f, 1.0f);
    return c * c * (3.0f - 2.0f * c);
}

// =============================================================================
// Shared Reusable States (Intro, PhaseTransition, SelfDestruct)
// =============================================================================

class BossIntroState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Intro; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return true; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "ENGAGING"; }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.MainBodyVisible = true;
        rt.SubEntities.clear();
        rt.CurrentPosition = Vector2f{rt.BasePosition.X, rt.BasePosition.Y - 140.0f};
        rt.WingSpread = -0.4f;
        rt.ThrusterFlare = 1.8f;
        rt.PhaseBannerText = rt.Name + "  -  " + rt.Title;
        rt.PhaseBannerTimer = 2.1f;
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::IntroAppear, 72.0f, 1.0f});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        const float duration = 1.25f;
        const float t = SmoothStep(rt.StateTimer / duration);
        rt.CurrentPosition.X = rt.BasePosition.X;
        rt.CurrentPosition.Y = (rt.BasePosition.Y - 140.0f) + 140.0f * t;
        rt.WingSpread = -0.4f + 0.55f * t;
        rt.ThrusterFlare = 1.8f - 0.8f * t;

        if (rt.StateTimer >= duration && ctx.CombatActive)
        {
            rt.CurrentPosition = rt.BasePosition;
            rt.WingSpread = 0.0f;
            rt.ThrusterFlare = 1.0f;
            fsm.TransitionTo(rt.UsesSpaceDreadnoughtMode ? BossBehaviorState::Idle : BossBehaviorState::Reposition, ctx);
        }
    }
};

class BossPhaseTransitionState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::PhaseTransition; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return true; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "PHASE SHIFT - IMMUNE"; }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.SubEntities.clear();
        rt.MainBodyVisible = true;
        rt.DamageFlashTimer = 0.0f;
        rt.InvincibleFlashTimer = 0.55f;
        rt.GravityFieldActive = false;
        rt.GravityFieldExpelling = false;
        rt.GravityFieldStrength = 0.0f;
        rt.ChargeTelegraphActive = false;
        rt.IsChargingDive = false;
        rt.CannonCharge = 0.0f;
        rt.WingSpread = 0.9f;
        rt.ThrusterFlare = 1.9f;
        rt.ArenaLightFlash = 0.9f;
        rt.ArenaLightColor = rt.AccentColor;

        if (rt.Phase == BossPhase::Phase2)
        {
            if (rt.Archetype == BossArchetype::PlasmaCore)
            {
                rt.PhaseBannerText = "PHASE 2  -  GRAVITY OVERRIDE";
                ctx.RequestFormationShift = true;
                ctx.RequestBonusMultiBallDrop = true;
                ctx.BonusDropPosition = rt.BasePosition + Vector2f{0.0f, 70.0f};
            }
            else if (rt.Archetype == BossArchetype::PyroCore)
            {
                rt.PhaseBannerText = "PHASE 2  -  MAGMA SURGE";
            }
            else
            {
                rt.PhaseBannerText = "PHASE 2  -  VOID ESCALATION";
            }
            ctx.HasMusicPitchChange = true;
            ctx.MusicPitchTarget = 1.06f;

            if (rt.Archetype != BossArchetype::PlasmaCore && rt.ActiveShieldBricks == 0)
            {
                ctx.RequestShieldDeploy = true;
                ctx.ShieldCount = (rt.Archetype == BossArchetype::PyroCore) ? 3 : 4;
                ctx.ShieldArmor = 1;
            }
        }
        else if (rt.Phase == BossPhase::Phase3)
        {
            if (rt.Archetype == BossArchetype::PlasmaCore)
            {
                rt.PhaseBannerText = "PHASE 3  -  PLASMA OVERLOAD";
                ctx.RequestFormationShift = true;
                ctx.RequestBonusMultiBallDrop = true;
                ctx.BonusDropPosition = rt.BasePosition + Vector2f{-130.0f, 70.0f};
            }
            else
            {
                rt.PhaseBannerText = "PHASE 3  -  OVERDRIVE";
            }
            ctx.HasMusicPitchChange = true;
            ctx.MusicPitchTarget = 1.13f;
            ctx.RequestRepairDrop = true;
            ctx.RepairDropPosition = rt.BasePosition + Vector2f{120.0f, 65.0f};
        }

        rt.PhaseBannerTimer = 2.4f;
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::PhaseShift, 84.0f, 0.96f});
        ctx.VisualFeedbacks.push_back(BossVisualFeedback{rt.CurrentPosition, rt.PrimaryColor, 480.0f, 40, true});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        const float duration = 1.70f;
        const float t = SmoothStep(rt.StateTimer / duration);
        rt.CurrentPosition.X += (rt.BasePosition.X - rt.CurrentPosition.X) * std::min(1.0f, ctx.Dt * 5.2f);
        rt.CurrentPosition.Y += (rt.BasePosition.Y - rt.CurrentPosition.Y) * std::min(1.0f, ctx.Dt * 5.2f);
        rt.ShipTiltDeg *= std::max(0.0f, 1.0f - ctx.Dt * 6.0f);
        rt.WingSpread = 0.9f * std::sin(t * kPi);
        rt.TelegraphRatio = t;

        if (rt.StateTimer >= duration)
        {
            rt.CurrentPosition = rt.BasePosition;
            rt.WingSpread = 0.0f;
            rt.ThrusterFlare = 1.0f;
            fsm.TransitionTo(rt.PostTransitionState, ctx);
        }
    }
};

class BossSelfDestructState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::SelfDestruct; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return true; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "CORE MELTDOWN"; }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.CurrentHealth = 0.0f;
        rt.Phase = BossPhase::Defeated;
        rt.DefeatTimer = 0.0f;
        rt.DefeatDuration = 3.0f;
        rt.DefeatExplosionIndex = 0;
        rt.DefeatCinematicComplete = false;
        rt.PhaseBannerText = rt.Name + "  NEUTRALIZED";
        rt.PhaseBannerTimer = 2.6f;

        ctx.HasMusicPitchChange = true;
        ctx.MusicPitchTarget = 0.88f;
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::SelfDestructBoom, 82.0f, 0.85f});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine&) override
    {
        rt.DefeatTimer += ctx.Dt;

        const int targetExplosions = static_cast<int>(rt.DefeatTimer / 0.24f);
        if (targetExplosions > rt.DefeatExplosionIndex && rt.DefeatExplosionIndex < 11)
        {
            rt.DefeatExplosionIndex++;
            const float angle = static_cast<float>(rt.DefeatExplosionIndex) * 2.15f;
            const float dist = 35.0f + static_cast<float>((rt.DefeatExplosionIndex * 37) % 105);
            const Vector2f expPos = rt.CurrentPosition + Vector2f{std::cos(angle) * dist, std::sin(angle) * (dist * 0.45f)};
            ctx.VisualFeedbacks.push_back(BossVisualFeedback{
                expPos,
                (rt.DefeatExplosionIndex % 2 == 0) ? rt.PrimaryColor : Color{255, 220, 90, 255},
                320.0f,
                26,
                (rt.DefeatExplosionIndex % 3 == 0)
            });
            ctx.AudioCues.push_back(BossAudioCue{
                BossAudioCueType::SelfDestructBoom,
                74.0f,
                0.78f + static_cast<float>(rt.DefeatExplosionIndex) * 0.045f
            });
        }

        if (rt.DefeatTimer >= rt.DefeatDuration && !rt.DefeatCinematicComplete)
        {
            rt.DefeatCinematicComplete = true;
            rt.MainBodyVisible = false;
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::DefeatClimax, 92.0f, 1.0f});
            ctx.VisualFeedbacks.push_back(BossVisualFeedback{rt.CurrentPosition, Color{255, 255, 255, 255}, 640.0f, 60, true});
        }
    }
};

// =============================================================================
// Plasma Boss — Dedicated Space Dreadnought State Machine
// States: Idle, Telegraph, PlasmaAttack, GravityField, PaddleCharge,
//         MeteorShower, GravityShift, Vulnerable, Invincible, PhaseTransition, Defeated
// =============================================================================

class PlasmaIdleState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Idle; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime& rt) const noexcept override
    {
        return rt.IsGravityShiftActive() ? BossRuntime::GravityDirectionLabel(rt.ActiveGravityDir) : "LOCKING TARGET";
    }

    void OnEnter(BossRuntime& rt, BossCombatContext&) override
    {
        rt.MainBodyVisible = true;
        rt.GravityFieldActive = false;
        rt.GravityFieldExpelling = false;
        rt.GravityFieldStrength = 0.0f;
        rt.ChargeTelegraphActive = false;
        rt.IsChargingDive = false;
        rt.CannonCharge = 0.0f;
        rt.ActiveTelegraph = BossTelegraphKind::None;
        rt.ThrusterFlare = 1.0f;

        const float swing = (rt.PatternStep % 2 == 0) ? 1.0f : -1.0f;
        const float patrolAmp = (rt.Phase == BossPhase::Phase3) ? 265.0f : ((rt.Phase == BossPhase::Phase2) ? 225.0f : 185.0f);
        const float targetX = (rt.PatternStep % 3 == 2) ? 0.0f : (swing * patrolAmp);
        rt.TargetPosition = Vector2f{targetX, rt.BasePosition.Y};
        m_startPos = rt.CurrentPosition;
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        const float duration = (rt.Phase == BossPhase::Phase3) ? 0.72f : ((rt.Phase == BossPhase::Phase2) ? 0.92f : 1.12f);
        const float t = SmoothStep(rt.StateTimer / duration);
        const float prevX = rt.CurrentPosition.X;

        rt.CurrentPosition.X = m_startPos.X + (rt.TargetPosition.X - m_startPos.X) * t;
        rt.CurrentPosition.Y = m_startPos.Y + (rt.TargetPosition.Y - m_startPos.Y) * t + std::sin(rt.AnimTime * 3.2f) * 8.0f;
        const float vx = (ctx.Dt > 0.0001f) ? (rt.CurrentPosition.X - prevX) / ctx.Dt : 0.0f;
        rt.ShipTiltDeg = std::clamp(vx * 0.025f, -10.0f, 10.0f);
        rt.WingSpread = std::sin(rt.AnimTime * 2.8f) * 0.12f;
        rt.ThrusterFlare = 0.95f + std::min(0.65f, std::abs(vx) * 0.002f);

        if (rt.StateTimer >= duration && ctx.CombatActive)
        {
            const BossBehaviorState nextAction = PickNextAction(rt);
            rt.PatternStep++;

            if (nextAction == BossBehaviorState::Invincible || nextAction == BossBehaviorState::Vulnerable)
            {
                fsm.TransitionTo(nextAction, ctx);
            }
            else
            {
                rt.PendingAttackState = nextAction;
                fsm.TransitionTo(BossBehaviorState::Telegraph, ctx);
            }
        }
    }

private:
    static BossBehaviorState PickNextAction(const BossRuntime& rt) noexcept
    {
        if (rt.Phase == BossPhase::Phase1)
        {
            // Phase 1 — Discovery: Frequent Dive Charges, Normal Plasma Bolts, Gravity Field, Workshop Plasma Ball ULTIMATE
            static constexpr BossBehaviorState kP1[] = {
                BossBehaviorState::Attack,       // Normal Plasma Bolts
                BossBehaviorState::PaddleCharge, // Dive Charge #1
                BossBehaviorState::GravityField, // Gravitational Field
                BossBehaviorState::PaddleCharge, // Dive Charge #2
                BossBehaviorState::PlasmaAttack, // TRUE Workshop Plasma Ball ULTIMATE!
                BossBehaviorState::Invincible
            };
            return kP1[static_cast<size_t>(rt.PatternStep) % 6];
        }
        if (rt.Phase == BossPhase::Phase2)
        {
            // Phase 2 — Pressure: Frequent Dive Charges, Gravity Field/Shifts, Meteors, Workshop Plasma Ball ULTIMATE
            static constexpr BossBehaviorState kP2[] = {
                BossBehaviorState::Attack,
                BossBehaviorState::PaddleCharge, // Dive Charge #1
                BossBehaviorState::GravityField,
                BossBehaviorState::GravityShift,
                BossBehaviorState::PaddleCharge, // Dive Charge #2
                BossBehaviorState::MeteorShower,
                BossBehaviorState::PlasmaAttack, // TRUE Workshop Plasma Ball ULTIMATE!
                BossBehaviorState::Invincible
            };
            return kP2[static_cast<size_t>(rt.PatternStep) % 8];
        }
        // Phase 3 — Overload: Aggressive frequent Dive Charges with deployed scythe arms + full arsenal
        static constexpr BossBehaviorState kP3[] = {
            BossBehaviorState::PaddleCharge, // Dive Charge #1
            BossBehaviorState::GravityShift,
            BossBehaviorState::Attack,
            BossBehaviorState::GravityField,
            BossBehaviorState::PaddleCharge, // Dive Charge #2
            BossBehaviorState::MeteorShower,
            BossBehaviorState::PlasmaAttack, // TRUE Workshop Plasma Ball ULTIMATE!
            BossBehaviorState::Invincible
        };
        return kP3[static_cast<size_t>(rt.PatternStep) % 8];
    }

    Vector2f m_startPos{0.0f, -235.0f};
};

class PlasmaTelegraphState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Telegraph; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime& rt) const noexcept override
    {
        switch (rt.ActiveTelegraph)
        {
        case BossTelegraphKind::PlasmaCannon: return "CHARGING PLASMA CANNON";
        case BossTelegraphKind::GravityField: return "GRAVITY FIELD PRIMING";
        case BossTelegraphKind::PaddleCharge: return "INCOMING DIVE CHARGE";
        case BossTelegraphKind::MeteorShower: return "SUMMONING METEOR SHOWER";
        case BossTelegraphKind::GravityShift: return BossRuntime::GravityDirectionLabel(rt.PendingGravityDir);
        case BossTelegraphKind::None:
        default:                              return "CHARGING ATTACK";
        }
    }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.TelegraphRatio = 0.0f;
        rt.CannonCharge = 0.0f;
        rt.ChargeTelegraphActive = false;

        switch (rt.PendingAttackState)
        {
        case BossBehaviorState::Attack:
            rt.ActiveTelegraph = BossTelegraphKind::None;
            rt.TelegraphDuration = (rt.Phase == BossPhase::Phase3) ? 0.42f : 0.55f;
            rt.ArenaLightColor = Color{75, 225, 255, 255};
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::TelegraphCharge, 60.0f, 1.15f});
            break;

        case BossBehaviorState::PlasmaAttack:
            rt.ActiveTelegraph = BossTelegraphKind::PlasmaCannon;
            rt.TelegraphDuration = (rt.Phase == BossPhase::Phase3) ? 1.05f : 1.22f;
            rt.PhaseBannerText = "ULTIMATE: PLASMA ORB";
            rt.PhaseBannerTimer = 1.65f;
            rt.ArenaLightColor = Color{175, 85, 255, 255};
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::CannonCharge, 84.0f, (rt.Phase == BossPhase::Phase3) ? 1.08f : 0.96f});
            ctx.VisualFeedbacks.push_back(BossVisualFeedback{rt.CurrentPosition + Vector2f{0.0f, 55.0f}, Color{190, 95, 255, 255}, 340.0f, 26, true});
            break;

        case BossBehaviorState::GravityField:
            rt.ActiveTelegraph = BossTelegraphKind::GravityField;
            rt.TelegraphDuration = (rt.Phase == BossPhase::Phase3) ? 0.65f : 0.80f;
            rt.ArenaLightColor = Color{185, 80, 255, 255};
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::GravityFieldActivate, 78.0f, 1.0f});
            break;

        case BossBehaviorState::PaddleCharge:
            rt.ActiveTelegraph = BossTelegraphKind::PaddleCharge;
            rt.TelegraphDuration = (rt.Phase == BossPhase::Phase3) ? 0.92f : 1.00f;
            rt.ChargeLaneX = std::clamp(ctx.PaddlePosition.X, -420.0f, 420.0f);
            rt.ChargeLaneWidth = (rt.Phase == BossPhase::Phase3) ? 330.0f : 176.0f;
            rt.ChargeTelegraphActive = true;
            rt.ArenaLightColor = Color{255, 70, 175, 255};
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::CannonCharge, 74.0f, 0.82f});
            break;

        case BossBehaviorState::MeteorShower:
            rt.ActiveTelegraph = BossTelegraphKind::MeteorShower;
            rt.TelegraphDuration = 0.78f;
            rt.MeteorAlertActive = true;
            rt.MeteorAlertTimer = 3.2f;
            rt.ArenaLightColor = Color{255, 110, 145, 255};
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::MeteorTrigger, 78.0f, 1.0f});
            break;

        case BossBehaviorState::GravityShift:
        default:
        {
            rt.ActiveTelegraph = BossTelegraphKind::GravityShift;
            rt.TelegraphDuration = 0.76f;
            static constexpr BossGravityDirection kDirs[] = {
                BossGravityDirection::Up,
                BossGravityDirection::Down,
                BossGravityDirection::Inverted,
                BossGravityDirection::LeftPull,
                BossGravityDirection::RightPull
            };
            rt.PendingGravityDir = kDirs[static_cast<size_t>(rt.GravityCycleIndex) % 5];
            rt.GravityCycleIndex++;
            rt.ArenaLightColor = Color{175, 90, 255, 255};
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::GravityShift, 76.0f, 1.0f});
            break;
        }
        }
        rt.ArenaLightFlash = 0.50f;
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        const float dur = std::max(0.25f, rt.TelegraphDuration);
        rt.TelegraphRatio = std::clamp(rt.StateTimer / dur, 0.0f, 1.0f);

        if (rt.ActiveTelegraph == BossTelegraphKind::PlasmaCannon)
        {
            rt.CannonCharge = rt.TelegraphRatio;
            rt.WingSpread = 0.90f * rt.TelegraphRatio;
            rt.ThrusterFlare = 1.0f + 0.85f * rt.TelegraphRatio;
            rt.ArenaLightFlash = std::max(rt.ArenaLightFlash, 0.28f + 0.45f * rt.TelegraphRatio);
        }
        else if (rt.ActiveTelegraph == BossTelegraphKind::GravityField)
        {
            rt.WingSpread = 0.85f * rt.TelegraphRatio;
            rt.GravityFieldCharge = rt.TelegraphRatio * 0.35f;
        }
        else if (rt.ActiveTelegraph == BossTelegraphKind::PaddleCharge)
        {
            // Align smoothly with locked lane early, then lock lane in final 45% so player can cleanly dodge!
            if (rt.TelegraphRatio < 0.55f)
            {
                const float desiredX = std::clamp(ctx.PaddlePosition.X, -420.0f, 420.0f);
                rt.ChargeLaneX += (desiredX - rt.ChargeLaneX) * std::min(1.0f, ctx.Dt * 4.5f);
            }
            rt.CurrentPosition.X += (rt.ChargeLaneX - rt.CurrentPosition.X) * std::min(1.0f, ctx.Dt * 6.5f);
            rt.CurrentPosition.Y = rt.BasePosition.Y - 22.0f * rt.TelegraphRatio;
            rt.WingSpread = -0.65f * rt.TelegraphRatio;
            rt.ThrusterFlare = 1.0f + 1.25f * rt.TelegraphRatio;
        }
        else if (rt.ActiveTelegraph == BossTelegraphKind::MeteorShower)
        {
            rt.CurrentPosition.Y = rt.BasePosition.Y - 18.0f * rt.TelegraphRatio;
            rt.WingSpread = 0.70f * rt.TelegraphRatio;
            rt.ThrusterFlare = 1.45f;
        }
        else if (rt.ActiveTelegraph == BossTelegraphKind::GravityShift)
        {
            rt.WingSpread = 0.55f * std::sin(rt.TelegraphRatio * kPi);
        }

        if (rt.StateTimer >= dur && ctx.CombatActive)
        {
            fsm.TransitionTo(rt.PendingAttackState, ctx);
        }
    }
};

// Normal Plasma Bolts (standard ranged attack — fast readable plasma pulses)
class PlasmaNormalShotState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Attack; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "PLASMA SALVO"; }

    void OnEnter(BossRuntime& rt, BossCombatContext&) override
    {
        m_waveIndex = 0;
        m_waveTimer = 0.0f;
        m_maxWaves = (rt.Phase == BossPhase::Phase3) ? 3 : 2;
        rt.WingSpread = 0.25f;
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        if (!ctx.CombatActive) return;

        const float swayVel = std::cos(rt.AnimTime * 2.5f) * 58.0f;
        rt.CurrentPosition.X = std::clamp(rt.CurrentPosition.X + swayVel * ctx.Dt, -340.0f, 340.0f);
        rt.ShipTiltDeg = std::clamp(swayVel * 0.05f, -6.0f, 6.0f);

        m_waveTimer -= ctx.Dt;
        const Vector2f muzzlePos = rt.CurrentPosition + Vector2f{0.0f, 60.0f};

        if (m_waveIndex < m_maxWaves && m_waveTimer <= 0.0f)
        {
            const float aimDx = std::clamp((ctx.PaddlePosition.X - muzzlePos.X) * 0.42f, -170.0f, 170.0f);
            const Color electricBlue{75, 232, 255, 255};
            const Color vividMagenta{232, 85, 255, 255};

            const int halfSpread = (rt.Phase == BossPhase::Phase1) ? 1 : 1;
            for (int i = -halfSpread; i <= halfSpread; ++i)
            {
                const float vx = aimDx * 0.55f + static_cast<float>(i) * 118.0f;
                const float vy = (rt.Phase == BossPhase::Phase3) ? 265.0f : 235.0f;
                ctx.ProjectilesToSpawn.push_back(BossProjectileSpawn{
                    muzzlePos + Vector2f{static_cast<float>(i) * 28.0f, 0.0f},
                    Vector2f{vx, vy}, 15.0f, 14.5f, (i == 0) ? vividMagenta : electricBlue, true
                });
            }

            rt.CannonRecoil = 0.65f;
            fsm.EmitAudioCue(ctx, BossAudioCueType::PlasmaShot, 70.0f, 1.05f + 0.07f * static_cast<float>(m_waveIndex), 0.07f);
            m_waveIndex++;
            m_waveTimer = (rt.Phase == BossPhase::Phase3) ? 0.46f : 0.62f;
        }

        if (rt.StateTimer >= 1.38f)
        {
            rt.WingSpread = 0.0f;
            fsm.TransitionTo((rt.Phase == BossPhase::Phase1) ? BossBehaviorState::Vulnerable : BossBehaviorState::Idle, ctx);
        }
    }

private:
    int   m_waveIndex = 0;
    int   m_maxWaves = 2;
    float m_waveTimer = 0.0f;
};

// Attack 1 — TRUE Workshop Plasma Ball ULTIMATE: Rare, fires real splitting Workshop Plasma Orbs toward paddle!
class PlasmaCannonAttackState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::PlasmaAttack; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "ULTIMATE: PLASMA ORB"; }

    void OnEnter(BossRuntime& rt, BossCombatContext&) override
    {
        m_fired = false;
        rt.CannonCharge = 1.0f;
        rt.WingSpread = 0.94f;
        rt.ThrusterFlare = 1.95f;
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        if (!ctx.CombatActive) return;

        rt.ShipTiltDeg *= std::max(0.0f, 1.0f - ctx.Dt * 6.0f);
        const Vector2f muzzlePos = rt.CurrentPosition + Vector2f{0.0f, 68.0f};

        if (!m_fired)
        {
            m_fired = true;

            const Vector2f toPaddle = ctx.PaddlePosition - muzzlePos;
            const Vector2f aimDir = (toPaddle.Length() > 1.0f) ? toPaddle.Normalized() : Vector2f{0.0f, 1.0f};
            const float baseAngle = std::atan2(aimDir.Y, aimDir.X);

            // True Workshop Level 4 Plasma Ball Ultimate:
            // 3 large Plasma Orbs (Scale 1.5, Radius 27, Gen 2 -> splits into 2 -> splits into 2 = 4 per orb!)
            const float speed = (rt.Phase == BossPhase::Phase3) ? 415.0f : ((rt.Phase == BossPhase::Phase2) ? 390.0f : 365.0f);
            const float dmg = (rt.Phase == BossPhase::Phase3) ? 24.0f : 20.0f;
            for (int i = -1; i <= 1; ++i)
            {
                const float a = baseAngle + static_cast<float>(i) * 0.34f; // +-20 deg fan matching Workshop Lv.4
                ctx.UltimatePlasmaOrbsToSpawn.push_back(BossUltimatePlasmaOrbSpawn{
                    muzzlePos + Vector2f{static_cast<float>(i) * 28.0f, 0.0f},
                    Vector2f{std::cos(a) * speed, std::sin(a) * speed},
                    1.5f, 27.0f, 1.15f, 2, 2, dmg
                });
            }

            rt.CannonRecoil = 1.0f;
            rt.PlasmaUltimateBeamTimer = 0.36f;
            rt.ArenaLightFlash = 0.98f;
            rt.ArenaLightColor = Color{185, 80, 255, 255};
            ctx.TriggerPlasmaUltimateFlash = true;

            fsm.EmitAudioCue(ctx, BossAudioCueType::PlasmaShot, 92.0f, 0.88f, 0.08f);
            ctx.VisualFeedbacks.push_back(BossVisualFeedback{muzzlePos, Color{190, 90, 255, 255}, 480.0f, 40, true});
        }

        const float totalDur = 1.35f;
        rt.CannonCharge = std::clamp(1.0f - (rt.StateTimer / totalDur) * 0.95f, 0.0f, 1.0f);

        if (rt.StateTimer >= totalDur)
        {
            rt.CannonCharge = 0.0f;
            rt.WingSpread = 0.0f;
            rt.ThrusterFlare = 1.0f;
            // Discharging the true Plasma Ultimate overheats the reactor -> generous Vulnerable window!
            fsm.TransitionTo(BossBehaviorState::Vulnerable, ctx);
        }
    }

private:
    bool m_fired = false;
};

// Attack 2 — Gravitational Field: Pulls active balls into a vortex, then violently expels them!
class PlasmaGravityFieldState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::GravityField; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime& rt) const noexcept override
    {
        return rt.GravityFieldExpelling ? "GRAVITY SHOCKWAVE!" : "GRAVITATIONAL FIELD";
    }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.GravityFieldActive = true;
        rt.GravityFieldExpelling = false;
        rt.GravityFieldRadius = 720.0f;
        rt.GravityFieldStrength = 1100.0f;
        rt.GravityFieldCharge = 0.2f;
        rt.WingSpread = 0.92f;
        rt.ArenaLightColor = Color{195, 75, 255, 255};
        rt.ArenaLightFlash = 0.55f;
        m_expelled = false;
        m_attractPulseTimer = 0.0f;
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::GravityAttract, 76.0f, 1.0f});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        if (!ctx.CombatActive) return;

        // Drift smoothly near upper center while channeling gravity well
        rt.CurrentPosition.X += (0.0f - rt.CurrentPosition.X) * std::min(1.0f, ctx.Dt * 2.2f);
        rt.CurrentPosition.Y = rt.BasePosition.Y + 14.0f + std::sin(rt.StateTimer * 8.0f) * 4.0f;

        const float attractDuration = (rt.Phase == BossPhase::Phase3) ? 1.60f : 1.85f;
        const float totalDuration = attractDuration + 0.65f;

        if (!m_expelled)
        {
            const float chargeT = std::clamp(rt.StateTimer / attractDuration, 0.0f, 1.0f);
            rt.GravityFieldCharge = 0.2f + 0.8f * chargeT;
            rt.GravityFieldStrength = (rt.Phase == BossPhase::Phase3 ? 1450.0f : 1220.0f) * (0.65f + 0.55f * chargeT);
            rt.WingSpread = 0.85f + 0.15f * std::sin(rt.StateTimer * 14.0f);

            m_attractPulseTimer += ctx.Dt;
            if (m_attractPulseTimer >= 0.72f)
            {
                m_attractPulseTimer = 0.0f;
                fsm.EmitAudioCue(ctx, BossAudioCueType::GravityAttract, 66.0f, 1.08f + chargeT * 0.2f, 0.35f);
            }

            if (rt.StateTimer >= attractDuration)
            {
                m_expelled = true;
                rt.GravityFieldExpelling = true;
                rt.GravityFieldStrength = 0.0f;
                rt.GravityExpelWaveTimer = 0.65f;
                rt.ArenaLightFlash = 0.95f;
                rt.ArenaLightColor = Color{240, 110, 255, 255};
                rt.WingSpread = -0.35f;

                ctx.TriggerGravityExpel = true;
                ctx.GravityExpelSpeed = 820.0f;
                fsm.EmitAudioCue(ctx, BossAudioCueType::GravityExpel, 88.0f, 1.0f, 0.15f);
                ctx.VisualFeedbacks.push_back(BossVisualFeedback{rt.CurrentPosition, Color{230, 95, 255, 255}, 520.0f, 38, true});
            }
        }
        else
        {
            rt.GravityFieldCharge = std::max(0.0f, 1.0f - (rt.StateTimer - attractDuration) / 0.55f);
        }

        if (rt.StateTimer >= totalDuration)
        {
            fsm.TransitionTo(BossBehaviorState::Vulnerable, ctx);
        }
    }

    void OnExit(BossRuntime& rt, BossCombatContext&) override
    {
        rt.GravityFieldActive = false;
        rt.GravityFieldExpelling = false;
        rt.GravityFieldStrength = 0.0f;
        rt.GravityFieldCharge = 0.0f;
        rt.WingSpread = 0.0f;
    }

private:
    bool  m_expelled = false;
    float m_attractPulseTimer = 0.0f;
};

// Attack 3 — Paddle Charge: Telegraphed high-speed ramming dive toward the paddle!
class PlasmaPaddleChargeState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::PaddleCharge; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime& rt) const noexcept override
    {
        return rt.IsChargingDive ? "DREADNOUGHT CHARGE!" : "RECOVERING ALTITUDE";
    }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.SubStage = 0;
        rt.ChargeTelegraphActive = true;
        rt.IsChargingDive = true;
        rt.ArmSwipeActive = (rt.Phase == BossPhase::Phase3);
        rt.ArmSwipeDeploy = 0.0f;
        rt.ChargeHitThisDive = false;
        rt.WingSpread = -0.78f;
        rt.ThrusterFlare = 2.4f;
        rt.ShipTiltDeg = 0.0f;
        rt.ArenaLightColor = Color{255, 70, 175, 255};
        rt.ArenaLightFlash = 0.65f;
        m_startY = rt.CurrentPosition.Y;
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::ShipCharge, 84.0f, (rt.Phase == BossPhase::Phase3) ? 1.12f : 1.0f});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        if (!ctx.CombatActive) return;

        const float diveDur = (rt.Phase == BossPhase::Phase3) ? 0.46f : 0.54f;
        const float pauseDur = 0.28f;
        const float ascentDur = 0.74f;
        // Dive directly through the paddle's actual Y corridor so failing to dodge reliably hits the paddle!
        const float apexY = std::clamp(ctx.PaddlePosition.Y - 10.0f, 260.0f, 330.0f);

        if (rt.StateTimer < diveDur)
        {
            const float t = rt.StateTimer / diveDur;
            const float accelT = t * t * (2.2f - 1.2f * t);
            rt.CurrentPosition.X = rt.ChargeLaneX;
            rt.CurrentPosition.Y = m_startY + (apexY - m_startY) * std::clamp(accelT, 0.0f, 1.0f);
            rt.ThrusterFlare = 2.4f;
            if (rt.ArmSwipeActive)
            {
                // Phase 3: Mechanical arms deploy wide outward & forward with plasma scythe blades!
                rt.ArmSwipeDeploy = SmoothStep(std::clamp((t - 0.15f) / 0.65f, 0.0f, 1.0f));
                rt.WingSpread = -0.60f + 1.65f * rt.ArmSwipeDeploy;
            }
            else
            {
                rt.WingSpread = -0.80f;
            }
            ctx.CheckShipChargePaddleHit = true;
            ctx.ShipChargeDamage = (rt.Phase == BossPhase::Phase3) ? 34.0f : 30.0f;
        }
        else if (rt.StateTimer < diveDur + pauseDur)
        {
            if (rt.SubStage == 0)
            {
                rt.SubStage = 1;
                const Vector2f slamPos{rt.ChargeLaneX, apexY + 32.0f};
                ctx.TriggerChargeGroundSlam = true;
                ctx.ChargeGroundSlamPos = slamPos;
                ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::PaddleImpact, 92.0f, 0.68f});
                ctx.VisualFeedbacks.push_back(BossVisualFeedback{
                    slamPos, Color{255, 85, 195, 255}, 340.0f, 28, true
                });
            }
            rt.ChargeTelegraphActive = false;
            rt.CurrentPosition.X = rt.ChargeLaneX;
            rt.CurrentPosition.Y = apexY;
            rt.ThrusterFlare = 1.5f;
            if (rt.ArmSwipeActive) rt.ArmSwipeDeploy = 1.0f;
            ctx.CheckShipChargePaddleHit = true;
            ctx.ShipChargeDamage = (rt.Phase == BossPhase::Phase3) ? 34.0f : 30.0f;
        }
        else
        {
            rt.ChargeTelegraphActive = false;
            rt.IsChargingDive = false;
            const float t = SmoothStep((rt.StateTimer - diveDur - pauseDur) / ascentDur);
            rt.CurrentPosition.X = rt.ChargeLaneX;
            rt.CurrentPosition.Y = apexY + (rt.BasePosition.Y - apexY) * t;
            rt.ArmSwipeDeploy = rt.ArmSwipeActive ? (1.0f - t) : 0.0f;
            rt.WingSpread = rt.ArmSwipeActive ? (1.05f * (1.0f - t)) : (-0.80f + 0.95f * t);
            rt.ThrusterFlare = 1.6f - 0.6f * t;

            if (rt.StateTimer >= diveDur + pauseDur + ascentDur)
            {
                rt.CurrentPosition.Y = rt.BasePosition.Y;
                rt.ArmSwipeActive = false;
                rt.ArmSwipeDeploy = 0.0f;
                rt.WingSpread = 0.0f;
                rt.ThrusterFlare = 1.0f;
                fsm.TransitionTo(BossBehaviorState::Vulnerable, ctx);
            }
        }
    }

    void OnExit(BossRuntime& rt, BossCombatContext&) override
    {
        rt.ChargeTelegraphActive = false;
        rt.IsChargingDive = false;
        rt.ArmSwipeActive = false;
        rt.ArmSwipeDeploy = 0.0f;
        rt.ThrusterFlare = 1.0f;
        rt.WingSpread = 0.0f;
    }

private:
    float m_startY = -235.0f;
};

// Environmental Event 1 — Meteor Shower (explicitly boss-triggered & choreographed!)
class PlasmaMeteorShowerState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::MeteorShower; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "METEOR BARRAGE"; }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.MeteorAlertActive = true;
        rt.MeteorAlertTimer = 3.0f;
        rt.WingSpread = 0.75f;
        rt.ThrusterFlare = 1.5f;
        rt.ArenaLightColor = Color{255, 105, 165, 255};
        rt.ArenaLightFlash = 0.65f;
        m_waveIndex = 0;
        m_waveTimer = 0.0f;
        m_totalWaves = (rt.Phase == BossPhase::Phase3) ? 3 : 2;
        ctx.VisualFeedbacks.push_back(BossVisualFeedback{rt.CurrentPosition + Vector2f{0.0f, -35.0f}, Color{255, 120, 190, 255}, 340.0f, 24, false});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        if (!ctx.CombatActive) return;

        rt.CurrentPosition.Y = rt.BasePosition.Y - 14.0f + std::sin(rt.StateTimer * 6.0f) * 5.0f;
        m_waveTimer -= ctx.Dt;

        if (m_waveIndex < m_totalWaves && m_waveTimer <= 0.0f)
        {
            const int count = (rt.Phase == BossPhase::Phase3) ? 3 : 2;
            for (int i = 0; i < count; ++i)
            {
                const int laneSeed = (rt.PatternStep * 3 + m_waveIndex * 5 + i * 7) % 9;
                const float spawnX = -460.0f + static_cast<float>(laneSeed) * 115.0f;
                const float driftX = (laneSeed % 2 == 0 ? 1.0f : -1.0f) * (35.0f + static_cast<float>((laneSeed * 19) % 75));
                const float speedY = (rt.Phase == BossPhase::Phase3 ? 285.0f : 245.0f) + static_cast<float>(i) * 24.0f;
                ctx.MeteorsToSpawn.push_back(BossMeteorSpawn{
                    Vector2f{spawnX, -400.0f},
                    Vector2f{driftX, speedY},
                    21.0f + static_cast<float>(i % 2) * 4.0f,
                    22.0f
                });
            }
            fsm.EmitAudioCue(ctx, BossAudioCueType::MeteorTrigger, 68.0f, 1.05f + 0.08f * static_cast<float>(m_waveIndex), 0.18f);
            m_waveIndex++;
            m_waveTimer = 0.52f;
        }

        if (rt.StateTimer >= 1.35f)
        {
            rt.WingSpread = 0.0f;
            rt.ThrusterFlare = 1.0f;
            fsm.TransitionTo(BossBehaviorState::Idle, ctx);
        }
    }

private:
    int   m_waveIndex = 0;
    int   m_totalWaves = 2;
    float m_waveTimer = 0.0f;
};

// Environmental Event 2 — Gravity Shift (boss alters real arena gravity forces!)
class PlasmaGravityShiftState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::GravityShift; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime& rt) const noexcept override
    {
        return BossRuntime::GravityDirectionLabel(rt.ActiveGravityDir);
    }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.ActiveGravityDir = (rt.PendingGravityDir == BossGravityDirection::Normal)
                                  ? BossGravityDirection::Up
                                  : rt.PendingGravityDir;
        rt.ActiveGravityForce = BossRuntime::GravityForceForDirection(rt.ActiveGravityDir, rt.Phase);
        rt.GravityShiftDuration = (rt.Phase == BossPhase::Phase3) ? 8.2f : 6.8f;
        rt.GravityShiftTimer = rt.GravityShiftDuration;

        rt.PhaseBannerText = BossRuntime::GravityDirectionLabel(rt.ActiveGravityDir);
        rt.PhaseBannerTimer = 1.9f;
        rt.ArenaLightColor = Color{180, 95, 255, 255};
        rt.ArenaLightFlash = 0.85f;
        rt.WingSpread = 0.78f;

        ctx.VisualFeedbacks.push_back(BossVisualFeedback{rt.CurrentPosition, Color{180, 95, 255, 255}, 420.0f, 28, true});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        rt.WingSpread = 0.78f * std::max(0.0f, 1.0f - rt.StateTimer / 0.65f);
        if (rt.StateTimer >= 0.65f && ctx.CombatActive)
        {
            // Boss keeps fighting while the shifted gravity persists across the arena!
            fsm.TransitionTo(BossBehaviorState::Idle, ctx);
        }
    }
};

// Dedicated Vulnerable state for Plasma Boss (returns cleanly to Idle!)
class PlasmaVulnerableState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Vulnerable; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return true; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "CORE EXPOSED - STRIKE NOW"; }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.TelegraphRatio = 0.0f;
        rt.WingSpread = 0.52f;
        rt.ThrusterFlare = 0.65f;
        rt.ArenaLightColor = Color{255, 215, 78, 255};
        rt.ArenaLightFlash = 0.35f;
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::VulnerableOpen, 68.0f, 1.06f});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        // Calm hover exposing the radiant energy core for bumper bank shots & direct hits
        rt.CurrentPosition.X += std::sin(rt.StateTimer * 1.4f) * 26.0f * ctx.Dt;
        rt.CurrentPosition.X = std::clamp(rt.CurrentPosition.X, -320.0f, 320.0f);
        rt.CurrentPosition.Y = rt.BasePosition.Y + 20.0f + std::sin(rt.StateTimer * 3.2f) * 6.0f;
        rt.ShipTiltDeg *= std::max(0.0f, 1.0f - ctx.Dt * 5.0f);

        const float duration = (rt.Phase == BossPhase::Phase3) ? 2.0f : ((rt.Phase == BossPhase::Phase2) ? 2.4f : 2.9f);
        if (rt.StateTimer >= duration && ctx.CombatActive)
        {
            rt.WingSpread = 0.0f;
            rt.ThrusterFlare = 1.0f;
            fsm.TransitionTo(BossBehaviorState::Idle, ctx);
        }
    }
};

// Dedicated Invincible Barrier state (true mechanical immunity with visible plasma shield dome!)
class PlasmaInvincibleState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Invincible; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return true; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "PLASMA SHIELD - IMMUNE"; }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.InvincibleFlashTimer = 0.45f;
        rt.WingSpread = -0.35f;
        rt.ThrusterFlare = 1.35f;
        rt.ArenaLightColor = Color{110, 225, 255, 255};
        rt.ArenaLightFlash = 0.35f;
        m_startPos = rt.CurrentPosition;
        const float side = (rt.CurrentPosition.X >= 0.0f) ? -230.0f : 230.0f;
        rt.TargetPosition = Vector2f{side, rt.BasePosition.Y - 12.0f};
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::HitInvincible, 66.0f, 0.88f});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        const float duration = (rt.Phase == BossPhase::Phase3) ? 1.55f : 1.75f;
        const float t = SmoothStep(rt.StateTimer / duration);
        rt.CurrentPosition.X = m_startPos.X + (rt.TargetPosition.X - m_startPos.X) * t;
        rt.CurrentPosition.Y = m_startPos.Y + (rt.TargetPosition.Y - m_startPos.Y) * t;

        if (rt.StateTimer >= duration && ctx.CombatActive)
        {
            rt.WingSpread = 0.0f;
            rt.ThrusterFlare = 1.0f;
            fsm.TransitionTo(BossBehaviorState::Idle, ctx);
        }
    }

private:
    Vector2f m_startPos{0.0f, -235.0f};
};

// Dedicated Spaceship Defeated Destruction Sequence for Plasma Boss
class PlasmaDefeatedState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Defeated; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return true; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "DREADNOUGHT DESTROYED"; }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        // Lock Boss at 1 HP (Invincible) during the Final Stand so the player can still lose balls/lives!
        rt.CurrentHealth = 1.0f;
        rt.Phase = BossPhase::Phase3;
        rt.MainBodyVisible = true;
        rt.GravityFieldActive = false;
        rt.GravityFieldExpelling = false;
        rt.ChargeTelegraphActive = false;
        rt.IsChargingDive = false;
        rt.ActiveGravityDir = BossGravityDirection::Normal;
        rt.ActiveGravityForce = Vector2f{0.0f, 0.0f};
        rt.GravityShiftTimer = 0.0f;
        rt.MeteorAlertActive = false;
        rt.HostileBumpersActive = true;
        rt.SubStage = 0;

        rt.DefeatTimer = 0.0f;
        // Fast & complete Final Stand: 0..3.4s ALL 6 Hostile Bumpers dive & explode -> 3.4..4.15s Final Charge -> 4.15..6.8s Crash & Victory!
        rt.DefeatDuration = 6.8f;
        rt.DefeatExplosionIndex = 0;
        rt.DefeatCinematicComplete = false;
        rt.LeftWingDetachOffset = 0.0f;
        rt.RightWingDetachOffset = 0.0f;
        rt.PhaseBannerText = "FINAL OVERLOAD";
        rt.PhaseBannerTimer = 2.0f;

        ctx.HasMusicPitchChange = true;
        ctx.MusicPitchTarget = 1.14f;
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::PhaseShift, 88.0f, 0.85f});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        // Wait until the ball is launched (CombatActive) before advancing the 1-HP Final Stand!
        if (rt.CurrentHealth > 0.0f && !ctx.CombatActive)
        {
            return;
        }
        rt.DefeatTimer += ctx.Dt;

        // Phase A (0.0s .. 3.4s): Boss locked at 1 HP until ALL 6 Hostile Bumpers have dived & exploded on the floor/paddle!
        if (rt.DefeatTimer < 3.4f)
        {
            rt.CurrentHealth = 1.0f;
            rt.ShipTiltDeg = std::sin(rt.DefeatTimer * 24.0f) * 7.0f;
            rt.CurrentPosition.X += (ctx.PaddlePosition.X - rt.CurrentPosition.X) * std::min(1.0f, ctx.Dt * 1.8f);
            rt.CurrentPosition.Y = rt.BasePosition.Y - 12.0f + std::sin(rt.DefeatTimer * 9.0f) * 6.0f;
            rt.ChargeLaneX = std::clamp(ctx.PaddlePosition.X, -520.0f, 520.0f);
            rt.ArenaLightColor = Color{255, 55, 85, 255};
            rt.ArenaLightFlash = 0.35f + 0.25f * std::sin(rt.DefeatTimer * 16.0f);
            return;
        }

        // Phase B (3.4s .. 4.15s): All 6 bumpers exploded -> Boss attempts one LAST DESPERATE CHARGE into the floor!
        if (rt.DefeatTimer < 4.15f)
        {
            rt.CurrentHealth = 1.0f;
            if (rt.SubStage == 0)
            {
                rt.SubStage = 1;
                rt.ChargeTelegraphActive = true;
                rt.IsChargingDive = true;
                rt.ChargeLaneX = std::clamp(ctx.PaddlePosition.X, -520.0f, 520.0f);
                rt.ThrusterFlare = 3.2f;
                ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::ShipCharge, 94.0f, 0.78f});
            }
            const float t = std::clamp((rt.DefeatTimer - 3.4f) / 0.75f, 0.0f, 1.0f);
            rt.CurrentPosition.X = rt.ChargeLaneX;
            rt.CurrentPosition.Y = rt.BasePosition.Y + (405.0f - rt.BasePosition.Y) * (t * t);
            rt.ShipTiltDeg = std::sin(rt.DefeatTimer * 44.0f) * 11.0f;
            ctx.CheckShipChargePaddleHit = true;
            ctx.ShipChargeDamage = 28.0f;
            return;
        }

        // Phase C (4.15s .. 6.8s): CRASHED INTO THE TRUE ARENA FLOOR (Y=450) -> Boss hits 0 HP & explodes!
        if (rt.SubStage < 2)
        {
            rt.SubStage = 2;
            rt.CurrentHealth = 0.0f;
            rt.Phase = BossPhase::Defeated;
            rt.ChargeTelegraphActive = false;
            rt.IsChargingDive = false;
            rt.HostileBumpersActive = false;
            rt.CurrentPosition.Y = 405.0f;
            rt.ArenaLightColor = Color{255, 95, 195, 255};
            rt.ArenaLightFlash = 1.0f;
            ctx.VisualFeedbacks.push_back(BossVisualFeedback{Vector2f{rt.CurrentPosition.X, 442.0f}, Color{255, 110, 215, 255}, 520.0f, 44, true});
            ctx.HasMusicPitchChange = true;
            ctx.MusicPitchTarget = 0.82f;
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::ShipDestruction, 96.0f, 1.0f});
        }

        const float crashProg = std::clamp((rt.DefeatTimer - 4.15f) / (rt.DefeatDuration - 4.15f), 0.0f, 1.0f);
        rt.ShipTiltDeg = std::sin(rt.DefeatTimer * 32.0f) * (8.0f + crashProg * 16.0f);
        rt.LeftWingDetachOffset = crashProg * crashProg * 130.0f;
        rt.RightWingDetachOffset = crashProg * crashProg * 130.0f;
        rt.ThrusterFlare = std::max(0.0f, 1.4f * (1.0f - crashProg));

        const int targetExplosions = static_cast<int>((rt.DefeatTimer - 4.15f) / 0.22f);
        if (targetExplosions > rt.DefeatExplosionIndex && rt.DefeatExplosionIndex < 11)
        {
            rt.DefeatExplosionIndex++;
            const float angle = static_cast<float>(rt.DefeatExplosionIndex) * 2.15f;
            const float dist = 30.0f + static_cast<float>((rt.DefeatExplosionIndex * 41) % 130);
            const Vector2f expPos = rt.CurrentPosition + Vector2f{std::cos(angle) * dist, std::sin(angle) * (dist * 0.45f)};
            const Color expCol = (rt.DefeatExplosionIndex % 3 == 0)
                                     ? Color{255, 224, 92, 255}
                                     : ((rt.DefeatExplosionIndex % 2 == 0) ? rt.PrimaryColor : rt.AccentColor);
            ctx.VisualFeedbacks.push_back(BossVisualFeedback{expPos, expCol, 380.0f, 32, true});
            fsm.EmitAudioCue(ctx, BossAudioCueType::SelfDestructBoom, 76.0f, 0.78f + static_cast<float>(rt.DefeatExplosionIndex) * 0.04f, 0.14f);
        }

        if (rt.DefeatTimer >= rt.DefeatDuration && !rt.DefeatCinematicComplete)
        {
            rt.DefeatCinematicComplete = true;
            rt.MainBodyVisible = false;
            rt.ArenaLightFlash = 1.0f;
            rt.ArenaLightColor = Color{255, 240, 255, 255};
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::DefeatClimax, 96.0f, 1.0f});
            ctx.VisualFeedbacks.push_back(BossVisualFeedback{rt.CurrentPosition, Color{255, 255, 255, 255}, 720.0f, 68, true});
        }
    }
};

// =============================================================================
// Standard Combat Cycle States (Used by Pyro-Core V2 and OMEGA-01)
// =============================================================================

class BossRepositionState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Reposition; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "REPOSITIONING"; }

    void OnEnter(BossRuntime& rt, BossCombatContext&) override
    {
        rt.MainBodyVisible = true;
        rt.SubEntities.clear();
        const float swing = (rt.PatternStep % 2 == 0) ? 1.0f : -1.0f;
        const float amp = (rt.Phase == BossPhase::Phase3) ? 245.0f : ((rt.Phase == BossPhase::Phase2) ? 205.0f : 165.0f);
        const float offsetX = (rt.PatternStep % 3 == 2) ? 0.0f : (swing * amp);
        rt.TargetPosition = Vector2f{rt.BasePosition.X + offsetX, rt.BasePosition.Y};
        m_startPos = rt.CurrentPosition;
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        const float duration = (rt.Phase == BossPhase::Phase3) ? 0.85f : 1.15f;
        const float t = SmoothStep(rt.StateTimer / duration);
        rt.CurrentPosition.X = m_startPos.X + (rt.TargetPosition.X - m_startPos.X) * t;
        rt.CurrentPosition.Y = m_startPos.Y + (rt.TargetPosition.Y - m_startPos.Y) * t + std::sin(t * kPi) * -18.0f;

        if (rt.StateTimer >= duration && ctx.CombatActive)
        {
            fsm.TransitionTo(BossBehaviorState::Telegraph, ctx);
        }
    }

private:
    Vector2f m_startPos{0.0f, -230.0f};
};

class BossTelegraphState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Telegraph; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "CHARGING ATTACK"; }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.TelegraphRatio = 0.0f;
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::TelegraphCharge, 56.0f, 1.15f});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        const float duration = (rt.Phase == BossPhase::Phase3) ? 0.52f : 0.72f;
        rt.TelegraphRatio = std::clamp(rt.StateTimer / duration, 0.0f, 1.0f);

        if (rt.StateTimer >= duration && ctx.CombatActive)
        {
            fsm.TransitionTo(BossBehaviorState::Attack, ctx);
        }
    }
};

class BossAttackState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Attack; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return false; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "ATTACKING"; }

    void OnEnter(BossRuntime& rt, BossCombatContext&) override
    {
        m_waveIndex = 0;
        m_pattern = rt.PatternStep % 3;
        rt.PatternStep++;
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        if (!ctx.CombatActive) return;

        rt.CurrentPosition.X += std::sin(rt.AnimTime * 2.2f) * 38.0f * ctx.Dt;
        rt.CurrentPosition.X = std::clamp(rt.CurrentPosition.X, -320.0f, 320.0f);

        const Vector2f corePos = rt.CurrentPosition + rt.WeakPointOffset;
        if (rt.Archetype == BossArchetype::PyroCore)
        {
            UpdatePyroAttack(rt, ctx, corePos);
            if (rt.StateTimer >= 1.55f)
            {
                fsm.TransitionTo(BossBehaviorState::Vulnerable, ctx);
            }
        }
        else
        {
            UpdateOmegaAttack(rt, ctx, corePos);
            if (rt.StateTimer >= 1.65f)
            {
                fsm.TransitionTo(BossBehaviorState::Vulnerable, ctx);
            }
        }
    }

private:
    void UpdatePyroAttack(const BossRuntime& rt, BossCombatContext& ctx, const Vector2f& corePos)
    {
        if (m_waveIndex > 0) return;
        m_waveIndex = 1;

        const Color cinderCol{255, 135, 40, 255};
        const Color beamCol{255, 110, 35, 235};
        const float px = ctx.PaddlePosition.X;

        if (rt.Phase == BossPhase::Phase1)
        {
            for (int i = -2; i <= 1; ++i)
            {
                ctx.ProjectilesToSpawn.push_back(BossProjectileSpawn{
                    corePos, Vector2f{(static_cast<float>(i) + 0.5f) * 90.0f, 235.0f}, 18.0f, 13.0f, cinderCol, false
                });
            }
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::PlasmaShot, 68.0f, 0.85f});
            if (m_pattern == 1)
            {
                ctx.HazardsToSpawn.push_back(BossHazardSpawn{
                    Vector2f{std::clamp(px, -350.0f, 350.0f), 195.0f},
                    Vector2f{175.0f, 52.0f}, HazardEffectType::CameraTilt, 1.2f
                });
            }
        }
        else if (rt.Phase == BossPhase::Phase2)
        {
            ctx.LasersToSpawn.push_back(BossLaserSpawn{px - 105.0f, 28.0f, 0.88f, 1.10f, beamCol});
            ctx.LasersToSpawn.push_back(BossLaserSpawn{px + 105.0f, 28.0f, 1.12f, 1.10f, beamCol});
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::LaserWarn, 62.0f, 1.25f});
            for (int i = -2; i <= 2; ++i)
            {
                ctx.ProjectilesToSpawn.push_back(BossProjectileSpawn{
                    corePos, Vector2f{static_cast<float>(i) * 72.0f, 245.0f}, 19.0f, 13.0f, cinderCol, false
                });
            }
        }
        else
        {
            ctx.LasersToSpawn.push_back(BossLaserSpawn{px - 185.0f, 28.0f, 0.72f, 1.15f, beamCol});
            ctx.LasersToSpawn.push_back(BossLaserSpawn{px, 28.0f, 0.90f, 1.15f, beamCol});
            ctx.LasersToSpawn.push_back(BossLaserSpawn{px + 185.0f, 28.0f, 1.08f, 1.15f, beamCol});
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::LaserWarn, 68.0f, 1.35f});
            for (int i = -3; i <= 3; ++i)
            {
                ctx.ProjectilesToSpawn.push_back(BossProjectileSpawn{
                    corePos, Vector2f{static_cast<float>(i) * 74.0f, 255.0f}, 20.0f, 13.0f, cinderCol, false
                });
            }
        }
    }

    void UpdateOmegaAttack(const BossRuntime& rt, BossCombatContext& ctx, const Vector2f& corePos)
    {
        if (m_waveIndex > 0) return;
        m_waveIndex = 1;

        const Color voidOrbCol{255, 65, 130, 255};
        const Color voidBeamCol{255, 45, 95, 235};
        const float px = ctx.PaddlePosition.X;

        if (rt.Phase == BossPhase::Phase1)
        {
            for (int i = -1; i <= 1; ++i)
            {
                ctx.ProjectilesToSpawn.push_back(BossProjectileSpawn{
                    corePos, Vector2f{static_cast<float>(i) * 110.0f, 240.0f}, 18.0f, 13.0f, voidOrbCol, false
                });
            }
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::PlasmaShot, 70.0f, 0.95f});
        }
        else if (rt.Phase == BossPhase::Phase2)
        {
            ctx.LasersToSpawn.push_back(BossLaserSpawn{px - 125.0f, 28.0f, 0.90f, 1.15f, voidBeamCol});
            ctx.LasersToSpawn.push_back(BossLaserSpawn{px + 125.0f, 28.0f, 0.90f, 1.15f, voidBeamCol});
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::LaserWarn, 66.0f, 1.3f});
            for (int i = -2; i <= 2; ++i)
            {
                ctx.ProjectilesToSpawn.push_back(BossProjectileSpawn{
                    corePos, Vector2f{static_cast<float>(i) * 70.0f, 245.0f}, 19.0f, 13.0f, voidOrbCol, false
                });
            }
        }
        else
        {
            ctx.LasersToSpawn.push_back(BossLaserSpawn{px, 30.0f, 0.68f, 1.25f, voidBeamCol});
            if (m_pattern != 0)
            {
                ctx.LasersToSpawn.push_back(BossLaserSpawn{px - 190.0f, 26.0f, 0.88f, 1.10f, voidBeamCol});
                ctx.LasersToSpawn.push_back(BossLaserSpawn{px + 190.0f, 26.0f, 0.88f, 1.10f, voidBeamCol});
            }
            ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::LaserWarn, 70.0f, 1.4f});
            for (int i = -3; i <= 3; ++i)
            {
                ctx.ProjectilesToSpawn.push_back(BossProjectileSpawn{
                    corePos, Vector2f{static_cast<float>(i) * 76.0f, 260.0f}, 21.0f, 13.0f, voidOrbCol, false
                });
            }
        }
    }

    int m_waveIndex = 0;
    int m_pattern = 0;
};

class BossVulnerableState final : public IBossBehaviorState
{
public:
    BossBehaviorState GetStateId() const noexcept override { return BossBehaviorState::Vulnerable; }
    bool IsInvincible(const BossRuntime&) const noexcept override { return false; }
    bool IsVulnerableWindow(const BossRuntime&) const noexcept override { return true; }
    const char* GetStateLabel(const BossRuntime&) const noexcept override { return "CORE EXPOSED - STRIKE NOW"; }

    void OnEnter(BossRuntime& rt, BossCombatContext& ctx) override
    {
        rt.TelegraphRatio = 0.0f;
        ctx.AudioCues.push_back(BossAudioCue{BossAudioCueType::VulnerableOpen, 64.0f, 1.05f});
    }

    void OnUpdate(BossRuntime& rt, BossCombatContext& ctx, BossStateMachine& fsm) override
    {
        rt.CurrentPosition.X += std::sin(rt.StateTimer * 1.4f) * 28.0f * ctx.Dt;
        rt.CurrentPosition.Y = rt.BasePosition.Y + 18.0f + std::sin(rt.StateTimer * 3.0f) * 6.0f;

        const float duration = (rt.Phase == BossPhase::Phase3) ? 2.4f : 3.2f;
        if (rt.StateTimer >= duration && ctx.CombatActive)
        {
            fsm.TransitionTo(BossBehaviorState::Reposition, ctx);
        }
    }
};
} // namespace

void BossArchetypeFactory::BuildBoss(BossStateMachine& fsm,
                                     BossArchetype archetype,
                                     const Vector2f& basePosition,
                                     float maxHealth,
                                     BossCombatContext& initCtx)
{
    BossRuntime rt{};
    rt.Archetype = archetype;
    rt.BasePosition = basePosition;
    rt.CurrentPosition = basePosition;
    rt.TargetPosition = basePosition;
    rt.MaxHealth = std::max(100.0f, maxHealth);
    rt.CurrentHealth = rt.MaxHealth;
    rt.Phase = BossPhase::Phase1;
    rt.HullSize = Vector2f{270.0f, 96.0f};
    rt.WeakPointOffset = Vector2f{0.0f, 24.0f};
    rt.WeakPointRadius = 34.0f;

    switch (archetype)
    {
    case BossArchetype::PlasmaCore:
        rt.Name = "PLASMA BOSS";
        rt.Title = "ORBITAL DREADNOUGHT";
        rt.MusicPath = "Resources/audio/music/plasma_ultimate.wav";
        rt.PrimaryColor = Color{75, 228, 255, 255};   // Electric Blue
        rt.AccentColor = Color{220, 78, 255, 255};    // Vivid Magenta-Violet
        rt.HullSize = Vector2f{296.0f, 114.0f};
        rt.WeakPointOffset = Vector2f{0.0f, 16.0f};
        rt.WeakPointRadius = 36.0f;
        rt.UsesSurvivalPhase3 = false;
        rt.UsesSpaceDreadnoughtMode = true;
        break;

    case BossArchetype::PyroCore:
        rt.Name = "PYRO-CORE V2";
        rt.Title = "THERMAL CRUSHER";
        rt.MusicPath = "Resources/audio/music/Game-4.ogg";
        rt.PrimaryColor = Color{255, 130, 40, 255};
        rt.AccentColor = Color{255, 225, 85, 255};
        rt.UsesSurvivalPhase3 = false;
        rt.UsesSpaceDreadnoughtMode = false;
        break;

    case BossArchetype::OmegaArchitect:
    default:
        rt.Name = "OMEGA-01";
        rt.Title = "NEXUS ARCHITECT";
        rt.MusicPath = "Resources/audio/music/Game-4.ogg";
        rt.PrimaryColor = Color{215, 65, 255, 255};
        rt.AccentColor = Color{255, 55, 105, 255};
        rt.UsesSurvivalPhase3 = false;
        rt.UsesSpaceDreadnoughtMode = false;
        break;
    }

    fsm.Reset(rt);

    // Shared lifecycle states
    fsm.RegisterState(std::make_unique<BossIntroState>());
    fsm.RegisterState(std::make_unique<BossPhaseTransitionState>());

    if (archetype == BossArchetype::PlasmaCore)
    {
        // Complete modular Space Dreadnought State Machine
        fsm.RegisterState(std::make_unique<PlasmaIdleState>());
        fsm.RegisterState(std::make_unique<PlasmaTelegraphState>());
        fsm.RegisterState(std::make_unique<PlasmaNormalShotState>());
        fsm.RegisterState(std::make_unique<PlasmaCannonAttackState>());
        fsm.RegisterState(std::make_unique<PlasmaGravityFieldState>());
        fsm.RegisterState(std::make_unique<PlasmaPaddleChargeState>());
        fsm.RegisterState(std::make_unique<PlasmaMeteorShowerState>());
        fsm.RegisterState(std::make_unique<PlasmaGravityShiftState>());
        fsm.RegisterState(std::make_unique<PlasmaVulnerableState>());
        fsm.RegisterState(std::make_unique<PlasmaInvincibleState>());
        fsm.RegisterState(std::make_unique<PlasmaDefeatedState>());
    }
    else
    {
        // Standard boss cycle for Pyro-Core V2 and OMEGA-01
        fsm.RegisterState(std::make_unique<BossRepositionState>());
        fsm.RegisterState(std::make_unique<BossTelegraphState>());
        fsm.RegisterState(std::make_unique<BossAttackState>());
        fsm.RegisterState(std::make_unique<BossVulnerableState>());
        fsm.RegisterState(std::make_unique<BossSelfDestructState>());
    }

    fsm.Start(BossBehaviorState::Intro, initCtx);
}
