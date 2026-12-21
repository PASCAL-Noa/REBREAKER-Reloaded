#pragma once
#include "ECS/Components/BossComponent.h"
#include "ECS/Components/HazardZoneComponent.h"
#include "Math/Vector2.h"
#include "Data/Color.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

enum class BossBehaviorState : uint8_t
{
    Intro = 0,
    Idle = 1,
    Reposition = 2,
    Telegraph = 3,
    Attack = 4,
    PlasmaAttack = 5,
    GravityField = 6,
    PaddleCharge = 7,
    MeteorShower = 8,
    GravityShift = 9,
    Vulnerable = 10,
    Invincible = 11,
    PhaseTransition = 12,
    SplitDive = 13,
    FinalSurvival = 14,
    SelfDestruct = 15,
    Defeated = 16
};

enum class BossGravityDirection : uint8_t
{
    Normal = 0,
    Up = 1,
    Down = 2,
    Inverted = 3,
    LeftPull = 4,
    RightPull = 5
};

enum class BossTelegraphKind : uint8_t
{
    None = 0,
    PlasmaCannon = 1,
    GravityField = 2,
    PaddleCharge = 3,
    MeteorShower = 4,
    GravityShift = 5
};

enum class BossAudioCueType : uint8_t
{
    None = 0,
    IntroAppear = 1,
    PhaseShift = 2,
    TelegraphCharge = 3,
    CannonCharge = 4,
    PlasmaShot = 5,
    GravityFieldActivate = 6,
    GravityAttract = 7,
    GravityExpel = 8,
    ShipCharge = 9,
    PaddleImpact = 10,
    MeteorTrigger = 11,
    GravityShift = 12,
    LaserWarn = 13,
    SplitBurst = 14,
    VulnerableOpen = 15,
    HitNormal = 16,
    HitCritical = 17,
    HitInvincible = 18,
    SurvivalTick = 19,
    SelfDestructBoom = 20,
    DefeatClimax = 21,
    ShipDestruction = 22,
    BumperHit = 23,
    PowerUpSpawn = 24,
    PowerUpPickup = 25,
    Count = 26
};

struct BossAudioCue
{
    BossAudioCueType Type = BossAudioCueType::None;
    float            Volume = 75.0f;
    float            Pitch = 1.0f;
};

struct BossProjectileSpawn
{
    Vector2f Position{0.0f, 0.0f};
    Vector2f Velocity{0.0f, 220.0f};
    float    Damage = 18.0f;
    float    Radius = 13.0f;
    Color    ColorTint{80, 225, 255, 255};
    bool     IsPlasmaOrb = true;
};

struct BossUltimatePlasmaOrbSpawn
{
    Vector2f Position{0.0f, -180.0f};
    Vector2f Velocity{0.0f, 320.0f};
    float    Scale = 1.25f;
    float    Radius = 22.0f;
    float    Lifetime = 1.25f;
    int      Generation = 1;
    int      ChildCount = 2;
    float    Damage = 24.0f;
};

struct BossMeteorSpawn
{
    Vector2f Position{0.0f, -380.0f};
    Vector2f Velocity{0.0f, 260.0f};
    float    Radius = 22.0f;
    float    Damage = 24.0f;
};

struct BossLaserSpawn
{
    float StartX = 0.0f;
    float Width = 28.0f;
    float ChargeDuration = 0.9f;
    float FireDuration = 1.2f;
    Color BeamColor{255, 70, 70, 230};
};

struct BossHazardSpawn
{
    Vector2f         Position{0.0f, 190.0f};
    Vector2f         Size{170.0f, 52.0f};
    HazardEffectType Effect = HazardEffectType::CameraTilt;
    float            Duration = 1.2f;
};

struct BossVisualFeedback
{
    Vector2f Position{0.0f, 0.0f};
    Color    Tint{100, 235, 255, 255};
    float    Radius = 160.0f;
    int      ParticleCount = 24;
    bool     CameraPulse = false;
};

struct BossSubEntity
{
    int      Id = 0;
    Vector2f Position{0.0f, -230.0f};
    Vector2f Velocity{0.0f, 0.0f};
    Vector2f AnchorOffset{0.0f, 0.0f};
    float    Radius = 38.0f;
    float    Rotation = 0.0f;
    float    PulseTimer = 0.0f;
    float    ShootTimer = 1.0f;
    bool     IsTargetable = true;
    bool     IsHazard = false;          // Damages paddle on contact
    bool     IsSurvivalFragment = false;
    Color    PrimaryColor{70, 225, 255, 255};
    Color    AccentColor{190, 110, 255, 255};
};

