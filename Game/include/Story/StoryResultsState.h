#pragma once
#include "Story/StoryData.h"
#include "Story/StoryCampaignManager.h"
#include "Data/Color.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct StoryRewardItem
{
    std::string Label;
    Color       Accent{255, 224, 118, 255};
    bool        IsSpecialUnlock = false;
};

struct StoryResultsSnapshot
{
    int         NodeIndex = 0;
    std::string NodeCode;
    std::string NodeName;
    std::string SectorName;
    Color       PrimaryAccent{65, 220, 255, 255};
    Color       SecondaryAccent{40, 125, 255, 255};

    bool     IsBossNode = false;
    bool     IsCampaignFinal = false;
    uint32_t RunScore = 0;
    uint32_t PreviousBestScore = 0;
    bool     IsNewBestScore = false;
    uint32_t ScoreImprovement = 0;

    int      PreviousStars = 0;
    bool     IsNewStarRecord = false;

    int      RemainingLives = 3;
    float    DurabilityRatio = 1.0f;
    uint32_t MaxCombo = 0;
    float    ClearTimeSeconds = 0.0f;
    int      CurrencyReward = 0;

    bool        UnlockedNextNode = false;
    std::string NextNodeLabel;
    std::string UnlockedBonusLabel;

    std::vector<StoryRewardItem>      Rewards;
    StoryStarEvaluation               StarEval{};
    std::array<StoryStarCondition, 3> StarConditions{};
};

struct StoryResultsUpdateEvents
{
    bool  PlayRevealSfx = false;
    bool  PlayScoreTickSfx = false;
    float ScoreTickPitch = 1.0f;
    bool  PlayScoreCompleteSfx = false;
    bool  PlayNewRecordSfx = false;
    int   ObjectiveValidatedIndex = -1; // 0..2 when newly validated
    int   StarEarnedIndex = -1;         // 0..2 when newly earned
    bool  PlayAllStarsFanfare = false;
    int   RewardRevealedIndex = -1;     // 0..N-1 when each reward pops in
    bool  RewardIsSpecial = false;
};

class StoryResultsState
{
public:
    void Begin(const StoryResultsSnapshot& snapshot);
    void Reset();

    StoryResultsUpdateEvents Update(float dt);
    void FastForwardReveal();

    [[nodiscard]] bool                        IsActive() const noexcept { return m_active; }
    [[nodiscard]] const StoryResultsSnapshot& GetSnapshot() const noexcept { return m_snapshot; }
    [[nodiscard]] float                       GetElapsedTime() const noexcept { return m_elapsedTime; }
    [[nodiscard]] float                       GetTotalRevealDuration() const noexcept;
    [[nodiscard]] bool                        IsRevealComplete() const noexcept;
    [[nodiscard]] bool                        AreButtonsInteractive() const noexcept;

    // Animation progress queries (0.0 .. 1.0 unless noted)
    [[nodiscard]] float    GetBackdropProgress() const noexcept;
    [[nodiscard]] float    GetCardEntranceProgress() const noexcept;
    [[nodiscard]] uint32_t GetDisplayedScore() const noexcept { return m_displayedScore; }
    [[nodiscard]] float    GetScorePopScale() const noexcept;
    [[nodiscard]] bool     ShouldShowNewBestBadge() const noexcept;
    [[nodiscard]] bool     ShouldShowNewStarRecordBadge() const noexcept;

    [[nodiscard]] float GetStatRevealProgress(int index) const noexcept;
    [[nodiscard]] float GetObjectiveRevealProgress(int index) const noexcept;
    [[nodiscard]] float GetObjectiveCheckProgress(int index) const noexcept;
    [[nodiscard]] bool  IsObjectiveValidatedVisible(int index) const noexcept;

    [[nodiscard]] float GetStarFillProgress(int index) const noexcept;
    [[nodiscard]] float GetStarPopScale(int index) const noexcept;
    [[nodiscard]] float GetStarRingProgress(int index) const noexcept;

    [[nodiscard]] float GetRewardRevealProgress(int index) const noexcept;
    [[nodiscard]] float GetRewardPopScale(int index) const noexcept;
    [[nodiscard]] float GetButtonsAlpha() const noexcept;

    // Explicit user actions (never triggered automatically)
    void RequestContinue() noexcept { m_continueRequested = true; }
    void RequestBack() noexcept { m_backRequested = true; }
    [[nodiscard]] bool IsContinueRequested() const noexcept { return m_continueRequested; }
    [[nodiscard]] bool IsBackRequested() const noexcept { return m_backRequested; }

    void SetFocusedButton(int idx) noexcept { m_focusedButton = (idx == 1) ? 1 : 0; }
    [[nodiscard]] int GetFocusedButton() const noexcept { return m_focusedButton; }

    [[nodiscard]] static std::string FormatScore(uint32_t score);
    [[nodiscard]] static std::string FormatDuration(float seconds);

private:
    static float EaseOutCubic(float t) noexcept;
    static float EaseOutBack(float t) noexcept;
    [[nodiscard]] float GetRewardsStartTime() const noexcept;

    bool                 m_active = false;
    StoryResultsSnapshot m_snapshot{};
    float                m_elapsedTime = 0.0f;
    uint32_t             m_displayedScore = 0;

    bool                 m_revealSfxPlayed = false;
    float                m_scoreTickAccumulator = 0.0f;
    bool                 m_scoreCompleteTriggered = false;
    std::array<bool, 3>  m_objectiveTriggered{false, false, false};
    std::array<bool, 3>  m_starTriggered{false, false, false};
    std::vector<bool>    m_rewardTriggered;

    bool m_continueRequested = false;
    bool m_backRequested = false;
    int  m_focusedButton = 0; // 0 = Continue, 1 = Back
};
