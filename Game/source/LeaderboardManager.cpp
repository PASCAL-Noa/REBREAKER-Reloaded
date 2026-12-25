#include "LeaderboardManager.h"
#include "Core/PlayerPrefs.h"
#include "Core/SaveNotifier.h"
#include <algorithm>
#include <cctype>
#include <cstdio>

LeaderboardManager::LeaderboardManager()
{
    Load();
}

std::string LeaderboardManager::SanitizeName(const std::string& name)
{
    std::string cleaned;
    cleaned.reserve(name.size());
    for (char ch : name)
    {
        if (ch == '|' || ch == '\r' || ch == '\n' || ch == '\t') continue;
        if (static_cast<unsigned char>(ch) >= 32)
        {
            cleaned.push_back(ch);
        }
    }

    const size_t first = cleaned.find_first_not_of(' ');
    if (first == std::string::npos)
    {
        cleaned.clear();
    }
    else
    {
        cleaned.erase(0, first);
        const size_t last = cleaned.find_last_not_of(' ');
        if (last != std::string::npos)
        {
            cleaned.erase(last + 1);
        }
    }

    std::string safe = cleaned.empty() ? "PLAYER" : cleaned;
    if (safe.length() > 16)
    {
        safe = safe.substr(0, 16);
    }
    return safe;
}

bool LeaderboardManager::NamesMatchCaseInsensitive(const std::string& a, const std::string& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
    {
        if (std::toupper(static_cast<unsigned char>(a[i])) !=
            std::toupper(static_cast<unsigned char>(b[i])))
        {
            return false;
        }
    }
    return true;
}

bool LeaderboardManager::IsBetterCampaignEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept
{
    if (a.Name != "---" && b.Name == "---") return true;
    if (a.Name == "---" && b.Name != "---") return false;
    if (a.Score != b.Score) return a.Score > b.Score;
    return a.Level > b.Level;
}

bool LeaderboardManager::IsBetterEndlessEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept
{
    if (a.Name != "---" && b.Name == "---") return true;
    if (a.Name == "---" && b.Name != "---") return false;
    if (a.Score != b.Score) return a.Score > b.Score;
    if (a.WaveReached != b.WaveReached) return a.WaveReached > b.WaveReached;
    if (a.SurvivalTime != b.SurvivalTime) return a.SurvivalTime > b.SurvivalTime;
    return a.MaxCombo > b.MaxCombo;
}

bool LeaderboardManager::IsBetterSurvivorEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept
{
    if (a.Name != "---" && b.Name == "---") return true;
    if (a.Name == "---" && b.Name != "---") return false;
    if (a.Score != b.Score) return a.Score > b.Score;
    if (a.Kills != b.Kills) return a.Kills > b.Kills;
    if (a.SurvivalTime != b.SurvivalTime) return a.SurvivalTime > b.SurvivalTime;
    return a.Level > b.Level;
}

bool LeaderboardManager::IsBetterCrashBallEntry(const LeaderboardEntry& a, const LeaderboardEntry& b) noexcept
{
    if (a.Name != "---" && b.Name == "---") return true;
    if (a.Name == "---" && b.Name != "---") return false;
    if (a.Score != b.Score) return a.Score > b.Score;
    if (a.Won != b.Won) return a.Won && !b.Won;
    if (a.Eliminations != b.Eliminations) return a.Eliminations > b.Eliminations;
    if (a.Won)
    {
        return a.SurvivalTime < b.SurvivalTime;
    }
    return a.SurvivalTime > b.SurvivalTime;
}

uint32_t LeaderboardManager::CalculateCrashBallScore(bool won, int eliminations, float matchTime, int remainingHp) noexcept
{
    const int safeElims = std::clamp(eliminations, 0, 3);
    const float safeTime = std::max(0.0f, matchTime);
    const int safeHp = std::max(0, remainingHp);

    uint32_t score = static_cast<uint32_t>(safeElims * 1000);
    score += static_cast<uint32_t>(safeTime * 12.0f);
    if (won)
    {
        score += 3000u;
        score += static_cast<uint32_t>(safeHp * 500);
        const float speedBonusSec = std::max(0.0f, 240.0f - safeTime);
        score += static_cast<uint32_t>(speedBonusSec * 25.0f);
    }
    return score;
}

void LeaderboardManager::PopulateDefaultCampaignEntries()
{
    m_entries.clear();
    m_entries.reserve(MAX_ENTRIES);
    for (size_t i = 0; i < MAX_ENTRIES; ++i)
    {
        m_entries.push_back(LeaderboardEntry{
            .Name = "---",
            .Score = 0,
            .Level = 1,
            .WaveReached = 0,
            .SurvivalTime = 0.0f,
            .MaxCombo = 0
        });
    }
}

