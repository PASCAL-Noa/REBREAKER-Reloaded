#pragma once
#include "Scenes/DefaultScene.h"
#include "PlaylistManager.h"
#include "LeaderboardManager.h"
#include "Math/Vector2.h"
#include "Data/Color.h"
#include "Data/PostProcessParams.h"
#include <array>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

class SurvivorBricksScene final : public DefaultScene
{
public:
    explicit SurvivorBricksScene(bool skipGlitchIntro = false) noexcept
        : m_skipGlitchIntro(skipGlitchIntro) {}

    void OnInit(GameContext& context) override;
    void OnUpdate(float dt, GameContext& context) override;
    void OnRender(GameContext& context) override;
    void OnDestroy(GameContext& context) override;

    [[nodiscard]] uint32_t          GetPostProcessShader() const override;
    [[nodiscard]] PostProcessParams GetPostProcessParams() const override;

private:
    enum class Phase : uint8_t
    {
        GlitchNoise = 0, // 10s fake bug + pixel noise shader + glitch SFX
        WallFill    = 1, // Bricks fill screen progressively from left & right
        WallExplode = 2, // Entire brick wall explodes simultaneously
        TitleReveal = 3, // "SURVIVOR BRICKS.io" title reveal
        Playing     = 4, // Open-world Vampire Survivors x Brick-Breaker mode
        LevelUp     = 5, // 3-card stackable roguelike upgrade draft
        Paused      = 6, // Pause overlay (Resume / Quit)
        GameOver    = 7  // Run recap (Retry / Quit)
    };

    enum class EnemyKind : uint8_t
    {
        LightBrick = 0,
        MediumBrick,
        HardBrick,
        BombBrick,
        PatrolDrone,
        // Mini-Boss Archetypes (using existing Story Mode / Boss assets!)
        MiniBossSkirmisher,
        MiniBossDasher,
        MiniBossDeflector,
        MiniBossFrigate
    };

    enum class UpgradeId : uint8_t
    {
        MultiBallSpread = 0,
        RapidFire,
        FireBallBlast,
        BigBallPierce,
        OrbitalShield,
        StormLightning,
        PlasmaNova,
        AutoLaserTurret,
        HomingPlasmaOrbs,
        GravityMagnet,
        TurboThrusters,
        HullRepair,
        Count
    };

    struct IntroBrick
    {
        Vector2f TargetPos{0.0f, 0.0f};
        Vector2f CurrentPos{0.0f, 0.0f};
        Vector2f ExplodeVel{0.0f, 0.0f};
        float    Rotation = 0.0f;
        float    Spin = 0.0f;
        Color    Tint{Colors::White};
        uint32_t TexId = 0;
        int      WaveCol = 0;
        bool     Spawned = false;
        bool     Exploded = false;
    };

