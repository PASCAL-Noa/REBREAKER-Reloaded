#include "Story/Boss/BossStateMachine.h"
#include <algorithm>
#include <cmath>

void BossStateMachine::Reset(const BossRuntime& initialRuntime)
{
    m_runtime = initialRuntime;
    m_runtime.AudioCooldowns.fill(0.0f);
    m_states.clear();
    m_currentState = nullptr;
}

void BossStateMachine::RegisterState(std::unique_ptr<IBossBehaviorState> state)
{
    if (!state) return;
    const BossBehaviorState id = state->GetStateId();
    m_states[id] = std::move(state);
}

void BossStateMachine::Start(BossBehaviorState initialState, BossCombatContext& ctx)
{
    m_currentState = nullptr;
    TransitionTo(initialState, ctx);
}

void BossStateMachine::TransitionTo(BossBehaviorState nextState, BossCombatContext& ctx)
{
    auto it = m_states.find(nextState);
    if (it == m_states.end() || !it->second)
    {
        return;
    }

    if (m_currentState)
    {
        m_currentState->OnExit(m_runtime, ctx);
    }

    m_currentState = it->second.get();
    m_runtime.StateTimer = 0.0f;
    m_runtime.SubStage = 0;
    m_runtime.TelegraphRatio = 0.0f;
    m_currentState->OnEnter(m_runtime, ctx);
}

void BossStateMachine::EmitAudioCue(BossCombatContext& ctx, BossAudioCueType type, float volume, float pitch, float minInterval)
{
    const auto idx = static_cast<size_t>(type);
    if (type == BossAudioCueType::None || idx >= m_runtime.AudioCooldowns.size())
    {
        return;
    }

    if (m_runtime.AudioCooldowns[idx] > 0.0f)
    {
        return;
    }

    m_runtime.AudioCooldowns[idx] = std::max(0.0f, minInterval);
    ctx.AudioCues.push_back(BossAudioCue{type, volume, pitch});
}

void BossStateMachine::Update(BossCombatContext& ctx)
{
    const float dt = std::max(0.0f, ctx.Dt);
    m_runtime.AnimTime += dt;
    m_runtime.PhaseElapsed += dt;

    // Tick audio cue throttling timers
    for (float& cd : m_runtime.AudioCooldowns)
    {
        if (cd > 0.0f)
        {
            cd = std::max(0.0f, cd - dt);
        }
    }

    // Tick per-ball & per-powerup impact deduplication cooldowns
    for (auto it = m_runtime.BallHitCooldowns.begin(); it != m_runtime.BallHitCooldowns.end(); )
    {
        it->second -= dt;
        if (it->second <= 0.0f)
        {
            it = m_runtime.BallHitCooldowns.erase(it);
        }
        else
        {
            ++it;
        }
    }

    // Tick visual & animation feedback timers
    if (m_runtime.DamageFlashTimer > 0.0f)
        m_runtime.DamageFlashTimer = std::max(0.0f, m_runtime.DamageFlashTimer - dt);
    if (m_runtime.CoreHitFlashTimer > 0.0f)
        m_runtime.CoreHitFlashTimer = std::max(0.0f, m_runtime.CoreHitFlashTimer - dt);
    if (m_runtime.InvincibleFlashTimer > 0.0f)
        m_runtime.InvincibleFlashTimer = std::max(0.0f, m_runtime.InvincibleFlashTimer - dt);
    if (m_runtime.PhaseBannerTimer > 0.0f)
        m_runtime.PhaseBannerTimer = std::max(0.0f, m_runtime.PhaseBannerTimer - dt);
    if (m_runtime.GravityExpelWaveTimer > 0.0f)
        m_runtime.GravityExpelWaveTimer = std::max(0.0f, m_runtime.GravityExpelWaveTimer - dt);
    if (m_runtime.MeteorAlertTimer > 0.0f)
    {
        m_runtime.MeteorAlertTimer = std::max(0.0f, m_runtime.MeteorAlertTimer - dt);
        if (m_runtime.MeteorAlertTimer <= 0.0f)
        {
            m_runtime.MeteorAlertActive = false;
        }
    }
    if (m_runtime.ArenaLightFlash > 0.0f)
        m_runtime.ArenaLightFlash = std::max(0.0f, m_runtime.ArenaLightFlash - dt * 2.2f);
    if (m_runtime.CannonRecoil > 0.0f)
        m_runtime.CannonRecoil = std::max(0.0f, m_runtime.CannonRecoil - dt * 5.0f);
    if (m_runtime.PlasmaUltimateBeamTimer > 0.0f)
        m_runtime.PlasmaUltimateBeamTimer = std::max(0.0f, m_runtime.PlasmaUltimateBeamTimer - dt);
    if (m_runtime.EmergencyShieldTimer > 0.0f)
        m_runtime.EmergencyShieldTimer = std::max(0.0f, m_runtime.EmergencyShieldTimer - dt);
    if (m_runtime.RegenFlashTimer > 0.0f)
        m_runtime.RegenFlashTimer = std::max(0.0f, m_runtime.RegenFlashTimer - dt);
    if (m_runtime.BurstDamageDecayTimer > 0.0f)
    {
        m_runtime.BurstDamageDecayTimer = std::max(0.0f, m_runtime.BurstDamageDecayTimer - dt);
        if (m_runtime.BurstDamageDecayTimer <= 0.0f)
        {
            m_runtime.BurstDamageAccum = 0.0f;
        }
    }

    if (std::abs(m_runtime.FlinchOffset) > 0.05f)
        m_runtime.FlinchOffset *= std::max(0.0f, 1.0f - dt * 12.0f);
    else
        m_runtime.FlinchOffset = 0.0f;

    // Tick active boss-controlled Gravity Shift timer
    if (m_runtime.GravityShiftTimer > 0.0f)
    {
        m_runtime.GravityShiftTimer = std::max(0.0f, m_runtime.GravityShiftTimer - dt);
        if (m_runtime.GravityShiftTimer <= 0.0f)
        {
            m_runtime.ActiveGravityDir = BossGravityDirection::Normal;
            m_runtime.ActiveGravityForce = Vector2f{0.0f, 0.0f};
        }
    }

    // Smooth core exposure target based on current vulnerability/invincibility state
    const float targetExposure = IsInvincible() ? 0.0f : (IsVulnerableWindow() ? 1.0f : 0.35f);
    m_runtime.CoreExposure += (targetExposure - m_runtime.CoreExposure) * std::min(1.0f, dt * 7.5f);

    if (m_currentState)
    {
        m_runtime.StateTimer += dt;
        m_currentState->OnUpdate(m_runtime, ctx, *this);
    }
}

