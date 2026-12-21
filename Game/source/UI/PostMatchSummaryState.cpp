#include "UI/PostMatchSummaryState.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
constexpr float kPi = 3.14159265359f;

float EaseOutCubic(float t) noexcept
{
    const float inv = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - inv * inv * inv;
}

float EaseOutBack(float t) noexcept
{
    const float x = std::clamp(t, 0.0f, 1.0f);
    constexpr float c1 = 1.70158f;
    constexpr float c3 = c1 + 1.0f;
    const float m = x - 1.0f;
    return 1.0f + c3 * m * m * m + c1 * m * m;
}
} // namespace

char PostMatchSummaryState::ComputeRankGrade(const PostMatchSummaryData& data) noexcept
{
    int points = 0;

    if (data.Mode == PostMatchMode::Victory || data.Mode == PostMatchMode::StageClear)
    {
        points += 25;
        points += std::min(25, std::max(0, data.LivesRemaining) * 8);
    }
    else if (data.Mode == PostMatchMode::EndlessGameOver)
    {
        points += std::min(45, std::max(1, data.StageOrWave) * 7);
    }
    else
    {
        points += std::min(25, std::max(1, data.StageOrWave) * 5);
    }

    if (data.FinalScore >= 15000) points += 30;
    else if (data.FinalScore >= 7500) points += 22;
    else if (data.FinalScore >= 3000) points += 14;
    else if (data.FinalScore >= 1000) points += 7;

    if (data.MaxCombo >= 15) points += 20;
    else if (data.MaxCombo >= 8) points += 14;
    else if (data.MaxCombo >= 4) points += 8;

    if (data.BricksDestroyed >= 80) points += 12;
    else if (data.BricksDestroyed >= 35) points += 7;
    else if (data.BricksDestroyed >= 15) points += 3;

    if (data.IsNewHighScore) points += 8;

    if (points >= 82) return 'S';
    if (points >= 60) return 'A';
    if (points >= 36) return 'B';
    return 'C';
}

Color PostMatchSummaryState::GetRankColor(char grade) noexcept
{
    switch (grade)
    {
        case 'S': return Color{255, 220, 65, 255};
        case 'A': return Color{95, 240, 255, 255};
        case 'B': return Color{110, 245, 155, 255};
        default:  return Color{220, 145, 110, 255};
    }
}

void PostMatchSummaryState::Begin(const PostMatchSummaryData& data)
{
    Reset();
    m_data = data;
    if (m_data.RankGrade != 'S' && m_data.RankGrade != 'A' &&
        m_data.RankGrade != 'B' && m_data.RankGrade != 'C')
    {
        m_data.RankGrade = ComputeRankGrade(m_data);
    }
    if (m_data.FinalScore > 0 && m_data.FinalScore > m_data.PreviousBestScore)
    {
        m_data.IsNewHighScore = true;
    }

    BuildBreakdownRows();

    m_active = true;
    m_finished = false;
    m_elapsed = 0.0f;
    m_shakeTimer = 0.24f;
    m_shakeIntensity = 9.0f;
    m_rngState = 0x9E3779B9u ^ m_data.FinalScore ^ (m_data.BricksDestroyed * 2654435761u);
}

void PostMatchSummaryState::Reset()
{
    m_active = false;
    m_finished = false;
    m_elapsed = 0.0f;
    m_data = PostMatchSummaryData{};
    m_rows.clear();
    m_particles.clear();
    m_displayedScore = 0;
    m_displayedCredits = 0;
    m_revealedRows = 0;
    m_slamTriggered = false;
    m_scoreFinalized = false;
    m_rankRevealed = false;
    m_highScoreRevealed = false;
    m_buttonsRevealed = false;
    m_scoreTickAccum = 0.0f;
    m_creditTickAccum = 0.0f;
    m_scoreFinalizeTime = -1.0f;
    m_rankRevealAt = -1.0f;
    m_highScoreRevealAt = -1.0f;
    m_shakeTimer = 0.0f;
    m_shakeIntensity = 0.0f;
}