void LeaderboardManager::PopulateDefaultEndlessEntries()
{
    m_endlessEntries.clear();
    m_endlessEntries.reserve(MAX_ENTRIES);
    for (size_t i = 0; i < MAX_ENTRIES; ++i)
    {
        m_endlessEntries.push_back(LeaderboardEntry{
            .Name = "---",
            .Score = 0,
            .Level = 0,
            .WaveReached = 0,
            .SurvivalTime = 0.0f,
            .MaxCombo = 0
        });
    }
}

void LeaderboardManager::PopulateDefaultSurvivorEntries()
{
    m_survivorEntries.clear();
    m_survivorEntries.reserve(MAX_ENTRIES);
    for (size_t i = 0; i < MAX_ENTRIES; ++i)
    {
        m_survivorEntries.push_back(LeaderboardEntry{
            .Name = "---",
            .Score = 0,
            .Level = 0,
            .WaveReached = 0,
            .SurvivalTime = 0.0f,
            .MaxCombo = 0,
            .Kills = 0,
            .Eliminations = 0,
            .RemainingHP = 0,
            .Won = false
        });
    }
}

void LeaderboardManager::PopulateDefaultCrashBallEntries()
{
    m_crashBallEntries.clear();
    m_crashBallEntries.reserve(MAX_ENTRIES);
    for (size_t i = 0; i < MAX_ENTRIES; ++i)
    {
        m_crashBallEntries.push_back(LeaderboardEntry{
            .Name = "---",
            .Score = 0,
            .Level = 0,
            .WaveReached = 0,
            .SurvivalTime = 0.0f,
            .MaxCombo = 0,
            .Kills = 0,
            .Eliminations = 0,
            .RemainingHP = 0,
            .Won = false
        });
    }
}

void LeaderboardManager::ResetToDefaults()
{
    PopulateDefaultCampaignEntries();
    PopulateDefaultEndlessEntries();
    PopulateDefaultSurvivorEntries();
    PopulateDefaultCrashBallEntries();
    Save();
}

void LeaderboardManager::ResetCategoryToDefaults(LeaderboardCategory category)
{
    switch (category)
    {
    case LeaderboardCategory::Endless:
        PopulateDefaultEndlessEntries();
        break;
    case LeaderboardCategory::SurvivorBricks:
        PopulateDefaultSurvivorEntries();
        break;
    case LeaderboardCategory::CrashBall:
        PopulateDefaultCrashBallEntries();
        break;
    case LeaderboardCategory::Campaign:
    default:
        PopulateDefaultCampaignEntries();
        break;
    }
    Save();
}