BossDamageResult BossStateMachine::ApplyResolvedDamage(float rawDamage, bool isWeakPointHit, bool isPowerUp,
                                                       const Vector2f& impactPos, BossCombatContext& ctx)
{
    BossDamageResult res{};
    res.WasWeakPoint = isWeakPointHit;
    res.WasPowerUp = isPowerUp;

    const bool isVuln = IsVulnerableWindow();
    float mult = 1.0f;
    if (isPowerUp)
    {
        // Power-ups deal balanced tactical damage (bonus during vulnerable windows, still capped!)
        mult = isVuln ? 1.15f : 0.72f;
    }
    else if (isVuln)
    {
        mult = isWeakPointHit ? 1.48f : 0.92f;
    }
    else
    {
        mult = isWeakPointHit ? 0.68f : 0.32f;
    }

    if (m_runtime.ShieldBarrierActive)
    {
        mult *= 0.55f;
    }

    float effectiveDamage = std::max(1.0f, rawDamage * mult);
    if (isPowerUp)
    {
        effectiveDamage = std::min(effectiveDamage, kMaxSinglePowerUpDamage);
    }

    // Clamp single hit so it can NEVER skip an entire phase without playing PhaseTransition!
    float targetHealth = std::max(0.0f, m_runtime.CurrentHealth - effectiveDamage);
    const float p2Threshold = m_runtime.MaxHealth * 0.66f;
    const float p3Threshold = m_runtime.MaxHealth * 0.33f;

    if (m_runtime.Phase == BossPhase::Phase1 && targetHealth < p2Threshold)
    {
        targetHealth = p2Threshold;
    }
    else if (m_runtime.Phase == BossPhase::Phase2 && targetHealth < p3Threshold)
    {
        targetHealth = p3Threshold;
    }

    res.Accepted = true;
    res.DamageDealt = std::max(0.0f, m_runtime.CurrentHealth - targetHealth);
    m_runtime.CurrentHealth = targetHealth;
    m_runtime.LastImpactPosition = impactPos;
    m_runtime.DamageFlashTimer = isVuln ? 0.22f : 0.14f;
    if (isWeakPointHit || isVuln)
    {
        m_runtime.CoreHitFlashTimer = 0.28f;
    }
    m_runtime.FlinchOffset = isVuln ? -13.0f : -6.0f;
    m_runtime.ArenaLightFlash = std::max(m_runtime.ArenaLightFlash, isVuln ? 0.55f : 0.28f);
    m_runtime.ArenaLightColor = (isVuln && isWeakPointHit) ? Color{255, 224, 90, 255} : m_runtime.PrimaryColor;

    const bool criticalCue = (isVuln && isWeakPointHit) || (isPowerUp && isVuln);
    EmitAudioCue(ctx,
                 criticalCue ? BossAudioCueType::HitCritical : BossAudioCueType::HitNormal,
                 criticalCue ? 84.0f : 68.0f,
                 criticalCue ? 1.12f : 0.96f,
                 0.06f);

    ctx.VisualFeedbacks.push_back(BossVisualFeedback{
        impactPos,
        criticalCue ? Color{255, 224, 88, 255} : m_runtime.PrimaryColor,
        criticalCue ? 250.0f : 140.0f,
        criticalCue ? 26 : 14,
        criticalCue
    });

    // Phase transitions & Defeat resolution
    const float ratio = m_runtime.GetHealthRatio();
    if (m_runtime.CurrentHealth <= 0.01f && !m_runtime.UsesSurvivalPhase3)
    {
        m_runtime.CurrentHealth = 0.0f;
        m_runtime.Phase = BossPhase::Defeated;
        res.TriggeredDefeat = true;
        const BossBehaviorState defeatState = m_states.contains(BossBehaviorState::Defeated)
                                                  ? BossBehaviorState::Defeated
                                                  : BossBehaviorState::SelfDestruct;
        TransitionTo(defeatState, ctx);
    }
    else if (m_runtime.Phase == BossPhase::Phase1 && ratio <= 0.665f)
    {
        m_runtime.Phase = BossPhase::Phase2;
        m_runtime.PhaseElapsed = 0.0f;
        m_runtime.PatternStep = 0;
        m_runtime.PostTransitionState = m_runtime.UsesSpaceDreadnoughtMode
                                            ? BossBehaviorState::Idle
                                            : (m_runtime.Archetype == BossArchetype::PlasmaCore
                                                   ? BossBehaviorState::SplitDive
                                                   : BossBehaviorState::Reposition);
        res.TriggeredPhaseChange = true;
        TransitionTo(BossBehaviorState::PhaseTransition, ctx);
    }
    else if (m_runtime.Phase == BossPhase::Phase2 && ratio <= 0.335f)
    {
        m_runtime.Phase = BossPhase::Phase3;
        m_runtime.PhaseElapsed = 0.0f;
        m_runtime.PatternStep = 0;
        m_runtime.PostTransitionState = m_runtime.UsesSpaceDreadnoughtMode
                                            ? BossBehaviorState::Idle
                                            : (m_runtime.UsesSurvivalPhase3
                                                   ? BossBehaviorState::FinalSurvival
                                                   : BossBehaviorState::Reposition);
        res.TriggeredPhaseChange = true;
        TransitionTo(BossBehaviorState::PhaseTransition, ctx);
    }

    // Anti-Burst Emergency Shield: if the Plasma Boss takes rapid chained damage (e.g. Lv.5 Storm / chain burst),
    // it automatically engages a temporary invincibility shield so it cannot be melted effortlessly!
    if (m_runtime.UsesSpaceDreadnoughtMode && m_runtime.CurrentHealth > 0.0f && m_runtime.EmergencyShieldTimer <= 0.0f)
    {
        m_runtime.BurstDamageAccum += res.DamageDealt;
        m_runtime.BurstDamageDecayTimer = 2.2f;
        if (m_runtime.BurstDamageAccum >= 52.0f)
        {
            m_runtime.BurstDamageAccum = 0.0f;
            m_runtime.EmergencyShieldTimer = 2.8f;
            m_runtime.InvincibleFlashTimer = 0.45f;
            m_runtime.ArenaLightColor = Color{95, 240, 255, 255};
            m_runtime.ArenaLightFlash = 0.90f;
            EmitAudioCue(ctx, BossAudioCueType::PhaseShift, 82.0f, 1.25f, 0.12f);
            ctx.VisualFeedbacks.push_back(BossVisualFeedback{
                m_runtime.CurrentPosition, Color{95, 240, 255, 255}, 290.0f, 26, true
            });
        }
    }

    return res;
}

