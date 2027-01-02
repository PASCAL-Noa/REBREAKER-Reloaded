#pragma once
#include "PlaylistManager.h"
#include "ECS/Systems/PaddleSystem.h"
#include "ECS/Systems/BallSystem.h"
#include "ECS/Systems/ParticleSystem.h"
#include "ECS/Systems/TweenSystem.h"
#include "ScoreManager.h"
#include "Scenes/DefaultScene.h"
#include "ECS/Entity.h"
#include "ECS/Components/BrickComponent.h"
#include "Events/EventDispatcher.h"
#include "StateMachine/StateMachine.h"
#include "Generators/ILevelGenerator.h"
#include "ECS/Components/PowerUpComponent.h"
#include "LevelManager.h"
#include "LeaderboardManager.h"
#include "UI/GameUIController.h"
#include "UI/GameplayHudFrame.h"
#include "AmbientBackground.h"
#include "Data/PostProcessParams.h"
#include "ECS/Components/LightSourceComponent.h"
#include "ECS/Components/HazardZoneComponent.h"
#include "ECS/Components/PaddleDurabilityComponent.h"
#include "Graphics/CosmeticRenderer.h"
#include <vector>
#include <memory>
#include <unordered_map>

class DynamicEventSystem;

struct Color;
class GameFeelSystem;

enum class SceneState : int
{
    Playing = 0,
    Paused = 1,
    GameOver = 2,
    Victory = 3,
    LevelTransition = 4,
    Countdown = 5
};

enum class BallState
{
    Active,
    Dying,
    Spawning,
    Attached
};

class GameScene : public DefaultScene
{
public:
    void    OnInit(GameContext& context) override;
    void    OnUpdate(float dt, GameContext& context) override;
    void    OnRender(GameContext& context) override;
    void    OnDestroy(GameContext& context) override;
    [[nodiscard]] bool PreservesMusicOnDestroy() const override { return true; }
    [[nodiscard]] uint32_t  GetPostProcessShader() const override;
    [[nodiscard]] PostProcessParams GetPostProcessParams() const override;
    void    TriggerPostProcessFlash(float caIntensity, float vignetteIntensity, const Color& vignetteColor, float flashIntensity = 0.0f, const Color& flashColor = Colors::White);
    void    UpdateComboBackgroundColor(uint32_t comboMultiplier);
    void    ApplyLevelTheme(int levelNumber);
    void    ApplyCustomLighting(const LevelTheme& theme, const Color& paddleLightColor, float coneAngleDeg, float lightRange, float lightIntensity);
    [[nodiscard]] const LevelTheme& GetCurrentTheme() const { return m_currentTheme; }

    [[nodiscard]] const GameContext*    GetContext() const { return mp_context; }
    [[nodiscard]] int     GetLives() const { return m_lives; }
    [[nodiscard]] virtual bool IsGameOver() const { return m_lives <= 0 && (!m_isPaddleExploding || m_paddleRespawnTimer <= 0.0f); }
    [[nodiscard]] bool    IsPaddleExploding() const noexcept { return m_isPaddleExploding; }
    bool    DamagePaddle(float rawDamage, const Vector2f& impactPos, GameContext& context, bool ignoreInvuln = false);
    void    ResetPaddleDurability(float spawnInvuln = 0.0f);
    [[nodiscard]] virtual bool IsLevelCleared() const { return m_brickCount <= 0; }
    [[nodiscard]] int     GetBrickCount() const { return m_brickCount; }
    [[nodiscard]] uint32_t GetRunBricksDestroyed() const noexcept { return m_runBricksDestroyed; }
    [[nodiscard]] uint32_t GetStageBricksDestroyed() const noexcept { return m_stageBricksDestroyed; }
    [[nodiscard]] float   GetRunElapsedTime() const noexcept { return m_runElapsedTime; }
    [[nodiscard]] float   GetStageElapsedTime() const noexcept { return m_stageElapsedTime; }
    [[nodiscard]] bool    CanUnpause() const;
    [[nodiscard]] bool    IsPaused() const;
    virtual void          RenderSceneWorldOverlay(GameContext& context) { (void)context; }
    virtual void          RenderSceneSpecificHUD(GameContext& context) { (void)context; }
    virtual bool          RenderCustomArenaBackground(GameContext& context, const Color& bgColor, const Vector2f& camPos, const Vector2f& paddlePos) { (void)context; (void)bgColor; (void)camPos; (void)paddlePos; return false; }
    virtual void          RenderCustomLights(GameContext& context, const Vector2f& camPos, const Vector2f& paddlePos) const { (void)context; (void)camPos; (void)paddlePos; }
    virtual void          PopulateHudFrameState(GameplayHudState& out) const;
    [[nodiscard]] virtual int GetMaxSimultaneousBalls() const { return 0; }
    [[nodiscard]] virtual bool IsBottomBallLossProtected() const { return false; }
    virtual void          FullReset();

