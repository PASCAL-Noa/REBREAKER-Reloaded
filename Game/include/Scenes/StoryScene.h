#pragma once
#include "Scenes/GameScene.h"
#include "Story/StoryData.h"
#include "Story/StoryResultsState.h"
#include "Story/Boss/BossStateMachine.h"
#include "Story/Boss/PlasmaBossArena.h"
#include "Story/Zone1EnvironmentRenderer.h"
#include "Story/Zone1Act3EncounterManager.h"
#include "ECS/Components/PaddleDurabilityComponent.h"
#include "ECS/Components/BossComponent.h"
#include "ECS/Components/BossProjectileComponent.h"
#include <vector>
#include <string>

class StoryScene : public GameScene
{
public:
    StoryScene();
    ~StoryScene() override = default;

    // Campaign map launch selection
    static void SetLaunchNodeIndex(int nodeIndex) noexcept { s_launchNodeIndex = nodeIndex; }
    [[nodiscard]] static int GetLaunchNodeIndex() noexcept { return s_launchNodeIndex; }

    void OnInit(GameContext& context) override;
    void OnUpdate(float dt, GameContext& context) override;
    void OnRender(GameContext& context) override;
    void OnDestroy(GameContext& context) override;

    // Preserve gameplay shaders while removing shaders on Story UI screens
    [[nodiscard]] uint32_t          GetPostProcessShader() const override;
    [[nodiscard]] PostProcessParams GetPostProcessParams() const override;

    // Victory & Defeat condition overrides
    [[nodiscard]] bool IsGameOver() const override;
    [[nodiscard]] bool IsLevelCleared() const override;
    [[nodiscard]] int  GetCurrentLevel() const override { return m_currentNodeIndex + 1; }
    [[nodiscard]] int  GetLevelCount() const override { return static_cast<int>(m_nodes.size()); }
    [[nodiscard]] bool HasNextLevel() const override;
    [[nodiscard]] bool UsesLevelTransitionOnFinalStage() const override { return true; }
    [[nodiscard]] bool IsLevelTransitionComplete() const override;
    void AdvanceToNextLevel() override;
    void StartLevelTransition() override;
    void CompleteLevelTransition() override;
    void FullReset() override;
    void OnGameOverEnter() override;
    void OnGameOverExit() override;
    void OnVictoryEnter() override;
    void OnVictoryExit() override;
    void RestorePostUltimateMusic() override;

    // Paddle modifiers overrides
    [[nodiscard]] float GetBasePaddleScaleX() const override;
    [[nodiscard]] int   GetMaxSimultaneousBalls() const override;
    [[nodiscard]] bool  IsBottomBallLossProtected() const override { return IsBossEncounter() && (m_bossFsm.GetRuntime().IsDefeated() || m_bossDefeated); }
    bool                RenderCustomArenaBackground(GameContext& context, const Color& bgColor, const Vector2f& camPos, const Vector2f& paddlePos) override;
    void                RenderCustomLights(GameContext& context, const Vector2f& camPos, const Vector2f& paddlePos) const override;

    // Story & Node queries
    [[nodiscard]] int                 GetCurrentChapter() const noexcept { return m_currentChapterIndex; }
    [[nodiscard]] int                 GetCurrentNodeIndex() const noexcept { return m_currentNodeIndex; }
    [[nodiscard]] const StoryChapter& GetCurrentStoryChapter() const { return m_chapters[static_cast<size_t>(m_currentChapterIndex)]; }
    [[nodiscard]] const StoryNode&    GetCurrentStoryNode() const { return m_nodes[static_cast<size_t>(m_currentNodeIndex)]; }
    [[nodiscard]] bool                IsDialogueActive() const noexcept { return m_isDialogueActive; }
    [[nodiscard]] bool                IsBossEncounter() const noexcept;
    [[nodiscard]] bool                IsPlasmaDreadnoughtEncounter() const noexcept;
    [[nodiscard]] bool                IsPaddleDestroyed() const noexcept { return IsPaddleExploding(); }

