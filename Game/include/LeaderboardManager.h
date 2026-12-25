#pragma once

#include <string>
#include <vector>
#include <cstdint>

enum class LeaderboardCategory : uint8_t
{
    Campaign       = 0,
    Endless        = 1,
    SurvivorBricks = 2,
    CrashBall      = 3
};

struct LeaderboardEntry
{
    std::string Name;
    uint32_t Score = 0;
    int Level = 1;
    int WaveReached = 0;
    float SurvivalTime = 0.0f;
    int MaxCombo = 0;
    int Kills = 0;
    int Eliminations = 0;
    int RemainingHP = 0;
    bool Won = false;
};

class LeaderboardManager
{
public:
    static constexpr size_t MAX_ENTRIES = 5;
    static constexpr int SCHEMA_VERSION = 4;

    LeaderboardManager();

    void Load();
    void Save();

    [[nodiscard]] const std::vector<LeaderboardEntry>& GetEntries(LeaderboardCategory category = LeaderboardCategory::Campaign) const;
    [[nodiscard]] const std::vector<LeaderboardEntry>& GetEndlessEntries() const { return m_endlessEntries; }
    [[nodiscard]] const std::vector<LeaderboardEntry>& GetSurvivorEntries() const { return m_survivorEntries; }
    [[nodiscard]] const std::vector<LeaderboardEntry>& GetCrashBallEntries() const { return m_crashBallEntries; }

    [[nodiscard]] bool Qualifies(uint32_t score, LeaderboardCategory category = LeaderboardCategory::Campaign) const;
    [[nodiscard]] bool QualifiesEndless(uint32_t score, int waveReached = 1) const;
    [[nodiscard]] bool QualifiesSurvivor(uint32_t score, int kills = 0) const;
    [[nodiscard]] bool QualifiesCrashBall(uint32_t score, bool won = false, int eliminations = 0) const;

    // Campaign / Arcade submissions
    int AddEntry(const std::string& name, uint32_t score, int level);
    int AddOrUpdateEntry(const std::string& oldName, const std::string& newName, uint32_t score, int level);

    // Endless Mode submissions
    int AddEndlessEntry(const std::string& name, uint32_t score, int waveReached, float survivalTime = 0.0f, int maxCombo = 0);
    int AddOrUpdateEndlessEntry(const std::string& oldName, const std::string& newName, uint32_t score, int waveReached, float survivalTime = 0.0f, int maxCombo = 0);

    // Mini-Game 1: SURVIVOR BRICKS.io submissions
    int AddSurvivorEntry(const std::string& name, uint32_t score, int levelReached, int kills, float survivalTime);
    int AddOrUpdateSurvivorEntry(const std::string& oldName, const std::string& newName, uint32_t score, int levelReached, int kills, float survivalTime);

    // Mini-Game 2: MULTI PLAYER ? (Crash Ball) submissions
    int AddCrashBallEntry(const std::string& name, uint32_t score, bool won, int eliminations, float matchTime, int remainingHp = 0);
    int AddOrUpdateCrashBallEntry(const std::string& oldName, const std::string& newName, uint32_t score, bool won, int eliminations, float matchTime, int remainingHp = 0);
    [[nodiscard]] static uint32_t CalculateCrashBallScore(bool won, int eliminations, float matchTime, int remainingHp) noexcept;

    // Personal best helpers
    [[nodiscard]] int FindPlayerRankIndex(const std::string& playerName, LeaderboardCategory category = LeaderboardCategory::Campaign) const;
    [[nodiscard]] static std::string SanitizeName(const std::string& name);
    [[nodiscard]] static std::string FormatSurvivalTime(float seconds);

    void ResetToDefaults();
    void ResetCategoryToDefaults(LeaderboardCategory category);

private:
    static bool IsBetterCampaignEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept;
    static bool IsBetterEndlessEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept;
    static bool IsBetterSurvivorEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept;
    static bool IsBetterCrashBallEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept;
    static bool NamesMatchCaseInsensitive(const std::string& a, const std::string& b);

    void PopulateDefaultCampaignEntries();
    void PopulateDefaultEndlessEntries();
    void PopulateDefaultSurvivorEntries();
    void PopulateDefaultCrashBallEntries();

    std::vector<LeaderboardEntry> m_entries;
    std::vector<LeaderboardEntry> m_endlessEntries;
    std::vector<LeaderboardEntry> m_survivorEntries;
    std::vector<LeaderboardEntry> m_crashBallEntries;
};