    // Level Management & Progression
    [[nodiscard]] LevelManager&       GetLevelManager() { return m_levelManager; }
    [[nodiscard]] const LevelManager& GetLevelManager() const { return m_levelManager; }
    [[nodiscard]] virtual int         GetCurrentLevel() const;
    [[nodiscard]] virtual int         GetLevelCount() const;
    [[nodiscard]] virtual bool        HasNextLevel() const;
    virtual void AdvanceToNextLevel();
    virtual void LoadLevel(int levelIndex, bool preserveStats = false);
    virtual void StartLevelTransition();
    virtual void UpdateLevelTransition();
    virtual void CompleteLevelTransition();
    [[nodiscard]] virtual bool        IsLevelTransitionComplete() const;
    [[nodiscard]] virtual bool        UsesLevelTransitionOnFinalStage() const { return false; }
    [[nodiscard]] float               GetTransitionTimer() const { return m_levelTransitionTimer; }
    void    SetTransitionTimer(float timer) { m_levelTransitionTimer = timer; }

    virtual void SetMusicEnabled(bool enabled) { m_musicEnabled = enabled; }
    [[nodiscard]] bool IsMusicEnabled() const { return m_musicEnabled; }
    virtual void SetAudioEnabled(bool enabled);
    [[nodiscard]] bool IsAudioEnabled() const { return m_audioEnabled; }
    virtual void RestorePostUltimateMusic();
    void ClearActiveUltimates();

    // Countdown & Ready Sequence
    virtual void StartCountdown();
    void SetCountdownSuppressed(bool suppressed) noexcept { m_suppressCountdown = suppressed; }
    [[nodiscard]] bool  IsCountdownSuppressed() const noexcept { return m_suppressCountdown; }
    [[nodiscard]] bool  IsCountdownActive() const noexcept { return m_countdownActive; }
    [[nodiscard]] bool  IsCountdownComplete() const noexcept { return !m_countdownActive; }
    [[nodiscard]] float GetCountdownTimer() const noexcept { return m_countdownTimer; }
    [[nodiscard]] float GetCountdownGoTimer() const noexcept { return m_countdownGoTimer; }
    [[nodiscard]] int   GetCountdownSecond() const noexcept { return m_countdownLastSecond; }

    // State Machine Lifecycle Hooks
    virtual void    OnGameOverEnter();
    virtual void    OnGameOverUpdate();
    virtual void    OnGameOverExit();
    virtual void    OnVictoryEnter();
    virtual void    OnVictoryUpdate();
    virtual void    OnVictoryExit();


    // Leaderboard & UI Interaction
    [[nodiscard]] LeaderboardManager&       GetLeaderboard() { return m_leaderboard; }
    [[nodiscard]] const LeaderboardManager& GetLeaderboard() const { return m_leaderboard; }
    [[nodiscard]] ScoreManager&             GetScoreManager() { return m_scoreManager; }
    [[nodiscard]] const ScoreManager&       GetScoreManager() const { return m_scoreManager; }
    [[nodiscard]] bool                      IsTypingName();
    [[nodiscard]] bool                      TryConfirmNameBeforeProceeding();
    void                                    PromptEnterName();
    virtual void ResumeGame();
    virtual void OnReplayRequested();

    // Power-Up Tester callbacks
    virtual void ApplyPowerUp(PowerUpType type);
    virtual void TriggerDebugPowerUp(PowerUpType type);
    void    SpawnPowerUpAtPaddle();
    void    SpawnAllPowerUps();
    void    RespawnBricks();
    void    ResetBallAndPaddle(bool smooth = false);