void LeaderboardManager::Load()
{
    m_entries.clear();
    m_endlessEntries.clear();
    m_survivorEntries.clear();
    m_crashBallEntries.clear();

    const int version = PlayerPrefs::GetInt("Leaderboard_Schema_Version", 0);
    if (version < 2)
    {
        ResetToDefaults();
        return;
    }

    // 1. Load Campaign / Arcade board (present in schema v2 and v3+)
    bool hasAnyCampaign = false;
    for (size_t i = 0; i < MAX_ENTRIES; ++i)
    {
        const std::string prefix = "Leaderboard_" + std::to_string(i) + "_";
        const std::string name = PlayerPrefs::GetString(prefix + "Name", "");
        const int score = PlayerPrefs::GetInt(prefix + "Score", -1);
        const int level = PlayerPrefs::GetInt(prefix + "Level", 1);

        if (!name.empty() && score >= 0)
        {
            m_entries.push_back(LeaderboardEntry{
                .Name = name,
                .Score = static_cast<uint32_t>(score),
                .Level = std::max(1, level),
                .WaveReached = 0,
                .SurvivalTime = 0.0f,
                .MaxCombo = 0
            });
            hasAnyCampaign = true;
        }
    }

    if (!hasAnyCampaign || m_entries.empty())
    {
        PopulateDefaultCampaignEntries();
    }
    else
    {
        std::sort(m_entries.begin(), m_entries.end(), IsBetterCampaignEntry);
        while (m_entries.size() < MAX_ENTRIES)
        {
            m_entries.push_back(LeaderboardEntry{"---", 0, 1, 0, 0.0f, 0});
        }
        if (m_entries.size() > MAX_ENTRIES)
        {
            m_entries.resize(MAX_ENTRIES);
        }
    }

    // 2. Load Endless board (present in schema v3+; initialize defaults on v2 -> v3+ upgrade)
    bool needsMigrationSave = false;
    if (version < 3)
    {
        PopulateDefaultEndlessEntries();
        needsMigrationSave = true;
    }
    else
    {
        bool hasAnyEndless = false;
        for (size_t i = 0; i < MAX_ENTRIES; ++i)
        {
            const std::string prefix = "Leaderboard_Endless_" + std::to_string(i) + "_";
            const std::string name = PlayerPrefs::GetString(prefix + "Name", "");
            const int score = PlayerPrefs::GetInt(prefix + "Score", -1);
            const int wave = PlayerPrefs::GetInt(prefix + "Wave", 0);
            const float survivalTime = std::max(0.0f, PlayerPrefs::GetFloat(prefix + "SurvivalTime", 0.0f));
            const int maxCombo = std::max(0, PlayerPrefs::GetInt(prefix + "MaxCombo", 0));

            if (!name.empty() && score >= 0)
            {
                const int safeWave = (name == "---") ? 0 : std::max(1, wave);
                m_endlessEntries.push_back(LeaderboardEntry{
                    .Name = name,
                    .Score = static_cast<uint32_t>(score),
                    .Level = safeWave,
                    .WaveReached = safeWave,
                    .SurvivalTime = (name == "---") ? 0.0f : survivalTime,
                    .MaxCombo = (name == "---") ? 0 : maxCombo
                });
                hasAnyEndless = true;
            }
        }

        if (!hasAnyEndless || m_endlessEntries.empty())
        {
            PopulateDefaultEndlessEntries();
        }
        else
        {
            std::sort(m_endlessEntries.begin(), m_endlessEntries.end(), IsBetterEndlessEntry);
            while (m_endlessEntries.size() < MAX_ENTRIES)
            {
                m_endlessEntries.push_back(LeaderboardEntry{"---", 0, 0, 0, 0.0f, 0});
            }
            if (m_endlessEntries.size() > MAX_ENTRIES)
            {
                m_endlessEntries.resize(MAX_ENTRIES);
            }
        }
    }

    // 3. Load Mini-Game boards (present in schema v4+; initialize defaults on v2/v3 -> v4 upgrade)
    if (version < SCHEMA_VERSION)
    {
        PopulateDefaultSurvivorEntries();
        PopulateDefaultCrashBallEntries();
        needsMigrationSave = true;
    }
    else
    {
        // 3a. SURVIVOR BRICKS.io board
        bool hasAnySurvivor = false;
        for (size_t i = 0; i < MAX_ENTRIES; ++i)
        {
            const std::string prefix = "Leaderboard_Survivor_" + std::to_string(i) + "_";
            const std::string name = PlayerPrefs::GetString(prefix + "Name", "");
            const int score = PlayerPrefs::GetInt(prefix + "Score", -1);
            const int level = PlayerPrefs::GetInt(prefix + "Level", 0);
            const int kills = std::max(0, PlayerPrefs::GetInt(prefix + "Kills", 0));
            const float survivalTime = std::max(0.0f, PlayerPrefs::GetFloat(prefix + "SurvivalTime", 0.0f));

            if (!name.empty() && score >= 0)
            {
                const bool isEmpty = (name == "---");
                m_survivorEntries.push_back(LeaderboardEntry{
                    .Name = name,
                    .Score = static_cast<uint32_t>(score),
                    .Level = isEmpty ? 0 : std::max(1, level),
                    .WaveReached = 0,
                    .SurvivalTime = isEmpty ? 0.0f : survivalTime,
                    .MaxCombo = 0,
                    .Kills = isEmpty ? 0 : kills,
                    .Eliminations = 0,
                    .RemainingHP = 0,
                    .Won = false
                });
                hasAnySurvivor = true;
            }
        }
        if (!hasAnySurvivor || m_survivorEntries.empty())
        {
            PopulateDefaultSurvivorEntries();
        }
        else
        {
            std::sort(m_survivorEntries.begin(), m_survivorEntries.end(), IsBetterSurvivorEntry);
            while (m_survivorEntries.size() < MAX_ENTRIES)
            {
                m_survivorEntries.push_back(LeaderboardEntry{"---", 0, 0, 0, 0.0f, 0});
            }
            if (m_survivorEntries.size() > MAX_ENTRIES)
            {
                m_survivorEntries.resize(MAX_ENTRIES);
            }
        }

        // 3b. MULTI PLAYER ? (Crash Ball) board
        bool hasAnyCrashBall = false;
        for (size_t i = 0; i < MAX_ENTRIES; ++i)
        {
            const std::string prefix = "Leaderboard_CrashBall_" + std::to_string(i) + "_";
            const std::string name = PlayerPrefs::GetString(prefix + "Name", "");
            const int score = PlayerPrefs::GetInt(prefix + "Score", -1);
            const bool won = PlayerPrefs::GetBool(prefix + "Won", false);
            const int elims = std::clamp(PlayerPrefs::GetInt(prefix + "Eliminations", 0), 0, 3);
            const float matchTime = std::max(0.0f, PlayerPrefs::GetFloat(prefix + "SurvivalTime", 0.0f));
            const int remHp = std::max(0, PlayerPrefs::GetInt(prefix + "RemainingHP", 0));

            if (!name.empty() && score >= 0)
            {
                const bool isEmpty = (name == "---");
                m_crashBallEntries.push_back(LeaderboardEntry{
                    .Name = name,
                    .Score = static_cast<uint32_t>(score),
                    .Level = 0,
                    .WaveReached = 0,
                    .SurvivalTime = isEmpty ? 0.0f : matchTime,
                    .MaxCombo = 0,
                    .Kills = 0,
                    .Eliminations = isEmpty ? 0 : elims,
                    .RemainingHP = isEmpty ? 0 : remHp,
                    .Won = isEmpty ? false : won
                });
                hasAnyCrashBall = true;
            }
        }
        if (!hasAnyCrashBall || m_crashBallEntries.empty())
        {
            PopulateDefaultCrashBallEntries();
        }
        else
        {
            std::sort(m_crashBallEntries.begin(), m_crashBallEntries.end(), IsBetterCrashBallEntry);
            while (m_crashBallEntries.size() < MAX_ENTRIES)
            {
                m_crashBallEntries.push_back(LeaderboardEntry{"---", 0, 0, 0, 0.0f, 0});
            }
            if (m_crashBallEntries.size() > MAX_ENTRIES)
            {
                m_crashBallEntries.resize(MAX_ENTRIES);
            }
        }
    }

    if (needsMigrationSave)
    {
        Save();
    }
}

