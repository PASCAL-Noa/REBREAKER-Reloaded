#include "Story/StoryCampaignManager.h"
#include "Core/PlayerPrefs.h"
#include <algorithm>
#include <limits>

StoryCampaignManager& StoryCampaignManager::Get()
{
    static StoryCampaignManager instance;
    return instance;
}

StoryCampaignManager::StoryCampaignManager()
{
    LoadFromPrefs();
}

void StoryCampaignManager::EnsureInitialized()
{
    const auto& nodes = StoryData::GetCampaignNodes();
    if (m_progress.size() != nodes.size())
    {
        m_progress.assign(nodes.size(), StoryNodeProgress{});
        if (!m_progress.empty())
        {
            m_progress[0].Unlocked = true;
        }
    }
}

void StoryCampaignManager::LoadFromPrefs()
{
    const auto& nodes = StoryData::GetCampaignNodes();
    m_progress.assign(nodes.size(), StoryNodeProgress{});

    for (size_t i = 0; i < nodes.size(); ++i)
    {
        const std::string prefix = "Story_Node_" + nodes[i].NodeId + "_";
        StoryNodeProgress& p = m_progress[i];
        p.Unlocked = PlayerPrefs::GetBool(prefix + "Unlocked", i == 0);
        p.Cleared = PlayerPrefs::GetBool(prefix + "Cleared", false);
        p.Stars = std::clamp(PlayerPrefs::GetInt(prefix + "Stars", 0), 0, 3);
        const int rawBest = PlayerPrefs::GetInt(prefix + "BestScore", 0);
        p.BestScore = rawBest > 0 ? static_cast<uint32_t>(rawBest) : 0u;

        // Maintain sequential consistency: a cleared node is always unlocked
        // and unlocks the following node.
        if (p.Cleared)
        {
            p.Unlocked = true;
            if (p.Stars <= 0)
            {
                p.Stars = 1;
            }
        }
    }

    if (!m_progress.empty())
    {
        m_progress[0].Unlocked = true;
        for (size_t i = 0; i + 1 < m_progress.size(); ++i)
        {
            if (m_progress[i].Cleared)
            {
                m_progress[i + 1].Unlocked = true;
            }
        }
    }

    const int rawLastCleared = PlayerPrefs::GetInt("Story_LastClearedNode", -1);
    if (rawLastCleared >= 0 && rawLastCleared < static_cast<int>(m_progress.size()) &&
        m_progress[static_cast<size_t>(rawLastCleared)].Cleared)
    {
        m_lastClearedNodeIndex = rawLastCleared;
    }
    else
    {
        m_lastClearedNodeIndex = -1;
        for (int i = static_cast<int>(m_progress.size()) - 1; i >= 0; --i)
        {
            if (m_progress[static_cast<size_t>(i)].Cleared)
            {
                m_lastClearedNodeIndex = i;
                break;
            }
        }
    }

    m_selectedNodeIndex = std::clamp(GetHighestUnlockedNodeIndex(), 0, std::max(0, GetNodeCount() - 1));
    m_recentlyUnlockedNodeIndex = -1;
    m_recentlyClearedNodeIndex = -1;
    const int defaultLives = std::max(3, PlayerPrefs::GetInt("Lives", 3));
    const int savedRunLives = PlayerPrefs::GetInt("Story_RunLives", defaultLives);
    m_currentRunLives = (savedRunLives > 0) ? std::clamp(savedRunLives, 1, 9) : defaultLives;
}

void StoryCampaignManager::SaveToPrefs() const
{
    const auto& nodes = StoryData::GetCampaignNodes();
    const size_t count = std::min(nodes.size(), m_progress.size());

    int highestClearedChapter = 0;
    for (size_t i = 0; i < count; ++i)
    {
        const std::string prefix = "Story_Node_" + nodes[i].NodeId + "_";
        const StoryNodeProgress& p = m_progress[i];
        PlayerPrefs::SetBool(prefix + "Unlocked", p.Unlocked);
        PlayerPrefs::SetBool(prefix + "Cleared", p.Cleared);
        PlayerPrefs::SetInt(prefix + "Stars", std::clamp(p.Stars, 0, 3));
        const int clampedScore = static_cast<int>(std::min<uint32_t>(
            p.BestScore, static_cast<uint32_t>(std::numeric_limits<int>::max())));
        PlayerPrefs::SetInt(prefix + "BestScore", clampedScore);
        if (p.Cleared && nodes[i].IsBossNode)
        {
            highestClearedChapter = std::max(highestClearedChapter, nodes[i].ChapterIndex + 1);
        }
    }
    const int existingChapter = std::max(0, PlayerPrefs::GetInt("Story_CompletedChapter", 0));
    PlayerPrefs::SetInt("Story_CompletedChapter", std::max(existingChapter, highestClearedChapter));
    PlayerPrefs::SetInt("Story_LastClearedNode", m_lastClearedNodeIndex);
    PlayerPrefs::SetInt("Story_RunLives", m_currentRunLives);
}