    // Stage Progression / Ultimate Ability
    [[nodiscard]] float GetUltimateCharge() const { return m_ultimateCharge; }
    [[nodiscard]] bool  IsUltimateReady() const { return m_ultimateReady; }
    [[nodiscard]] bool  IsUltimateActive() const;
    void  AddUltimateCharge(float amount);
    void  SetUltimateCharge(float charge);
    void  DrainUltimateCharge(float amount);
    virtual void TryTriggerUltimate();

    // Visual Malus & Screen Disruption API (#83)
    void    TriggerVisualMalus(float duration = 1.2f, bool zoomPulse = true, bool cameraTilt = true, bool screenGlitch = true);
    void    TriggerCameraZoomPulse(float duration = 1.2f, float frequency = 2.5f, float amplitude = 0.05f);
    void    TriggerCameraTilt(float duration = 1.2f, float maxAngle = 2.5f, float frequency = 2.2f);
    void    TriggerScreenGlitch(float duration = 1.2f, float intensity = 0.85f);
    void    ClearVisualMalus();
    [[nodiscard]] bool IsVisualMalusActive() const noexcept;
    [[nodiscard]] float GetCameraZoomPulseRemaining() const noexcept { return m_cameraZoomPulseDuration; }
    [[nodiscard]] float GetCameraTiltRemaining() const noexcept { return m_cameraTiltDuration; }
    [[nodiscard]] float GetScreenGlitchRemaining() const noexcept { return m_screenGlitchDuration; }

    // Temporal Audio Distortion API (#83)
    void    TriggerTemporalAudioDistortion(float pitchTarget = 1.15f, float transitionDuration = 0.15f, float duration = 0.0f);
    void    RestoreTemporalAudio(float restoreDuration = 0.12f);
    [[nodiscard]] bool IsTemporalAudioDistortionActive() const noexcept { return m_tempoAudioDistortionActive; }
    [[nodiscard]] float GetTempoAudioDistortionRemaining() const noexcept { return m_tempoAudioDistortionDuration; }

    // Hazard Zones & Debuff Spawner (#83)
    Entity  SpawnHazardZone(const Vector2f& position, const Vector2f& size = {180.0f, 60.0f}, HazardEffectType effect = HazardEffectType::AllMaluses, float duration = 1.4f);
    Entity  SpawnDebuffCapsule(const Vector2f& position, PowerUpType type = PowerUpType::GlitchMalus);

    // 2D Sprite Asset Pipeline (#88)
    [[nodiscard]] uint32_t GetPowerUpOrbTexture(PowerUpType type) const;
    [[nodiscard]] uint32_t GetHazardTexture(HazardEffectType effect) const;

    // Dynamic Arena Event System
    [[nodiscard]] DynamicEventSystem*       GetDynamicEventSystem() noexcept { return mp_eventSystem; }
    [[nodiscard]] const DynamicEventSystem* GetDynamicEventSystem() const noexcept { return mp_eventSystem; }

protected:
    Entity  CreateWall(float x, float y, float w, float h);
    virtual void HandleInput(float dt, const GameContext& context);
    virtual void PlaySfx(uint32_t id, float volume = 100.0f, float pitch = 1.0f, float pan = 0.0f) const;
    [[nodiscard]] virtual bool  AllowsLoopingGameplaySfx() const { return true; }
    [[nodiscard]] virtual float GetLoopingSfxVolumeScale() const { return 1.0f; }

    void    HandleDeath();
    virtual void HandleBrickCollision(Entity entity, Entity ballEntity = NULL_ENTITY, bool isLaser = false, bool isExplosion = false, int damage = 1);
    [[nodiscard]] virtual float GetBasePaddleScaleX() const { return 1.0f; }
    [[nodiscard]] virtual float GetBasePaddleSpeedMultiplier() const { return 1.0f; }
    void    DetonateBombBrick(Entity bombEntity);
    void    HandlePaddleCollision(Entity ballEntity);
    void    HandleBallBottomCollision(Entity ballEntity);
    virtual void ClearTemporaryDefenses();
    void    SanitizeActiveBallsAndCheckOutOfBounds(GameContext& context);