void LeaderboardManager::Save()
{
    PlayerPrefs::SetInt("Leaderboard_Schema_Version", SCHEMA_VERSION);

    for (size_t i = 0; i < MAX_ENTRIES; ++i)
    {
        const std::string prefix = "Leaderboard_" + std::to_string(i) + "_";
        if (i < m_entries.size())
        {
            PlayerPrefs::SetString(prefix + "Name", m_entries[i].Name);
            PlayerPrefs::SetInt(prefix + "Score", static_cast<int>(m_entries[i].Score));
            PlayerPrefs::SetInt(prefix + "Level", m_entries[i].Level);
        }
        else
        {
            PlayerPrefs::SetString(prefix + "Name", "---");
            PlayerPrefs::SetInt(prefix + "Score", 0);
            PlayerPrefs::SetInt(prefix + "Level", 1);
        }
    }

    for (size_t i = 0; i < MAX_ENTRIES; ++i)
    {
        const std::string prefix = "Leaderboard_Endless_" + std::to_string(i) + "_";
        if (i < m_endlessEntries.size())
        {
            PlayerPrefs::SetString(prefix + "Name", m_endlessEntries[i].Name);
            PlayerPrefs::SetInt(prefix + "Score", static_cast<int>(m_endlessEntries[i].Score));
            PlayerPrefs::SetInt(prefix + "Wave", m_endlessEntries[i].WaveReached);
            PlayerPrefs::SetFloat(prefix + "SurvivalTime", m_endlessEntries[i].SurvivalTime);
            PlayerPrefs::SetInt(prefix + "MaxCombo", m_endlessEntries[i].MaxCombo);
        }
        else
        {
            PlayerPrefs::SetString(prefix + "Name", "---");
            PlayerPrefs::SetInt(prefix + "Score", 0);
            PlayerPrefs::SetInt(prefix + "Wave", 0);
            PlayerPrefs::SetFloat(prefix + "SurvivalTime", 0.0f);
            PlayerPrefs::SetInt(prefix + "MaxCombo", 0);
        }
    }

    for (size_t i = 0; i < MAX_ENTRIES; ++i)
    {
        const std::string prefix = "Leaderboard_Survivor_" + std::to_string(i) + "_";
        if (i < m_survivorEntries.size())
        {
            PlayerPrefs::SetString(prefix + "Name", m_survivorEntries[i].Name);
            PlayerPrefs::SetInt(prefix + "Score", static_cast<int>(m_survivorEntries[i].Score));
            PlayerPrefs::SetInt(prefix + "Level", m_survivorEntries[i].Level);
            PlayerPrefs::SetInt(prefix + "Kills", m_survivorEntries[i].Kills);
            PlayerPrefs::SetFloat(prefix + "SurvivalTime", m_survivorEntries[i].SurvivalTime);
        }
        else
        {
            PlayerPrefs::SetString(prefix + "Name", "---");
            PlayerPrefs::SetInt(prefix + "Score", 0);
            PlayerPrefs::SetInt(prefix + "Level", 0);
            PlayerPrefs::SetInt(prefix + "Kills", 0);
            PlayerPrefs::SetFloat(prefix + "SurvivalTime", 0.0f);
        }
    }

    for (size_t i = 0; i < MAX_ENTRIES; ++i)
    {
        const std::string prefix = "Leaderboard_CrashBall_" + std::to_string(i) + "_";
        if (i < m_crashBallEntries.size())
        {
            PlayerPrefs::SetString(prefix + "Name", m_crashBallEntries[i].Name);
            PlayerPrefs::SetInt(prefix + "Score", static_cast<int>(m_crashBallEntries[i].Score));
            PlayerPrefs::SetBool(prefix + "Won", m_crashBallEntries[i].Won);
            PlayerPrefs::SetInt(prefix + "Eliminations", m_crashBallEntries[i].Eliminations);
            PlayerPrefs::SetFloat(prefix + "SurvivalTime", m_crashBallEntries[i].SurvivalTime);
            PlayerPrefs::SetInt(prefix + "RemainingHP", m_crashBallEntries[i].RemainingHP);
        }
        else
        {
            PlayerPrefs::SetString(prefix + "Name", "---");
            PlayerPrefs::SetInt(prefix + "Score", 0);
            PlayerPrefs::SetBool(prefix + "Won", false);
            PlayerPrefs::SetInt(prefix + "Eliminations", 0);
            PlayerPrefs::SetFloat(prefix + "SurvivalTime", 0.0f);
            PlayerPrefs::SetInt(prefix + "RemainingHP", 0);
        }
    }

    PlayerPrefs::Save();
    SaveNotifier::Notify(SaveSource::Leaderboard);
}

