#include "Story/StoryResultsState.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
constexpr float kEntranceDuration = 0.34f;
constexpr float kScoreStart = 0.32f;
constexpr float kScoreDuration = 0.90f;
constexpr float kScoreTickInterval = 0.075f;
constexpr float kScorePopDuration = 0.28f;

constexpr float kStatsStart = 0.56f;
constexpr float kStatsStagger = 0.085f;
constexpr float kStatFadeDuration = 0.24f;

constexpr float kObjectivesStart = 1.24f;
constexpr float kObjectiveStagger = 0.28f;
constexpr float kObjectiveAnimDuration = 0.26f;

constexpr float kStarsStart = 2.02f;
constexpr float kStarStagger = 0.38f;
constexpr float kStarAnimDuration = 0.36f;
constexpr float kStarRingDuration = 0.54f;

constexpr float kRewardStagger = 0.28f;
constexpr float kRewardAnimDuration = 0.30f;

constexpr float kButtonsStart = 0.36f;
constexpr float kButtonsFadeDuration = 0.28f;
}

void StoryResultsState::Begin(const StoryResultsSnapshot& snapshot)
{
    m_active = true;
    m_snapshot = snapshot;
    m_snapshot.StarEval.EarnedStars = std::clamp(m_snapshot.StarEval.EarnedStars, 1, 3);
    if (m_snapshot.RunScore > m_snapshot.PreviousBestScore && m_snapshot.PreviousBestScore > 0)
    {
        m_snapshot.ScoreImprovement = m_snapshot.RunScore - m_snapshot.PreviousBestScore;
    }
    m_snapshot.IsNewStarRecord = (m_snapshot.StarEval.EarnedStars > m_snapshot.PreviousStars);

    m_elapsedTime = 0.0f;
    m_displayedScore = 0;

    m_revealSfxPlayed = false;
    m_scoreTickAccumulator = 0.0f;
    m_scoreCompleteTriggered = (m_snapshot.RunScore == 0);
    m_objectiveTriggered = {false, false, false};
    m_starTriggered = {false, false, false};
    m_rewardTriggered.assign(m_snapshot.Rewards.size(), false);

    m_continueRequested = false;
    m_backRequested = false;
    m_focusedButton = 0;
}

void StoryResultsState::Reset()
{
    m_active = false;
    m_elapsedTime = 0.0f;
    m_displayedScore = 0;
    m_revealSfxPlayed = false;
    m_scoreTickAccumulator = 0.0f;
    m_scoreCompleteTriggered = false;
    m_objectiveTriggered = {false, false, false};
    m_starTriggered = {false, false, false};
    m_rewardTriggered.clear();
    m_continueRequested = false;
    m_backRequested = false;
    m_focusedButton = 0;
}

float StoryResultsState::EaseOutCubic(float t) noexcept
{
    const float c = std::clamp(t, 0.0f, 1.0f);
    const float inv = 1.0f - c;
    return 1.0f - inv * inv * inv;
}

float StoryResultsState::EaseOutBack(float t) noexcept
{
    const float c = std::clamp(t, 0.0f, 1.0f);
    constexpr float c1 = 1.70158f;
    constexpr float c3 = c1 + 1.0f;
    const float x = c - 1.0f;
    return 1.0f + c3 * x * x * x + c1 * x * x;
}

float StoryResultsState::GetRewardsStartTime() const noexcept
{
    const int earned = std::clamp(m_snapshot.StarEval.EarnedStars, 1, 3);
    return kStarsStart + static_cast<float>(earned - 1) * kStarStagger + kStarAnimDuration + 0.10f;
}

float StoryResultsState::GetTotalRevealDuration() const noexcept
{
    const int earned = std::clamp(m_snapshot.StarEval.EarnedStars, 1, 3);
    const float starsEnd = kStarsStart + static_cast<float>(earned - 1) * kStarStagger + kStarAnimDuration;
    if (m_snapshot.Rewards.empty())
    {
        return starsEnd;
    }
    const float rewardsStart = GetRewardsStartTime();
    return rewardsStart + static_cast<float>(m_snapshot.Rewards.size() - 1) * kRewardStagger + kRewardAnimDuration;
}

bool StoryResultsState::IsRevealComplete() const noexcept
{
    return m_active && m_elapsedTime >= GetTotalRevealDuration();
}

bool StoryResultsState::AreButtonsInteractive() const noexcept
{
    return m_active && m_elapsedTime >= kButtonsStart;
}