    void    ExplodeFireBall(Entity ballEntity, const Vector2f& explosionCenter);
    void    SpawnFireTrailParticle(const Vector2f& position, const Vector2f& ballVelocity, bool isFuseActive);
    void    SpawnFireExplosionParticles(const Vector2f& position, float radius, int count = 45);
    void    SpawnPlasmaExplosionParticles(const Vector2f& position, float radius, int count = 35);

    Entity  CreateBall(const Vector2f& position, const Vector2f& velocity);
    virtual void SpawnPowerUp(const Vector2f& position);
    void    SpawnSpecificPowerUp(const Vector2f& position, PowerUpType type);
    void    BeginBrickDescent(Entity brickEntity, float targetY, float startOffsetY = 220.0f, float speed = 360.0f);
    void    UpdateDescendingBricks(float dt, GameContext& context);
    [[nodiscard]] bool  IsAnyBrickDescending();
    [[nodiscard]] Color GetTopSpawnLightColor(uint8_t alpha = 255) const;
    void    RenderTopSpawnLight(GameContext& context);
    void    TriggerStormStrike();
    void    FireLasers();
    static Color GetPowerUpColor(PowerUpType type);
    static Color HsvToRgb(float h, float s, float v, uint8_t a = 255);

    void    SpawnExplosionParticles(const Vector2f& position, const Color& color, int count = 20);
    void    SpawnCosmeticExplosion(const Vector2f& position, float scale = 1.0f);
    void    SpawnBleedParticles(const Vector2f& position);
    void    UpdatePowerUpTimers(float dt);
    void    UpdatePaddleSpeed();
    void    UpdateVisualMalus(float dt);
    void    UpdateHazardZones(float dt);

    // Event Bricks & Unified Paddle Damage System
    void    TriggerEventBrick(Entity entity, const Vector2f& pos);
    void    UpdateEventBrickFeedback(float dt);
    void    RenderEventBrickWorldFeedback(GameContext& context);
    void    RenderEventBrickToastHUD(GameContext& context);
    void    UpdatePaddleDamageSystem(float dt, GameContext& context);
    void    RenderPaddleDamageFeedback(GameContext& context);
    virtual void OnPaddleShattered(GameContext& context) { (void)context; }
    virtual void OnPaddleRespawned(GameContext& context) { (void)context; }
    virtual void OnLifeLost(GameContext& context) { (void)context; }
    virtual void OnFireBallExploded(const Vector2f& center, float radius) { (void)center; (void)radius; }
    virtual void OnStormStrikePath(const std::vector<Vector2f>& nodes, float strikeRadius, int damage) { (void)nodes; (void)strikeRadius; (void)damage; }
    virtual void OnAreaDamagePulse(const Vector2f& center, float radius, int damage, bool continuous = false) { (void)center; (void)radius; (void)damage; (void)continuous; }
    virtual void OnPowerUpCollected(PowerUpType type) { (void)type; }
    [[nodiscard]] bool IsBallDying() const noexcept { return m_ballState == BallState::Dying; }
    [[nodiscard]] bool IsBallAttached() const noexcept { return m_ballState == BallState::Attached; }

    bool m_arenaEventsAllowed = true;

    std::unique_ptr<StateMachine<GameScene>> mp_state_machine;
    Entity  m_ball{};
    Entity  m_paddle{};
    Entity  m_bottomWall{};

    uint32_t    m_shaderId = 0;
    uint32_t    m_crackShaderId = 0;
    uint32_t    m_fontId = 0;
    uint32_t    m_ballTexId = 0;
    uint32_t    m_paddleTexId = 0;
    uint32_t    m_brickTexId = 0;
    uint32_t    m_brickCrackTexId = 0;
    uint32_t    m_bounceSfxId = 0;
    uint32_t    m_despawnSfxId = 0;
    uint32_t    m_explosionSfxId = 0;
    uint32_t    m_fireballBurnSfxId = 0;
    uint32_t    m_fireballExplosionSfxId = 0;
    uint32_t    m_lightningSfxId = 0;
    uint32_t    m_conductionSfxId = 0;
    uint32_t    m_fireTexId = 0;
    uint32_t    m_heartTexId = 0;
    uint32_t    m_gameOverSfxId = 0;
    uint32_t    m_levelClearSfxId = 0;
    uint32_t    m_victorySfxId = 0;
    uint32_t    m_scoreRecordedSfxId = 0;
    uint32_t    m_countdownReadySfxId = 0;
    uint32_t    m_countdown3SfxId = 0;
    uint32_t    m_countdown2SfxId = 0;
    uint32_t    m_countdown1SfxId = 0;
    uint32_t    m_countdownGoSfxId = 0;
    uint32_t    m_countdownWhooshSfxId = 0;