const std::vector<LeaderboardEntry>& LeaderboardManager::GetEntries(LeaderboardCategory category) const
{
    switch (category)
    {
    case LeaderboardCategory::Endless:        return m_endlessEntries;
    case LeaderboardCategory::SurvivorBricks: return m_survivorEntries;
    case LeaderboardCategory::CrashBall:      return m_crashBallEntries;
    case LeaderboardCategory::Campaign:
    default:                                  return m_entries;
    }
}

bool LeaderboardManager::Qualifies(uint32_t score, LeaderboardCategory category) const
{
    if (category == LeaderboardCategory::Endless)
    {
        return QualifiesEndless(score, 1);
    }
    if (category == LeaderboardCategory::SurvivorBricks)
    {
        return QualifiesSurvivor(score, 0);
    }
    if (category == LeaderboardCategory::CrashBall)
    {
        return QualifiesCrashBall(score, false, 0);
    }

    if (m_entries.size() < MAX_ENTRIES) return true;
    for (const auto& entry : m_entries)
    {
        if (entry.Name == "---") return true;
    }
    return score > m_entries.back().Score;
}

bool LeaderboardManager::QualifiesEndless(uint32_t score, int waveReached) const
{
    const int safeWave = std::max(1, waveReached);
    if (m_endlessEntries.size() < MAX_ENTRIES) return true;
    for (const auto& entry : m_endlessEntries)
    {
        if (entry.Name == "---") return true;
    }
    const auto& lowest = m_endlessEntries.back();
    if (score != lowest.Score) return score > lowest.Score;
    return safeWave > lowest.WaveReached;
}

bool LeaderboardManager::QualifiesSurvivor(uint32_t score, int kills) const
{
    const int safeKills = std::max(0, kills);
    if (m_survivorEntries.size() < MAX_ENTRIES) return true;
    for (const auto& entry : m_survivorEntries)
    {
        if (entry.Name == "---") return true;
    }
    const auto& lowest = m_survivorEntries.back();
    if (score != lowest.Score) return score > lowest.Score;
    return safeKills > lowest.Kills;
}

bool LeaderboardManager::QualifiesCrashBall(uint32_t score, bool won, int eliminations) const
{
    const int safeElims = std::clamp(eliminations, 0, 3);
    if (m_crashBallEntries.size() < MAX_ENTRIES) return true;
    for (const auto& entry : m_crashBallEntries)
    {
        if (entry.Name == "---") return true;
    }
    const auto& lowest = m_crashBallEntries.back();
    if (score != lowest.Score) return score > lowest.Score;
    if (won != lowest.Won) return won && !lowest.Won;
    return safeElims > lowest.Eliminations;
}

