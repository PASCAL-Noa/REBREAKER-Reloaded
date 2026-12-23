#pragma once

#include <string>
#include <vector>
#include <cstdint>

enum class LeaderboardCategory : uint8_t
{
    Campaign = 0,
    Endless  = 1
};

struct LeaderboardEntry
{
    std::string Name;
    uint32_t Score = 0;
    int Level = 1;
    int WaveReached = 0;
    float SurvivalTime = 0.0f;
    int MaxCombo = 0;
};

class LeaderboardManager
{
public:
    static constexpr size_t MAX_ENTRIES = 5;
    static constexpr int SCHEMA_VERSION = 3;

    LeaderboardManager();

    void Load();
    void Save();

    [[nodiscard]] const std::vector<LeaderboardEntry>& GetEntries(LeaderboardCategory category = LeaderboardCategory::Campaign) const;
    [[nodiscard]] const std::vector<LeaderboardEntry>& GetEndlessEntries() const { return m_endlessEntries; }

    [[nodiscard]] bool Qualifies(uint32_t score, LeaderboardCategory category = LeaderboardCategory::Campaign) const;
    [[nodiscard]] bool QualifiesEndless(uint32_t score, int waveReached = 1) const;

    // Campaign / Arcade submissions
    int AddEntry(const std::string& name, uint32_t score, int level);
    int AddOrUpdateEntry(const std::string& oldName, const std::string& newName, uint32_t score, int level);

    // Endless Mode submissions
    int AddEndlessEntry(const std::string& name, uint32_t score, int waveReached, float survivalTime = 0.0f, int maxCombo = 0);
    int AddOrUpdateEndlessEntry(const std::string& oldName, const std::string& newName, uint32_t score, int waveReached, float survivalTime = 0.0f, int maxCombo = 0);

    // Personal best helpers
    [[nodiscard]] int FindPlayerRankIndex(const std::string& playerName, LeaderboardCategory category = LeaderboardCategory::Campaign) const;
    [[nodiscard]] static std::string SanitizeName(const std::string& name);
    [[nodiscard]] static std::string FormatSurvivalTime(float seconds);

    void ResetToDefaults();
    void ResetCategoryToDefaults(LeaderboardCategory category);

private:
    static bool IsBetterCampaignEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept;
    static bool IsBetterEndlessEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept;
    static bool NamesMatchCaseInsensitive(const std::string& a, const std::string& b);

    void PopulateDefaultCampaignEntries();
    void PopulateDefaultEndlessEntries();

    std::vector<LeaderboardEntry> m_entries;
    std::vector<LeaderboardEntry> m_endlessEntries;
};