    // 2D Sprite Asset Pipeline: Spherical Power-Up Orbs & Hazards (#88)
    uint32_t    m_orbTexIds[24] = {0};
    uint32_t    m_hazardPatternTexId = 0;
    uint32_t    m_hazardElectricTexId = 0;
    uint32_t    m_hazardGravityTexId = 0;

    float       m_countdownTimer = 0.0f;
    float       m_countdownGoTimer = 0.0f;
    int         m_countdownLastSecond = 0;
    int         m_countdownWhooshPlayedForSecond = 0;
    bool        m_countdownActive = false;
    bool        m_suppressCountdown = false;

    LeaderboardManager m_leaderboard;
    ScoreManager       m_scoreManager;

    BallState   m_ballState = BallState::Spawning;

    int     m_lives = 3;
    bool    m_comboLifeAwarded = false;
    int     m_brickCount = 0;

    std::unique_ptr<ILevelGenerator> mp_levelGenerator;
    PlaylistManager     m_playlist;

    ScopedSubscription m_collisionSub;
    ScopedSubscription m_powerUpSub;
    ScopedSubscription m_nextLevelSub;

    LevelManager m_levelManager;
    float   m_levelTransitionTimer = 0.0f;
    uint32_t m_levelStartScore = 0;

    PaddleSystem*       mp_paddleSystem = nullptr;
    BallSystem*         mp_ballSystem = nullptr;
    DynamicEventSystem* mp_eventSystem = nullptr;

    float   m_paddleSizeDuration = 0.0f;
    bool    m_isShrinkPaddle = false;
    float   m_stormDuration = 0.0f;
    float   m_stormOverchargeDuration = 0.0f;
    float   m_stormOverchargeProcCooldown = 0.0f;
    int     m_stormCharges = 0;
    float   m_laserDuration = 0.0f;
    float   m_tempoBallDuration = 0.0f;
    int     m_tempoBallStacks = 0;
    float   m_bigBallDuration = 0.0f;
    float   m_stickyPaddleDuration = 0.0f;
    bool    m_forceRhythmLaunch = false;
    bool    m_acceptCollisionEvents = true;
    float   m_bottomBarrierDuration = 0.0f;
    int     m_bottomBarrierCharges = 0;
    bool    m_bottomBarrierActive = false;
    float   m_magnetDuration = 0.0f;
    float   m_ghostBallDuration = 0.0f;
    float   m_ghostPaddleDuration = 0.0f;
    bool    m_ghostBallPendingExpiry = false;
    float   m_ghostBallExpiryGraceTimer = 0.0f;

    struct LightningSegment
    {
        Vector2f Start;
        Vector2f End;
    };

    struct ActiveLightningBolt
    {
        std::vector<LightningSegment> Segments;
        std::vector<Vector2f> Nodes;
        float Lifetime = 0.22f;
        float MaxLifetime = 0.22f;
    };
    std::vector<ActiveLightningBolt> m_activeLightningBolts;

    struct ElectrifiedBrickEffect
    {
        Vector2f Position;
        float Lifetime = 0.35f;
        float MaxLifetime = 0.35f;
    };
    std::vector<ElectrifiedBrickEffect> m_electrifiedBricks;

    struct StuckBall
    {
        Entity Ball = NULL_ENTITY;
        float  RelativeOffsetX = 0.0f;
        float  HoldTimer = 0.0f;
    };
    std::vector<StuckBall> m_stuckBalls;

    ParticleSystem* m_particleSystem = nullptr;
    GameFeelSystem* mp_gameFeelSystem = nullptr;