    struct PlayerBall
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        float    Radius = 11.0f;
        float    Lifetime = 2.6f;
        int      Damage = 1;
        int      PierceLeft = 0;
        bool     IsFireBall = false;
        bool     IsLaser = false;
        bool     IsPlasmaOrb = false;
        Color    Tint{90, 235, 255, 255};
        std::array<Vector2f, 6> Trail{};
        size_t   TrailCount = 0;
        float    TrailAccum = 0.0f;
    };

    struct EnemyProjectile
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        float    Radius = 11.0f;
        float    Lifetime = 4.2f;
        Color    Tint{255, 75, 210, 255};
        bool     Alive = true;
    };

    struct PursuingEnemy
    {
        EnemyKind   Kind = EnemyKind::LightBrick;
        std::string BossName;
        bool        IsMiniBoss = false;
        Vector2f    Position{0.0f, 0.0f};
        Vector2f    KnockbackVel{0.0f, 0.0f};
        Vector2f    DashDir{0.0f, 0.0f};
        float       HalfW = 42.0f;
        float       HalfH = 16.0f;
        float       Speed = 120.0f;
        int         HP = 1;
        int         MaxHP = 1;
        int         XpValue = 1;
        int         ScoreValue = 50;
        float       HitFlash = 0.0f;
        float       RotationDeg = 0.0f;
        float       AttackTimer = 2.4f;
        int         ActionState = 0; // MiniBossDasher: 0=chase, 1=telegraph, 2=dashing
        float       ActionTimer = 0.0f;
        Color       Tint{80, 225, 255, 255};
        bool        Alive = true;
    };

    struct PickupGem
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        int      XpValue = 1;
        bool     IsHeart = false;
        float    BobPhase = 0.0f;
        float    Lifetime = 28.0f;
        bool     Alive = true;
    };

    struct SparkParticle
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        float    Life = 0.0f;
        float    MaxLife = 0.4f;
        float    Size = 5.0f;
        Color    Tint{Colors::White};
    };

    struct ShockwaveRing
    {
        Vector2f Position{0.0f, 0.0f};
        float    StartR = 12.0f;
        float    EndR = 140.0f;
        float    Timer = 0.0f;
        float    Duration = 0.35f;
        Color    Tint{90, 235, 255, 255};
        float    Thickness = 3.5f;
    };

    struct LightningBoltVfx
    {
        std::vector<Vector2f> Nodes;
        float                 Timer = 0.0f;
        float                 Duration = 0.24f;
    };

    struct UpgradeOption
    {
        UpgradeId   Id = UpgradeId::MultiBallSpread;
        int         CurrentLevel = 0;
        int         MaxLevel = 5;
        std::string Title;
        std::string Description;
        Color       Accent{85, 230, 255, 255};
    };

    // Lifecycle & phase helpers
    void StartIntroWallGrid(const Vector2f& viewSize);
    void InitPlaylist(GameContext& context);
    void ResetRunState();
    void UpdateGlitchPhase(float dt, GameContext& context);
    void UpdateWallFillPhase(float dt, GameContext& context);
    void UpdateWallExplodePhase(float dt, GameContext& context);
    void UpdateTitleRevealPhase(float dt, GameContext& context);
    void UpdateGameplay(float dt, GameContext& context);
    void UpdateLevelUpInput(GameContext& context);
    void UpdatePauseInput(GameContext& context);
    void UpdateGameOverInput(GameContext& context);

    // Gameplay helpers
    void DamagePlayer(GameContext& context);
    void FirePlayerBalls(GameContext& context);
    void FireAutoLaser(GameContext& context);
    void FireHomingPlasmaOrb(GameContext& context);
    void SpawnEnemyWave(GameContext& context);
    void SpawnNextMiniBoss(GameContext& context);
    void DamageEnemy(PursuingEnemy& e, int dmg, const Vector2f& hitDir, bool fromFireBall, GameContext& context);
    void TriggerBombBlast(const Vector2f& center, float radius, int damage, const Color& tint, GameContext& context);
    void TriggerStormLightning(GameContext& context);
    void TriggerPlasmaNova(GameContext& context);
    [[nodiscard]] int GetUpgradeMaxLevel(UpgradeId id) const noexcept;
    [[nodiscard]] UpgradeOption BuildUpgradeOption(UpgradeId id) const;
    void RollUpgradeDraft();
    void ApplyUpgrade(UpgradeId id, GameContext& context);
    void SpawnSparks(const Vector2f& pos, const Color& tint, int count, float minSpd = 80.0f, float maxSpd = 320.0f);
    void SpawnShockwave(const Vector2f& pos, float startR, float endR, float dur, const Color& tint, float thick = 3.5f);
    void SubmitRunToLeaderboard();
    void ExitToMenu(GameContext& context);

    // Rendering helpers
    void RenderIntroGlitch(GameContext& context) const;
    void RenderIntroWall(GameContext& context) const;
    void RenderTitleReveal(GameContext& context) const;
    void RenderOpenWorld(GameContext& context) const;
    void RenderHUD(GameContext& context) const;
    void RenderLevelUpOverlay(GameContext& context) const;
    void RenderPauseOverlay(GameContext& context) const;
    void RenderGameOverOverlay(GameContext& context) const;

    // Scene phase & timers
    bool   m_skipGlitchIntro = false;
    Phase  m_phase = Phase::GlitchNoise;
    float  m_phaseTimer = 0.0f;
    float  m_totalTime = 0.0f;
    float  m_glitchSfxCooldown = 0.0f;
    float  m_wallFillColTimer = 0.0f;
    int    m_wallFilledCols = 0;
    int    m_wallMaxWaveCol = 0;

    // Shaders, post-process & playlist
    uint32_t          m_pixelNoiseShaderId = 0;
    uint32_t          m_crtShaderId = 0;
    PostProcessParams m_postParams{};
    PlaylistManager   m_playlist;
    bool              m_playlistStarted = false;

    // Audio & visual assets (reusing existing project assets)
    uint32_t m_bodyFontId = 0;
    uint32_t m_paddleTexId = 0;
    uint32_t m_ballTexId = 0;
    uint32_t m_brickTexId = 0;
    uint32_t m_orbitalBrickTexId = 0;
    uint32_t m_plasmaCellTexId = 0;
    uint32_t m_skirmisherTexId = 0;
    uint32_t m_dasherTexId = 0;
    uint32_t m_deflectorTexId = 0;
    uint32_t m_bossHullTexId = 0;
    uint32_t m_bossCoreTexId = 0;
    uint32_t m_plasmaOrbTexId = 0;
    uint32_t m_droneFrames[4] = {0, 0, 0, 0};

    uint32_t m_sfxStatic = 0;
    uint32_t m_sfxSwitch = 0;
    uint32_t m_sfxKlaxon = 0;
    uint32_t m_sfxBrickHit = 0;
    uint32_t m_sfxBrickBreak = 0;
    uint32_t m_sfxFireExplode = 0;
    uint32_t m_sfxPlasmaExplode = 0;
    uint32_t m_sfxPlasmaLaunch = 0;
    uint32_t m_sfxPaddleHit = 0;
    uint32_t m_sfxPowerUp = 0;
    uint32_t m_sfxShoot = 0;
    uint32_t m_sfxStorm = 0;
    uint32_t m_sfxDashLaunch = 0;
    uint32_t m_sfxClick = 0;

    // Intro wall state
    std::vector<IntroBrick> m_introBricks;

    // Open-world player state
    static constexpr float kWorldHalfSize = 2200.0f;
    Vector2f m_playerPos{0.0f, 0.0f};
    Vector2f m_playerAimDir{0.0f, -1.0f};
    Vector2f m_cameraPos{0.0f, 0.0f};
    float    m_screenShakeTimer = 0.0f;
    float    m_screenShakeMag = 0.0f;

    int      m_hp = 5;
    int      m_maxHp = 5;
    float    m_invincibleTimer = 0.0f; // 3.0s invincibility + blink after damage
    float    m_fireCooldown = 0.0f;
    float    m_survivalTime = 0.0f;
    int      m_kills = 0;
    uint32_t m_score = 0;

    // Progression & stackable roguelike upgrades
    int      m_playerLevel = 1;
    int      m_xp = 0;
    int      m_xpToNext = 8;
    std::array<int, static_cast<size_t>(UpgradeId::Count)> m_upgradeLevels{};
    float    m_ballSpeed = 820.0f;
    int      m_multiBallCount = 1;
    float    m_fireInterval = 0.30f;
    float    m_ballSizeMult = 1.0f;
    int      m_ballPierce = 0;
    int      m_ballBonusDamage = 0;
    int      m_fireBallLevel = 0;
    int      m_orbitalCount = 0;
    float    m_orbitalAngle = 0.0f;
    int      m_stormLevel = 0;
    float    m_stormTimer = 0.0f;
    int      m_plasmaNovaLevel = 0;
    float    m_plasmaNovaTimer = 0.0f;
    int      m_autoLaserLevel = 0;
    float    m_autoLaserTimer = 0.0f;
    int      m_homingOrbLevel = 0;
    float    m_homingOrbTimer = 0.0f;
    float    m_xpMultiplier = 1.0f;
    float    m_moveSpeed = 370.0f;
    float    m_pickupRadius = 150.0f;

    // Spawner, mini-bosses & active entities
    float                         m_spawnTimer = 0.4f;
    float                         m_miniBossTimer = 35.0f;
    int                           m_miniBossCycle = 0;
    float                         m_bossAlertTimer = 0.0f;
    std::string                   m_bossAlertName;
    std::vector<PlayerBall>       m_balls;
    std::vector<EnemyProjectile>  m_enemyProjectiles;
    std::vector<PursuingEnemy>    m_enemies;
    std::vector<PickupGem>        m_gems;
    std::vector<SparkParticle>    m_sparks;
    std::vector<ShockwaveRing>    m_shockwaves;
    std::vector<LightningBoltVfx> m_lightningVfx;

    // UI selection state (LevelUp / Pause / GameOver)
    std::array<UpgradeOption, 3> m_draftOptions{};
    int                          m_uiChoice = 0;
    LeaderboardManager           m_leaderboard;
    int                          m_lastSubmittedRank = -1;
    bool                         m_isNewBest = false;
    std::mt19937                 m_rng{20261225u};
};