void PostMatchSummaryState::SkipToEnd()
{
    if (!m_active) return;

    const float targetTime = kButtonsRevealTime + 0.25f;
    if (m_elapsed < targetTime)
    {
        m_elapsed = targetTime;
    }

    m_displayedScore = m_data.FinalScore;
    m_displayedCredits = m_data.EarnedCredits;
    m_revealedRows = static_cast<int>(m_rows.size());
    m_slamTriggered = true;

    if (!m_scoreFinalized)
    {
        m_scoreFinalized = true;
        m_scoreFinalizeTime = m_elapsed;
    }
    if (!m_rankRevealed)
    {
        m_rankRevealed = true;
        m_rankRevealAt = m_elapsed;
    }
    if (m_data.IsNewHighScore && !m_highScoreRevealed)
    {
        m_highScoreRevealed = true;
        m_highScoreRevealAt = m_elapsed;
    }
    m_buttonsRevealed = true;
    m_finished = true;
}

PostMatchUpdateEvents PostMatchSummaryState::Update(float dt)
{
    PostMatchUpdateEvents events{};
    if (!m_active) return events;

    const float clampedDt = std::clamp(dt, 0.0f, 0.1f);
    m_elapsed += clampedDt;

    if (m_shakeTimer > 0.0f)
    {
        m_shakeTimer = std::max(0.0f, m_shakeTimer - clampedDt);
    }

    // Update particles
    for (auto& p : m_particles)
    {
        p.Age += clampedDt;
        p.Position.X += p.Velocity.X * clampedDt;
        p.Position.Y += p.Velocity.Y * clampedDt;
        p.Velocity.Y += 420.0f * clampedDt; // Arcade confetti gravity
        p.Velocity.X *= std::max(0.0f, 1.0f - 1.4f * clampedDt);
        p.Rotation += p.AngularVel * clampedDt;
    }
    m_particles.erase(
        std::remove_if(m_particles.begin(), m_particles.end(),
            [](const PostMatchParticle& p) { return p.Age >= p.Lifetime; }),
        m_particles.end());

    // 1. Card Slam Impact
    if (!m_slamTriggered && m_elapsed >= 0.02f)
    {
        m_slamTriggered = true;
        events.SlamImpact = true;
    }

    // 2. Animated Score Ticker
    if (!m_scoreFinalized)
    {
        if (m_elapsed >= kScoreStartTime)
        {
            const float raw = (m_elapsed - kScoreStartTime) / kScoreDuration;
            if (raw >= 1.0f || m_data.FinalScore == 0)
            {
                m_displayedScore = m_data.FinalScore;
                m_scoreFinalized = true;
                m_scoreFinalizeTime = m_elapsed;
                events.ScoreFinalized = true;
                m_shakeTimer = std::max(m_shakeTimer, 0.16f);
                m_shakeIntensity = std::max(m_shakeIntensity, 5.5f);
            }
            else
            {
                const float eased = EaseOutCubic(raw);
                const uint32_t nextVal = static_cast<uint32_t>(std::round(static_cast<double>(m_data.FinalScore) * eased));
                if (nextVal != m_displayedScore)
                {
                    m_displayedScore = nextVal;
                    m_scoreTickAccum += clampedDt;
                    if (m_scoreTickAccum >= 0.042f)
                    {
                        m_scoreTickAccum = 0.0f;
                        events.ScoreTick = true;
                    }
                }
            }
        }
    }

    // 3. Sequential Breakdown Rows
    const int totalRows = static_cast<int>(m_rows.size());
    if (m_revealedRows < totalRows)
    {
        const float nextRowTime = kRowStartTime + static_cast<float>(m_revealedRows) * kRowInterval;
        if (m_elapsed >= nextRowTime)
        {
            events.NewlyRevealedRow = m_revealedRows;
            m_revealedRows++;
        }
    }

    // 4. Credits Earned Ticker
    if (m_displayedCredits < m_data.EarnedCredits && m_elapsed >= kCreditsStartTime)
    {
        const float raw = (m_elapsed - kCreditsStartTime) / kCreditsDuration;
        if (raw >= 1.0f)
        {
            m_displayedCredits = m_data.EarnedCredits;
            events.CreditTick = true;
        }
        else
        {
            const float eased = EaseOutCubic(raw);
            const uint32_t nextCr = static_cast<uint32_t>(std::round(static_cast<double>(m_data.EarnedCredits) * eased));
            if (nextCr != m_displayedCredits)
            {
                m_displayedCredits = nextCr;
                m_creditTickAccum += clampedDt;
                if (m_creditTickAccum >= 0.055f)
                {
                    m_creditTickAccum = 0.0f;
                    events.CreditTick = true;
                }
            }
        }
    }

    // 5. Rank Badge Reveal
    if (!m_rankRevealed && m_elapsed >= kRankRevealTime)
    {
        m_rankRevealed = true;
        m_rankRevealAt = m_elapsed;
        events.RankRevealed = true;
        m_shakeTimer = std::max(m_shakeTimer, 0.22f);
        m_shakeIntensity = std::max(m_shakeIntensity, 7.5f);
    }

    // 6. New High Score Stamp Reveal
    if (m_data.IsNewHighScore && !m_highScoreRevealed && m_elapsed >= kHighScoreStampTime)
    {
        m_highScoreRevealed = true;
        m_highScoreRevealAt = m_elapsed;
        events.HighScoreRevealed = true;
        m_shakeTimer = std::max(m_shakeTimer, 0.26f);
        m_shakeIntensity = std::max(m_shakeIntensity, 8.5f);
    }

    // 7. Navigation Buttons Reveal
    const float buttonsTime = m_data.IsNewHighScore ? kButtonsRevealTime : (kRankRevealTime + 0.26f);
    if (!m_buttonsRevealed && m_elapsed >= buttonsTime)
    {
        m_buttonsRevealed = true;
        m_finished = true;
        events.ButtonsRevealed = true;
    }

    return events;
}

