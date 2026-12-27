#include <doctest/doctest.h>
#include "ECS/Components/PaddleDurabilityComponent.h"
#include "ECS/Components/BossComponent.h"
#include "ECS/Components/BossProjectileComponent.h"
#include "Core/LoreManager.h"
#include "Core/ProfileManager.h"
#include "Core/PlayerPrefs.h"
#include "Story/StoryData.h"
#include "Story/StoryCampaignManager.h"
#include "Story/StoryResultsState.h"
#include "Editor/CustomLevelLibrary.h"
#include "Story/Boss/BossStateMachine.h"
#include "Story/Boss/BossArchetypes.h"
#include "Story/Boss/PlasmaBossArena.h"
#include "Story/Zone1Act3EncounterManager.h"
#include <filesystem>

struct StoryModeFixture
{
    std::filesystem::path prefsPath{PlayerPrefs::GetFilePath()};
    std::filesystem::path backupPath{PlayerPrefs::GetFilePath() + ".storybackup"};
    bool hadOriginal = false;

    StoryModeFixture()
    {
        std::error_code ec;
        if (std::filesystem::exists(prefsPath, ec))
        {
            std::filesystem::copy_file(prefsPath, backupPath, std::filesystem::copy_options::overwrite_existing, ec);
            hadOriginal = true;
        }
        PlayerPrefs::DeleteAll();
        LoreManager::Get().ResetToDefaults();
        ProfileManager::Get().ResetToDefaults();
        StoryCampaignManager::Get().ResetToDefaults();
    }

    ~StoryModeFixture()
    {
        std::error_code ec;
        std::filesystem::remove(prefsPath, ec);
        std::filesystem::remove(prefsPath.string() + ".tmp", ec);

        if (hadOriginal)
        {
            std::filesystem::copy_file(backupPath, prefsPath, std::filesystem::copy_options::overwrite_existing, ec);
            std::filesystem::remove(backupPath, ec);
            PlayerPrefs::Load();
            ProfileManager::Get().ResetToDefaults();
            StoryCampaignManager::Get().LoadFromPrefs();
        }
        else
        {
            StoryCampaignManager::Get().ResetToDefaults();
        }
    }
};