int LeaderboardManager::AddOrUpdateEntry(const std::string& oldName, const std::string& newName, uint32_t score, int level)
{
    const std::string safeNew = SanitizeName(newName);
    const int safeLevel = std::max(1, level);
    const LeaderboardEntry candidate{
        .Name = safeNew,
        .Score = score,
        .Level = safeLevel,
        .WaveReached = 0,
        .SurvivalTime = 0.0f,
        .MaxCombo = 0
    };

    bool updated = false;

    // 1. If renaming an existing entry from oldName -> safeNew
    if (!oldName.empty() && oldName != safeNew)
    {
        for (auto& entry : m_entries)
        {
            if (entry.Name == oldName)
            {
                entry.Name = safeNew;
                if (!IsBetterCampaignEntry(entry, candidate))
                {
                    entry.Score = score;
                    entry.Level = safeLevel;
                }
                updated = true;
                break;
            }
        }
    }

    // 2. If same name already exists in leaderboard, keep personal best (upgrade if >= existing)
    if (!updated)
    {
        for (auto& entry : m_entries)
        {
            if (entry.Name == safeNew)
            {
                if (!IsBetterCampaignEntry(entry, candidate))
                {
                    entry.Score = score;
                    entry.Level = safeLevel;
                }
                updated = true;
                break;
            }
        }
    }

    // 3. Replace an empty/placeholder slot if available
    if (!updated)
    {
        for (auto& entry : m_entries)
        {
            if (entry.Name == "---")
            {
                entry = candidate;
                updated = true;
                break;
            }
        }
    }

    // 4. Otherwise add and let sorting decide
    if (!updated)
    {
        m_entries.push_back(candidate);
    }

    // Sort: real names first, higher score first, higher level first
    std::sort(m_entries.begin(), m_entries.end(), IsBetterCampaignEntry);

    // Deduplicate same name if a rename collided with an existing record (keep highest ranked)
    for (size_t i = 0; i < m_entries.size(); ++i)
    {
        if (m_entries[i].Name == "---") continue;
        for (size_t j = i + 1; j < m_entries.size(); )
        {
            if (m_entries[j].Name == m_entries[i].Name)
            {
                m_entries.erase(m_entries.begin() + static_cast<ptrdiff_t>(j));
            }
            else
            {
                ++j;
            }
        }
    }

    while (m_entries.size() < MAX_ENTRIES)
    {
        m_entries.push_back(LeaderboardEntry{"---", 0, 1, 0, 0.0f, 0});
    }
    if (m_entries.size() > MAX_ENTRIES)
    {
        m_entries.resize(MAX_ENTRIES);
    }

    int rank = -1;
    for (size_t i = 0; i < m_entries.size(); ++i)
    {
        if (m_entries[i].Name == safeNew)
        {
            rank = static_cast<int>(i + 1);
            break;
        }
    }

    Save();
    return rank;
}

int LeaderboardManager::AddEntry(const std::string& name, uint32_t score, int level)
{
    return AddOrUpdateEntry("", name, score, level);
}

int LeaderboardManager::AddOrUpdateEndlessEntry(const std::string& oldName,
                                                const std::string& newName,
                                                uint32_t score,
                                                int waveReached,
                                                float survivalTime,
                                                int maxCombo)
{
    const std::string safeNew = SanitizeName(newName);
    const int safeWave = std::max(1, waveReached);
    const float safeTime = std::max(0.0f, survivalTime);
    const int safeCombo = std::max(0, maxCombo);

    const LeaderboardEntry candidate{
        .Name = safeNew,
        .Score = score,
        .Level = safeWave,
        .WaveReached = safeWave,
        .SurvivalTime = safeTime,
        .MaxCombo = safeCombo
    };

    bool updated = false;

    // 1. If renaming an existing entry from oldName -> safeNew
    if (!oldName.empty() && oldName != safeNew)
    {
        for (auto& entry : m_endlessEntries)
        {
            if (entry.Name == oldName)
            {
                entry.Name = safeNew;
                if (!IsBetterEndlessEntry(entry, candidate))
                {
                    entry.Score = score;
                    entry.Level = safeWave;
                    entry.WaveReached = safeWave;
                    entry.SurvivalTime = safeTime;
                    entry.MaxCombo = safeCombo;
                }
                updated = true;
                break;
            }
        }
    }

    // 2. If same name already exists in endless board, preserve personal best
    if (!updated)
    {
        for (auto& entry : m_endlessEntries)
        {
            if (entry.Name == safeNew)
            {
                if (!IsBetterEndlessEntry(entry, candidate))
                {
                    entry = candidate;
                }
                updated = true;
                break;
            }
        }
    }

    // 3. Replace an empty placeholder slot if available
    if (!updated)
    {
        for (auto& entry : m_endlessEntries)
        {
            if (entry.Name == "---")
            {
                entry = candidate;
                updated = true;
                break;
            }
        }
    }

    // 4. Otherwise append and let comparator decide Top 5
    if (!updated)
    {
        m_endlessEntries.push_back(candidate);
    }

    // Sort: real names first, Score desc, WaveReached desc, SurvivalTime desc, MaxCombo desc
    std::sort(m_endlessEntries.begin(), m_endlessEntries.end(), IsBetterEndlessEntry);

    // Deduplicate same name if a rename collided with an existing record (keep highest ranked)
    for (size_t i = 0; i < m_endlessEntries.size(); ++i)
    {
        if (m_endlessEntries[i].Name == "---") continue;
        for (size_t j = i + 1; j < m_endlessEntries.size(); )
        {
            if (m_endlessEntries[j].Name == m_endlessEntries[i].Name)
            {
                m_endlessEntries.erase(m_endlessEntries.begin() + static_cast<ptrdiff_t>(j));
            }
            else
            {
                ++j;
            }
        }
    }

    while (m_endlessEntries.size() < MAX_ENTRIES)
    {
        m_endlessEntries.push_back(LeaderboardEntry{"---", 0, 0, 0, 0.0f, 0});
    }
    if (m_endlessEntries.size() > MAX_ENTRIES)
    {
        m_endlessEntries.resize(MAX_ENTRIES);
    }

    int rank = -1;
    for (size_t i = 0; i < m_endlessEntries.size(); ++i)
    {
        if (m_endlessEntries[i].Name == safeNew)
        {
            rank = static_cast<int>(i + 1);
            break;
        }
    }

    Save();
    return rank;
}