struct BossDamageResult
{
    bool  Accepted = false;
    bool  WasInvincible = false;
    bool  WasWeakPoint = false;
    bool  WasDeduplicated = false;
    bool  WasPowerUp = false;
    float DamageDealt = 0.0f;
    bool  TriggeredPhaseChange = false;
    bool  TriggeredDefeat = false;
};

struct BossCombatContext
{
    // Read-only inputs from scene
    float    Dt = 0.0f;
    Vector2f PaddlePosition{0.0f, 300.0f};
    bool     CombatActive = true; // False during countdown / ball attached / exploding

    // Emitted commands consumed by StoryScene / PlasmaBossArena
    std::vector<BossProjectileSpawn>        ProjectilesToSpawn;
    std::vector<BossUltimatePlasmaOrbSpawn> UltimatePlasmaOrbsToSpawn;
    std::vector<BossMeteorSpawn>            MeteorsToSpawn;
    std::vector<BossLaserSpawn>      LasersToSpawn;
    std::vector<BossHazardSpawn>     HazardsToSpawn;
    std::vector<BossAudioCue>        AudioCues;
    std::vector<BossVisualFeedback>  VisualFeedbacks;

    bool  HasMusicPitchChange = false;
    float MusicPitchTarget = 1.0f;

    bool  TriggerGravityExpel = false;
    float GravityExpelSpeed = 760.0f;

    bool  TriggerPlasmaUltimateFlash = false;
    bool  RequestFormationShift = false;
    bool  RequestBonusMultiBallDrop = false;
    Vector2f BonusDropPosition{0.0f, -150.0f};

    bool  CheckShipChargePaddleHit = false;
    float ShipChargeDamage = 32.0f;

    bool     TriggerChargeGroundSlam = false;
    Vector2f ChargeGroundSlamPos{0.0f, 310.0f};

    bool    RequestShieldDeploy = false;
    int     ShieldCount = 0;
    uint8_t ShieldArmor = 1;

    bool     RequestRepairDrop = false;
    Vector2f RepairDropPosition{0.0f, -150.0f};

    void ResetFrameCommands()
    {
        ProjectilesToSpawn.clear();
        UltimatePlasmaOrbsToSpawn.clear();
        MeteorsToSpawn.clear();
        LasersToSpawn.clear();
        HazardsToSpawn.clear();
        AudioCues.clear();
        VisualFeedbacks.clear();
        HasMusicPitchChange = false;
        TriggerGravityExpel = false;
        TriggerPlasmaUltimateFlash = false;
        RequestFormationShift = false;
        RequestBonusMultiBallDrop = false;
        CheckShipChargePaddleHit = false;
        TriggerChargeGroundSlam = false;
        RequestShieldDeploy = false;
        RequestRepairDrop = false;
    }
};

struct BossRuntime
{
    BossArchetype Archetype = BossArchetype::PlasmaCore;
    std::string   Name = "PLASMA BOSS";
    std::string   Title = "ORBITAL DREADNOUGHT";
    std::string   MusicPath = "Resources/audio/music/plasma_ultimate.wav";
    Color         PrimaryColor{75, 225, 255, 255};
    Color         AccentColor{215, 78, 255, 255};

    float     MaxHealth = 420.0f;
    float     CurrentHealth = 420.0f;
    BossPhase Phase = BossPhase::Phase1;
    bool      UsesSurvivalPhase3 = false;
    bool      UsesSpaceDreadnoughtMode = false;

    Vector2f BasePosition{0.0f, -235.0f};
    Vector2f CurrentPosition{0.0f, -235.0f};
    Vector2f TargetPosition{0.0f, -235.0f};
    Vector2f HullSize{290.0f, 112.0f};
    Vector2f WeakPointOffset{0.0f, 18.0f};
    float    WeakPointRadius = 36.0f;

    float StateTimer = 0.0f;
    float PhaseElapsed = 0.0f;
    float AnimTime = 0.0f;
    int   PatternStep = 0;
    int   SubStage = 0;
    bool  MainBodyVisible = true;

    // Scheduled attack & telegraph state
    BossBehaviorState PendingAttackState = BossBehaviorState::PlasmaAttack;
    BossTelegraphKind ActiveTelegraph = BossTelegraphKind::None;
    float             TelegraphDuration = 0.8f;

    // Articulated spaceship animation state
    float ShipTiltDeg = 0.0f;
    float WingSpread = 0.0f;       // 0 = neutral, +1 = flared wide, -0.8 = tucked aerodynamic dive
    float CannonCharge = 0.0f;     // 0..1 plasma muzzle glow
    float CannonRecoil = 0.0f;     // 0..1 barrel recoil
    float PlasmaUltimateBeamTimer = 0.0f; // Brief dazzling discharge beam when Plasma Ultimate fires
    float ThrusterFlare = 1.0f;    // 0.6..2.4 thruster plume scale
    float CoreExposure = 0.35f;    // 0 = shielded, 0.35 = normal, 1.0 = wide open vulnerable