void StoryCampaignManager::SetCurrentRunLives(int lives)
{
    m_currentRunLives = std::clamp(lives, 1, 9);
    PlayerPrefs::SetInt("Story_RunLives", m_currentRunLives);
    PlayerPrefs::Save();
}

void StoryCampaignManager::ResetRunLives()
{
    m_currentRunLives = std::max(3, PlayerPrefs::GetInt("Lives", 3));
    PlayerPrefs::SetInt("Story_RunLives", m_currentRunLives);
    PlayerPrefs::Save();
}

void StoryCampaignManager::ResetToDefaults()
{
    const auto& nodes = StoryData::GetCampaignNodes();
    m_progress.assign(nodes.size(), StoryNodeProgress{});
    if (!m_progress.empty())
    {
        m_progress[0].Unlocked = true;
    }
    m_selectedNodeIndex = 0;
    m_lastClearedNodeIndex = -1;
    m_recentlyUnlockedNodeIndex = -1;
    m_recentlyClearedNodeIndex = -1;
    m_currentRunLives = std::max(3, PlayerPrefs::GetInt("Lives", 3));
    PlayerPrefs::SetInt("Story_CompletedChapter", 0);
    SaveToPrefs();
    PlayerPrefs::Save();
}

bool StoryCampaignManager::CompleteNode(int nodeIndex, uint32_t score, int stars)
{
    EnsureInitialized();
    if (nodeIndex < 0 || nodeIndex >= static_cast<int>(m_progress.size()))
    {
        return false;
    }

    StoryNodeProgress& current = m_progress[static_cast<size_t>(nodeIndex)];
    current.Unlocked = true;
    current.Cleared = true;
    current.Stars = std::max(current.Stars, std::clamp(stars, 1, 3));
    current.BestScore = std::max(current.BestScore, score);
    m_lastClearedNodeIndex = nodeIndex;
    m_recentlyClearedNodeIndex = nodeIndex;

    bool newlyUnlockedNext = false;
    if (nodeIndex + 1 < static_cast<int>(m_progress.size()))
    {
        StoryNodeProgress& next = m_progress[static_cast<size_t>(nodeIndex + 1)];
        if (!next.Unlocked)
        {
            next.Unlocked = true;
            newlyUnlockedNext = true;
            m_recentlyUnlockedNodeIndex = nodeIndex + 1;
        }
        m_selectedNodeIndex = nodeIndex + 1;
    }
    else
    {
        m_selectedNodeIndex = nodeIndex;
    }

    SaveToPrefs();
    PlayerPrefs::Save();
    return newlyUnlockedNext;
}

void StoryCampaignManager::CompleteAllNodes(uint32_t minScore)
{
    EnsureInitialized();
    for (size_t i = 0; i < m_progress.size(); ++i)
    {
        StoryNodeProgress& p = m_progress[i];
        p.Unlocked = true;
        p.Cleared = true;
        p.Stars = 3;
        p.BestScore = std::max(p.BestScore, minScore);
    }

    if (!m_progress.empty())
    {
        m_lastClearedNodeIndex = static_cast<int>(m_progress.size()) - 1;
        m_selectedNodeIndex = m_lastClearedNodeIndex;
    }
    m_recentlyUnlockedNodeIndex = -1;
    m_recentlyClearedNodeIndex = -1;

    SaveToPrefs();
    PlayerPrefs::Save();
}

StoryStarEvaluation StoryCampaignManager::EvaluateStars(int remainingLives, float durabilityRatio) noexcept
{
    StoryStarEvaluation eval{};
    eval.ConditionsMet[0] = true; // Stage completed
    eval.ConditionsMet[1] = (remainingLives >= 2 && durabilityRatio >= 0.35f);
    eval.ConditionsMet[2] = (remainingLives >= 3 && durabilityRatio >= 0.70f);

    if (eval.ConditionsMet[2])
    {
        eval.EarnedStars = 3;
    }
    else if (eval.ConditionsMet[1])
    {
        eval.EarnedStars = 2;
    }
    else
    {
        eval.EarnedStars = 1;
    }
    return eval;
}

int StoryCampaignManager::CalculateStars(int remainingLives, float durabilityRatio) noexcept
{
    return EvaluateStars(remainingLives, durabilityRatio).EarnedStars;
}

StoryNodeStatus StoryCampaignManager::GetNodeStatus(int nodeIndex) const
{
    if (nodeIndex < 0 || nodeIndex >= static_cast<int>(m_progress.size()))
    {
        return StoryNodeStatus::Locked;
    }
    const auto& p = m_progress[static_cast<size_t>(nodeIndex)];
    if (p.Cleared) return StoryNodeStatus::Cleared;
    if (p.Unlocked) return StoryNodeStatus::Available;
    return StoryNodeStatus::Locked;
}

