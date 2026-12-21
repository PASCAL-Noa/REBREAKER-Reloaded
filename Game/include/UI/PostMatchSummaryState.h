#pragma once

#include "Data/Color.h"
#include "Math/Vector2.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

enum class PostMatchMode : uint8_t
{
    StageClear = 0,
    Victory,
    GameOver,
    EndlessGameOver
};

struct PostMatchSummaryData
{
    PostMatchMode Mode = PostMatchMode::GameOver;
    std::string Title = "GAME OVER";
    uint32_t FinalScore = 0;
    uint32_t PreviousBestScore = 0;
    bool IsNewHighScore = false;
    uint32_t BricksDestroyed = 0;
    int MaxCombo = 0;
    float ElapsedSeconds = 0.0f;
    int StageOrWave = 1;
    int LivesRemaining = 0;
    uint32_t TimeOrWaveBonus = 0;
    uint32_t LivesBonus = 0;
    uint32_t EarnedCredits = 0;
    char RankGrade = 'C';
};

struct PostMatchBreakdownRow
{
    std::string Label;
    std::string ValueText;
    Color AccentColor = Colors::White;
    bool IsCreditsRow = false;
};

struct PostMatchParticle
{
    Vector2f Position{0.0f, 0.0f};
    Vector2f Velocity{0.0f, 0.0f};
    Color Tint = Colors::Gold;
    float Size = 6.0f;
    float Age = 0.0f;
    float Lifetime = 0.9f;
    float Rotation = 0.0f;
    float AngularVel = 0.0f;
};

struct PostMatchUpdateEvents
{
    bool SlamImpact = false;
    bool ScoreTick = false;
    bool CreditTick = false;
    bool ScoreFinalized = false;
    int NewlyRevealedRow = -1;
    bool RankRevealed = false;
    bool HighScoreRevealed = false;
    bool ButtonsRevealed = false;
};

class PostMatchSummaryState
{
public:
    static constexpr int kMaxBreakdownRows = 5;

    static constexpr float kSlamDuration       = 0.18f;
    static constexpr float kScoreStartTime     = 0.16f;
    static constexpr float kScoreDuration      = 0.92f;
    static constexpr float kRowStartTime       = 0.42f;
    static constexpr float kRowInterval        = 0.17f;
    static constexpr float kCreditsStartTime   = 1.12f;
    static constexpr float kCreditsDuration    = 0.56f;
    static constexpr float kRankRevealTime     = 1.56f;
    static constexpr float kHighScoreStampTime = 1.84f;
    static constexpr float kButtonsRevealTime  = 2.02f;

    static char ComputeRankGrade(const PostMatchSummaryData& data) noexcept;
    static Color GetRankColor(char grade) noexcept;

    void Begin(const PostMatchSummaryData& data);
    void Reset();
    void SkipToEnd();

    PostMatchUpdateEvents Update(float dt);

    void SpawnBurst(const Vector2f& origin, const Color& primaryColor, const Color& secondaryColor, int count);

    [[nodiscard]] bool IsActive() const noexcept { return m_active; }
    [[nodiscard]] bool IsFinished() const noexcept { return m_finished; }
    [[nodiscard]] bool AreButtonsVisible() const noexcept { return m_buttonsRevealed; }
    [[nodiscard]] float GetElapsed() const noexcept { return m_elapsed; }
    [[nodiscard]] const PostMatchSummaryData& GetData() const noexcept { return m_data; }

    [[nodiscard]] uint32_t GetDisplayedScore() const noexcept { return m_displayedScore; }
    [[nodiscard]] uint32_t GetDisplayedCredits() const noexcept { return m_displayedCredits; }
    [[nodiscard]] int GetRevealedRowCount() const noexcept { return m_revealedRows; }
    [[nodiscard]] bool IsScoreFinalized() const noexcept { return m_scoreFinalized; }
    [[nodiscard]] bool IsRankRevealed() const noexcept { return m_rankRevealed; }
    [[nodiscard]] bool IsHighScoreRevealed() const noexcept { return m_highScoreRevealed; }

    [[nodiscard]] float GetCardSlamScale() const noexcept;
    [[nodiscard]] float GetScoreFlashAlpha() const noexcept;
    [[nodiscard]] float GetRankSlamScale() const noexcept;
    [[nodiscard]] float GetHighScoreSlamScale() const noexcept;
    [[nodiscard]] float GetRowRevealProgress(int rowIndex) const noexcept;
    [[nodiscard]] Vector2f GetShakeOffset() const noexcept;

    [[nodiscard]] const std::vector<PostMatchBreakdownRow>& GetRows() const noexcept { return m_rows; }
    [[nodiscard]] const std::vector<PostMatchParticle>& GetParticles() const noexcept { return m_particles; }

private:
    void BuildBreakdownRows();
    static std::string FormatTime(float seconds);

    bool m_active = false;
    bool m_finished = false;
    float m_elapsed = 0.0f;

    PostMatchSummaryData m_data{};
    std::vector<PostMatchBreakdownRow> m_rows;
    std::vector<PostMatchParticle> m_particles;

    uint32_t m_displayedScore = 0;
    uint32_t m_displayedCredits = 0;
    int m_revealedRows = 0;
    bool m_slamTriggered = false;
    bool m_scoreFinalized = false;
    bool m_rankRevealed = false;
    bool m_highScoreRevealed = false;
    bool m_buttonsRevealed = false;

    float m_scoreTickAccum = 0.0f;
    float m_creditTickAccum = 0.0f;
    float m_scoreFinalizeTime = -1.0f;
    float m_rankRevealAt = -1.0f;
    float m_highScoreRevealAt = -1.0f;
    float m_shakeTimer = 0.0f;
    float m_shakeIntensity = 0.0f;
    uint32_t m_rngState = 0x51A7F00Du;
};