    // Dialogue Navigation
    void AdvanceDialogue();
    void SkipDialogue();

    // Node / Chapter / Boss API
    void   LoadNode(int nodeIndex);
    void   LoadChapter(int chapterIndex);
    Entity SpawnBoss(const Vector2f& position, BossArchetype archetype = BossArchetype::OmegaArchitect, float maxHealth = 360.0f);
    void   SpawnBossBullet(const Vector2f& pos, const Vector2f& vel, float damage = 18.0f,
                           const Color& tint = Color{255, 60, 60, 255}, float radius = 12.0f);
    void   TriggerBossLaser(float startX, float chargeDuration = 1.0f, float fireDuration = 1.2f,
                            const Color& beamColor = Color{255, 70, 70, 225});
    [[nodiscard]] Entity GetBossEntity() const noexcept { return m_bossEntity; }
    [[nodiscard]] const std::vector<Entity>& GetBossBullets() const noexcept { return m_bossBullets; }
    [[nodiscard]] const BossStateMachine& GetBossStateMachine() const noexcept { return m_bossFsm; }
    [[nodiscard]] const PlasmaBossArena&  GetPlasmaBossArena() const noexcept { return m_plasmaArena; }
    [[nodiscard]] PlasmaBossArena&        GetPlasmaBossArena() noexcept { return m_plasmaArena; }

protected:
    void RenderSceneWorldOverlay(GameContext& context) override;
    void RenderSceneSpecificHUD(GameContext& context) override;
    void PopulateHudFrameState(GameplayHudState& out) const override;
    void HandleBrickCollision(Entity entity, Entity ballEntity = NULL_ENTITY, bool isLaser = false, bool isExplosion = false, int damage = 1) override;
    void OnPaddleShattered(GameContext& context) override;
    void OnLifeLost(GameContext& context) override;
    void OnFireBallExploded(const Vector2f& center, float radius) override;
    void OnStormStrikePath(const std::vector<Vector2f>& nodes, float strikeRadius, int damage) override;
    void OnAreaDamagePulse(const Vector2f& center, float radius, int damage, bool continuous = false) override;
    void OnPowerUpCollected(PowerUpType type) override;

private:
    struct ResultsSparkle
    {
        Vector2f Pos{0.0f, 0.0f};
        Vector2f Vel{0.0f, 0.0f};
        float    Life = 0.0f;
        float    MaxLife = 0.6f;
        float    Size = 4.0f;
        Color    Tint{255, 225, 95, 255};
    };

    struct ResultsRect
    {
        float X = 0.0f;
        float Y = 0.0f;
        float W = 0.0f;
        float H = 0.0f;

        [[nodiscard]] bool Contains(const Vector2f& p) const noexcept
        {
            return p.X >= (X - W * 0.5f) && p.X <= (X + W * 0.5f) &&
                   p.Y >= (Y - H * 0.5f) && p.Y <= (Y + H * 0.5f);
        }
    };

    void InitChapters();
    void SetupNodePlayfield(int nodeIndex);
    void BuildStageLayout(const StoryNode& node, const StoryChapterTheme& theme);
    void BuildStageWave(const StoryNode& node, const StoryChapterTheme& theme, int waveIndex);
    void UpdateZone1Mechanics(float dt, GameContext& context);
    void RenderZone1Obstacles(GameContext& context) const;
    [[nodiscard]] static float GetStageTrackPlayDuration(const std::string& path);
    void ApplyStoryNodeAudio(const StoryNode& node);
    void StartChapterDialogue(bool isIntro);
    void CompleteChapter();
    bool GrantChapterRewards();
    void ReturnToStoryMap();