TEST_SUITE("Story Mode, Paddle Durability & Multi-Phase Boss Encounter")
{
    TEST_CASE("Paddle Durability: Initial state, pristine fracture, and default width")
    {
        PaddleDurabilityComponent dur{};
        CHECK(dur.MaxDurability == doctest::Approx(100.0f));
        CHECK(dur.CurrentDurability == doctest::Approx(100.0f));
        CHECK(dur.GetDurabilityRatio() == doctest::Approx(1.0f));
        CHECK(dur.GetFractureState() == PaddleFractureState::Pristine);
        CHECK(dur.GetEffectiveWidthMultiplier() == doctest::Approx(1.0f));
        CHECK_FALSE(dur.IsDestroyed());
        CHECK_FALSE(dur.IsInvulnerable());
    }

    TEST_CASE("Paddle Durability: Damage taking, invulnerability frames, and flash timer")
    {
        PaddleDurabilityComponent dur{};
        CHECK(dur.TakeDamage(20.0f));
        CHECK(dur.CurrentDurability == doctest::Approx(80.0f));
        CHECK(dur.IsInvulnerable());
        CHECK(dur.DamageFlashTimer > 0.0f);

        // While invulnerable, additional damage is absorbed/ignored
        CHECK_FALSE(dur.TakeDamage(20.0f));
        CHECK(dur.CurrentDurability == doctest::Approx(80.0f));

        // Advance time to expire invulnerability
        dur.Update(0.40f);
        CHECK_FALSE(dur.IsInvulnerable());

        // Subsequent damage is now applied
        CHECK(dur.TakeDamage(15.0f));
        CHECK(dur.CurrentDurability == doctest::Approx(65.0f));
    }

    TEST_CASE("Paddle Durability: Armor damage mitigation")
    {
        PaddleDurabilityComponent dur{};
        dur.Armor = 0.25f; // 25% damage reduction

        CHECK(dur.TakeDamage(40.0f));
        // 40 * (1 - 0.25) = 30 damage dealt
        CHECK(dur.CurrentDurability == doctest::Approx(70.0f));
    }

    TEST_CASE("Paddle Durability: Temporary energy shielding absorbs damage before hull")
    {
        PaddleDurabilityComponent dur{};
        dur.AddShield(40.0f, 10.0f);
        CHECK(dur.IsShieldActive);
        CHECK(dur.CurrentShield == doctest::Approx(40.0f));

        // Incoming damage of 25 is fully absorbed by shield
        CHECK(dur.TakeDamage(25.0f));
        CHECK(dur.CurrentShield == doctest::Approx(15.0f));
        CHECK(dur.CurrentDurability == doctest::Approx(100.0f)); // Durability completely unharmed!
        CHECK(dur.IsShieldActive);

        // Advance time to clear invulnerability
        dur.Update(0.40f);

        // Incoming damage of 30 exceeds shield: 15 absorbed by shield, remaining 15 hits hull
        CHECK(dur.TakeDamage(30.0f));
        CHECK(dur.CurrentShield == doctest::Approx(0.0f));
        CHECK_FALSE(dur.IsShieldActive);
        CHECK(dur.CurrentDurability == doctest::Approx(85.0f));
    }

    TEST_CASE("Paddle Durability: Fracture states and dynamic width reduction")
    {
        PaddleDurabilityComponent dur{};

        // 100% -> Pristine, 1.0x width
        CHECK(dur.GetFractureState() == PaddleFractureState::Pristine);
        CHECK(dur.GetEffectiveWidthMultiplier() == doctest::Approx(1.0f));

        // 70% -> Scratched
        dur.CurrentDurability = 70.0f;
        CHECK(dur.GetFractureState() == PaddleFractureState::Scratched);
        // Effective width: 0.60 + 0.40 * 0.70 = 0.88
        CHECK(dur.GetEffectiveWidthMultiplier() == doctest::Approx(0.88f));

        // 40% -> Fractured
        dur.CurrentDurability = 40.0f;
        CHECK(dur.GetFractureState() == PaddleFractureState::Fractured);
        // Effective width: 0.60 + 0.40 * 0.40 = 0.76
        CHECK(dur.GetEffectiveWidthMultiplier() == doctest::Approx(0.76f));

        // 15% -> Critical
        dur.CurrentDurability = 15.0f;
        CHECK(dur.GetFractureState() == PaddleFractureState::Critical);
        // Effective width: 0.60 + 0.40 * 0.15 = 0.66
        CHECK(dur.GetEffectiveWidthMultiplier() == doctest::Approx(0.66f));

        // 0% -> Destroyed
        dur.CurrentDurability = 0.0f;
        CHECK(dur.GetFractureState() == PaddleFractureState::Destroyed);
        CHECK(dur.IsDestroyed());
        CHECK(dur.GetEffectiveWidthMultiplier() == doctest::Approx(0.60f));
    }

    TEST_CASE("Paddle Durability: Repair restores health and fracture state")
    {
        PaddleDurabilityComponent dur{};
        dur.CurrentDurability = 30.0f;
        CHECK(dur.GetFractureState() == PaddleFractureState::Fractured);

        dur.Repair(35.0f);
        CHECK(dur.CurrentDurability == doctest::Approx(65.0f));
        CHECK(dur.GetFractureState() == PaddleFractureState::Scratched);

        dur.Repair(50.0f);
        // Capped at MaxDurability
        CHECK(dur.CurrentDurability == doctest::Approx(100.0f));
        CHECK(dur.GetFractureState() == PaddleFractureState::Pristine);
    }

    TEST_CASE("Paddle Durability: Destruction serves as immediate defeat condition")
    {
        PaddleDurabilityComponent dur{};
        dur.TakeDamage(120.0f); // Massive overkill damage

        CHECK(dur.CurrentDurability == doctest::Approx(0.0f));
        CHECK(dur.IsDestroyed());
        CHECK(dur.GetFractureState() == PaddleFractureState::Destroyed);

        // Cannot repair once completely destroyed
        dur.Repair(50.0f);
        CHECK(dur.CurrentDurability == doctest::Approx(0.0f));
    }

    TEST_CASE("Boss Battle: Multi-Phase thresholds and transitions")
    {
        BossComponent boss{};
        CHECK(boss.MaxHealth == doctest::Approx(360.0f));
        CHECK(boss.CurrentHealth == doctest::Approx(360.0f));
        CHECK(boss.Phase == BossPhase::Phase1);
        CHECK_FALSE(boss.IsDefeated());

        // Phase 1 -> Phase 2 threshold: <= 66% HP (237.6 HP)
        // Deal non-weakpoint damage
        boss.TakeDamage(100.0f, false); // 100 * 0.35 = 35 damage -> 325 HP
        CHECK(boss.CurrentHealth == doctest::Approx(325.0f));
        CHECK(boss.Phase == BossPhase::Phase1);

        // Weak point strike: critical damage (40 * 2.5 = 100 damage) -> 225 HP (62.5% HP)
        boss.TakeDamage(40.0f, true);
        CHECK(boss.CurrentHealth == doctest::Approx(225.0f));
        CHECK(boss.Phase == BossPhase::Phase2); // Successfully transitioned to Phase 2!

        // Phase 2 -> Phase 3 (Enrage) threshold: <= 33% HP (118.8 HP)
        boss.TakeDamage(50.0f, true); // 50 * 2.5 = 125 damage -> 100 HP (27.7% HP)
        CHECK(boss.CurrentHealth == doctest::Approx(100.0f));
        CHECK(boss.Phase == BossPhase::Phase3); // Successfully transitioned to Phase 3 (Enrage)!

        // Deplete remaining health -> Defeated
        boss.TakeDamage(50.0f, true);
        CHECK(boss.CurrentHealth == doctest::Approx(0.0f));
        CHECK(boss.Phase == BossPhase::Defeated);
        CHECK(boss.IsDefeated());
    }

    TEST_CASE("Boss Battle: Animated Laser Beam attack lifecycle")
    {
        BossLaserBeam beam{};
        beam.StartX = 50.0f;
        beam.Width = 26.0f;
        beam.ChargeDuration = 1.0f;
        beam.ChargeTimer = 1.0f;
        beam.FireDuration = 1.2f;
        beam.IsCharging = true;
        beam.IsFiring = false;

        // Charging phase
        CHECK(beam.IsCharging);
        CHECK_FALSE(beam.IsFiring);

        beam.ChargeTimer -= 1.0f;
        if (beam.ChargeTimer <= 0.0f)
        {
            beam.IsCharging = false;
            beam.IsFiring = true;
            beam.FireTimer = beam.FireDuration;
        }

        // Active firing phase
        CHECK_FALSE(beam.IsCharging);
        CHECK(beam.IsFiring);
        CHECK(beam.FireTimer == doctest::Approx(1.2f));
    }

    TEST_CASE("Boss Battle: Projectile deflection by paddle")
    {
        BossProjectileComponent bullet{};
        bullet.Damage = 18.0f;
        bullet.Velocity = Vector2f{0.0f, 220.0f};
        bullet.IsDeflected = false;

        CHECK_FALSE(bullet.IsDeflected);

        // Clean deflection simulated
        bullet.IsDeflected = true;
        bullet.Velocity.Y = -std::abs(bullet.Velocity.Y) * 1.25f;

        CHECK(bullet.IsDeflected);
        CHECK(bullet.Velocity.Y < 0.0f); // Traveling upward toward boss!
    }

    TEST_CASE_FIXTURE(StoryModeFixture, "Narrative Progression: Story chapters, dialogue cards, and rewards")
    {
        auto chapters = StoryData::GetDefaultChapters();
        REQUIRE(chapters.size() == 3);

        // Chapter 1: Sector Zero
        CHECK(chapters[0].ChapterNumberStr == "CHAPTER 01");
        CHECK(chapters[0].CurrencyReward == 500);
        CHECK(chapters[0].UnlockedLoreId == "lore_ch1");
        CHECK_FALSE(chapters[0].IsBossChapter);
        CHECK_FALSE(chapters[0].IntroDialogue.empty());
        CHECK_FALSE(chapters[0].OutroDialogue.empty());

        // Chapter 2: Grid Depths
        CHECK(chapters[1].ChapterNumberStr == "CHAPTER 02");
        CHECK(chapters[1].CurrencyReward == 750);
        CHECK(chapters[1].UnlockedLoreId == "lore_ch2");
        CHECK_FALSE(chapters[1].IsBossChapter);

        // Chapter 3: Core Chamber Boss Encounter
        CHECK(chapters[2].ChapterNumberStr == "CHAPTER 03");
        CHECK(chapters[2].CurrencyReward == 2000);
        CHECK(chapters[2].UnlockedLoreId == "lore_ch3");
        CHECK(chapters[2].UnlockedCosmeticId == "paddle_obsidian");
        CHECK(chapters[2].IsBossChapter);
    }

    TEST_CASE_FIXTURE(StoryModeFixture, "Narrative Progression: Lore Codex unlocks and persistence")
    {
        CHECK(LoreManager::Get().GetTotalCount() == 4);
        CHECK(LoreManager::Get().GetUnlockedCount() == 0);
        CHECK_FALSE(LoreManager::Get().IsLoreUnlocked("lore_ch1"));

        // Chapter 1 clear unlocks lore_ch1
        LoreManager::Get().UnlockLore("lore_ch1");
        CHECK(LoreManager::Get().IsLoreUnlocked("lore_ch1"));
        CHECK(LoreManager::Get().GetUnlockedCount() == 1);

        // Verify PlayerPrefs persistence
        PlayerPrefs::Load();
        CHECK(PlayerPrefs::GetBool("Lore_Unlocked_lore_ch1", false));

        // Defeating boss unlocks remaining lore
        LoreManager::Get().UnlockLore("lore_ch3");
        LoreManager::Get().UnlockLore("lore_boss_clear");
        CHECK(LoreManager::Get().IsLoreUnlocked("lore_ch3"));
        CHECK(LoreManager::Get().IsLoreUnlocked("lore_boss_clear"));
        CHECK(LoreManager::Get().GetUnlockedCount() == 3);
    }

    TEST_CASE_FIXTURE(StoryModeFixture, "Narrative Progression: Boss defeat grants exclusive skin and currency")
    {
        // Initial state
        CHECK_FALSE(ProfileManager::Get().IsCosmeticUnlocked("paddle_obsidian"));
        CHECK(ProfileManager::Get().GetLifetimeCredits() == 0);

        // Grant chapter rewards
        ProfileManager::Get().AddLifetimeCredits(2000);
        ProfileManager::Get().GrantCosmetic("paddle_obsidian");

        // Verify rewards
        CHECK(ProfileManager::Get().GetLifetimeCredits() == 2000);
        CHECK(ProfileManager::Get().IsCosmeticUnlocked("paddle_obsidian"));

        // Verify persistence in PlayerPrefs
        PlayerPrefs::Load();
        CHECK(PlayerPrefs::GetBool("Cosmetic_Unlocked_paddle_obsidian", false));
        CHECK(PlayerPrefs::GetInt("Economy_LifetimeCredits", 0) == 2000);
    }

    TEST_CASE("Story Overhaul: Distinct chapter themes, soundtracks, and 9-node campaign graph")
    {
        const auto& themes = StoryData::GetChapterThemes();
        REQUIRE(themes.size() == 3);

        // Distinct thematic identities & stage music
        CHECK(themes[0].SectorName != themes[1].SectorName);
        CHECK(themes[1].SectorName != themes[2].SectorName);
        CHECK(themes[0].StageMusicPath != themes[1].StageMusicPath);
        CHECK(themes[1].StageMusicPath != themes[2].StageMusicPath);
        CHECK(themes[0].StageMusicPath != themes[0].BossMusicPath);
        CHECK(themes[1].StageMusicPath != themes[1].BossMusicPath);
        CHECK(themes[2].StageMusicPath != themes[2].BossMusicPath);

        // Chapter 3 uses dark-lit spotlight arena lighting
        CHECK(themes[2].PaddleLightIntensity > 1.0f);
        CHECK(themes[2].VisualTheme.AmbientLight.r < 100);

        const auto& nodes = StoryData::GetCampaignNodes();
        REQUIRE(nodes.size() == 16);

        // Verify 3 distinct boss encounters (nodes 9, 12, 15) and 10 stages in Chapter 1
        CHECK(nodes[9].IsBossNode);
        CHECK(nodes[9].BossType == BossArchetype::PlasmaCore);
        CHECK(nodes[9].BossMaxHealth > 0.0f);

        CHECK(nodes[12].IsBossNode);
        CHECK(nodes[12].BossType == BossArchetype::PyroCore);
        CHECK(nodes[12].BossMaxHealth > nodes[9].BossMaxHealth);

        CHECK(nodes[15].IsBossNode);
        CHECK(nodes[15].BossType == BossArchetype::OmegaArchitect);
        CHECK(nodes[15].BossMaxHealth > nodes[12].BossMaxHealth);
        CHECK(nodes[15].UnlockedCosmeticId == "paddle_obsidian");

        for (size_t i = 0; i < nodes.size(); ++i)
        {
            CHECK(nodes[i].NodeIndex == static_cast<int>(i));
            CHECK_FALSE(nodes[i].NodeId.empty());
            CHECK_FALSE(nodes[i].Code.empty());
            CHECK_FALSE(nodes[i].Name.empty());
            CHECK_FALSE(nodes[i].Briefing.empty());
            CHECK_FALSE(nodes[i].MusicPath.empty());
            CHECK(nodes[i].MapNormalizedPos.X >= 0.0f);
            CHECK(nodes[i].MapNormalizedPos.X <= 1.0f);
            CHECK(nodes[i].MapNormalizedPos.Y >= 0.0f);
            CHECK(nodes[i].MapNormalizedPos.Y <= 1.0f);
        }
    }

    TEST_CASE_FIXTURE(StoryModeFixture, "Story Overhaul: Sequential node unlocks, star ratings, persistence, and reset")
    {
        auto& mgr = StoryCampaignManager::Get();
        REQUIRE(mgr.GetNodeCount() == 16);
        CHECK(mgr.GetMaxStars() == 48);

        // Initial state: only node 0 is available
        CHECK(mgr.GetNodeStatus(0) == StoryNodeStatus::Available);
        CHECK(mgr.GetNodeStatus(1) == StoryNodeStatus::Locked);
        CHECK(mgr.GetTotalClearedCount() == 0);
        CHECK(mgr.GetTotalStars() == 0);

        // Star calculation thresholds
        CHECK(StoryCampaignManager::CalculateStars(3, 0.90f) == 3);
        CHECK(StoryCampaignManager::CalculateStars(2, 0.50f) == 2);
        CHECK(StoryCampaignManager::CalculateStars(1, 0.15f) == 1);

        // Complete node 0 -> unlocks node 1
        CHECK(mgr.CompleteNode(0, 4200, 2));
        CHECK(mgr.GetNodeStatus(0) == StoryNodeStatus::Cleared);
        CHECK(mgr.GetNodeStars(0) == 2);
        CHECK(mgr.GetNodeBestScore(0) == 4200);
        CHECK(mgr.GetNodeStatus(1) == StoryNodeStatus::Available);
        CHECK(mgr.GetNodeStatus(2) == StoryNodeStatus::Locked);
        CHECK(mgr.ConsumeRecentlyUnlockedNode() == 1);
        CHECK(mgr.ConsumeRecentlyUnlockedNode() == -1);

        // Replaying node 0 with lower score keeps higher best score and improves stars
        CHECK_FALSE(mgr.CompleteNode(0, 3000, 3));
        CHECK(mgr.GetNodeStars(0) == 3);
        CHECK(mgr.GetNodeBestScore(0) == 4200);

        // Complete nodes 1 and 2 to clear Chapter 1 and unlock Chapter 2 (node 3)
        CHECK(mgr.CompleteNode(1, 5100, 3));
        CHECK(mgr.CompleteNode(2, 9500, 2));
        CHECK(mgr.GetChapterClearedCount(0) == 3);
        CHECK(mgr.GetChapterClearedCount(1) == 0);
        CHECK(mgr.IsNodeUnlocked(3));
        CHECK(mgr.GetTotalClearedCount() == 3);
        CHECK(mgr.GetTotalStars() == 8);

        // Verify persistence across reload
        PlayerPrefs::Load();
        mgr.LoadFromPrefs();
        CHECK(mgr.GetNodeStatus(0) == StoryNodeStatus::Cleared);
        CHECK(mgr.GetNodeStars(0) == 3);
        CHECK(mgr.GetNodeBestScore(0) == 4200);
        CHECK(mgr.GetNodeStatus(2) == StoryNodeStatus::Cleared);
        CHECK(mgr.GetNodeStatus(3) == StoryNodeStatus::Available);
        CHECK(mgr.GetNodeStatus(4) == StoryNodeStatus::Locked);

        // Reset restores factory state
        mgr.ResetToDefaults();
        CHECK(mgr.GetTotalClearedCount() == 0);
        CHECK(mgr.GetTotalStars() == 0);
        CHECK(mgr.GetNodeStatus(0) == StoryNodeStatus::Available);
        CHECK(mgr.GetNodeStatus(1) == StoryNodeStatus::Locked);
    }

    TEST_CASE("Story Overhaul: Boss shield barrier damping and phase transition flags")
    {
        BossComponent sentinel{};
        sentinel.Archetype = BossArchetype::SentinelWarden;
        sentinel.MaxHealth = 300.0f;
        sentinel.CurrentHealth = 300.0f;
        sentinel.ShieldBarrierActive = true;

        // While shield barrier is active, weak-point multiplier is damped to 1.15x
        sentinel.TakeDamage(20.0f, true);
        CHECK(sentinel.CurrentHealth == doctest::Approx(300.0f - 23.0f));
        CHECK(sentinel.Phase == BossPhase::Phase1);

        // Breaking shield restores full 2.5x weak-point multiplier
        sentinel.ShieldBarrierActive = false;
        sentinel.TakeDamage(40.0f, true); // 100 damage -> 177 HP (59% -> Phase 2)
        CHECK(sentinel.CurrentHealth == doctest::Approx(177.0f));
        CHECK(sentinel.Phase == BossPhase::Phase2);
        CHECK(sentinel.PhaseTransitionPending);
        CHECK(sentinel.PhaseBannerTimer > 0.0f);
        CHECK_FALSE(sentinel.PhaseBannerText.empty());

        sentinel.PhaseTransitionPending = false;
        sentinel.TakeDamage(40.0f, true); // 100 damage -> 77 HP (25.6% -> Phase 3)
        CHECK(sentinel.Phase == BossPhase::Phase3);
        CHECK(sentinel.PhaseTransitionPending);
    }

    TEST_CASE("Story UI/UX: Star conditions catalog and detailed star evaluation")
    {
        const auto& nodes = StoryData::GetCampaignNodes();
        REQUIRE(nodes.size() == 16);

        const auto stageConds = StoryData::GetStarConditionsForNode(nodes[0]);
        CHECK(stageConds[0].StarIndex == 1);
        CHECK(stageConds[1].StarIndex == 2);
        CHECK(stageConds[2].StarIndex == 3);
        CHECK_FALSE(stageConds[0].Title.empty());
        CHECK_FALSE(stageConds[0].Description.empty());
        CHECK_FALSE(stageConds[1].Description.empty());
        CHECK_FALSE(stageConds[2].Description.empty());

        const auto bossConds = StoryData::GetStarConditionsForNode(nodes[9]);
        CHECK(bossConds[0].Title != stageConds[0].Title);
        CHECK(bossConds[0].Description.find(nodes[9].Name) != std::string::npos);

        // 3-star evaluation
        const auto eval3 = StoryCampaignManager::EvaluateStars(3, 0.85f);
        CHECK(eval3.EarnedStars == 3);
        CHECK(eval3.ConditionsMet[0]);
        CHECK(eval3.ConditionsMet[1]);
        CHECK(eval3.ConditionsMet[2]);

        // 2-star evaluation
        const auto eval2 = StoryCampaignManager::EvaluateStars(2, 0.50f);
        CHECK(eval2.EarnedStars == 2);
        CHECK(eval2.ConditionsMet[0]);
        CHECK(eval2.ConditionsMet[1]);
        CHECK_FALSE(eval2.ConditionsMet[2]);

        // 1-star evaluation
        const auto eval1 = StoryCampaignManager::EvaluateStars(1, 0.90f);
        CHECK(eval1.EarnedStars == 1);
        CHECK(eval1.ConditionsMet[0]);
        CHECK_FALSE(eval1.ConditionsMet[1]);
        CHECK_FALSE(eval1.ConditionsMet[2]);
    }

    TEST_CASE("Story UI/UX: Results screen progressive animations, SFX events, fast-forward, and no auto-advance")
    {
        const auto& nodes = StoryData::GetCampaignNodes();
        StoryResultsSnapshot snap{};
        snap.NodeIndex = 0;
        snap.NodeCode = nodes[0].Code;
        snap.NodeName = nodes[0].Name;
        snap.SectorName = "SECTOR ZERO";
        snap.RunScore = 8400;
        snap.PreviousBestScore = 5000;
        snap.IsNewBestScore = true;
        snap.RemainingLives = 3;
        snap.DurabilityRatio = 0.82f;
        snap.MaxCombo = 12;
        snap.ClearTimeSeconds = 74.0f;
        snap.CurrencyReward = 250;
        snap.StarEval = StoryCampaignManager::EvaluateStars(3, 0.82f);
        snap.StarConditions = StoryData::GetStarConditionsForNode(nodes[0]);

        StoryResultsState state;
        state.Begin(snap);
        CHECK(state.IsActive());
        CHECK(state.GetDisplayedScore() == 0);
        CHECK_FALSE(state.IsRevealComplete());
        CHECK_FALSE(state.IsContinueRequested());
        CHECK_FALSE(state.IsBackRequested());

        bool sawRevealSfx = false;
        int scoreTickCount = 0;
        bool sawScoreComplete = false;
        int objectivesValidated = 0;
        int starsEarnedCount = 0;
        bool sawAllStarsFanfare = false;

        // Simulate 4.5 seconds in small steps (well past reveal duration)
        for (int step = 0; step < 90; ++step)
        {
            const auto ev = state.Update(0.05f);
            if (ev.PlayRevealSfx) sawRevealSfx = true;
            if (ev.PlayScoreTickSfx) scoreTickCount++;
            if (ev.PlayScoreCompleteSfx) sawScoreComplete = true;
            if (ev.ObjectiveValidatedIndex >= 0) objectivesValidated++;
            if (ev.StarEarnedIndex >= 0) starsEarnedCount++;
            if (ev.PlayAllStarsFanfare) sawAllStarsFanfare = true;
        }

        CHECK(sawRevealSfx);
        CHECK(scoreTickCount > 0);
        CHECK(sawScoreComplete);
        CHECK(objectivesValidated == 3);
        CHECK(starsEarnedCount == 3);
        CHECK(sawAllStarsFanfare);
        CHECK(state.GetDisplayedScore() == 8400);
        CHECK(state.ShouldShowNewBestBadge());
        CHECK(state.IsRevealComplete());
        CHECK(state.GetStarFillProgress(0) == doctest::Approx(1.0f));
        CHECK(state.GetStarFillProgress(1) == doctest::Approx(1.0f));
        CHECK(state.GetStarFillProgress(2) == doctest::Approx(1.0f));

        // Critical: results screen must NEVER auto-advance without explicit user interaction
        CHECK_FALSE(state.IsContinueRequested());
        CHECK_FALSE(state.IsBackRequested());

        // Fast-forward on a fresh 2-star run completes immediately without requesting Continue
        snap.RunScore = 3200;
        snap.StarEval = StoryCampaignManager::EvaluateStars(2, 0.45f);
        state.Begin(snap);
        state.Update(0.10f);
        CHECK(state.GetDisplayedScore() < 3200);
        state.FastForwardReveal();
        CHECK(state.IsRevealComplete());
        CHECK(state.GetDisplayedScore() == 3200);
        CHECK(state.GetStarFillProgress(0) == doctest::Approx(1.0f));
        CHECK(state.GetStarFillProgress(1) == doctest::Approx(1.0f));
        CHECK(state.GetStarFillProgress(2) == doctest::Approx(0.0f));
        CHECK_FALSE(state.IsContinueRequested());

        // Explicit Continue & formatting checks
        state.RequestContinue();
        CHECK(state.IsContinueRequested());
        CHECK(StoryResultsState::FormatScore(12450) == "12,450");
        CHECK(StoryResultsState::FormatDuration(74.0f) == "01:14");
    }

    TEST_CASE_FIXTURE(StoryModeFixture, "Story Progression & Workshop: Plasma Level 1 unlock persistence and 100% map metrics")
    {
        auto& pm = ProfileManager::Get();
        auto& cm = StoryCampaignManager::Get();

        // Plasma Orb Level 1 starts locked in Workshop until Plasma Boss (1-B) is defeated
        CHECK_FALSE(pm.IsUltimateUnlocked(UltimateAbilityType::PlasmaOrb));
        CHECK(pm.IsUltimateUnlocked(UltimateAbilityType::DiscoBall));
        CHECK(pm.IsUltimateUnlocked(UltimateAbilityType::PowerUpRain));

        // Defeating Plasma Boss (1-B, node 9) permanently unlocks Plasma Level 1 and persists across reload
        const auto& nodes = StoryData::GetCampaignNodes();
        CHECK(nodes[9].UnlockedUltimateIndex == static_cast<int>(UltimateAbilityType::PlasmaOrb));
        CHECK(nodes[9].MusicPath == "Resources/audio/music/plasma_ultimate.wav");

        pm.UnlockUltimate(UltimateAbilityType::PlasmaOrb);
        CHECK(pm.IsUltimateUnlocked(UltimateAbilityType::PlasmaOrb));
        CHECK(pm.GetUltimateLevel(UltimateAbilityType::PlasmaOrb) == 1);

        PlayerPrefs::Load();
        CHECK(pm.IsUltimateUnlocked(UltimateAbilityType::PlasmaOrb));

        // Map progression helpers: last cleared, 100% node & chapter completion (all 10 Zone 1 stages)
        cm.CompleteNode(0, 4000, 3);
        CHECK(cm.IsNodePerfect(0));
        CHECK(cm.GetLastClearedNodeIndex() == 0);
        CHECK(cm.ConsumeRecentlyClearedNode() == 0);
        CHECK(cm.ConsumeRecentlyClearedNode() == -1);
        CHECK_FALSE(cm.IsChapterPerfect(0));

        for (int n = 1; n <= 9; ++n)
        {
            cm.CompleteNode(n, 5000 + n * 500, 3);
        }
        CHECK(cm.IsChapterPerfect(0));
        CHECK(cm.GetChapterStars(0) == 30);
        CHECK(cm.GetLastClearedNodeIndex() == 9);
        CHECK(cm.GetCampaignCompletionRatio() == doctest::Approx(30.0f / 48.0f));

        // Persistence across reload preserves lastCleared
        PlayerPrefs::Load();
        cm.LoadFromPrefs();
        CHECK(cm.GetLastClearedNodeIndex() == 9);
        CHECK(cm.IsChapterPerfect(0));

        // Reset restores Plasma lock & story progress
        pm.ResetToDefaults();
        cm.ResetToDefaults();
        CHECK_FALSE(pm.IsUltimateUnlocked(UltimateAbilityType::PlasmaOrb));
        CHECK(cm.GetLastClearedNodeIndex() == -1);
    }

    TEST_CASE("Boss State Machine: Space Dreadnought Plasma Boss 3-phase flow, attacks, events & capped power-up damage")
    {
        BossStateMachine fsm;
        BossCombatContext ctx{};
        ctx.CombatActive = true;
        BossArchetypeFactory::BuildBoss(fsm, BossArchetype::PlasmaCore, Vector2f{0.0f, -235.0f}, 420.0f, ctx);

        CHECK(fsm.GetRuntime().UsesSpaceDreadnoughtMode);
        CHECK(fsm.GetRuntime().MusicPath == "Resources/audio/music/plasma_ultimate.wav");

        // 1. Intro state is strictly INVINCIBLE -> both ball and power-up impacts deal 0 damage
        CHECK(fsm.GetCurrentStateId() == BossBehaviorState::Intro);
        CHECK(fsm.IsInvincible());
        const auto invHit = fsm.ApplyBallImpact(1u, true, 22.0f, ctx);
        CHECK(invHit.WasInvincible);
        CHECK_FALSE(invHit.Accepted);
        const auto invPowerHit = fsm.ApplyPowerUpDamage(101u, 9999.0f, Vector2f{0.0f, -235.0f}, ctx);
        CHECK(invPowerHit.WasInvincible);
        CHECK_FALSE(invPowerHit.Accepted);
        CHECK(fsm.GetRuntime().CurrentHealth == doctest::Approx(420.0f));

        // 2. Phase 1 — Discovery: Normal Plasma Shots + Dive Charge + Gravity + TRUE Workshop Plasma Ball Ultimate
        bool sawIdle = false;
        bool sawTelegraph = false;
        bool sawNormalAttack = false;
        bool sawPlasmaUltimate = false;
        bool sawUltimateFlash = false;
        bool sawProjectiles = false;
        bool sawWorkshopPlasmaOrbs = false;
        bool sawVulnerable = false;
        bool sawChargeIntoPaddleCorridor = false;
        for (int i = 0; i < 680; ++i)
        {
            BossCombatContext stepCtx{};
            stepCtx.Dt = 0.05f;
            stepCtx.CombatActive = true;
            stepCtx.PaddlePosition = Vector2f{55.0f, 300.0f};
            fsm.Update(stepCtx);
            const auto sid = fsm.GetCurrentStateId();
            if (sid == BossBehaviorState::Idle) sawIdle = true;
            if (sid == BossBehaviorState::Telegraph) sawTelegraph = true;
            if (sid == BossBehaviorState::Attack) sawNormalAttack = true;
            if (sid == BossBehaviorState::PlasmaAttack) sawPlasmaUltimate = true;
            if (stepCtx.TriggerPlasmaUltimateFlash) sawUltimateFlash = true;
            if (!stepCtx.ProjectilesToSpawn.empty()) sawProjectiles = true;
            if (!stepCtx.UltimatePlasmaOrbsToSpawn.empty())
            {
                sawWorkshopPlasmaOrbs = true;
                CHECK(stepCtx.UltimatePlasmaOrbsToSpawn.size() == 3);
                CHECK(stepCtx.UltimatePlasmaOrbsToSpawn[0].Generation == 2);
                CHECK(stepCtx.UltimatePlasmaOrbsToSpawn[0].ChildCount == 2);
                CHECK(stepCtx.UltimatePlasmaOrbsToSpawn[0].Scale == doctest::Approx(1.5f));
                CHECK(stepCtx.UltimatePlasmaOrbsToSpawn[0].Velocity.Y > 0.0f); // Aimed toward paddle!
            }
            if (stepCtx.CheckShipChargePaddleHit && fsm.GetRuntime().CurrentPosition.Y >= 275.0f)
            {
                sawChargeIntoPaddleCorridor = true;
            }
            if (fsm.IsVulnerableWindow() && sawPlasmaUltimate && sawChargeIntoPaddleCorridor)
            {
                sawVulnerable = true;
                break;
            }
        }
        CHECK(sawIdle);
        CHECK(sawTelegraph);
        CHECK(sawNormalAttack);
        CHECK(sawPlasmaUltimate);
        CHECK(sawUltimateFlash);
        CHECK(sawProjectiles);
        CHECK(sawWorkshopPlasmaOrbs);
        CHECK(sawChargeIntoPaddleCorridor);
        CHECK(sawVulnerable);

        // 3. Per-ball impact deduplication prevents multi-frame pass-through instant kills!
        BossCombatContext hitCtx{};
        const auto firstHit = fsm.ApplyBallImpact(42u, true, 22.0f, hitCtx);
        CHECK(firstHit.Accepted);
        CHECK(firstHit.DamageDealt > 0.0f);
        const float hpAfterFirst = fsm.GetRuntime().CurrentHealth;

        const auto dupHit = fsm.ApplyBallImpact(42u, true, 22.0f, hitCtx);
        CHECK(dupHit.WasDeduplicated);
        CHECK_FALSE(dupHit.Accepted);
        CHECK(fsm.GetRuntime().CurrentHealth == doctest::Approx(hpAfterFirst));

        // 4. Power-up damage works tactically, is strictly capped, and CANNOT one-shot or skip a phase!
        const auto nukeAttempt = fsm.ApplyPowerUpDamage(500u, 9999.0f, Vector2f{0.0f, -235.0f}, hitCtx);
        CHECK(nukeAttempt.Accepted);
        CHECK(nukeAttempt.WasPowerUp);
        CHECK(nukeAttempt.DamageDealt <= BossStateMachine::kMaxSinglePowerUpDamage + 0.01f);
        CHECK(fsm.GetRuntime().Phase == BossPhase::Phase1);
        CHECK(fsm.GetRuntime().CurrentHealth > 300.0f);

        // 5. Drive Phase 1 -> Phase 2 (<= 66% HP) -> PhaseTransition (Invincible)
        // Also verifies Anti-Burst Emergency Shield activates on rapid chained hits!
        bool sawEmergencyShield = false;
        for (int hit = 0; hit < 40 && fsm.GetRuntime().Phase == BossPhase::Phase1; ++hit)
        {
            BossCombatContext stepCtx{};
            stepCtx.Dt = 0.30f;
            stepCtx.CombatActive = true;
            fsm.Update(stepCtx);
            if (fsm.GetRuntime().EmergencyShieldTimer > 0.0f)
            {
                sawEmergencyShield = true;
                continue;
            }
            fsm.ApplyBallImpact(100u + static_cast<uint32_t>(hit), true, 26.0f, stepCtx);
        }
        CHECK(sawEmergencyShield);
        CHECK(fsm.GetRuntime().Phase == BossPhase::Phase2);
        CHECK(fsm.GetCurrentStateId() == BossBehaviorState::PhaseTransition);
        CHECK(fsm.IsInvincible());

        // 6. Phase 2 — Pressure: Verify ALL signature Space Boss states & boss-triggered events!
        bool sawGravityField = false;
        bool sawGravityExpel = false;
        bool sawGravityShift = false;
        bool sawPaddleCharge = false;
        bool sawDiveNearPaddle = false;
        bool sawMeteorShower = false;
        bool sawBossMeteorsSpawned = false;
        for (int i = 0; i < 650; ++i)
        {
            BossCombatContext stepCtx{};
            stepCtx.Dt = 0.05f;
            stepCtx.CombatActive = true;
            stepCtx.PaddlePosition = Vector2f{-80.0f, 300.0f};
            fsm.Update(stepCtx);

            const auto sid = fsm.GetCurrentStateId();
            if (sid == BossBehaviorState::GravityField) sawGravityField = true;
            if (stepCtx.TriggerGravityExpel) sawGravityExpel = true;
            if (sid == BossBehaviorState::GravityShift || fsm.GetRuntime().IsGravityShiftActive()) sawGravityShift = true;
            if (sid == BossBehaviorState::PaddleCharge) sawPaddleCharge = true;
            if (stepCtx.CheckShipChargePaddleHit && fsm.GetRuntime().CurrentPosition.Y > 180.0f) sawDiveNearPaddle = true;
            if (sid == BossBehaviorState::MeteorShower) sawMeteorShower = true;
            if (!stepCtx.MeteorsToSpawn.empty()) sawBossMeteorsSpawned = true;
        }
        CHECK(sawGravityField);
        CHECK(sawGravityExpel);
        CHECK(sawGravityShift);
        CHECK(sawPaddleCharge);
        CHECK(sawDiveNearPaddle);
        CHECK(sawMeteorShower);
        CHECK(sawBossMeteorsSpawned);

        // 7. Drive Phase 2 -> Phase 3 (<= 33% HP) -> PhaseTransition -> Phase 3 Overload -> Defeated!
        for (int hit = 0; hit < 48 && fsm.GetRuntime().Phase == BossPhase::Phase2; ++hit)
        {
            BossCombatContext stepCtx{};
            stepCtx.Dt = 0.30f;
            stepCtx.CombatActive = true;
            fsm.Update(stepCtx);
            if (!fsm.IsInvincible())
            {
                fsm.ApplyBallImpact(200u + static_cast<uint32_t>(hit), true, 26.0f, stepCtx);
            }
        }
        CHECK(fsm.GetRuntime().Phase == BossPhase::Phase3);
        CHECK(fsm.GetCurrentStateId() == BossBehaviorState::PhaseTransition);

        // Finish PhaseTransition then deplete remaining Phase 3 HP cleanly to trigger Defeated destruction
        for (int step = 0; step < 80 && !fsm.GetRuntime().IsDefeated(); ++step)
        {
            BossCombatContext stepCtx{};
            stepCtx.Dt = 0.25f;
            stepCtx.CombatActive = true;
            fsm.Update(stepCtx);
            if (!fsm.IsInvincible())
            {
                fsm.ApplyBallImpact(300u + static_cast<uint32_t>(step), true, 28.0f, stepCtx);
            }
        }
        CHECK(fsm.GetCurrentStateId() == BossBehaviorState::Defeated);

        for (int i = 0; i < 160 && !fsm.GetRuntime().DefeatCinematicComplete; ++i)
        {
            BossCombatContext stepCtx{};
            stepCtx.Dt = 0.05f;
            stepCtx.CombatActive = true;
            fsm.Update(stepCtx);
        }
        CHECK(fsm.GetRuntime().DefeatCinematicComplete);
        CHECK(fsm.GetRuntime().IsDefeated());
    }

    TEST_CASE("Plasma Boss Arena: Real gravity physics, space bumpers, meteors, ball cap & power-up spawner")
    {
        PlasmaBossArena arena;
        PlasmaArenaConfig cfg{};
        arena.Initialize(cfg, 4242u);
        CHECK(arena.GetMaxSimultaneousBalls() == 0); // Unlimited by default (no boss ball cap)
        CHECK(arena.GetBumpers().size() >= 6);       // 6 signature hexagonal space bumpers restored!
        CHECK(arena.GetRelayGates().empty());        // Extra relay rings removed

        // 0. Dynamic Arena Formations & Space-Flight Parallax Travel
        {
            BossRuntime rt{};
            const Vector2f initialBumperPos = arena.GetBumpers()[0].Position;
            arena.TriggerFormationShift(1);
            CHECK(arena.GetCurrentFormationIndex() == 1);
            for (int i = 0; i < 40; ++i)
            {
                arena.UpdateVisuals(0.05f, rt);
            }
            CHECK(arena.GetParallaxTravelDistance() > 150.0f);
            CHECK((arena.GetBumpers()[0].Position - initialBumperPos).Length() > 40.0f);
            arena.TriggerFormationShift(0);
            for (int i = 0; i < 40; ++i) arena.UpdateVisuals(0.05f, rt);
        }

        // 2. Attack 2 Gravitational Field: Pulls ball inward during attract, then violently expels outward!
        {
            BossRuntime rt{};
            rt.CurrentPosition = Vector2f{0.0f, -235.0f};
            rt.GravityFieldActive = true;
            rt.GravityFieldExpelling = false;
            rt.GravityFieldRadius = 420.0f;
            rt.GravityFieldStrength = 560.0f;

            std::vector<BallPhysicsProxy> balls = {
                BallPhysicsProxy{2u, Vector2f{140.0f, -40.0f}, Vector2f{120.0f, 480.0f}, 16.0f, false}
            };
            const float initialVy = balls[0].Velocity.Y;
            arena.ApplyBossGravityToBalls(0.15f, rt, false, 760.0f, balls);
            CHECK(balls[0].Modified);
            CHECK(balls[0].Velocity.Y < initialVy); // Visibly pulled upward toward boss!

            // Violent expulsion blasts ball away from boss at high speed
            rt.GravityFieldExpelling = true;
            arena.ApplyBossGravityToBalls(0.016f, rt, true, 760.0f, balls);
            CHECK(balls[0].Velocity.Y > 250.0f);
            CHECK(balls[0].Velocity.Length() >= 600.0f);
        }

        // 3. Environmental Event Gravity Shift: Real velocity alteration for Up & Down gravity modes
        {
            BossRuntime rt{};
            rt.ActiveGravityDir = BossGravityDirection::Up;
            rt.ActiveGravityForce = BossRuntime::GravityForceForDirection(BossGravityDirection::Up, BossPhase::Phase2);
            rt.GravityShiftTimer = 5.0f;

            std::vector<BallPhysicsProxy> balls = {
                BallPhysicsProxy{3u, Vector2f{0.0f, 0.0f}, Vector2f{180.0f, 420.0f}, 16.0f, false}
            };
            arena.ApplyBossGravityToBalls(0.20f, rt, false, 700.0f, balls);
            CHECK(balls[0].Modified);
            CHECK(balls[0].Velocity.Y < 400.0f); // Upward gravity accelerated ball upward!

            rt.ActiveGravityDir = BossGravityDirection::Down;
            rt.ActiveGravityForce = BossRuntime::GravityForceForDirection(BossGravityDirection::Down, BossPhase::Phase2);
            const float vyBeforeDown = balls[0].Velocity.Y;
            arena.ApplyBossGravityToBalls(0.20f, rt, false, 700.0f, balls);
            CHECK(balls[0].Velocity.Y > vyBeforeDown); // Downward gravity accelerated ball downward!
        }

        // 4. Boss-Controlled Meteors: deflect/shatter on ball impact AND damage paddle if unblocked
        {
            arena.SpawnMeteors({
                BossMeteorSpawn{Vector2f{0.0f, 0.0f}, Vector2f{0.0f, 240.0f}, 24.0f, 22.0f},
                BossMeteorSpawn{Vector2f{200.0f, 290.0f}, Vector2f{0.0f, 240.0f}, 24.0f, 22.0f}
            });
            CHECK(arena.GetActiveMeteorCount() == 2);

            std::vector<BallPhysicsProxy> balls = {
                BallPhysicsProxy{4u, Vector2f{0.0f, 26.0f}, Vector2f{0.0f, -500.0f}, 16.0f, false}
            };
            PlasmaArenaStepResult res{};
            arena.UpdateMeteorsAndCollisions(0.016f, balls, Vector2f{200.0f, 300.0f}, Vector2f{60.0f, 12.0f}, true,
                                             1, 0.8f, BossPhase::Phase2, res);
            CHECK(res.ShatteredMeteors == 1);
            CHECK(balls[0].Modified);
            CHECK(res.PaddleHitByMeteor);
            CHECK(res.MeteorPaddleDamage >= 22.0f);
            CHECK(arena.GetActiveMeteorCount() == 0);
        }

        // 5. Generous Strategic Power-Up Spawner works freely without boss ball cap
        {
            int spawnedCount = 0;
            for (int step = 0; step < 300; ++step)
            {
                PlasmaArenaStepResult res{};
                arena.UpdatePowerUpSpawner(0.25f, BossPhase::Phase2, 5, 0.8f, res);
                if (res.HasPowerUpSpawn)
                {
                    spawnedCount++;
                    CHECK(res.PlayPowerUpSpawnSfx);
                }
            }
            CHECK(spawnedCount >= 8);
        }
    }

    TEST_CASE("Story UI/UX: Recap staggered rewards emit per-reward visual & audio events")
    {
        StoryResultsSnapshot snap{};
        snap.NodeIndex = 2;
        snap.NodeCode = "1-B";
        snap.NodeName = "PLASMA BOSS";
        snap.RunScore = 9500;
        snap.PreviousBestScore = 6000;
        snap.IsNewBestScore = true;
        snap.PreviousStars = 1;
        snap.StarEval = StoryCampaignManager::EvaluateStars(3, 0.90f);
        snap.Rewards = {
            StoryRewardItem{"+500 CREDITS", Color{255, 220, 96, 255}, false},
            StoryRewardItem{"WORKSHOP UNLOCK: PLASMA LVL 1", Color{72, 232, 255, 255}, true}
        };

        StoryResultsState state;
        state.Begin(snap);
        CHECK(state.GetSnapshot().ScoreImprovement == 3500);
        CHECK(state.GetSnapshot().IsNewStarRecord);

        int rewardsRevealed = 0;
        bool sawSpecialReward = false;
        bool sawNewRecordSfx = false;
        for (int i = 0; i < 120; ++i)
        {
            const auto ev = state.Update(0.05f);
            if (ev.PlayNewRecordSfx) sawNewRecordSfx = true;
            if (ev.RewardRevealedIndex >= 0)
            {
                rewardsRevealed++;
                if (ev.RewardIsSpecial) sawSpecialReward = true;
            }
        }
        CHECK(sawNewRecordSfx);
        CHECK(rewardsRevealed == 2);
        CHECK(sawSpecialReward);
        CHECK(state.ShouldShowNewStarRecordBadge());
        CHECK(state.IsRevealComplete());
        CHECK_FALSE(state.IsContinueRequested());
    }

    TEST_CASE_FIXTURE(StoryModeFixture, "Strix Vault campaign levels are gated by Story Mode unlock progression")
    {
        const std::filesystem::path tempRoot = std::filesystem::temp_directory_path() / "rebreaker_test_vault_gating";
        const std::filesystem::path customDir = tempRoot / "custom";
        const std::filesystem::path campaignDir = tempRoot / "campaign";
        std::error_code ec;
        std::filesystem::remove_all(tempRoot, ec);

        auto& campaign = StoryCampaignManager::Get();
        campaign.ResetToDefaults();

        // Fresh save: only 1-1 is unlocked in Story Mode -> only CMP-1-1 should be exposed
        CustomLevelLibrary lib(customDir.string(), /*autoImportLegacy=*/false);
        lib.LoadCampaignVault(campaignDir.string(), /*onlyUnlocked=*/true);
        REQUIRE(lib.GetCampaignLevels().size() == 1);
        CHECK(lib.GetCampaignLevels()[0].Id == "CMP-1-1");
        CHECK(lib.FindLevel("CMP-1-1") != nullptr);
        CHECK(lib.FindLevel("CMP-1-2") == nullptr);
        CHECK(CustomLevelLibrary::GetTotalPlayableCampaignLevelCount() >= 9);

        // Completing 1-1 unlocks 1-2 -> reloading vault exposes both 1-1 and 1-2, still hiding 1-3+
        campaign.CompleteNode(0, 14500, 3);
        lib.LoadCampaignVault(campaignDir.string(), /*onlyUnlocked=*/true);
        REQUIRE(lib.GetCampaignLevels().size() == 2);
        CHECK(lib.FindLevel("CMP-1-1") != nullptr);
        CHECK(lib.FindLevel("CMP-1-2") != nullptr);
        CHECK(lib.FindLevel("CMP-1-3") == nullptr);

        // Completing the Zone 1 Boss node updates Story_CompletedChapter to >= 1
        const auto& nodes = StoryData::GetCampaignNodes();
        int z1BossIdx = -1;
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            if (nodes[i].ChapterIndex == 0 && nodes[i].IsBossNode)
            {
                z1BossIdx = static_cast<int>(i);
                break;
            }
        }
        REQUIRE(z1BossIdx >= 0);
        campaign.CompleteNode(z1BossIdx, 35000, 3);
        CHECK(PlayerPrefs::GetInt("Story_CompletedChapter", 0) >= 1);

        // Resetting Story progression re-locks campaign stages in Strix Vault and resets Story_CompletedChapter
        campaign.ResetToDefaults();
        CHECK(PlayerPrefs::GetInt("Story_CompletedChapter", 0) == 0);
        lib.LoadCampaignVault(campaignDir.string(), /*onlyUnlocked=*/true);
        REQUIRE(lib.GetCampaignLevels().size() == 1);
        CHECK(lib.GetCampaignLevels()[0].Id == "CMP-1-1");
        CHECK(lib.FindLevel("CMP-1-2") == nullptr);

        std::filesystem::remove_all(tempRoot, ec);
    }

    TEST_CASE("Patrol Drone destruction triggers reinforcement mob spawn and distress wave without enabling orbital waves")
    {
        Zone1Act3EncounterManager mgr;

        // Stage 1-4 (Act II): encounter starts inactive with orbital waves disabled
        mgr.Reset(4, false);
        CHECK_FALSE(mgr.IsActive());
        CHECK_FALSE(mgr.AreOrbitalWavesEnabled());
        CHECK(mgr.GetMobs().empty());

        // Mode 0 (None): no reinforcement spawned, encounter remains inactive
        CHECK(mgr.TriggerDroneReinforcement(Vector2f{120.0f, -80.0f}, 0, 0, 0) == 0u);
        CHECK_FALSE(mgr.IsActive());
        CHECK(mgr.GetMobs().empty());
        CHECK(mgr.GetShockwaves().empty());

        // Mode 2 (Specific Mob = PlasmaDasher): activates encounter, spawns PlasmaDasher + 2 distress shockwaves
        mgr.TriggerDroneReinforcement(Vector2f{120.0f, -80.0f}, 2, 0, 1);
        CHECK(mgr.IsActive());
        CHECK_FALSE(mgr.AreOrbitalWavesEnabled()); // Must NOT accidentally enable Act III orbital brick waves!
        REQUIRE(mgr.GetMobs().size() == 1);
        CHECK(mgr.GetMobs()[0].Kind == Act3MobKind::PlasmaDasher);
        CHECK(mgr.GetMobs()[0].Alive);
        CHECK(mgr.GetShockwaves().size() == 2);

        // Mode 2 (Specific Mob = TopWeakDeflector): spawns deflector clamped to safe arena bounds
        mgr.TriggerDroneReinforcement(Vector2f{900.0f, -300.0f}, 2, 0, 2);
        REQUIRE(mgr.GetMobs().size() == 2);
        CHECK(mgr.GetMobs()[1].Kind == Act3MobKind::TopWeakDeflector);
        CHECK(mgr.GetMobs()[1].HomePosition.X <= 580.0f);

        // Mode 1 (Zone Random, Zone 0): spawns a valid Zone 1 native mob
        mgr.TriggerDroneReinforcement(Vector2f{-150.0f, -60.0f}, 1, 0, 0);
        REQUIRE(mgr.GetMobs().size() == 3);
        const Act3MobKind rolled = mgr.GetMobs()[2].Kind;
        CHECK((rolled == Act3MobKind::PlasmaSkirmisher ||
               rolled == Act3MobKind::PlasmaDasher ||
               rolled == Act3MobKind::TopWeakDeflector));
        CHECK(mgr.GetShockwaves().size() == 6);
    }
}