    // Dedicated UI Controller & Retro-CRT Bezel HUD Frame
    std::unique_ptr<GameUIController> m_uiController;
    GameplayHudFrame    m_hudFrame;
    uint32_t            m_hudBodyFontId = 0;
    int                 m_initialBrickCount = 0;
    bool                m_musicEnabled = true;
    bool                m_audioEnabled = true;
    bool                m_ownsFireballBurnLoop = false;
    bool                m_renderGameUI = true;
    bool                m_isInUpdateStep = false;

    // Ambient background & dynamic shader effects
    AmbientBackground   m_ambientBackground;
    LevelTheme          m_currentTheme{};
    PostProcessParams   m_postProcessParams;
    Entity              m_bgTweenEntity = NULL_ENTITY;
    uint32_t            m_currentComboMultiplier = 0;
    float               m_gameplayTime = 0.0f;

    // Top-of-screen smooth color-cycling spawn light & square pixel particles
    float               m_topSpawnLightHue = 0.0f;
    float               m_topSpawnLightAlpha = 0.0f;
    float               m_topSpawnParticleTimer = 0.0f;

    // Dynamic decaying light flashes (bombs, fireball explosions)
    struct LightFlash
    {
        Vector2f Position;
        float Radius = 550.0f;
        Color LightColor{255, 210, 120, 255};
        float Intensity = 2.0f;
        float InitialIntensity = 2.0f;
        float Lifetime = 0.45f;
        float InitialLifetime = 0.45f;
    };
    std::vector<LightFlash> m_lightFlashes;
    void SpawnLightFlash(const Vector2f& position, float radius = 550.0f, const Color& color = Color{255, 210, 120, 255}, float intensity = 2.0f, float duration = 0.45f);

    // Visual Malus & Screen Disruption state (#83)
    float       m_cameraZoomPulseDuration = 0.0f;
    float       m_cameraZoomPulseTimer = 0.0f;
    float       m_cameraZoomPulseFrequency = 5.0f;
    float       m_cameraZoomPulseAmplitude = 0.08f;

    float       m_cameraTiltDuration = 0.0f;
    float       m_cameraTiltTimer = 0.0f;
    float       m_cameraTiltAngle = 3.5f;
    float       m_cameraTiltFrequency = 3.2f;

    float       m_screenGlitchDuration = 0.0f;
    float       m_screenGlitchTimer = 0.0f;
    float       m_screenGlitchIntensity = 0.0f;

    // Temporal Audio Distortion state (#83)
    bool        m_tempoAudioDistortionActive = false;
    float       m_tempoAudioTargetPitch = 1.0f;
    float       m_tempoAudioDistortionDuration = 0.0f;

    // Stage Progression / Ultimate Ability System
    float       m_ultimateCharge = 0.0f;
    float       m_ultimateMaxCharge = 100.0f;
    bool        m_ultimateReady = false;
    float       m_ultimateReadyPulseTime = 0.0f;
    float       m_ultimateDrainFlashTimer = 0.0f;
    uint32_t    m_ultimateReadySfxId = 0;
    uint32_t    m_plasmaLaunchSfxId = 0;
    uint32_t    m_plasmaExplodeSfxId = 0;
    uint32_t    m_discoShockwaveSfxId = 0;
    uint32_t    m_discoVoiceoverSfxId = 0;
    std::array<uint32_t, 6> m_discoHitSfxIds{};
    uint32_t    m_itemRegenRestoreSfxId = 0;
    uint32_t    m_plasmaShaderId = 0;
    uint32_t    m_discoShaderId = 0;

    struct PlasmaTrailPoint
    {
        Vector2f Position;
        float    Lifetime = 0.22f;
        float    MaxLifetime = 0.22f;
    };

    // Active Ultimate 1: Boule de Plasma (Plasma Orb)
    struct PlasmaOrbInstance
    {
        Vector2f Position;
        Vector2f Velocity;
        float    Radius = 18.0f;
        float    Scale = 1.0f;
        float    Lifetime = 1.4f;
        int      Generation = 0; // 0 = smallest, explodes on impact/expiration; > 0 splits
        int      ChildCount = 2;
        int      Damage = 2;
        float    AnimTime = 0.0f;
        std::vector<PlasmaTrailPoint> Trail;
    };
    std::vector<PlasmaOrbInstance> m_plasmaOrbs;
    float       m_plasmaActiveTimer = 0.0f;
    float       m_plasmaAnimTime = 0.0f;
    std::string m_prePlasmaMusicPath;