void PostMatchSummaryState::SpawnBurst(const Vector2f& origin, const Color& primaryColor, const Color& secondaryColor, int count)
{
    auto nextRand = [this]() -> float {
        m_rngState = m_rngState * 1664525u + 1013904223u;
        return static_cast<float>((m_rngState >> 8) & 0xFFFFu) / 65535.0f;
    };

    const int clampedCount = std::clamp(count, 1, 64);
    m_particles.reserve(m_particles.size() + static_cast<size_t>(clampedCount));

    for (int i = 0; i < clampedCount; ++i)
    {
        const float angle = nextRand() * (2.0f * kPi);
        const float speed = 130.0f + nextRand() * 340.0f;
        PostMatchParticle p{};
        p.Position = origin;
        p.Velocity = {std::cos(angle) * speed, std::sin(angle) * speed - 95.0f};
        p.Tint = (i % 3 == 0) ? Colors::White : ((i % 2 == 0) ? primaryColor : secondaryColor);
        p.Size = 4.0f + nextRand() * 6.5f;
        p.Age = 0.0f;
        p.Lifetime = 0.65f + nextRand() * 0.55f;
        p.Rotation = nextRand() * 360.0f;
        p.AngularVel = (nextRand() - 0.5f) * 520.0f;
        m_particles.push_back(p);
    }
}

float PostMatchSummaryState::GetCardSlamScale() const noexcept
{
    if (!m_active) return 1.0f;
    if (m_elapsed >= kSlamDuration) return 1.0f;
    const float t = EaseOutBack(m_elapsed / kSlamDuration);
    return 1.14f - 0.14f * t;
}

float PostMatchSummaryState::GetScoreFlashAlpha() const noexcept
{
    if (!m_scoreFinalized || m_scoreFinalizeTime < 0.0f) return 0.0f;
    const float age = m_elapsed - m_scoreFinalizeTime;
    if (age < 0.0f || age >= 0.42f) return 0.0f;
    return 1.0f - (age / 0.42f);
}

float PostMatchSummaryState::GetRankSlamScale() const noexcept
{
    if (!m_rankRevealed || m_rankRevealAt < 0.0f) return 0.0f;
    const float age = m_elapsed - m_rankRevealAt;
    if (age >= 0.28f) return 1.0f;
    const float t = EaseOutBack(age / 0.28f);
    return 2.1f - 1.1f * t;
}

float PostMatchSummaryState::GetHighScoreSlamScale() const noexcept
{
    if (!m_highScoreRevealed || m_highScoreRevealAt < 0.0f) return 0.0f;
    const float age = m_elapsed - m_highScoreRevealAt;
    if (age >= 0.26f) return 1.0f;
    const float t = EaseOutBack(age / 0.26f);
    return 2.25f - 1.25f * t;
}