    // Post-level Story Results Screen (Game Recap)
    void UpdateResultsScreen(float dt, GameContext& context);
    void RenderResultsScreen(GameContext& context) const;
    void SpawnResultsStarSparkles(const Vector2f& center, const Color& tint, int count);
    void DrawResultsStar(GameContext& context, const Vector2f& center, float radius,
                         const Color& fillCol, const Color& outlineCol) const;
    void DrawResultsCheckmark(GameContext& context, const Vector2f& center, float scale, const Color& color) const;
    void DrawResultsCross(GameContext& context, const Vector2f& center, float scale, const Color& color) const;
    [[nodiscard]] ResultsRect ComputeResultsCardRect(const Vector2f& viewSize, float entranceT) const noexcept;
    [[nodiscard]] ResultsRect ComputeResultsContinueButtonRect(const ResultsRect& cardRect) const noexcept;
    [[nodiscard]] ResultsRect ComputeResultsBackButtonRect(const ResultsRect& cardRect) const noexcept;
    [[nodiscard]] Vector2f    ComputeResultsStarCenter(const ResultsRect& cardRect, int starIndex) const noexcept;

    // Boss Combat Loop driven by BossStateMachine & PlasmaBossArena
    void UpdateBoss(float dt, GameContext& context);
    void UpdatePlasmaArenaCombat(float dt, GameContext& context, bool triggerExpel, float expelSpeed,
                                 bool checkShipChargeHit, float shipChargeDamage);
    void UpdateBossLasers(float dt, GameContext& context);
    void UpdateBossProjectiles(float dt, GameContext& context);
    void UpdateBossUltimatePlasmaOrbs(float dt, GameContext& context);
    void SpawnBossUltimatePlasmaOrb(const BossUltimatePlasmaOrbSpawn& spawn);
    void CheckBossCollisions(GameContext& context);
    void ProcessBossCombatOutput(const BossCombatContext& combatCtx, GameContext& context);
    void SyncBossEntityFromRuntime();
    void TriggerBossDefeat(GameContext& context);
    void SpawnBossShieldBricks(int count, float yPos, uint8_t armorTier);
    void SpawnPowerUpCapsule(const Vector2f& position, PowerUpType type);