int LeaderboardManager::AddEndlessEntry(const std::string& name,
                                        uint32_t score,
                                        int waveReached,
                                        float survivalTime,
                                        int maxCombo)
{
    return AddOrUpdateEndlessEntry("", name, score, waveReached, survivalTime, maxCombo);
}

int LeaderboardManager::AddOrUpdateSurvivorEntry(const std::string& oldName,
                                                 const std::string& newName,
                                                 uint32_t score,
                                                 int levelReached,
                                                 int kills,
                                                 float survivalTime)
{
    const std::string safeNew = SanitizeName(newName);
    const int safeLevel = std::max(1, levelReached);
    const int safeKills = std::max(0, kills);
    const float safeTime = std::max(0.0f, survivalTime);

    const LeaderboardEntry candidate{
        .Name = safeNew,
        .Score = score,
        .Level = safeLevel,
        .WaveReached = 0,
        .SurvivalTime = safeTime,
        .MaxCombo = 0,
        .Kills = safeKills,
        .Eliminations = 0,
        .RemainingHP = 0,
        .Won = false
    };

    bool updated = false;

    if (!oldName.empty() && oldName != safeNew)
    {
        for (auto& entry : m_survivorEntries)
        {
            if (entry.Name == oldName)
            {
                entry.Name = safeNew;
                if (!IsBetterSurvivorEntry(entry, candidate))
                {
                    entry = candidate;
                }
                updated = true;
                break;
            }
        }
    }

    if (!updated)
    {
        for (auto& entry : m_survivorEntries)
        {
            if (entry.Name == safeNew)
            {
                if (!IsBetterSurvivorEntry(entry, candidate))
                {
                    entry = candidate;
                }
                updated = true;
                break;
            }
        }
    }

    if (!updated)
    {
        for (auto& entry : m_survivorEntries)
        {
            if (entry.Name == "---")
            {
                entry = candidate;
                updated = true;
                break;
            }
        }
    }

    if (!updated)
    {
        m_survivorEntries.push_back(candidate);
    }

    std::sort(m_survivorEntries.begin(), m_survivorEntries.end(), IsBetterSurvivorEntry);

    for (size_t i = 0; i < m_survivorEntries.size(); ++i)
    {
        if (m_survivorEntries[i].Name == "---") continue;
        for (size_t j = i + 1; j < m_survivorEntries.size(); )
        {
            if (m_survivorEntries[j].Name == m_survivorEntries[i].Name)
            {
                m_survivorEntries.erase(m_survivorEntries.begin() + static_cast<ptrdiff_t>(j));
            }
            else
            {
                ++j;
            }
        }
    }

    while (m_survivorEntries.size() < MAX_ENTRIES)
    {
        m_survivorEntries.push_back(LeaderboardEntry{"---", 0, 0, 0, 0.0f, 0});
    }
    if (m_survivorEntries.size() > MAX_ENTRIES)
    {
        m_survivorEntries.resize(MAX_ENTRIES);
    }

    int rank = -1;
    for (size_t i = 0; i < m_survivorEntries.size(); ++i)
    {
        if (m_survivorEntries[i].Name == safeNew)
        {
            rank = static_cast<int>(i + 1);
            break;
        }
    }

    Save();
    return rank;
}