float PostMatchSummaryState::GetRowRevealProgress(int rowIndex) const noexcept
{
    if (rowIndex < 0 || rowIndex >= static_cast<int>(m_rows.size())) return 0.0f;
    if (m_finished) return 1.0f;
    const float startT = kRowStartTime + static_cast<float>(rowIndex) * kRowInterval;
    if (m_elapsed < startT) return 0.0f;
    return EaseOutCubic((m_elapsed - startT) / 0.22f);
}

Vector2f PostMatchSummaryState::GetShakeOffset() const noexcept
{
    if (m_shakeTimer <= 0.0f) return {0.0f, 0.0f};
    const float decay = m_shakeTimer / 0.26f;
    const float mag = m_shakeIntensity * std::clamp(decay, 0.0f, 1.0f);
    return {
        std::sin(m_elapsed * 95.0f) * mag,
        std::cos(m_elapsed * 112.0f) * mag * 0.7f
    };
}

void PostMatchSummaryState::BuildBreakdownRows()
{
    m_rows.clear();
    m_rows.reserve(kMaxBreakdownRows);

    m_rows.push_back(PostMatchBreakdownRow{
        .Label = "BRICKS DESTROYED",
        .ValueText = std::to_string(m_data.BricksDestroyed),
        .AccentColor = Color{110, 235, 255, 255},
        .IsCreditsRow = false
    });

    m_rows.push_back(PostMatchBreakdownRow{
        .Label = "MAX COMBO",
        .ValueText = "x" + std::to_string(std::max(1, m_data.MaxCombo)),
        .AccentColor = Color{255, 130, 195, 255},
        .IsCreditsRow = false
    });

    if (m_data.Mode == PostMatchMode::EndlessGameOver)
    {
        const std::string waveStr = "WAVE " + std::to_string(std::max(1, m_data.StageOrWave)) +
                                    " (" + FormatTime(m_data.ElapsedSeconds) + ")";
        m_rows.push_back(PostMatchBreakdownRow{
            .Label = "WAVE / SURVIVAL",
            .ValueText = waveStr,
            .AccentColor = Color{255, 215, 95, 255},
            .IsCreditsRow = false
        });
    }
    else
    {
        const std::string timeBonusStr = (m_data.TimeOrWaveBonus > 0)
            ? (FormatTime(m_data.ElapsedSeconds) + "  +" + std::to_string(m_data.TimeOrWaveBonus))
            : FormatTime(m_data.ElapsedSeconds);
        m_rows.push_back(PostMatchBreakdownRow{
            .Label = "TIME BONUS",
            .ValueText = timeBonusStr,
            .AccentColor = Color{130, 225, 255, 255},
            .IsCreditsRow = false
        });
    }

    if (m_data.Mode == PostMatchMode::StageClear || m_data.Mode == PostMatchMode::Victory)
    {
        const std::string livesStr = std::to_string(std::max(0, m_data.LivesRemaining)) +
                                     "  (+" + std::to_string(m_data.LivesBonus) + ")";
        m_rows.push_back(PostMatchBreakdownRow{
            .Label = "LIVES BONUS",
            .ValueText = livesStr,
            .AccentColor = Color{115, 250, 155, 255},
            .IsCreditsRow = false
        });
    }
    else
    {
        m_rows.push_back(PostMatchBreakdownRow{
            .Label = (m_data.Mode == PostMatchMode::EndlessGameOver) ? "WAVE BONUS" : "STAGE REACHED",
            .ValueText = (m_data.Mode == PostMatchMode::EndlessGameOver)
                ? ("+" + std::to_string(m_data.TimeOrWaveBonus))
                : ("STAGE " + std::to_string(std::max(1, m_data.StageOrWave))),
            .AccentColor = Color{175, 200, 255, 255},
            .IsCreditsRow = false
        });
    }

    m_rows.push_back(PostMatchBreakdownRow{
        .Label = "CREDITS EARNED",
        .ValueText = "+" + std::to_string(m_data.EarnedCredits) + " CR",
        .AccentColor = Color{255, 215, 75, 255},
        .IsCreditsRow = true
    });
}

std::string PostMatchSummaryState::FormatTime(float seconds)
{
    const int total = std::max(0, static_cast<int>(seconds));
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", total / 60, total % 60);
    return std::string(buf);
}
