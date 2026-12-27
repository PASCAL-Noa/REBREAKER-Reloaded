#pragma once
#include "Data/Color.h"
#include "Math/Vector2.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct GameContext;
class Renderer;
class ResourceManager;

enum class GameplayHudAction
{
    None = 0,
    TogglePause,
    TriggerUltimate
};

// Snapshot of all mode-agnostic gameplay telemetry rendered inside the retro-arcade CRT bezel frame.
struct GameplayHudState
{
    // Score & Pre-Run Best Score (HUD displays max(BestScore, Score) and celebrates when Score beats BestScore!)
    uint32_t Score = 0;
    uint32_t BestScore = 0;

    // Combo & Animated Flame (rendered inline on the same row as Score)
    uint32_t ComboMultiplier = 1;
    float    ComboTimerRatio = 0.0f;    // [0, 1] remaining combo window before decay

    // Lives (tiered 1..9 across 3 hearts: red / yellow / green)
    int      Lives = 3;

    // Compact stage code ("1-1" .. "1-9", "1-B", "W-1")
    std::string StageCode = "1-1";

    // Shared Top-Center Bar: Level Progress OR Boss HP Bar
    bool     IsBossBar = false;
    float    LevelProgress = 0.0f;      // [0, 1] for normal stages / Endless wave time
    int      CurrentWave = 1;
    int      TotalWaves = 1;

    // Boss HP Bar fields (used when IsBossBar == true)
    float    BossHealthRatio = 1.0f;    // [0, 1]
    int      BossRemainingPhases = 3;   // 0..3 phase diamonds
    bool     BossVulnerable = false;
    bool     BossInvincible = false;
    bool     BossDamageFlash = false;
    Color    BossPrimaryColor{185, 85, 255, 255};
    Color    BossAccentColor{80, 225, 255, 255};
    bool     BossGravityShiftActive = false;
    Vector2f BossGravityDir{0.0f, 1.0f};

    // Ultimate Gauge (Bottom-Center, clickable/tappable when ready)
    float    UltimateRatio = 0.0f;      // [0, 1]
    bool     UltimateEnabled = true;
    bool     UltimateReady = false;
    bool     UltimateActive = false;
    bool     UltimateDrainFlash = false;
    bool     UltimateBlocked = false;

    // Active Arena / Boss Events + Countdown Timers (up to 3 simultaneous events, static when empty)
    static constexpr size_t kMaxEventSlots = 3;

    struct EventSlot
    {
        bool        Active = false;
        bool        Warning = false;
        std::string Name;
        float       TimeRemaining = 0.0f;
        float       Duration = 1.0f;
        Color       Tint{75, 220, 255, 255};
    };

    std::array<EventSlot, kMaxEventSlots> Events{};

    // Theme Accent & Interactivity
    Color    AccentColor{65, 220, 255, 255};
    float    CameraZoom = 0.75f;
    bool     IsPaused = false;
    bool     AllowButtons = true;
    bool     AudioEnabled = true;
};

// =============================================================================
// GameplayHudFrame
// Generic retro-arcade CRT television bezel & HUD framing the 1600x900 TV
// playfield across Story, Classic, Endless, and Custom modes.
// =============================================================================
class GameplayHudFrame
{
public:
    struct RectBox
    {
        float X = 0.0f; // Center X
        float Y = 0.0f; // Center Y
        float W = 0.0f;
        float H = 0.0f;

        [[nodiscard]] bool Contains(const Vector2f& p) const noexcept
        {
            return p.X >= X - W * 0.5f && p.X <= X + W * 0.5f &&
                   p.Y >= Y - H * 0.5f && p.Y <= Y + H * 0.5f;
        }
    };

    struct Layout
    {
        float   TvLeft = 355.5f;
        float   TvRight = 2488.9f;
        float   TvTop = 200.0f;
        float   TvBottom = 1400.0f;
        float   TopBarY = 100.0f;
        float   BottomBarY = 1500.0f;

        RectBox StageBadge;
        RectBox ScoreComboBox;   // Inline: SCORE + digits + Flame + xN
        RectBox ProgressBarBox;  // Shared Level Progress / Boss HP Bar
        RectBox BestScoreBox;    // Dedicated Best Score bay with New Record celebration
        RectBox HeartsBox;
        RectBox PauseBtn;

        RectBox UltimateBox;     // Bottom-Left (shifted left to leave room for 3 Event Visualizers!)
        std::array<RectBox, GameplayHudState::kMaxEventSlots> EventBoxes{}; // 3 simultaneous Event Visualizers
    };