int LeaderboardManager::AddSurvivorEntry(const std::string& name,
                                         uint32_t score,
                                         int levelReached,
                                         int kills,
                                         float survivalTime)
{
    return AddOrUpdateSurvivorEntry("", name, score, levelReached, kills, survivalTime);
}

int LeaderboardManager::AddOrUpdateCrashBallEntry(const std::string& oldName,
                                                  const std::string& newName,
                                                  uint32_t score,
                                                  bool won,
                                                  int eliminations,
                                                  float matchTime,
                                                  int remainingHp)
{
    const std::string safeNew = SanitizeName(newName);
    const int safeElims = std::clamp(eliminations, 0, 3);
    const float safeTime = std::max(0.0f, matchTime);
    const int safeHp = std::max(0, remainingHp);

    const LeaderboardEntry candidate{
        .Name = safeNew,
        .Score = score,
        .Level = 0,
        .WaveReached = 0,
        .SurvivalTime = safeTime,
        .MaxCombo = 0,
        .Kills = 0,
        .Eliminations = safeElims,
        .RemainingHP = safeHp,
        .Won = won
    };

    bool updated = false;

    if (!oldName.empty() && oldName != safeNew)
    {
        for (auto& entry : m_crashBallEntries)
        {
            if (entry.Name == oldName)
            {
                entry.Name = safeNew;
                if (!IsBetterCrashBallEntry(entry, candidate))
                {
                    entry = candidate;
                }
                updated = true;
                break;
            }
        }
    }

    if (!updated)
    {
        for (auto& entry : m_crashBallEntries)
        {
            if (entry.Name == safeNew)
            {
                if (!IsBetterCrashBallEntry(entry, candidate))
                {
                    entry = candidate;
                }
                updated = true;
                break;
            }
        }
    }

    if (!updated)
    {
        for (auto& entry : m_crashBallEntries)
        {
            if (entry.Name == "---")
            {
                entry = candidate;
                updated = true;
                break;
            }
        }
    }

    if (!updated)
    {
        m_crashBallEntries.push_back(candidate);
    }

    std::sort(m_crashBallEntries.begin(), m_crashBallEntries.end(), IsBetterCrashBallEntry);

    for (size_t i = 0; i < m_crashBallEntries.size(); ++i)
    {
        if (m_crashBallEntries[i].Name == "---") continue;
        for (size_t j = i + 1; j < m_crashBallEntries.size(); )
        {
            if (m_crashBallEntries[j].Name == m_crashBallEntries[i].Name)
            {
                m_crashBallEntries.erase(m_crashBallEntries.begin() + static_cast<ptrdiff_t>(j));
            }
            else
            {
                ++j;
            }
        }
    }

    while (m_crashBallEntries.size() < MAX_ENTRIES)
    {
        m_crashBallEntries.push_back(LeaderboardEntry{"---", 0, 0, 0, 0.0f, 0});
    }
    if (m_crashBallEntries.size() > MAX_ENTRIES)
    {
        m_crashBallEntries.resize(MAX_ENTRIES);
    }

    int rank = -1;
    for (size_t i = 0; i < m_crashBallEntries.size(); ++i)
    {
        if (m_crashBallEntries[i].Name == safeNew)
        {
            rank = static_cast<int>(i + 1);
            break;
        }
    }

    Save();
    return rank;
}

int LeaderboardManager::AddCrashBallEntry(const std::string& name,
                                          uint32_t score,
                                          bool won,
                                          int eliminations,
                                          float matchTime,
                                          int remainingHp)
{
    return AddOrUpdateCrashBallEntry("", name, score, won, eliminations, matchTime, remainingHp);
}

int LeaderboardManager::FindPlayerRankIndex(const std::string& playerName, LeaderboardCategory category) const
{
    if (playerName.empty() || playerName == "---")
    {
        return -1;
    }

    const std::string safeName = SanitizeName(playerName);
    const auto& board = GetEntries(category);
    for (size_t i = 0; i < board.size(); ++i)
    {
        if (board[i].Name != "---" && NamesMatchCaseInsensitive(board[i].Name, safeName))
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::string LeaderboardManager::FormatSurvivalTime(float seconds)
{
    const int totalSeconds = std::max(0, static_cast<int>(seconds));
    const int minutes = totalSeconds / 60;
    const int secs = totalSeconds % 60;
    char buffer[24];
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d", minutes, secs);
    return std::string(buffer);
}