    // Attack 2: Gravitational Field real physics state
    bool  GravityFieldActive = false;
    bool  GravityFieldExpelling = false;
    float GravityFieldRadius = 420.0f;
    float GravityFieldStrength = 0.0f;
    float GravityFieldCharge = 0.0f;
    float GravityExpelWaveTimer = 0.0f;

    // Attack 3: Paddle Charge state (with Phase 3 mechanical arm-deploy swipe!)
    bool  ChargeTelegraphActive = false;
    bool  IsChargingDive = false;
    bool  ArmSwipeActive = false;
    float ArmSwipeDeploy = 0.0f; // 0..1 deployed scythe arms in Phase 3
    float ChargeLaneX = 0.0f;
    float ChargeLaneWidth = 176.0f;
    bool  ChargeHitThisDive = false;

    // Boss-controlled environmental events (Meteor Shower & Gravity Shift)
    bool                 MeteorAlertActive = false;
    float                MeteorAlertTimer = 0.0f;
    BossGravityDirection ActiveGravityDir = BossGravityDirection::Normal;
    BossGravityDirection PendingGravityDir = BossGravityDirection::Up;
    Vector2f             ActiveGravityForce{0.0f, 0.0f};
    float                GravityShiftTimer = 0.0f;
    float                GravityShiftDuration = 0.0f;
    int                  GravityCycleIndex = 0;

    // Dynamic arena lighting reaction driven by boss actions
    float ArenaLightFlash = 0.0f;
    Color ArenaLightColor{165, 75, 255, 255};

    // Visual & hit feedback timers
    float    DamageFlashTimer = 0.0f;
    float    CoreHitFlashTimer = 0.0f;
    float    InvincibleFlashTimer = 0.0f;
    float    RegenFlashTimer = 0.0f;
    bool     HostileBumpersActive = false;
    float    FlinchOffset = 0.0f;
    float    TelegraphRatio = 0.0f;
    Vector2f LastImpactPosition{0.0f, -235.0f};

    // Shield tracking (for Pyro/Omega shield bricks + Plasma Boss Anti-Burst Emergency Shield!)
    bool  ShieldBarrierActive = false;
    int   ActiveShieldBricks = 0;
    float BurstDamageAccum = 0.0f;
    float BurstDamageDecayTimer = 0.0f;
    float EmergencyShieldTimer = 0.0f;

    // Survival phase (legacy optional support)
    float SurvivalTimer = 0.0f;
    float SurvivalDuration = 15.0f;
    int   LastSurvivalSecondTick = -1;

    // Phase banner
    float       PhaseBannerTimer = 0.0f;
    std::string PhaseBannerText;

    // Defeat / destruction sequence
    float DefeatTimer = 0.0f;
    float DefeatDuration = 3.2f;
    int   DefeatExplosionIndex = 0;
    bool  DefeatCinematicComplete = false;
    float LeftWingDetachOffset = 0.0f;
    float RightWingDetachOffset = 0.0f;

    // Optional split clones / sub-entities
    std::vector<BossSubEntity> SubEntities;

    // Per-ball & per-powerup hit deduplication cooldowns (key -> remaining seconds)
    std::unordered_map<uint32_t, float> BallHitCooldowns;

    // Per-cue audio throttling timers to prevent SFX clipping/stacking
    std::array<float, static_cast<size_t>(BossAudioCueType::Count)> AudioCooldowns{};

    // Pending transition target used by PhaseTransition state
    BossBehaviorState PostTransitionState = BossBehaviorState::Reposition;

    [[nodiscard]] float GetHealthRatio() const noexcept
    {
        return MaxHealth > 0.0f ? std::clamp(CurrentHealth / MaxHealth, 0.0f, 1.0f) : 0.0f;
    }

    [[nodiscard]] float GetSurvivalRatio() const noexcept
    {
        return SurvivalDuration > 0.0f ? std::clamp(SurvivalTimer / SurvivalDuration, 0.0f, 1.0f) : 0.0f;
    }

    [[nodiscard]] bool IsDefeated() const noexcept
    {
        return Phase == BossPhase::Defeated || DefeatCinematicComplete;
    }

    [[nodiscard]] bool IsGravityShiftActive() const noexcept
    {
        return GravityShiftTimer > 0.0f && ActiveGravityDir != BossGravityDirection::Normal;
    }