BossDamageResult BossStateMachine::ApplyBallImpact(uint32_t ballKey, bool isWeakPointHit, float baseDamage,
                                                   BossCombatContext& ctx, float hitCooldown)
{
    BossDamageResult res{};
    res.WasWeakPoint = isWeakPointHit;

    if (m_runtime.IsDefeated() || baseDamage <= 0.0f)
    {
        return res;
    }

    // 1. Per-ball impact deduplication: prevents multi-frame pass-through damage!
    if (ballKey != 0u)
    {
        auto it = m_runtime.BallHitCooldowns.find(ballKey);
        if (it != m_runtime.BallHitCooldowns.end() && it->second > 0.0f)
        {
            res.WasDeduplicated = true;
            return res;
        }
        m_runtime.BallHitCooldowns[ballKey] = std::max(0.05f, hitCooldown);
    }

    const Vector2f impactPos = m_runtime.CurrentPosition + (isWeakPointHit ? m_runtime.WeakPointOffset : Vector2f{0.0f, 0.0f});

    // 2. Real Invincibility check from active State Machine state
    if (IsInvincible())
    {
        res.WasInvincible = true;
        m_runtime.InvincibleFlashTimer = 0.26f;
        m_runtime.LastImpactPosition = impactPos;
        EmitAudioCue(ctx, BossAudioCueType::HitInvincible, 66.0f, 1.15f, 0.09f);
        ctx.VisualFeedbacks.push_back(BossVisualFeedback{
            impactPos,
            Color{165, 228, 255, 255},
            120.0f,
            12,
            false
        });
        return res;
    }

    return ApplyResolvedDamage(baseDamage, isWeakPointHit, false, impactPos, ctx);
}

