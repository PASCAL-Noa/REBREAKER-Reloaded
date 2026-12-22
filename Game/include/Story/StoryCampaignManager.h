#pragma once
#include "Story/StoryData.h"
#include <array>
#include <cstdint>
#include <vector>

struct StoryStarEvaluation
{
    std::array<bool, 3> ConditionsMet{true, false, false};
    int                 EarnedStars = 1;
};

struct StoryNodeProgress
{
    bool     Unlocked = false;
    bool     Cleared = false;
    int      Stars = 0;       // 0..3
    uint32_t BestScore = 0;
};

class StoryCampaignManager
{
public:
    static StoryCampaignManager& Get();

    void LoadFromPrefs();
    void SaveToPrefs() const;
    void ResetToDefaults();

    // Records completion of a campaign node, updates stars/best score,
    // unlocks the next sequential node if available, and persists to PlayerPrefs.
    // Returns true if completing this node newly unlocked the next node.
    bool CompleteNode(int nodeIndex, uint32_t score, int stars);

    // Marks every campaign node as unlocked & cleared with 3/3 stars (100% completion) and persists.
    void CompleteAllNodes(uint32_t minScore = 25000u);

    [[nodiscard]] static StoryStarEvaluation EvaluateStars(int remainingLives, float durabilityRatio) noexcept;
    [[nodiscard]] static int                 CalculateStars(int remainingLives, float durabilityRatio) noexcept;

    [[nodiscard]] StoryNodeStatus GetNodeStatus(int nodeIndex) const;
    [[nodiscard]] bool            IsNodeUnlocked(int nodeIndex) const;
    [[nodiscard]] bool            IsNodeCleared(int nodeIndex) const;
    [[nodiscard]] bool            IsNodePerfect(int nodeIndex) const; // 3/3 stars (100% completion)
    [[nodiscard]] int             GetNodeStars(int nodeIndex) const;
    [[nodiscard]] uint32_t        GetNodeBestScore(int nodeIndex) const;
    [[nodiscard]] int             GetNodeCount() const noexcept;

    [[nodiscard]] int   GetChapterClearedCount(int chapterIndex) const;
    [[nodiscard]] int   GetChapterNodeCount(int chapterIndex) const;
    [[nodiscard]] int   GetChapterStars(int chapterIndex) const;
    [[nodiscard]] int   GetChapterMaxStars(int chapterIndex) const;
    [[nodiscard]] bool  IsChapterPerfect(int chapterIndex) const;
    [[nodiscard]] int   GetTotalClearedCount() const;
    [[nodiscard]] int   GetTotalStars() const;
    [[nodiscard]] int   GetMaxStars() const noexcept;
    [[nodiscard]] float GetCampaignCompletionRatio() const noexcept;
    [[nodiscard]] int   GetHighestUnlockedNodeIndex() const;
    [[nodiscard]] int   GetLastClearedNodeIndex() const noexcept { return m_lastClearedNodeIndex; }

    void              SetSelectedNodeIndex(int nodeIndex);
    [[nodiscard]] int GetSelectedNodeIndex() const noexcept { return m_selectedNodeIndex; }
    int               ConsumeRecentlyUnlockedNode();
    int               ConsumeRecentlyClearedNode();

    // Persistent Story run lives (preserved across cleared stages until Game Over)
    [[nodiscard]] int GetCurrentRunLives() const noexcept { return m_currentRunLives; }
    void              SetCurrentRunLives(int lives);
    void              ResetRunLives();

private:
    StoryCampaignManager();
    void EnsureInitialized();

    std::vector<StoryNodeProgress> m_progress;
    int                            m_selectedNodeIndex = 0;
    int                            m_lastClearedNodeIndex = -1;
    int                            m_recentlyUnlockedNodeIndex = -1;
    int                            m_recentlyClearedNodeIndex = -1;
    int                            m_currentRunLives = 3;
};