StoryResultsUpdateEvents StoryResultsState::Update(float dt)
{
    StoryResultsUpdateEvents events{};
    if (!m_active)
    {
        return events;
    }

    const float clampedDt = std::max(0.0f, dt);
    m_elapsedTime += clampedDt;

    // 1. Panel reveal sound on first update
    if (!m_revealSfxPlayed)
    {
        m_revealSfxPlayed = true;
        events.PlayRevealSfx = true;
    }

    // 2. Progressive score count-up
    if (m_snapshot.RunScore > 0 && m_elapsedTime >= kScoreStart)
    {
        const float scoreT = std::clamp((m_elapsedTime - kScoreStart) / kScoreDuration, 0.0f, 1.0f);
        const float eased = 1.0f - std::pow(1.0f - scoreT, 2.4f);
        const uint32_t nextDisplayed = static_cast<uint32_t>(std::round(static_cast<double>(m_snapshot.RunScore) * static_cast<double>(eased)));
        const bool scoreChanged = (nextDisplayed != m_displayedScore);
        m_displayedScore = std::min(m_snapshot.RunScore, nextDisplayed);

        if (scoreT < 1.0f)
        {
            m_scoreTickAccumulator += clampedDt;
            if (m_scoreTickAccumulator >= kScoreTickInterval && scoreChanged)
            {
                m_scoreTickAccumulator = 0.0f;
                events.PlayScoreTickSfx = true;
                events.ScoreTickPitch = 0.94f + 0.34f * scoreT;
            }
        }
        else if (!m_scoreCompleteTriggered)
        {
            m_displayedScore = m_snapshot.RunScore;
            m_scoreCompleteTriggered = true;
            events.PlayScoreCompleteSfx = true;
            if (m_snapshot.IsNewBestScore)
            {
                events.PlayNewRecordSfx = true;
            }
        }
    }

    // 3. Staggered objective validations
    for (int i = 0; i < 3; ++i)
    {
        const float objTriggerTime = kObjectivesStart + static_cast<float>(i) * kObjectiveStagger;
        if (!m_objectiveTriggered[static_cast<size_t>(i)] && m_elapsedTime >= objTriggerTime)
        {
            m_objectiveTriggered[static_cast<size_t>(i)] = true;
            if (m_snapshot.StarEval.ConditionsMet[static_cast<size_t>(i)])
            {
                events.ObjectiveValidatedIndex = i;
            }
        }
    }

    // 4. Sequential earned star bursts
    const int earned = std::clamp(m_snapshot.StarEval.EarnedStars, 1, 3);
    for (int i = 0; i < earned; ++i)
    {
        const float starTriggerTime = kStarsStart + static_cast<float>(i) * kStarStagger;
        if (!m_starTriggered[static_cast<size_t>(i)] && m_elapsedTime >= starTriggerTime)
        {
            m_starTriggered[static_cast<size_t>(i)] = true;
            events.StarEarnedIndex = i;
            if (i == 2 && earned == 3)
            {
                events.PlayAllStarsFanfare = true;
            }
        }
    }

    // 5. Staggered per-reward reveals & audio cues
    if (!m_snapshot.Rewards.empty())
    {
        const float rewardsStart = GetRewardsStartTime();
        for (size_t i = 0; i < m_snapshot.Rewards.size() && i < m_rewardTriggered.size(); ++i)
        {
            const float rewardTime = rewardsStart + static_cast<float>(i) * kRewardStagger;
            if (!m_rewardTriggered[i] && m_elapsedTime >= rewardTime)
            {
                m_rewardTriggered[i] = true;
                events.RewardRevealedIndex = static_cast<int>(i);
                events.RewardIsSpecial = m_snapshot.Rewards[i].IsSpecialUnlock;
                break; // Emit at most one reward cue per tick cleanly
            }
        }
    }

    return events;
}

void StoryResultsState::FastForwardReveal()
{
    if (!m_active)
    {
        return;
    }

    const float finalT = GetTotalRevealDuration();
    if (m_elapsedTime < finalT)
    {
        m_elapsedTime = finalT;
    }
    m_displayedScore = m_snapshot.RunScore;
    m_revealSfxPlayed = true;
    m_scoreCompleteTriggered = true;
    m_objectiveTriggered = {true, true, true};
    const int earned = std::clamp(m_snapshot.StarEval.EarnedStars, 1, 3);
    for (int i = 0; i < earned; ++i)
    {
        m_starTriggered[static_cast<size_t>(i)] = true;
    }
    std::fill(m_rewardTriggered.begin(), m_rewardTriggered.end(), true);
}

float StoryResultsState::GetBackdropProgress() const noexcept
{
    return EaseOutCubic(m_elapsedTime / kEntranceDuration);
}

float StoryResultsState::GetCardEntranceProgress() const noexcept
{
    return EaseOutCubic(m_elapsedTime / kEntranceDuration);
}

float StoryResultsState::GetScorePopScale() const noexcept
{
    if (!m_scoreCompleteTriggered || m_snapshot.RunScore == 0)
    {
        return 1.0f;
    }
    const float elapsedSinceEnd = m_elapsedTime - (kScoreStart + kScoreDuration);
    if (elapsedSinceEnd <= 0.0f || elapsedSinceEnd >= kScorePopDuration)
    {
        return 1.0f;
    }
    const float t = elapsedSinceEnd / kScorePopDuration;
    return 1.0f + 0.12f * std::sin(t * 3.14159265f);
}

