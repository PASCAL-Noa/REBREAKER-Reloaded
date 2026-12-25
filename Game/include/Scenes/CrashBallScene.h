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

// Secret Easter Egg mode unlocked via NOEL26-TRISTAN: "MULTI PLAYER ?"
// 4-sided Crash Bash (PS1) inspired arena: 1 Human (Bottom) vs 3 AIs (Top, Left, Right).
class CrashBallScene final : public DefaultScene
{
public:
    explicit CrashBallScene(bool skipGlitchIntro = false) noexcept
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
        WallFill    = 1, // Bricks fill screen from left & right
        WallExplode = 2, // Full-screen brick wall explosion
        TitleReveal = 3, // "MULTI PLAYER ?" title reveal
        Playing     = 4, // 4-player Crash Bash arena match
        Paused      = 5, // Pause overlay (Resume / Quit)
        MatchOver   = 6  // Victory or Defeat overlay (Retry / Quit)
    };

    enum class Side : uint8_t
    {
        Bottom = 0, // Human Player (P1)
        Top    = 1, // AI 1
        Left   = 2, // AI 2
        Right  = 3  // AI 3
    };

    enum class BrickKind : uint8_t
    {
        Light = 0,
        Medium,
        Hard,
        Special, // Drops Stun Power-Up or spawns Heal Ball
        Bomb,    // Explodes in AoE + spawns bonus ball
        Metal    // High-bounce armored brick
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
    };

    struct ArenaPlayer
    {
        Side        PlayerSide = Side::Bottom;
        std::string Name;
        bool        IsHuman = false;
        bool        Alive = true;
        bool        WallClosed = false;
        float       WallCloseAnim = 0.0f;
        int         HP = 5;
        int         MaxHP = 5;
        float       Offset = 0.0f;
        float       HalfLength = 74.0f;
        float       Thickness = 18.0f;
        float       HitFlash = 0.0f;
        float       KickCooldown = 0.0f;
        float       KickFlash = 0.0f;
        float       StunTimer = 0.0f; // 3.0s stun freeze with electric VFX
        float       AiErrorOffset = 0.0f;
        float       AiReactionTimer = 0.0f;
        Color       Accent{85, 235, 255, 255};
    };

    struct ArenaBall
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        float    Radius = 12.0f;
        int      LastTouchPlayer = -1;
        bool     IsHealBall = false; // Green glowing life-restoring ball!
        Color    Tint{255, 255, 255, 255};
        std::array<Vector2f, 9> Trail{};
        size_t   TrailCount = 0;
        float    TrailAccum = 0.0f;
        bool     Alive = true;
    };

    struct ArenaBrick
    {
        BrickKind Kind = BrickKind::Light;
        Vector2f  Position{0.0f, 0.0f};
        float     HalfW = 24.0f;
        float     HalfH = 11.0f;
        int       HP = 1;
        int       MaxHP = 1;
        float     HitFlash = 0.0f;
        Color     Tint{85, 225, 255, 255};
        bool      Alive = true;
    };

    struct MobileBumper
    {
        Vector2f Position{0.0f, 0.0f};
        float    OrbitRadius = 205.0f;
        float    OrbitAngle = 0.0f;
        float    OrbitSpeed = 1.28f;
        float    Radius = 26.0f;
        float    FlashTimer = 0.0f;
        Color    Accent{85, 235, 255, 255};
    };

    // Roaming disrupter entity that deflects balls unpredictably and emits interference pulses
    struct DisrupterEntity
    {
        Vector2f Position{0.0f, 0.0f};
        float    Phase = 0.0f;
        float    Radius = 26.0f;
        float    HitCooldown = 0.0f;
        float    FlashTimer = 0.0f;
        float    PulseTimer = 4.5f;
    };

    // Collectible Stun Power-Up drifting in the arena (hit by ball or paddle -> stuns an opponent for 3s!)
    struct StunPowerUp
    {
        Vector2f Position{0.0f, 0.0f};
        Vector2f Velocity{0.0f, 0.0f};
        float    Radius = 18.0f;
        float    Lifetime = 12.0f;
        float    BobPhase = 0.0f;
        bool     Alive = true;
    };

    struct FloatingPopup
    {
        Vector2f    Position{0.0f, 0.0f};
        std::string Text;
        Color       Tint{Colors::White};
        float       Life = 1.0f;
        float       MaxLife = 1.0f;
    };

    struct LightningVfx
    {
        Vector2f From{0.0f, 0.0f};
        Vector2f To{0.0f, 0.0f};
        float    Timer = 0.0f;
        float    Duration = 0.35f;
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

    // Lifecycle & phases
    void InitPlaylist(GameContext& context);
    void StartIntroWallGrid(const Vector2f& viewSize);
    void ResetMatch(const Vector2f& viewSize);
    void PopulateArenaBricks();
    void SpawnBallFromCenter(float speed, bool isHealBall = false);
    void TriggerPlayerBoostKick(int playerIndex, GameContext& context);
    void TriggerStunOnOpponent(int casterIndex, const Vector2f& origin, GameContext& context);
    void UpdateGlitchPhase(float dt, GameContext& context);
    void UpdateWallFillPhase(float dt, GameContext& context);
    void UpdateWallExplodePhase(float dt, GameContext& context);
    void UpdateTitleRevealPhase(float dt, GameContext& context);
    void UpdateMatch(float dt, GameContext& context);
    void UpdatePauseInput(GameContext& context);
    void UpdateMatchOverInput(GameContext& context);

    // Match helpers
    void UpdatePlayerControl(float dt, GameContext& context);
    void UpdateAiPlayer(int aiIndex, float dt, GameContext& context);
    [[nodiscard]] Vector2f GetPaddleCenter(const ArenaPlayer& p) const noexcept;
    [[nodiscard]] Vector2f GetPaddleHalfSize(const ArenaPlayer& p) const noexcept;
    void HandleGoalConceded(int playerIndex, GameContext& context);
    void SpawnPopup(const Vector2f& pos, const std::string& text, const Color& tint);
    void SpawnSparks(const Vector2f& pos, const Color& tint, int count, float minSpd = 90.0f, float maxSpd = 380.0f);
    void SpawnShockwave(const Vector2f& pos, float startR, float endR, float dur, const Color& tint, float thick = 3.5f);
    void FinishMatch(bool humanWon, GameContext& context);
    void ExitToMenu(GameContext& context);

    // Rendering
    void RenderIntroGlitch(GameContext& context) const;
    void RenderIntroWall(GameContext& context) const;
    void RenderTitleReveal(GameContext& context) const;
    void RenderArena(GameContext& context) const;
    void RenderSideHUD(GameContext& context) const;
    void RenderPauseOverlay(GameContext& context) const;
    void RenderMatchOverOverlay(GameContext& context) const;

    // Scene state
    bool   m_skipGlitchIntro = false;
    Phase  m_phase = Phase::GlitchNoise;
    float  m_phaseTimer = 0.0f;
    float  m_totalTime = 0.0f;
    float  m_glitchSfxCooldown = 0.0f;
    float  m_wallFillColTimer = 0.0f;
    int    m_wallFilledCols = 0;
    int    m_wallMaxWaveCol = 0;

    // Shaders & playlist
    uint32_t          m_pixelNoiseShaderId = 0;
    uint32_t          m_crtShaderId = 0;
    PostProcessParams m_postParams{};
    PlaylistManager   m_playlist;
    bool              m_playlistStarted = false;

    // Assets
    uint32_t m_bodyFontId = 0;
    uint32_t m_paddleTexId = 0;
    uint32_t m_brickTexId = 0;
    uint32_t m_orbitalBrickTexId = 0;
    uint32_t m_plasmaCellTexId = 0;
    uint32_t m_centerBumperTexId = 0;
    uint32_t m_mobileBumperTexId = 0;
    uint32_t m_droneFrames[4] = {0, 0, 0, 0};

    uint32_t m_sfxStatic = 0;
    uint32_t m_sfxSwitch = 0;
    uint32_t m_sfxKlaxon = 0;
    uint32_t m_sfxBrickHit = 0;
    uint32_t m_sfxBrickBreak = 0;
    uint32_t m_sfxBumperHit = 0;
    uint32_t m_sfxFireExplode = 0;
    uint32_t m_sfxPlasmaExplode = 0;
    uint32_t m_sfxPaddleHit = 0;
    uint32_t m_sfxPowerUp = 0;
    uint32_t m_sfxLifeUp = 0;
    uint32_t m_sfxLightning = 0;
    uint32_t m_sfxClick = 0;

    // Intro wall
    std::vector<IntroBrick> m_introBricks;

    // Arena geometry
    Vector2f m_arenaCenter{960.0f, 540.0f};
    float    m_arenaHalf = 430.0f;
    float    m_centerBumperRadius = 68.0f;
    float    m_centerBumperFlash = 0.0f;

    // Match runtime
    std::array<ArenaPlayer, 4> m_players{};
    std::vector<ArenaBall>     m_balls;
    std::vector<ArenaBrick>    m_bricks;
    std::vector<MobileBumper>  m_mobileBumpers;
    DisrupterEntity            m_disrupter{};
    std::vector<StunPowerUp>   m_stunPowerUps;
    std::vector<FloatingPopup> m_popups;
    std::vector<LightningVfx>  m_lightningVfx;
    std::vector<SparkParticle> m_sparks;
    std::vector<ShockwaveRing> m_shockwaves;

    float       m_matchTime = 0.0f;
    float       m_extraBallTimer = 8.0f;
    float       m_healBallTimer = 15.0f;
    float       m_stunSpawnTimer = 11.0f;
    float       m_brickRespawnTimer = 0.0f;
    float       m_screenShakeTimer = 0.0f;
    float       m_screenShakeMag = 0.0f;
    float       m_bannerTimer = 0.0f;
    std::string m_bannerText;
    Color       m_bannerColor{Colors::White};
    bool               m_humanWon = false;
    uint32_t           m_matchScore = 0;
    int                m_aiEliminatedCount = 0;
    int                m_lastSubmittedRank = -1;
    bool               m_isNewBest = false;
    int                m_uiChoice = 0;
    LeaderboardManager m_leaderboard;

    std::mt19937 m_rng{20261226u};
};
