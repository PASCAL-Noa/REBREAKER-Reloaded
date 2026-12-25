#include <doctest/doctest.h>

#include "Core/PlayerPrefs.h"
#include "LeaderboardManager.h"
#include "ScoreManager.h"

#include <filesystem>
#include <string>

namespace
{
    struct ScopedLeaderboardPrefsGuard
    {
        std::string PrevPath;
        std::string TempPath;

        explicit ScopedLeaderboardPrefsGuard(const std::string& filename)
            : PrevPath(PlayerPrefs::GetFilePath()),
              TempPath((std::filesystem::temp_directory_path() / filename).string())
        {
            std::error_code ec;
            std::filesystem::remove(TempPath, ec);
            PlayerPrefs::SetCustomFilePath(TempPath);
            PlayerPrefs::DeleteAll();
            PlayerPrefs::Save();
        }

        ~ScopedLeaderboardPrefsGuard()
        {
            std::error_code ec;
            std::filesystem::remove(TempPath, ec);
            PlayerPrefs::SetCustomFilePath(PrevPath);
            PlayerPrefs::Load();
        }
    };
}

TEST_SUITE("Endless Mode Leaderboard")
{
    TEST_CASE("Endless leaderboard persists separate rankings with wave, survival time, and max combo")
    {
        ScopedLeaderboardPrefsGuard guard("rebreaker_test_endless_lb_serialize.cfg");

        {
            LeaderboardManager lb;
            lb.ResetToDefaults();

            // Submit distinct Campaign and Endless entries
            CHECK(lb.AddEntry("CAMPAIGN_ACE", 42000, 5) == 1);
            CHECK(lb.AddEndlessEntry("SURVIVOR_A", 31500, 12, 275.5f, 24) == 1);
            CHECK(lb.AddEndlessEntry("SURVIVOR_B", 18400, 7, 142.0f, 15) == 2);

            CHECK(lb.GetEntries(LeaderboardCategory::Campaign).size() == LeaderboardManager::MAX_ENTRIES);
            CHECK(lb.GetEntries(LeaderboardCategory::Endless).size() == LeaderboardManager::MAX_ENTRIES);

            // Categories must remain completely isolated
            CHECK(lb.GetEntries(LeaderboardCategory::Campaign)[0].Name == "CAMPAIGN_ACE");
            CHECK(lb.GetEntries(LeaderboardCategory::Campaign)[0].Score == 42000u);
            CHECK(lb.GetEntries(LeaderboardCategory::Campaign)[0].Level == 5);
            CHECK(lb.GetEntries(LeaderboardCategory::Campaign)[1].Name == "---");

            CHECK(lb.GetEndlessEntries()[0].Name == "SURVIVOR_A");
            CHECK(lb.GetEndlessEntries()[0].Score == 31500u);
            CHECK(lb.GetEndlessEntries()[0].WaveReached == 12);
            CHECK(lb.GetEndlessEntries()[0].SurvivalTime == doctest::Approx(275.5f));
            CHECK(lb.GetEndlessEntries()[0].MaxCombo == 24);
        }

        // Mutate in-memory state (without saving) and force a cold reload from disk
        PlayerPrefs::SetString("Leaderboard_0_Name", "MEMORY_STALE");
        PlayerPrefs::SetString("Leaderboard_Endless_0_Name", "MEMORY_STALE");
        PlayerPrefs::Load();

        LeaderboardManager reloaded;
        reloaded.Load();

        const auto& campaign = reloaded.GetEntries(LeaderboardCategory::Campaign);
        const auto& endless = reloaded.GetEntries(LeaderboardCategory::Endless);

        REQUIRE(campaign.size() == LeaderboardManager::MAX_ENTRIES);
        REQUIRE(endless.size() == LeaderboardManager::MAX_ENTRIES);

        CHECK(campaign[0].Name == "CAMPAIGN_ACE");
        CHECK(campaign[0].Score == 42000u);
        CHECK(campaign[0].Level == 5);

        CHECK(endless[0].Name == "SURVIVOR_A");
        CHECK(endless[0].Score == 31500u);
        CHECK(endless[0].WaveReached == 12);
        CHECK(endless[0].SurvivalTime == doctest::Approx(275.5f));
        CHECK(endless[0].MaxCombo == 24);

        CHECK(endless[1].Name == "SURVIVOR_B");
        CHECK(endless[1].Score == 18400u);
        CHECK(endless[1].WaveReached == 7);
        CHECK(endless[1].SurvivalTime == doctest::Approx(142.0f));
        CHECK(endless[1].MaxCombo == 15);
        CHECK(endless[2].Name == "---");
    }

    TEST_CASE("Endless leaderboard sorts by score descending with wave, survival time, and combo tie-breakers")
    {
        ScopedLeaderboardPrefsGuard guard("rebreaker_test_endless_lb_sort.cfg");

        LeaderboardManager lb;
        lb.ResetToDefaults();

        // Same score (20000), different waves -> higher wave wins
        lb.AddEndlessEntry("WAVE_5", 20000, 5, 180.0f, 10);
        lb.AddEndlessEntry("WAVE_9", 20000, 9, 120.0f, 8);
        // Higher score always ranks #1 even with lower wave
        lb.AddEndlessEntry("TOP_SCORER", 35000, 6, 150.0f, 12);
        // Same score (20000) and same wave (9), longer survival time wins
        lb.AddEndlessEntry("WAVE_9_LONG", 20000, 9, 260.0f, 6);
        // Lower score fills slot #5
        lb.AddEndlessEntry("FIFTH", 12000, 4, 95.0f, 7);

        const auto& board = lb.GetEndlessEntries();
        REQUIRE(board.size() == 5);
        CHECK(board[0].Name == "TOP_SCORER");
        CHECK(board[1].Name == "WAVE_9_LONG");
        CHECK(board[2].Name == "WAVE_9");
        CHECK(board[3].Name == "WAVE_5");
        CHECK(board[4].Name == "FIFTH");

        // Qualification tie-breaker against #5 (score=12000, wave=4)
        CHECK_FALSE(lb.QualifiesEndless(11999, 20));
        CHECK_FALSE(lb.QualifiesEndless(12000, 4));
        CHECK(lb.QualifiesEndless(12000, 5));
        CHECK(lb.QualifiesEndless(12001, 1));

        // 6th runner with equal score and higher wave displaces FIFTH
        const int newRank = lb.AddEndlessEntry("CLUTCH", 12000, 6, 110.0f, 9);
        CHECK(newRank == 5);
        CHECK(lb.GetEndlessEntries()[4].Name == "CLUTCH");
        CHECK(lb.GetEndlessEntries()[4].WaveReached == 6);

        // Non-qualifying 6th runner does not enter top 5
        CHECK(lb.AddEndlessEntry("OUTSIDER", 5000, 3, 45.0f, 4) == -1);
        CHECK(lb.FindPlayerRankIndex("OUTSIDER", LeaderboardCategory::Endless) == -1);
    }

    TEST_CASE("Personal best preservation, lookup, and survival time formatting")
    {
        ScopedLeaderboardPrefsGuard guard("rebreaker_test_endless_lb_pb.cfg");

        LeaderboardManager lb;
        lb.ResetToDefaults();

        CHECK(lb.AddEndlessEntry("PILOT", 25000, 8, 210.0f, 19) == 1);

        // Lower subsequent run must NOT overwrite personal best
        CHECK(lb.AddEndlessEntry("PILOT", 9000, 3, 60.0f, 5) == 1);
        CHECK(lb.GetEndlessEntries()[0].Score == 25000u);
        CHECK(lb.GetEndlessEntries()[0].WaveReached == 8);

        // Same score with higher wave MUST upgrade personal best
        CHECK(lb.AddEndlessEntry("PILOT", 25000, 10, 245.0f, 22) == 1);
        CHECK(lb.GetEndlessEntries()[0].WaveReached == 10);
        CHECK(lb.GetEndlessEntries()[0].MaxCombo == 22);

        // Case-insensitive personal best lookup
        CHECK(lb.FindPlayerRankIndex("pilot", LeaderboardCategory::Endless) == 0);
        CHECK(lb.FindPlayerRankIndex("PILOT", LeaderboardCategory::Campaign) == -1);
        CHECK(lb.FindPlayerRankIndex("", LeaderboardCategory::Endless) == -1);
        CHECK(lb.FindPlayerRankIndex("---", LeaderboardCategory::Endless) == -1);

        // MM:SS formatting
        CHECK(LeaderboardManager::FormatSurvivalTime(0.0f) == "00:00");
        CHECK(LeaderboardManager::FormatSurvivalTime(-12.0f) == "00:00");
        CHECK(LeaderboardManager::FormatSurvivalTime(65.0f) == "01:05");
        CHECK(LeaderboardManager::FormatSurvivalTime(612.9f) == "10:12");
    }

    TEST_CASE("Schema v2 to v3 migration preserves Campaign entries and initializes Endless board")
    {
        ScopedLeaderboardPrefsGuard guard("rebreaker_test_endless_lb_migration.cfg");

        // Simulate a legacy v2 PlayerPrefs save with Campaign scores only
        PlayerPrefs::SetInt("Leaderboard_Schema_Version", 2);
        PlayerPrefs::SetString("Leaderboard_0_Name", "VETERAN");
        PlayerPrefs::SetInt("Leaderboard_0_Score", 88000);
        PlayerPrefs::SetInt("Leaderboard_0_Level", 7);
        PlayerPrefs::Save();

        LeaderboardManager lb;
        lb.Load();

        CHECK(PlayerPrefs::GetInt("Leaderboard_Schema_Version", 0) == LeaderboardManager::SCHEMA_VERSION);
        CHECK(lb.GetEntries(LeaderboardCategory::Campaign)[0].Name == "VETERAN");
        CHECK(lb.GetEntries(LeaderboardCategory::Campaign)[0].Score == 88000u);
        CHECK(lb.GetEntries(LeaderboardCategory::Campaign)[0].Level == 7);

        // Endless board initialized cleanly with placeholders
        REQUIRE(lb.GetEndlessEntries().size() == LeaderboardManager::MAX_ENTRIES);
        for (const auto& entry : lb.GetEndlessEntries())
        {
            CHECK(entry.Name == "---");
            CHECK(entry.Score == 0u);
            CHECK(entry.WaveReached == 0);
        }
    }

    TEST_CASE("ResetCategoryToDefaults and ResetToDefaults wipe Endless rankings and persist cleanly")
    {
        ScopedLeaderboardPrefsGuard guard("rebreaker_test_endless_lb_reset.cfg");

        LeaderboardManager lb;
        lb.ResetToDefaults();
        lb.AddEntry("CAMP_HERO", 50000, 6);
        lb.AddEndlessEntry("ENDLESS_HERO", 64000, 15, 390.0f, 33);

        // Category-specific reset clears only Endless while keeping Campaign intact
        lb.ResetCategoryToDefaults(LeaderboardCategory::Endless);
        CHECK(lb.GetEntries(LeaderboardCategory::Campaign)[0].Name == "CAMP_HERO");
        CHECK(lb.GetEndlessEntries()[0].Name == "---");
        CHECK(lb.GetEndlessEntries()[0].Score == 0u);
        CHECK(lb.GetEndlessEntries()[0].WaveReached == 0);

        // Re-populate Endless then perform full ResetToDefaults
        lb.AddEndlessEntry("ENDLESS_HERO", 64000, 15, 390.0f, 33);
        lb.ResetToDefaults();

        // Reload from disk to verify wipe persisted (mutate in-memory without saving first)
        PlayerPrefs::SetString("Leaderboard_Endless_0_Name", "STALE_MEM");
        PlayerPrefs::Load();

        LeaderboardManager reloaded;
        reloaded.Load();
        for (size_t i = 0; i < LeaderboardManager::MAX_ENTRIES; ++i)
        {
            CHECK(reloaded.GetEntries(LeaderboardCategory::Campaign)[i].Name == "---");
            CHECK(reloaded.GetEntries(LeaderboardCategory::Campaign)[i].Score == 0u);
            CHECK(reloaded.GetEndlessEntries()[i].Name == "---");
            CHECK(reloaded.GetEndlessEntries()[i].Score == 0u);
            CHECK(reloaded.GetEndlessEntries()[i].WaveReached == 0);
            CHECK(reloaded.GetEndlessEntries()[i].SurvivalTime == doctest::Approx(0.0f));
            CHECK(reloaded.GetEndlessEntries()[i].MaxCombo == 0);
        }
    }

    TEST_CASE("ScoreManager tracks per-run maximum combo across combo breaks and resets cleanly")
    {
        ScopedLeaderboardPrefsGuard guard("rebreaker_test_score_max_combo.cfg");

        ScoreManager sm;
        CHECK(sm.GetMaxCombo() == 0u);

        sm.AddScore(100);
        sm.AddScore(100);
        sm.AddScore(100);
        CHECK(sm.GetComboMultiplier() == 3u);
        CHECK(sm.GetMaxCombo() == 3u);

        sm.BreakCombo();
        CHECK(sm.GetComboMultiplier() == 0u);
        CHECK(sm.GetMaxCombo() == 3u);

        // Smaller combo streak does not reduce max combo
        sm.AddScore(100);
        sm.AddScore(100);
        CHECK(sm.GetMaxCombo() == 3u);

        // Larger streak raises max combo
        sm.AddScore(100);
        sm.AddScore(100);
        sm.AddScore(100);
        CHECK(sm.GetComboMultiplier() == 5u);
        CHECK(sm.GetMaxCombo() == 5u);

        sm.Reset();
        CHECK(sm.GetScore() == 0u);
        CHECK(sm.GetMaxCombo() == 0u);
    }

    TEST_CASE("Mini-Games leaderboards persist SurvivorBricks and CrashBall separately with tie-breakers and v3->v4 migration")
    {
        ScopedLeaderboardPrefsGuard guard("rebreaker_test_minigames_lb.cfg");

        // 1. Verify schema v3 -> v4 migration preserves Campaign + Endless while initializing mini-game boards
        PlayerPrefs::SetInt("Leaderboard_Schema_Version", 3);
        PlayerPrefs::SetString("Leaderboard_0_Name", "STORY_PRO");
        PlayerPrefs::SetInt("Leaderboard_0_Score", 77000);
        PlayerPrefs::SetInt("Leaderboard_0_Level", 9);
        PlayerPrefs::SetString("Leaderboard_Endless_0_Name", "ENDLESS_PRO");
        PlayerPrefs::SetInt("Leaderboard_Endless_0_Score", 55000);
        PlayerPrefs::SetInt("Leaderboard_Endless_0_Wave", 14);
        PlayerPrefs::Save();

        {
            LeaderboardManager lb;
            lb.Load();

            CHECK(PlayerPrefs::GetInt("Leaderboard_Schema_Version", 0) == LeaderboardManager::SCHEMA_VERSION);
            CHECK(lb.GetEntries(LeaderboardCategory::Campaign)[0].Name == "STORY_PRO");
            CHECK(lb.GetEntries(LeaderboardCategory::Endless)[0].Name == "ENDLESS_PRO");
            REQUIRE(lb.GetSurvivorEntries().size() == LeaderboardManager::MAX_ENTRIES);
            REQUIRE(lb.GetCrashBallEntries().size() == LeaderboardManager::MAX_ENTRIES);
            CHECK(lb.GetSurvivorEntries()[0].Name == "---");
            CHECK(lb.GetCrashBallEntries()[0].Name == "---");

            // 2. Submit Survivor Bricks runs (score desc, then kills desc, then survival time desc)
            CHECK(lb.AddSurvivorEntry("ETHAN", 18500, 9, 210, 312.0f) == 1);
            CHECK(lb.AddSurvivorEntry("ACE", 18500, 8, 245, 290.0f) == 1); // Same score, more kills -> #1!
            CHECK(lb.AddSurvivorEntry("ETHAN", 9000, 4, 80, 120.0f) == 2); // Lower run preserves personal best

            CHECK(lb.GetSurvivorEntries()[0].Name == "ACE");
            CHECK(lb.GetSurvivorEntries()[0].Kills == 245);
            CHECK(lb.GetSurvivorEntries()[1].Name == "ETHAN");
            CHECK(lb.GetSurvivorEntries()[1].Score == 18500u);

            // 3. Verify Crash Ball score formula & ranking (faster win > slower win > high-KO loss > low-KO loss)
            const uint32_t fastWin = LeaderboardManager::CalculateCrashBallScore(true, 3, 45.0f, 3);
            const uint32_t slowWin = LeaderboardManager::CalculateCrashBallScore(true, 3, 140.0f, 3);
            const uint32_t lowHpWin = LeaderboardManager::CalculateCrashBallScore(true, 3, 140.0f, 1);
            const uint32_t loss2Ko = LeaderboardManager::CalculateCrashBallScore(false, 2, 110.0f, 0);
            const uint32_t loss0Ko = LeaderboardManager::CalculateCrashBallScore(false, 0, 30.0f, 0);
            CHECK(fastWin > slowWin);
            CHECK(slowWin > lowHpWin);
            CHECK(lowHpWin > loss2Ko);
            CHECK(loss2Ko > loss0Ko);

            CHECK(lb.AddCrashBallEntry("TRISTAN", fastWin, true, 3, 45.0f, 3) == 1);
            CHECK(lb.AddCrashBallEntry("RIVAL", loss2Ko, false, 2, 110.0f, 0) == 2);
            CHECK(lb.FindPlayerRankIndex("tristan", LeaderboardCategory::CrashBall) == 0);
            CHECK(lb.FindPlayerRankIndex("TRISTAN", LeaderboardCategory::SurvivorBricks) == -1);
        }

        // 4. Cold reload from disk verifies complete persistence across all 4 categories
        PlayerPrefs::SetString("Leaderboard_Survivor_0_Name", "STALE");
        PlayerPrefs::SetString("Leaderboard_CrashBall_0_Name", "STALE");
        PlayerPrefs::Load();

        LeaderboardManager reloaded;
        reloaded.Load();
        CHECK(reloaded.GetSurvivorEntries()[0].Name == "ACE");
        CHECK(reloaded.GetSurvivorEntries()[0].Kills == 245);
        CHECK(reloaded.GetSurvivorEntries()[1].Name == "ETHAN");
        CHECK(reloaded.GetSurvivorEntries()[1].Level == 9);
        CHECK(reloaded.GetCrashBallEntries()[0].Name == "TRISTAN");
        CHECK(reloaded.GetCrashBallEntries()[0].Won == true);
        CHECK(reloaded.GetCrashBallEntries()[0].Eliminations == 3);
        CHECK(reloaded.GetCrashBallEntries()[0].RemainingHP == 3);
        CHECK(reloaded.GetCrashBallEntries()[1].Name == "RIVAL");
        CHECK(reloaded.GetCrashBallEntries()[1].Won == false);

        // Category-specific reset clears only CrashBall while preserving SurvivorBricks
        reloaded.ResetCategoryToDefaults(LeaderboardCategory::CrashBall);
        CHECK(reloaded.GetCrashBallEntries()[0].Name == "---");
        CHECK(reloaded.GetSurvivorEntries()[0].Name == "ACE");
    }
}