    // Active Ultimate 2: Ball Disco (Disco Fever)
    float       m_discoTimer = 0.0f;
    float       m_discoDuration = 7.0f;
    float       m_discoRainbowHue = 0.0f;
    int         m_discoLevel = 1;
    std::string m_preDiscoMusicPath;
    std::unordered_map<Entity, Color> m_preDiscoBrickTints;

    struct SoundWaveInstance
    {
        float CurrentY = 0.0f;
        float TargetY = 0.0f;
        float StartY = 0.0f;
        float Lifetime = 0.75f;
        float MaxLifetime = 0.75f;
        int   Damage = 1;
        float ArcWidth = 1400.0f;
        float Delay = 0.0f;
    };
    std::vector<SoundWaveInstance> m_soundWaves;

    struct DiscoTrailPoint
    {
        Vector2f Position;
        float    Lifetime = 0.28f;
        float    MaxLifetime = 0.28f;
    };

    struct DiscoBigBall
    {
        int      InstrumentIndex = 0;
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        Vector2f DanceCenter{0.0f, 0.0f};
        Vector2f DanceVelocity{70.0f, 50.0f};
        float    DancePhaseX = 0.0f;
        float    DancePhaseY = 0.0f;
        float    DanceFreqX = 2.0f;
        float    DanceFreqY = 2.6f;
        float    DanceAmpX = 140.0f;
        float    DanceAmpY = 85.0f;
        Color    BaseColor{255, 255, 255, 255};
        float    Radius = 20.0f;
        float    Scale = 1.35f;
        bool     IsIndependent = false;
        float    SparkleTimer = 0.0f;
        std::vector<DiscoTrailPoint> Trail;
        std::vector<Entity> DamagedBricks;
    };
    std::vector<DiscoBigBall> m_discoBigBalls;

    struct DiscoMirrorBall
    {
        Vector2f Position{0.0f, -120.0f};
        Vector2f Velocity{340.0f, -250.0f};
        float    Radius = 26.0f;
        float    Scale = 1.35f;
        float    TargetScale = 1.35f;
        float    Lifetime = 5.0f;
        bool     IsActive = false;
        bool     IsFrenzy = false;
        float    FrenzyPulseTime = 0.0f;
    } m_discoMirrorBall;

    struct DiscoExplosionAnim
    {
        Vector2f Position{0.0f, 0.0f};
        Color    BallColor{255, 255, 255, 255};
        float    Lifetime = 0.60f;
        float    MaxLifetime = 0.60f;
        float    Radius = 25.0f;
        float    MaxRadius = 150.0f;
    };
    std::vector<DiscoExplosionAnim> m_discoExplosionAnims;