    // Turret Bricks & Downward Triangle Projectiles
    struct TriangleProjectile
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 210.0f};
        float    Size = 16.0f;
        float    Damage = 34.0f;
        Color    Tint{255, 50, 40, 245};
    };

    struct TurretBrick
    {
        Entity EntityId = NULL_ENTITY;
        float  ShootTimer = 2.0f;
        float  Cooldown = 2.5f;
        Color  BaseTint{255, 45, 55, 255};
    };

    struct PatrolDroneBrick
    {
        Entity   EntityId = NULL_ENTITY;
        float    BaseX = 0.0f;
        float    Amplitude = 120.0f;
        float    Speed = 1.6f;
        float    Phase = 0.0f;
        Vector2f LastPosition{0.0f, -120.0f};
        int      SpawnMode = 1;    // 0=None, 1=Zone Random, 2=Specific Mob
        int      SpawnZone = 0;    // 0=Zone 1 native roster
        int      SpecificMob = 0;  // 0=PlasmaSkirmisher, 1=PlasmaDasher, 2=TopWeakDeflector
    };

    struct StageOrbitalBumper
    {
        Vector2f Position{0.0f, 40.0f};
        Vector2f BasePosition{0.0f, 40.0f};
        float    Radius = 32.0f;
        float    FlashTimer = 0.0f;
        float    HitCooldown = 0.0f;
        float    MoveAmpX = 0.0f;
        float    MoveSpeed = 0.0f;
        float    MovePhase = 0.0f;
        Color    Accent{85, 236, 255, 255};
    };

    struct AmbientSpark
    {
        Vector2f Pos{0.0f, 0.0f};
        Vector2f Vel{0.0f, -30.0f};
        float    Size = 2.5f;
        float    Phase = 0.0f;
    };

    void InitChapterAmbience();
    void UpdateChapterAmbience(float dt);
    void RenderChapterAmbience(GameContext& context) const;

    void ResetTurretsAndProjectiles();
    void UpdateTurretBricks(float dt, GameContext& context);
    void UpdateTriangleProjectiles(float dt, GameContext& context);
    void RenderTurretBricks(GameContext& context);
    void RenderTriangleProjectiles(GameContext& context);

    // Hazards Loop (routed through GameScene::DamagePaddle)
    void CheckHazardPaddleCollisions(GameContext& context);

    // Rendering Sub-passes
    void RenderDialogueModal(GameContext& context);
    void RenderStageHeaderHUD(GameContext& context);
    void RenderBossHUD(GameContext& context);
    void RenderBossHull(GameContext& context);
    void RenderPlasmaSpaceship(GameContext& context);
    void RenderPlasmaAttackEffects(GameContext& context);
    void RenderBossSubEntities(GameContext& context);
    void RenderBossBullets(GameContext& context);
    void RenderBossUltimatePlasmaOrbs(GameContext& context);
    void RenderBossLasers(GameContext& context);
    void RenderBossWeakPoint(GameContext& context);

    static int s_launchNodeIndex;

    // Campaign & Dialogue state
    int                       m_currentNodeIndex = 0;
    int                       m_currentChapterIndex = 0;
    std::vector<StoryChapter> m_chapters;
    std::vector<StoryNode>    m_nodes;
    bool                      m_isDialogueActive = false;
    bool                      m_isIntroDialogue = true;
    size_t                    m_dialogueCardIndex = 0;
    float                     m_dialogueCharTimer = 0.0f;
    int                       m_dialogueVisibleChars = 0;

    // Post-level Results Screen state
    StoryResultsState           m_resultsState;
    std::vector<ResultsSparkle> m_resultsSparkles;
    bool                        m_resultsContinueHovered = false;
    bool                        m_resultsBackHovered = false;
    bool                        m_returningToMap = false;
    float                       m_stageElapsedTime = 0.0f;

    // Thematic ambience & per-stage jukebox playlist state
    float                     m_storyAnimTime = 0.0f;
    float                     m_stageBannerTimer = 0.0f;
    std::string               m_activeMusicPath;
    float                     m_activeMusicPitch = 1.0f;
    std::vector<std::string>  m_stagePlaylist;
    size_t                    m_stagePlaylistIndex = 0;
    float                     m_stageTrackElapsed = 0.0f;
    float                     m_stageTrackDuration = 60.0f;
    std::vector<AmbientSpark> m_ambientSparks;

    // Turret, Zone 1 Multi-Wave, Patrol Drones, Plasma Cells & Orbital Bumpers
    std::vector<TurretBrick>        m_turretBricks;
    std::vector<TriangleProjectile> m_triangleProjectiles;
    std::vector<PatrolDroneBrick>   m_patrolDrones;
    std::vector<Entity>             m_plasmaCellBricks;
    std::vector<StageOrbitalBumper> m_stageBumpers;
    int                             m_stageCurrentWave = 1;
    int                             m_stageTotalWaves = 1;
    float                           m_waveTransitionTimer = 0.0f;

    // Boss Ultimate Workshop Plasma Ball (true splitting plasma orb fired by the boss!)
    struct BossOrbTrailPoint
    {
        Vector2f Position{0.0f, 0.0f};
        float    Lifetime = 0.22f;
        float    MaxLifetime = 0.22f;
    };

    struct BossUltimatePlasmaOrb
    {
        Vector2f                       Position{0.0f, -180.0f};
        Vector2f                       Velocity{0.0f, 360.0f};
        float                          Scale = 1.35f;
        float                          Radius = 24.0f;
        float                          Lifetime = 1.15f;
        int                            Generation = 1;
        int                            ChildCount = 2;
        float                          Damage = 22.0f;
        float                          AnimTime = 0.0f;
        std::vector<BossOrbTrailPoint> Trail;
    };

    // Boss State Machine, Space Arena & Active Combat State
    BossStateMachine                   m_bossFsm;
    PlasmaBossArena                    m_plasmaArena;
    BossCombatContext                  m_bossCombatScratch;
    std::vector<BallPhysicsProxy>      m_ballPhysicsScratch;
    std::vector<BossUltimatePlasmaOrb> m_bossUltimatePlasmaOrbs;
    float                              m_bossPlasmaOverlayTimer = 0.0f;
    float                              m_bossPlasmaAnimTime = 0.0f;
    Entity                             m_bossEntity = NULL_ENTITY;
    std::vector<Entity>           m_bossBullets;
    std::vector<Entity>           m_bossShieldBricks;
    bool                          m_chapterRewardsGranted = false;
    bool                          m_bossDefeated = false;

    // Bespoke Plasma Boss Spaceship Sprite Assets
    uint32_t m_plasmaShipHullTexId = 0;
    uint32_t m_plasmaShipWingLeftTexId = 0;
    uint32_t m_plasmaShipWingRightTexId = 0;
    uint32_t m_plasmaShipCannonTexId = 0;
    uint32_t m_plasmaShipCoreTexId = 0;
    uint32_t m_plasmaBossOrbTexId = 0;

    // Bespoke Story Mode UI sprite assets (Resources/sprite/ui/story/)
    uint32_t m_uiRecapFrameTexId = 0;
    uint32_t m_uiBtnPrimaryTexId = 0;
    uint32_t m_uiBtnPrimaryHoverTexId = 0;
    uint32_t m_uiBtnSecondaryTexId = 0;
    uint32_t m_uiBtnSecondaryHoverTexId = 0;
    uint32_t m_uiStarFilledTexId = 0;
    uint32_t m_uiStarEmptyTexId = 0;

    // Zone 1 Dedicated Animated Mob-Brick, Obstacle, Environment & SFX Assets
    Zone1EnvironmentRenderer  m_zone1Env;
    Zone1Act3EncounterManager m_act3Encounter;
    std::array<uint32_t, 4>  m_z1DroneFrames{};
    std::array<uint32_t, 4>  m_z1PlasmaCellFrames{};
    uint32_t                 m_z1BumperTexId = 0;
    uint32_t                 m_z1WaveAdvanceSfxId = 0;
    uint32_t                 m_z1DroneHitSfxId = 0;
    uint32_t                 m_z1PlasmaCellSfxId = 0;
    uint32_t                 m_z1BumperSfxId = 0;

    // Fonts & Audio SFX
    uint32_t m_bodyFontId = 0;

    uint32_t m_bossLaserSfxId = 0;
    uint32_t m_bossWarningSfxId = 0;
    uint32_t m_bossHitSfxId = 0;
    uint32_t m_bossDefeatSfxId = 0;
    uint32_t m_bossPlasmaLaunchSfxId = 0;
    uint32_t m_bossLightningSfxId = 0;
    uint32_t m_bossConductionSfxId = 0;
    uint32_t m_bossFireBurnSfxId = 0;
    uint32_t m_shieldAbsorbSfxId = 0;
    uint32_t m_repairSfxId = 0;

    // Dedicated Plasma Boss Space Combat Sound Design SFX
    uint32_t m_sfxCannonCharge = 0;
    uint32_t m_sfxPlasmaFire = 0;
    uint32_t m_sfxGravityActivate = 0;
    uint32_t m_sfxGravityAttract = 0;
    uint32_t m_sfxGravityExpel = 0;
    uint32_t m_sfxShipCharge = 0;
    uint32_t m_sfxPaddleImpact = 0;
    uint32_t m_sfxMeteorTrigger = 0;
    uint32_t m_sfxGravityShift = 0;
    uint32_t m_sfxHullHit = 0;
    uint32_t m_sfxCoreHit = 0;
    uint32_t m_sfxInvincibleHit = 0;
    uint32_t m_sfxPhaseShift = 0;
    uint32_t m_sfxShipDestroy = 0;
    uint32_t m_sfxBumperHit = 0;
    uint32_t m_sfxPowerUpSpawn = 0;

    // Results screen sound design SFX
    uint32_t m_resultsRevealSfxId = 0;
    uint32_t m_resultsScoreTickSfxId = 0;
    uint32_t m_resultsObjCheckSfxId = 0;
    uint32_t m_resultsStarSfxId = 0;
    uint32_t m_resultsAllStarsSfxId = 0;
    uint32_t m_resultsContinueSfxId = 0;
    uint32_t m_resultsBackSfxId = 0;
    uint32_t m_resultsHoverSfxId = 0;
};