    static Vector2f GravityForceForDirection(BossGravityDirection dir, BossPhase phase) noexcept
    {
        const float intensityBoost = (phase == BossPhase::Phase3) ? 1.24f : 1.0f;
        switch (dir)
        {
        case BossGravityDirection::Up:        return Vector2f{0.0f, -340.0f * intensityBoost};
        case BossGravityDirection::Down:      return Vector2f{0.0f,  365.0f * intensityBoost};
        case BossGravityDirection::Inverted:  return Vector2f{0.0f, -430.0f * intensityBoost};
        case BossGravityDirection::LeftPull:  return Vector2f{-310.0f * intensityBoost, 130.0f};
        case BossGravityDirection::RightPull: return Vector2f{ 310.0f * intensityBoost, 130.0f};
        case BossGravityDirection::Normal:
        default:                              return Vector2f{0.0f, 0.0f};
        }
    }

    static const char* GravityDirectionLabel(BossGravityDirection dir) noexcept
    {
        switch (dir)
        {
        case BossGravityDirection::Up:        return "GRAVITY SHIFT: UPWARD";
        case BossGravityDirection::Down:      return "GRAVITY SHIFT: HEAVY DOWN";
        case BossGravityDirection::Inverted:  return "GRAVITY SHIFT: INVERTED";
        case BossGravityDirection::LeftPull:  return "GRAVITY SHIFT: PORT VORTEX";
        case BossGravityDirection::RightPull: return "GRAVITY SHIFT: STARBOARD VORTEX";
        case BossGravityDirection::Normal:
        default:                              return "GRAVITY NOMINAL";
        }
    }
};

class BossStateMachine;

class IBossBehaviorState
{
public:
    virtual ~IBossBehaviorState() = default;

    [[nodiscard]] virtual BossBehaviorState GetStateId() const noexcept = 0;
    [[nodiscard]] virtual bool              IsInvincible(const BossRuntime& runtime) const noexcept = 0;
    [[nodiscard]] virtual bool              IsVulnerableWindow(const BossRuntime& runtime) const noexcept = 0;
    [[nodiscard]] virtual const char*       GetStateLabel(const BossRuntime& runtime) const noexcept = 0;

    virtual void OnEnter(BossRuntime& runtime, BossCombatContext& ctx) = 0;
    virtual void OnUpdate(BossRuntime& runtime, BossCombatContext& ctx, BossStateMachine& fsm) = 0;
    virtual void OnExit(BossRuntime& runtime, BossCombatContext& ctx) { (void)runtime; (void)ctx; }
};

class BossStateMachine
{
public:
    static constexpr float kDefaultBallHitCooldown = 0.24f;
    static constexpr float kDefaultPowerUpHitCooldown = 0.36f;
    static constexpr float kMaxSinglePowerUpDamage = 30.0f;

    BossStateMachine() = default;

    void Reset(const BossRuntime& initialRuntime);
    void RegisterState(std::unique_ptr<IBossBehaviorState> state);
    void Start(BossBehaviorState initialState, BossCombatContext& ctx);
    void TransitionTo(BossBehaviorState nextState, BossCombatContext& ctx);

    void Update(BossCombatContext& ctx);

    // Throttled audio cue helper preventing overlapping SFX clutter
    void EmitAudioCue(BossCombatContext& ctx, BossAudioCueType type, float volume, float pitch = 1.0f, float minInterval = 0.08f);

    // Impact-based ball damage resolver with per-ball deduplication, invincibility checks,
    // vulnerability multipliers, and phase threshold clamping.
    BossDamageResult ApplyBallImpact(uint32_t ballKey, bool isWeakPointHit, float baseDamage,
                                     BossCombatContext& ctx, float hitCooldown = kDefaultBallHitCooldown);

    // Capped power-up / ultimate damage resolver: can damage boss tactically,
    // respects invincibility, deduplicates per source, and can NEVER one-shot or skip a phase.
    BossDamageResult ApplyPowerUpDamage(uint32_t sourceKey, float rawDamage, const Vector2f& impactPos,
                                        BossCombatContext& ctx, float hitCooldown = kDefaultPowerUpHitCooldown);

    [[nodiscard]] BossBehaviorState  GetCurrentStateId() const noexcept;
    [[nodiscard]] bool               IsInvincible() const noexcept;
    [[nodiscard]] bool               IsVulnerableWindow() const noexcept;
    [[nodiscard]] const char*        GetCurrentStateLabel() const noexcept;
    [[nodiscard]] BossRuntime&       GetRuntime() noexcept { return m_runtime; }
    [[nodiscard]] const BossRuntime& GetRuntime() const noexcept { return m_runtime; }

private:
    BossDamageResult ApplyResolvedDamage(float rawDamage, bool isWeakPointHit, bool isPowerUp,
                                         const Vector2f& impactPos, BossCombatContext& ctx);

    BossRuntime m_runtime{};
    std::unordered_map<BossBehaviorState, std::unique_ptr<IBossBehaviorState>> m_states;
    IBossBehaviorState* m_currentState = nullptr;
};