bool StoryResultsState::ShouldShowNewBestBadge() const noexcept
{
    return m_snapshot.IsNewBestScore && m_snapshot.RunScore > 0 && m_scoreCompleteTriggered;
}

bool StoryResultsState::ShouldShowNewStarRecordBadge() const noexcept
{
    const int earned = std::clamp(m_snapshot.StarEval.EarnedStars, 1, 3);
    return m_snapshot.IsNewStarRecord && m_starTriggered[static_cast<size_t>(earned - 1)];
}

float StoryResultsState::GetStatRevealProgress(int index) const noexcept
{
    if (index < 0) return 0.0f;
    const float start = kStatsStart + static_cast<float>(index) * kStatsStagger;
    return EaseOutCubic((m_elapsedTime - start) / kStatFadeDuration);
}

float StoryResultsState::GetObjectiveRevealProgress(int index) const noexcept
{
    if (index < 0 || index >= 3) return 0.0f;
    const float start = kObjectivesStart + static_cast<float>(index) * kObjectiveStagger;
    return EaseOutCubic((m_elapsedTime - start) / kObjectiveAnimDuration);
}

float StoryResultsState::GetObjectiveCheckProgress(int index) const noexcept
{
    if (index < 0 || index >= 3) return 0.0f;
    if (!m_snapshot.StarEval.ConditionsMet[static_cast<size_t>(index)]) return 0.0f;
    const float start = kObjectivesStart + static_cast<float>(index) * kObjectiveStagger;
    const float raw = std::clamp((m_elapsedTime - start) / kObjectiveAnimDuration, 0.0f, 1.0f);
    return EaseOutBack(raw);
}

bool StoryResultsState::IsObjectiveValidatedVisible(int index) const noexcept
{
    if (index < 0 || index >= 3) return false;
    return m_objectiveTriggered[static_cast<size_t>(index)] &&
           m_snapshot.StarEval.ConditionsMet[static_cast<size_t>(index)];
}

float StoryResultsState::GetStarFillProgress(int index) const noexcept
{
    if (index < 0 || index >= 3) return 0.0f;
    if (index >= m_snapshot.StarEval.EarnedStars) return 0.0f;
    const float start = kStarsStart + static_cast<float>(index) * kStarStagger;
    return EaseOutCubic((m_elapsedTime - start) / (kStarAnimDuration * 0.72f));
}

float StoryResultsState::GetStarPopScale(int index) const noexcept
{
    if (index < 0 || index >= 3) return 1.0f;
    if (index >= m_snapshot.StarEval.EarnedStars) return 1.0f;
    const float start = kStarsStart + static_cast<float>(index) * kStarStagger;
    const float raw = (m_elapsedTime - start) / kStarAnimDuration;
    if (raw <= 0.0f) return 0.0f;
    if (raw >= 1.0f) return 1.0f;
    return 0.25f + 0.75f * EaseOutBack(raw);
}

float StoryResultsState::GetStarRingProgress(int index) const noexcept
{
    if (index < 0 || index >= 3) return 0.0f;
    if (index >= m_snapshot.StarEval.EarnedStars) return 0.0f;
    const float start = kStarsStart + static_cast<float>(index) * kStarStagger;
    const float raw = (m_elapsedTime - start) / kStarRingDuration;
    if (raw <= 0.0f || raw >= 1.0f) return 0.0f;
    return EaseOutCubic(raw);
}

float StoryResultsState::GetRewardRevealProgress(int index) const noexcept
{
    if (index < 0 || index >= static_cast<int>(m_snapshot.Rewards.size())) return 0.0f;
    const float start = GetRewardsStartTime() + static_cast<float>(index) * kRewardStagger;
    return EaseOutCubic((m_elapsedTime - start) / kRewardAnimDuration);
}

float StoryResultsState::GetRewardPopScale(int index) const noexcept
{
    if (index < 0 || index >= static_cast<int>(m_snapshot.Rewards.size())) return 1.0f;
    const float start = GetRewardsStartTime() + static_cast<float>(index) * kRewardStagger;
    const float raw = (m_elapsedTime - start) / kRewardAnimDuration;
    if (raw <= 0.0f) return 0.0f;
    if (raw >= 1.0f) return 1.0f;
    return 0.6f + 0.4f * EaseOutBack(raw);
}

float StoryResultsState::GetButtonsAlpha() const noexcept
{
    return EaseOutCubic((m_elapsedTime - kButtonsStart) / kButtonsFadeDuration);
}

std::string StoryResultsState::FormatScore(uint32_t score)
{
    std::string s = std::to_string(score);
    int pos = static_cast<int>(s.length()) - 3;
    while (pos > 0)
    {
        s.insert(static_cast<size_t>(pos), ",");
        pos -= 3;
    }
    return s;
}

std::string StoryResultsState::FormatDuration(float seconds)
{
    const int clamped = std::max(0, static_cast<int>(std::round(seconds)));
    const int mins = clamped / 60;
    const int secs = clamped % 60;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", mins, secs);
    return std::string(buf);
}