BossDamageResult BossStateMachine::ApplyPowerUpDamage(uint32_t sourceKey, float rawDamage, const Vector2f& impactPos,
                                                      BossCombatContext& ctx, float hitCooldown)
{
    BossDamageResult res{};
    res.WasPowerUp = true;

    if (m_runtime.IsDefeated() || rawDamage <= 0.0f)
    {
        return res;
    }

    // Namespace power-up keys separately from ball entity IDs
    const uint32_t namespacedKey = 0x80000000u | (sourceKey & 0x7FFFFFFFu);
    auto it = m_runtime.BallHitCooldowns.find(namespacedKey);
    if (it != m_runtime.BallHitCooldowns.end() && it->second > 0.0f)
    {
        res.WasDeduplicated = true;
        return res;
    }
    m_runtime.BallHitCooldowns[namespacedKey] = std::max(0.10f, hitCooldown);

    if (IsInvincible())
    {
        res.WasInvincible = true;
        m_runtime.InvincibleFlashTimer = 0.26f;
        m_runtime.LastImpactPosition = impactPos;
        EmitAudioCue(ctx, BossAudioCueType::HitInvincible, 66.0f, 1.08f, 0.09f);
        ctx.VisualFeedbacks.push_back(BossVisualFeedback{
            impactPos,
            Color{165, 228, 255, 255},
            135.0f,
            14,
            false
        });
        return res;
    }

    // Clamp raw power-up hit BEFORE multipliers too so no upgrade tier can nuke the boss
    const float clampedRaw = std::min(rawDamage, kMaxSinglePowerUpDamage);
    return ApplyResolvedDamage(clampedRaw, false, true, impactPos, ctx);
}

BossBehaviorState BossStateMachine::GetCurrentStateId() const noexcept
{
    return m_currentState ? m_currentState->GetStateId() : BossBehaviorState::Intro;
}

bool BossStateMachine::IsInvincible() const noexcept
{
    if (m_runtime.EmergencyShieldTimer > 0.0f) return true;
    return m_currentState ? m_currentState->IsInvincible(m_runtime) : true;
}

bool BossStateMachine::IsVulnerableWindow() const noexcept
{
    return m_currentState ? m_currentState->IsVulnerableWindow(m_runtime) : false;
}

const char* BossStateMachine::GetCurrentStateLabel() const noexcept
{
    return m_currentState ? m_currentState->GetStateLabel(m_runtime) : "ENGAGING";
}