    GameplayHudFrame() = default;

    void LoadAssets(ResourceManager& resources, uint32_t arcadeFontId, uint32_t bodyFontId,
                    uint32_t heartRedTexId, uint32_t heartYellowTexId, uint32_t heartGreenTexId,
                    uint32_t fireTexId);

    void Reset();

    // Updates timers, animated combo flame, New Best celebration & button hit-testing.
    GameplayHudAction Update(float dt, GameContext& context, const GameplayHudState& state);

    // Renders the complete retro-arcade CRT bezel + all HUD instrumentation slots in screen/UI space.
    void Render(Renderer& render, const GameplayHudState& state) const;

    [[nodiscard]] static Layout ComputeLayout(const Vector2f& viewSize, float cameraZoom) noexcept;

    [[nodiscard]] bool IsPointerOverControls() const noexcept
    {
        return m_pauseHovered || m_ultimateHovered;
    }

private:
    struct BestSparkle
    {
        Vector2f Pos{0.0f, 0.0f};
        Vector2f Vel{0.0f, 0.0f};
        float    Life = 0.0f;
        float    MaxLife = 0.7f;
        float    Size = 4.0f;
        Color    Tint{255, 224, 90, 255};
    };

    void SpawnBestRecordSparkles(const RectBox& bestBox);
    void DrawStretchedSprite(Renderer& render, uint32_t texId, const Vector2f& center,
                             float targetW, float targetH, const Color& tint = Colors::White,
                             bool flipX = false) const;
    void DrawTextCrisp(Renderer& render, const std::string& text, uint32_t fontId, float fontSize,
                       const Vector2f& pos, const Color& color) const;
    void DrawTextCenteredCrisp(Renderer& render, const std::string& text, uint32_t fontId, float fontSize,
                               const Vector2f& center, const Color& color) const;

    void RenderArenaBezelContour(Renderer& render, const Layout& layout, const GameplayHudState& state) const;
    void RenderStageBadge(Renderer& render, const Layout& layout, const GameplayHudState& state) const;
    void RenderScoreAndComboInline(Renderer& render, const Layout& layout, const GameplayHudState& state) const;
    void RenderProgressOrBossBar(Renderer& render, const Layout& layout, const GameplayHudState& state) const;
    void RenderBestScore(Renderer& render, const Layout& layout, const GameplayHudState& state) const;
    void RenderHearts(Renderer& render, const Layout& layout, const GameplayHudState& state) const;
    void RenderEventVisualizers(Renderer& render, const Layout& layout, const GameplayHudState& state) const;
    void RenderUltimateBar(Renderer& render, const Layout& layout, const GameplayHudState& state) const;

    // Fonts & Gameplay Icon Assets
    uint32_t m_arcadeFontId = 0;
    uint32_t m_bodyFontId = 0;
    uint32_t m_heartRedTexId = 0;
    uint32_t m_heartYellowTexId = 0;
    uint32_t m_heartGreenTexId = 0;
    uint32_t m_fireTexId = 0;

    // Bespoke Retro-Arcade HUD Panel Assets (Resources/sprite/ui/hud/)
    uint32_t m_slotPanelTexId = 0;
    uint32_t m_bestPanelTexId = 0;
    uint32_t m_barHousingTexId = 0;
    uint32_t m_stageBadgeTexId = 0;
    uint32_t m_btnPauseTexId = 0;
    uint32_t m_btnPauseHoverTexId = 0;

    // Feedback SFX
    uint32_t m_hoverSfxId = 0;
    uint32_t m_clickSfxId = 0;
    uint32_t m_newBestSfxId = 0;

    // Animation & Celebration State
    float    m_animTime = 0.0f;
    float    m_flameAnimTimer = 0.0f;
    float    m_smoothedProgress = 0.0f;
    float    m_smoothedComboScale = 0.0f;
    float    m_lifeLostFlashTimer = 0.0f;
    float    m_lifeGainedFlashTimer = 0.0f;
    int      m_lastLives = 3;
    uint32_t m_lastScore = 0;
    float    m_scoreBumpTimer = 0.0f;
    uint32_t m_lastCombo = 1;
    float    m_comboBumpTimer = 0.0f;

    // New Best Score feedback state
    bool     m_bestBaselineCaptured = false;
    uint32_t m_initialBestScore = 0;
    bool     m_hasBeatenBestThisRun = false;
    float    m_newBestCelebrateTimer = 0.0f;
    std::vector<BestSparkle> m_bestSparkles;

    bool     m_pauseHovered = false;
    bool     m_ultimateHovered = false;
};