    struct DiscoMusicNoteParticle
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        float    Scale = 1.0f;
        float    Rotation = 0.0f;
        float    RotSpeed = 0.5f;
        float    WobblePhase = 0.0f;
        float    WobbleFreq = 2.0f;
        float    Lifetime = 5.0f;
        float    MaxLifetime = 5.0f;
        uint8_t  BaseAlpha = 220;
        bool     IsDoubleNote = false;
    };
    std::vector<DiscoMusicNoteParticle> m_discoMusicNotes;
    float m_discoNoteSpawnTimer = 0.0f;

    float m_discoGrandFinaleBannerTimer = 0.0f;

    // Active Ultimate 3: Pluie de Power-Up (Power-Up Rain)
    struct PowerUpRainDrop
    {
        float       DelayTimer = 0.0f;
        float       SpawnX = 0.0f;
        PowerUpType Type = PowerUpType::MultiBall;
        int         Tier = 1;
    };
    std::vector<PowerUpRainDrop> m_powerUpRainQueue;

    struct LuckyQuestionMarkParticle
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        float    Scale = 1.0f;
        float    Rotation = 0.0f;
        float    RotSpeed = 0.0f;
        float    WobblePhase = 0.0f;
        float    WobbleFreq = 2.0f;
        float    Lifetime = 3.5f;
        float    MaxLifetime = 3.5f;
        uint8_t  BaseAlpha = 220;
        Color    Tint{255, 235, 60, 255};
    };
    std::vector<LuckyQuestionMarkParticle> m_luckyQuestionMarks;
    float       m_luckyQuestionMarkSpawnTimer = 0.0f;
    float       m_powerUpRainActiveTimer = 0.0f;
    float       m_powerUpRainAnimTime = 0.0f;
    uint32_t    m_powerUpRainShaderId = 0;
    std::string m_prePowerUpRainMusicPath;

    void    ExecutePlasmaOrb(int level);
    void    ExecuteDiscoBall(int level);
    virtual void ExecutePowerUpRain(int level);
    void    TriggerSoundWave(float targetHeightRatio, int damage, float delay = 0.0f);
    void    SpawnDiscoMusicNote(bool randomSpread = false);
    void    SpawnLuckyQuestionMark(const Vector2f& pos, bool popUp = false);
    void    UpdateUltimateAbilities(float dt);
    void    UpdateRegeneratingItemBricks(float dt);
    void    RenderRegeneratingBricks(GameContext& context);
    void    RenderUltimateMeterHUD(GameContext& context);
    void    RenderDiscoBackgroundMusicNotes(GameContext& context);
    void    RenderLuckyQuestionMarks(GameContext& context);
    void    RenderActiveUltimateVisuals(GameContext& context);
    void    RestoreDiscoBricks();

    // Event Brick Subtle World & HUD Feedback
    struct EventRipple
    {
        Vector2f Position{0.0f, 0.0f};
        Color    Accent{45, 220, 235, 255};
        float    Radius = 16.0f;
        float    MaxRadius = 180.0f;
        float    Lifetime = 0.55f;
        float    MaxLifetime = 0.55f;
    };
    std::vector<EventRipple> m_eventRipples;
    std::string m_eventToastTitle;
    std::string m_eventToastDesc;
    Color       m_eventToastColor{45, 220, 235, 255};
    float       m_eventToastTimer = 0.0f;
    float       m_eventToastMaxDuration = 2.8f;

    // Unified Paddle Damage, Visual Feedback & Life-Based Shatter/Respawn System
    uint32_t    m_paddleCrackSfxId = 0;
    bool        m_isPaddleExploding = false;
    float       m_paddleRespawnTimer = 0.0f;
    float       m_paddleHitFlashTimer = 0.0f;
    float       m_paddleShieldFlashTimer = 0.0f;
    float       m_paddleRecoilY = 0.0f;
    float       m_paddleRecoilTilt = 0.0f;
    float       m_paddleSquashTimer = 0.0f;
    float       m_paddleRematerializeTimer = 0.0f;
    float       m_paddleCritSparkTimer = 0.0f;
    float       m_paddleHudRevealTimer = 0.0f;
    float       m_paddleBeamFeedbackCooldown = 0.0f;
    float       m_paddleBaseY = 300.0f;

    struct PaddleImpactRipple
    {
        Vector2f Position{0.0f, 0.0f};
        Color    Accent{255, 110, 70, 255};
        float    Radius = 10.0f;
        float    MaxRadius = 90.0f;
        float    Lifetime = 0.35f;
        float    MaxLifetime = 0.35f;
    };
    std::vector<PaddleImpactRipple> m_paddleImpactRipples;

    struct FloatingCallout
    {
        Vector2f    Position{0.0f, 0.0f};
        Vector2f    Velocity{0.0f, -55.0f};
        std::string Text;
        Color       Tint{255, 100, 80, 255};
        float       Lifetime = 0.95f;
        float       MaxLifetime = 0.95f;
        float       FontSize = 20.0f;
    };
    std::vector<FloatingCallout> m_floatingCallouts;

    // Equipped Death / Impact Explosion Cosmetic Pool
    CosmeticExplosionPool m_cosmeticExplosions;

    // Post-Match Summary Performance Tracking (#111)
    uint32_t    m_runBricksDestroyed = 0;
    uint32_t    m_stageBricksDestroyed = 0;
    float       m_runElapsedTime = 0.0f;
    float       m_stageElapsedTime = 0.0f;
};