bool StoryCampaignManager::IsNodeUnlocked(int nodeIndex) const
{
    if (nodeIndex < 0 || nodeIndex >= static_cast<int>(m_progress.size()))
    {
        return false;
    }
    return m_progress[static_cast<size_t>(nodeIndex)].Unlocked;
}

bool StoryCampaignManager::IsNodeCleared(int nodeIndex) const
{
    if (nodeIndex < 0 || nodeIndex >= static_cast<int>(m_progress.size()))
    {
        return false;
    }
    return m_progress[static_cast<size_t>(nodeIndex)].Cleared;
}

bool StoryCampaignManager::IsNodePerfect(int nodeIndex) const
{
    if (nodeIndex < 0 || nodeIndex >= static_cast<int>(m_progress.size()))
    {
        return false;
    }
    const auto& p = m_progress[static_cast<size_t>(nodeIndex)];
    return p.Cleared && p.Stars >= 3;
}

int StoryCampaignManager::GetNodeStars(int nodeIndex) const
{
    if (nodeIndex < 0 || nodeIndex >= static_cast<int>(m_progress.size()))
    {
        return 0;
    }
    return m_progress[static_cast<size_t>(nodeIndex)].Stars;
}

uint32_t StoryCampaignManager::GetNodeBestScore(int nodeIndex) const
{
    if (nodeIndex < 0 || nodeIndex >= static_cast<int>(m_progress.size()))
    {
        return 0u;
    }
    return m_progress[static_cast<size_t>(nodeIndex)].BestScore;
}

int StoryCampaignManager::GetNodeCount() const noexcept
{
    return static_cast<int>(m_progress.size());
}

int StoryCampaignManager::GetChapterClearedCount(int chapterIndex) const
{
    const auto& nodes = StoryData::GetCampaignNodes();
    const size_t count = std::min(nodes.size(), m_progress.size());
    int cleared = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (nodes[i].ChapterIndex == chapterIndex && m_progress[i].Cleared)
        {
            ++cleared;
        }
    }
    return cleared;
}

int StoryCampaignManager::GetChapterNodeCount(int chapterIndex) const
{
    const auto& nodes = StoryData::GetCampaignNodes();
    int total = 0;
    for (const auto& n : nodes)
    {
        if (n.ChapterIndex == chapterIndex)
        {
            ++total;
        }
    }
    return total;
}

int StoryCampaignManager::GetChapterStars(int chapterIndex) const
{
    const auto& nodes = StoryData::GetCampaignNodes();
    const size_t count = std::min(nodes.size(), m_progress.size());
    int total = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (nodes[i].ChapterIndex == chapterIndex)
        {
            total += std::clamp(m_progress[i].Stars, 0, 3);
        }
    }
    return total;
}

int StoryCampaignManager::GetChapterMaxStars(int chapterIndex) const
{
    return GetChapterNodeCount(chapterIndex) * 3;
}

bool StoryCampaignManager::IsChapterPerfect(int chapterIndex) const
{
    const int maxStars = GetChapterMaxStars(chapterIndex);
    return maxStars > 0 && GetChapterStars(chapterIndex) >= maxStars;
}

int StoryCampaignManager::GetTotalClearedCount() const
{
    int cleared = 0;
    for (const auto& p : m_progress)
    {
        if (p.Cleared) ++cleared;
    }
    return cleared;
}

int StoryCampaignManager::GetTotalStars() const
{
    int total = 0;
    for (const auto& p : m_progress)
    {
        total += std::clamp(p.Stars, 0, 3);
    }
    return total;
}

int StoryCampaignManager::GetMaxStars() const noexcept
{
    return static_cast<int>(m_progress.size()) * 3;
}

float StoryCampaignManager::GetCampaignCompletionRatio() const noexcept
{
    const int maxStars = GetMaxStars();
    if (maxStars <= 0) return 0.0f;
    return std::clamp(static_cast<float>(GetTotalStars()) / static_cast<float>(maxStars), 0.0f, 1.0f);
}

int StoryCampaignManager::GetHighestUnlockedNodeIndex() const
{
    int highest = 0;
    for (size_t i = 0; i < m_progress.size(); ++i)
    {
        if (m_progress[i].Unlocked)
        {
            highest = static_cast<int>(i);
        }
    }
    return highest;
}

void StoryCampaignManager::SetSelectedNodeIndex(int nodeIndex)
{
    if (m_progress.empty())
    {
        m_selectedNodeIndex = 0;
        return;
    }
    m_selectedNodeIndex = std::clamp(nodeIndex, 0, static_cast<int>(m_progress.size()) - 1);
}

int StoryCampaignManager::ConsumeRecentlyUnlockedNode()
{
    const int idx = m_recentlyUnlockedNodeIndex;
    m_recentlyUnlockedNodeIndex = -1;
    return idx;
}

int StoryCampaignManager::ConsumeRecentlyClearedNode()
{
    const int idx = m_recentlyClearedNodeIndex;
    m_recentlyClearedNodeIndex = -1;
    return idx;
}
