#include <doctest/doctest.h>
#include "Core/AchievementManager.h"
#include "Core/LoreManager.h"
#include "Core/ProfileManager.h"
#include "Core/PlayerPrefs.h"
#include "LevelManager.h"
#include "LeaderboardManager.h"
#include "PowerUps/PowerUpConfig.h"
#include "Graphics/CosmeticRenderer.h"
#include "UI/ProfileGarageState.h"
#include "UI/ProfileGarageInput.h"
#include "UI/ProfileGarageLayout.h"
#include "Core/InputManager.h"
#include <filesystem>

struct ProfileCustomizationFixture
{
    ProfileCustomizationFixture()
    {
        PlayerPrefs::DeleteAll();
        std::error_code ec;
        std::filesystem::remove(ProfileManager::GetProfileFilePath(), ec);
        std::filesystem::remove(ProfileManager::GetProfileFilePath() + ".tmp", ec);
        ProfileManager::Get().ResetToDefaults();
        PowerUpManager::Get().ResetToDefaults();
    }

    ~ProfileCustomizationFixture()
    {
        PlayerPrefs::DeleteAll();
        ProfileManager::Get().ResetToDefaults();
        PowerUpManager::Get().ResetToDefaults();
        std::error_code ec;
        std::filesystem::remove(ProfileManager::GetProfileFilePath(), ec);
        std::filesystem::remove(ProfileManager::GetProfileFilePath() + ".tmp", ec);
    }
};

TEST_SUITE("Profile Customization Garage & Persistence")
{
    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "Catalog populates all 6 cosmetic categories and required archetypes")
    {
        auto& pm = ProfileManager::Get();

        CHECK(pm.GetCosmeticsBySlot(CosmeticSlot::PrimaryColor).size() >= 12);
        CHECK(pm.GetCosmeticsBySlot(CosmeticSlot::SecondaryColor).size() >= 12);
        CHECK(pm.GetCosmeticsBySlot(CosmeticSlot::PaddleSkin).size() >= 5);
        CHECK(pm.GetCosmeticsBySlot(CosmeticSlot::BallSkin).size() >= 5);
        CHECK(pm.GetCosmeticsBySlot(CosmeticSlot::BallTrail).size() >= 5);
        CHECK(pm.GetCosmeticsBySlot(CosmeticSlot::DeathEffect).size() >= 5);

        // Original classic default skins are preserved & unlocked by default
        CHECK(pm.IsCosmeticUnlocked("paddle_classic_default"));
        CHECK(pm.IsCosmeticUnlocked("ball_classic_default"));
        CHECK(pm.IsCosmeticUnlocked("trail_classic_white"));
        CHECK(pm.IsCosmeticUnlocked("death_classic_default"));
        CHECK(pm.GetEquippedCosmetic(CosmeticSlot::PaddleSkin) == "paddle_classic_default");
        CHECK(pm.GetEquippedCosmetic(CosmeticSlot::BallSkin) == "ball_classic_default");
        CHECK(pm.GetEquippedCosmetic(CosmeticSlot::BallTrail) == "trail_classic_white");
        CHECK(pm.GetEquippedCosmetic(CosmeticSlot::DeathEffect) == "death_classic_default");
        CHECK(pm.GetEquippedPaddleSkinStyle() == PaddleSkinStyle::ClassicSprite);
        CHECK(pm.GetEquippedBallSkinStyle() == BallSkinStyle::ClassicSprite);
        CHECK(pm.GetEquippedTrailStyle() == TrailStyle::ClassicWhite);
        CHECK(pm.GetEquippedDeathEffectStyle() == DeathEffectStyle::ClassicMinimal);

        // Required paddle archetypes: Classic Default + Cyber, Neon, Retro Wood, Golden, Steampunk
        CHECK(ProfileManager::ResolvePaddleSkinStyle("paddle_classic_default") == PaddleSkinStyle::ClassicSprite);
        CHECK(ProfileManager::ResolvePaddleSkinStyle("paddle_neon_cyan") == PaddleSkinStyle::Cyber);
        CHECK(ProfileManager::ResolvePaddleSkinStyle("paddle_neon_pulse") == PaddleSkinStyle::Neon);
        CHECK(ProfileManager::ResolvePaddleSkinStyle("paddle_retro_wood") == PaddleSkinStyle::RetroWood);
        CHECK(ProfileManager::ResolvePaddleSkinStyle("paddle_gold_plating") == PaddleSkinStyle::Golden);
        CHECK(ProfileManager::ResolvePaddleSkinStyle("paddle_steampunk") == PaddleSkinStyle::Steampunk);
        CHECK(ProfileManager::ResolvePaddleSkinStyle("paddle_obsidian") == PaddleSkinStyle::VoidObsidian);
        CHECK(ProfileManager::ResolvePaddleSkinStyle("paddle_prism_wing") == PaddleSkinStyle::PrismStriker);

        // Required particle trail styles: Classic White + Ribbon, Stardust, Flame, Matrix Binary, Rainbow
        CHECK(ProfileManager::ResolveTrailStyle("trail_classic_white") == TrailStyle::ClassicWhite);
        CHECK(ProfileManager::ResolveTrailStyle("trail_plasma_blue") == TrailStyle::Ribbon);
        CHECK(ProfileManager::ResolveTrailStyle("trail_stardust") == TrailStyle::Stardust);
        CHECK(ProfileManager::ResolveTrailStyle("trail_inferno_sparks") == TrailStyle::Flame);
        CHECK(ProfileManager::ResolveTrailStyle("trail_matrix_binary") == TrailStyle::MatrixBinary);
        CHECK(ProfileManager::ResolveTrailStyle("trail_rainbow_warp") == TrailStyle::Rainbow);
        CHECK(ProfileManager::ResolveTrailStyle("trail_void_lightning") == TrailStyle::ArcPulse);
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "Shop purchase unlocks cosmetic, deducts credits, and rejects insufficient funds or achievement items")
    {
        auto& pm = ProfileManager::Get();
        auto& pum = PowerUpManager::Get();

        // Locked shop item cannot be bought with 0 credits
        CHECK_FALSE(pm.IsCosmeticUnlocked("paddle_steampunk"));
        CHECK_FALSE(pm.UnlockCosmetic("paddle_steampunk"));

        // Achievement-locked item cannot be bought with credits even with plenty of coins
        pum.AddCoins(5000);
        CHECK_FALSE(pm.IsCosmeticUnlocked("paddle_prism_wing"));
        CHECK_FALSE(pm.UnlockCosmetic("paddle_prism_wing"));
        CHECK(pum.GetCoins() == 5000);

        // Purchase Steampunk Brass paddle (650 CR) & Matrix Binary trail (550 CR)
        const CosmeticItem* steampunk = pm.GetCosmeticById("paddle_steampunk");
        REQUIRE(steampunk != nullptr);
        CHECK(steampunk->UnlockType == CosmeticUnlockType::Shop);
        CHECK(steampunk->Price > 0);

        const int coinsBefore = pum.GetCoins();
        CHECK(pm.UnlockCosmetic("paddle_steampunk"));
        CHECK(pm.IsCosmeticUnlocked("paddle_steampunk"));
        CHECK(pum.GetCoins() == coinsBefore - steampunk->Price);

        pm.EquipCosmetic(CosmeticSlot::PaddleSkin, "paddle_steampunk");
        CHECK(pm.GetEquippedCosmetic(CosmeticSlot::PaddleSkin) == "paddle_steampunk");
        CHECK(pm.GetEquippedPaddleSkinStyle() == PaddleSkinStyle::Steampunk);
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "Achievement milestones track live progress and auto-unlock cosmetics")
    {
        auto& pm = ProfileManager::Get();

        // Initially locked with 0 progress
        CHECK_FALSE(pm.IsCosmeticUnlocked("paddle_prism_wing"));
        const auto progBefore = pm.GetCosmeticMilestoneProgress("paddle_prism_wing");
        CHECK(progBefore.Current == 0);
        CHECK(progBefore.Target == 10);
        CHECK(progBefore.GetRatio() == doctest::Approx(0.0f));

        // Simulate Endless Mode run reaching wave 10 and high score (auto-evaluates milestones)
        pm.RecordEndlessRun(320.0f, 10, 35000);
        pm.AddLifetimeScore(35000);
        CHECK(pm.IsCosmeticUnlocked("paddle_prism_wing"));
        CHECK(pm.IsCosmeticUnlocked("trail_void_lightning"));
        CHECK(pm.IsCosmeticUnlocked("death_nova_implosion"));

        // Verify explicit EvaluateAchievementUnlocks unlocks campaign stage milestones
        CHECK_FALSE(pm.IsCosmeticUnlocked("color_pri_ice"));
        CHECK_FALSE(pm.IsCosmeticUnlocked("color_sec_crimson"));
        PlayerPrefs::SetInt("HighestClearedLevel", 3);
        const int newlyUnlocked = pm.EvaluateAchievementUnlocks();
        CHECK(newlyUnlocked >= 2);
        CHECK(pm.IsCosmeticUnlocked("color_pri_ice"));
        CHECK(pm.IsCosmeticUnlocked("color_sec_crimson"));

        const auto progAfter = pm.GetCosmeticMilestoneProgress("paddle_prism_wing");
        CHECK(progAfter.IsAchieved());
        CHECK(progAfter.GetRatio() == doctest::Approx(1.0f));
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "Selected customizations persist atomically in profile.json across reload")
    {
        auto& pm = ProfileManager::Get();
        auto& pum = PowerUpManager::Get();
        pum.AddCoins(3000);

        pm.SetUsername("GD_PILOT");
        REQUIRE(pm.UnlockCosmetic("paddle_retro_wood"));
        REQUIRE(pm.UnlockCosmetic("trail_matrix_binary"));
        REQUIRE(pm.UnlockCosmetic("ball_sawblade"));
        REQUIRE(pm.UnlockCosmetic("death_pixel_shatter"));
        pm.GrantCosmetic("death_matrix_glitch");

        pm.EquipCosmetic(CosmeticSlot::PrimaryColor, "color_pri_lime");
        pm.EquipCosmetic(CosmeticSlot::SecondaryColor, "color_sec_gold");
        pm.EquipCosmetic(CosmeticSlot::PaddleSkin, "paddle_retro_wood");
        pm.EquipCosmetic(CosmeticSlot::BallSkin, "ball_sawblade");
        pm.EquipCosmetic(CosmeticSlot::BallTrail, "trail_matrix_binary");
        pm.EquipCosmetic(CosmeticSlot::DeathEffect, "death_matrix_glitch");
        pm.SaveProfile();

        REQUIRE(std::filesystem::exists(ProfileManager::GetProfileFilePath()));

        // Wipe PlayerPrefs in memory to prove reload comes from profile.json
        PlayerPrefs::DeleteAll();
        pm.LoadProfile();

        CHECK(pm.GetUsername() == "GD_PILOT");
        CHECK(pm.IsCosmeticUnlocked("paddle_retro_wood"));
        CHECK(pm.IsCosmeticUnlocked("trail_matrix_binary"));
        CHECK(pm.IsCosmeticUnlocked("ball_sawblade"));
        CHECK(pm.IsCosmeticUnlocked("death_pixel_shatter"));
        CHECK(pm.IsCosmeticUnlocked("death_matrix_glitch"));
        CHECK(pm.GetEquippedCosmetic(CosmeticSlot::PrimaryColor) == "color_pri_lime");
        CHECK(pm.GetEquippedCosmetic(CosmeticSlot::SecondaryColor) == "color_sec_gold");
        CHECK(pm.GetEquippedPaddleSkinStyle() == PaddleSkinStyle::RetroWood);
        CHECK(pm.GetEquippedBallSkinStyle() == BallSkinStyle::NeonSawblade);
        CHECK(pm.GetEquippedTrailStyle() == TrailStyle::MatrixBinary);
        CHECK(pm.GetEquippedDeathEffectStyle() == DeathEffectStyle::MatrixGlitch);
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "CosmeticRenderer trail configs and explosion pool lifecycle work cleanly")
    {
        const Color pri{0, 230, 255, 255};
        const Color sec{255, 220, 60, 255};

        const TrailConfig classicWhite = CosmeticRenderer::BuildTrailConfig(TrailStyle::ClassicWhite, pri, sec);
        CHECK(classicWhite.CosmeticId == TrailCosmeticId::DefaultNeon);
        CHECK(classicWhite.Shape == TrailShape::Ribbon);

        const TrailConfig ribbon = CosmeticRenderer::BuildTrailConfig(TrailStyle::Ribbon, pri, sec);
        CHECK(ribbon.Shape == TrailShape::Ribbon);

        const TrailConfig stardust = CosmeticRenderer::BuildTrailConfig(TrailStyle::Stardust, pri, sec);
        CHECK(stardust.Shape == TrailShape::Stardust);

        const TrailConfig flame = CosmeticRenderer::BuildTrailConfig(TrailStyle::Flame, pri, sec);
        CHECK(flame.Shape == TrailShape::Flame);

        const TrailConfig matrix = CosmeticRenderer::BuildTrailConfig(TrailStyle::MatrixBinary, pri, sec);
        CHECK(matrix.Shape == TrailShape::MatrixBinary);

        const TrailConfig rainbow = CosmeticRenderer::BuildTrailConfig(TrailStyle::Rainbow, pri, sec);
        CHECK(rainbow.CosmeticId == TrailCosmeticId::Rainbow);

        CosmeticExplosionPool pool;
        CHECK(pool.GetActiveCount() == 0);
        pool.Spawn(Vector2f{0.0f, 0.0f}, DeathEffectStyle::ClassicMinimal, pri, sec, 1.0f);
        pool.Spawn(Vector2f{100.0f, 50.0f}, DeathEffectStyle::MatrixGlitch, pri, sec, 1.0f);
        pool.Spawn(Vector2f{-50.0f, 20.0f}, DeathEffectStyle::ShockwaveRing, pri, sec, 1.2f);
        CHECK(pool.GetActiveCount() == 3);

        pool.Update(0.15f);
        CHECK(pool.GetActiveCount() == 3);

        // Advance well past max duration -> bursts expire cleanly
        for (int i = 0; i < 30; ++i)
        {
            pool.Update(0.05f);
        }
        CHECK(pool.GetActiveCount() == 0);
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "ProfileGarageState uses 2x4 grid and paginates within active category without switching tabs")
    {
        ProfileGarageState state;
        state.Initialize();

        CHECK(ProfileGarageState::kTabCount == 4);
        CHECK(ProfileGarageState::kSideButtonCount == 3);
        CHECK(ProfileGarageState::kGridCols == 4);
        CHECK(ProfileGarageState::kGridRows == 2);
        CHECK(ProfileGarageState::kItemsPerPage == 8);
        CHECK(state.GetActiveTab() == 0);
        CHECK(state.GetActiveSlot() == CosmeticSlot::PaddleSkin);
        CHECK(state.GetCurrentPage() == 0);
        CHECK(state.GetPageItemCount() <= ProfileGarageState::kItemsPerPage);
        CHECK(state.GetPageItemCount() > 0);

        const int initialTab = state.GetActiveTab();
        state.NextPage();
        CHECK(state.GetActiveTab() == initialTab);
        CHECK(state.GetActiveSlot() == CosmeticSlot::PaddleSkin);

        state.PrevPage();
        CHECK(state.GetActiveTab() == initialTab);
        CHECK(state.GetCurrentPage() == 0);

        CHECK(state.SwitchTab(1));
        CHECK(state.GetActiveSlot() == CosmeticSlot::BallSkin);
        CHECK(state.GetCurrentPage() == 0);

        state.SetSelectedIndex(2);
        CHECK_FALSE(state.GetInspectedItem()->Unlocked);
        state.NotifySelectedLockedItem();
        CHECK_FALSE(state.GetToastText().empty());
        CHECK(state.ActivateSelectedItem() == ProfileActionResult::InsufficientFunds);

        PowerUpManager::Get().AddCoins(1000);
        CHECK(state.ActivateSelectedItem() == ProfileActionResult::UnlockedAndEquipped);
        CHECK(state.GetInspectedItem()->Unlocked);
    }

    TEST_CASE("ProfileGarageLayout centers 3 action buttons above 4 tabs and flanks inline stats panels without overlap")
    {
        const Vector2f view{1920.0f, 1080.0f};
        const UIRect back = ProfileGarageLayout::GetBackButtonRect(view);
        const UIRect nick = ProfileGarageLayout::GetNicknameRect(view);
        const UIRect statsLeft = ProfileGarageLayout::GetProfileStatsLeftRect(view);
        const UIRect statsRight = ProfileGarageLayout::GetProfileStatsRightRect(view);
        const UIRect showcase = ProfileGarageLayout::GetShowcaseBounds(view);
        const UIRect action0 = ProfileGarageLayout::GetSideButtonRect(0, view);
        const UIRect action1 = ProfileGarageLayout::GetSideButtonRect(1, view);
        const UIRect action2 = ProfileGarageLayout::GetSideButtonRect(2, view);
        const UIRect tab0 = ProfileGarageLayout::GetTabRect(0, view);
        const UIRect tab3 = ProfileGarageLayout::GetTabRect(3, view);
        const UIRect drawer = ProfileGarageLayout::GetDrawerRect(view);
        const UIRect pills = ProfileGarageLayout::GetPageIndicatorRect(0, 2, view);
        const UIRect leftArrow = ProfileGarageLayout::GetPageArrowRect(false, view);
        const UIRect rightArrow = ProfileGarageLayout::GetPageArrowRect(true, view);
        const UIRect colorModal = ProfileGarageLayout::GetColorModalRect(view);

        CHECK(action0.Center.Y == doctest::Approx(action1.Center.Y));
        CHECK(action1.Center.Y == doctest::Approx(action2.Center.Y));
        CHECK(action1.Center.X == doctest::Approx(0.0f));
        CHECK(action0.Center.X == doctest::Approx(-action2.Center.X));
        CHECK(action0.Right() < action1.Left());
        CHECK(action1.Right() < action2.Left());

        CHECK(tab0.Center.Y == doctest::Approx(tab3.Center.Y));
        CHECK(tab0.Center.X == doctest::Approx(-tab3.Center.X));

        CHECK(nick.Center.Y > back.Center.Y);
        CHECK(nick.Bottom() < showcase.Top());
        CHECK(showcase.Bottom() < action0.Top());
        CHECK(action0.Bottom() < tab0.Top());
        CHECK(tab0.Bottom() < drawer.Top());
        CHECK(drawer.Bottom() < pills.Top());

        CHECK(std::abs((nick.Top() + pills.Bottom()) * 0.5f) <= 15.0f);
        CHECK(colorModal.Center.X == doctest::Approx(0.0f));
        CHECK(colorModal.Center.Y == doctest::Approx(0.0f));

        CHECK(leftArrow.Center.Y == doctest::Approx(drawer.Center.Y));
        CHECK(rightArrow.Center.Y == doctest::Approx(drawer.Center.Y));
        CHECK(leftArrow.Size.X == doctest::Approx(leftArrow.Size.Y));

        CHECK(statsLeft.Center.X == doctest::Approx(-statsRight.Center.X));
        CHECK(statsLeft.Center.Y == doctest::Approx(statsRight.Center.Y));
        CHECK(statsLeft.Top() > back.Bottom());
        CHECK(statsLeft.Bottom() < drawer.Top());
        CHECK(statsLeft.Right() < tab0.Left());
        CHECK(statsLeft.Right() < nick.Left());
        CHECK(statsLeft.Right() < showcase.Left());
        CHECK(statsRight.Left() > tab3.Right());
        CHECK(statsRight.Left() > nick.Right());
        CHECK(statsRight.Left() > showcase.Right());

        const Vector2f view720{1280.0f, 720.0f};
        const UIRect back720 = ProfileGarageLayout::GetBackButtonRect(view720);
        const UIRect drawer720 = ProfileGarageLayout::GetDrawerRect(view720);
        const UIRect tab0720 = ProfileGarageLayout::GetTabRect(0, view720);
        const UIRect left720 = ProfileGarageLayout::GetProfileStatsLeftRect(view720);
        const UIRect right720 = ProfileGarageLayout::GetProfileStatsRightRect(view720);
        CHECK(left720.Top() > back720.Bottom());
        CHECK(left720.Bottom() < drawer720.Top());
        CHECK(left720.Right() < tab0720.Left());
        CHECK(left720.Left() > -view720.X * 0.5f);
        CHECK(right720.Right() < view720.X * 0.5f);
    }

    TEST_CASE("ProfileGarageLayout places RESET DATA button and confirmation modal cleanly without overlap")
    {
        for (const Vector2f view : {Vector2f{1920.0f, 1080.0f}, Vector2f{1280.0f, 720.0f}})
        {
            const UIRect back = ProfileGarageLayout::GetBackButtonRect(view);
            const UIRect resetBtn = ProfileGarageLayout::GetResetDataButtonRect(view);
            const UIRect nick = ProfileGarageLayout::GetNicknameRect(view);
            const UIRect credits = ProfileGarageLayout::GetCreditsHudRect(view);
            const UIRect statsLeft = ProfileGarageLayout::GetProfileStatsLeftRect(view);

            // Clean placement on the top HUD row to the right of Back, never overlapping nickname or stats panel
            CHECK(resetBtn.Left() > back.Right());
            CHECK(resetBtn.Right() < nick.Left());
            CHECK(resetBtn.Right() < credits.Left());
            CHECK(resetBtn.Bottom() < statsLeft.Top());
            CHECK(resetBtn.Center.Y == doctest::Approx(back.Center.Y));
            CHECK(resetBtn.Top() > -view.Y * 0.5f);

            // Reset Confirmation Modal centered with cleanly separated CANCEL / CONFIRM buttons inside modal bounds
            const UIRect modal = ProfileGarageLayout::GetResetModalRect(view);
            const UIRect cancelBtn = ProfileGarageLayout::GetResetModalCancelRect(view);
            const UIRect confirmBtn = ProfileGarageLayout::GetResetModalConfirmRect(view);
            CHECK(modal.Center.X == doctest::Approx(0.0f));
            CHECK(modal.Center.Y == doctest::Approx(0.0f));
            CHECK(cancelBtn.Center.Y == doctest::Approx(confirmBtn.Center.Y));
            CHECK(cancelBtn.Center.X == doctest::Approx(-confirmBtn.Center.X));
            CHECK(cancelBtn.Right() < confirmBtn.Left());
            CHECK(cancelBtn.Left() > modal.Left());
            CHECK(confirmBtn.Right() < modal.Right());
            CHECK(confirmBtn.Bottom() < modal.Bottom());
        }
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "ProfileGarageState reset data modal cancels safely and confirming performs full persisted state wipe")
    {
        auto& pm = ProfileManager::Get();
        auto& am = AchievementManager::Get();
        auto& pum = PowerUpManager::Get();
        auto& lore = LoreManager::Get();

        // Populate rich progression across every persisted manager
        pum.AddCoins(4200);
        pum.SetLevel(PowerUpType::MultiBall, 4);
        pum.SaveToPrefs();

        pm.SetUsername("PILOT_ZERO");
        pm.AddLifetimeScore(75000);
        pm.AddLifetimeCredits(4200);
        pm.SetUltimateLevel(UltimateAbilityType::PlasmaOrb, 3);
        pm.SetEquippedUltimate(UltimateAbilityType::DiscoBall);
        pm.RecordEndlessRun(615.0f, 12, 42000);
        pm.SetEndlessPerkLevel(EndlessPerkType::StartingLives, 2);
        REQUIRE(pm.UnlockCosmetic("paddle_steampunk"));
        pm.EquipCosmetic(CosmeticSlot::PaddleSkin, "paddle_steampunk");
        pm.EquipCosmetic(CosmeticSlot::PrimaryColor, "color_pri_gold");
        pm.SaveProfile();

        am.SetTrackingEnabled(true);
        am.NotifyKonamiCodeActivated();
        am.NotifyStageCleared(5, 3);
        REQUIRE(am.GetUnlockedCount() >= 2);

        lore.UnlockLore("lore_ch1");
        REQUIRE(lore.GetUnlockedCount() >= 1);

        LevelManager lm;
        lm.UnlockLevel(6);
        lm.SetHighestClearedLevel(5);
        lm.SetHighScoreForLevel(1, 18500);

        LeaderboardManager lb;
        lb.AddEntry("PILOT_ZERO", 75000, 6);
        REQUIRE(lb.GetEntries().front().Name == "PILOT_ZERO");

        PlayerPrefs::SetInt("HighScore", 75000);
        PlayerPrefs::SetInt("Story_CompletedChapter", 3);
        PlayerPrefs::Save();

        ProfileGarageState state;
        state.Initialize();

        // Step 1: Opening and cancelling modal must leave all player data intact
        CHECK_FALSE(state.IsResetModalOpen());
        state.OpenColorModal(0);
        CHECK(state.IsColorModalOpen());
        state.OpenResetModal();
        CHECK(state.IsResetModalOpen());
        CHECK(state.IsAnyModalOpen());
        CHECK_FALSE(state.IsColorModalOpen());

        state.CloseResetModal();
        CHECK_FALSE(state.IsResetModalOpen());
        CHECK(pm.GetUsername() == "PILOT_ZERO");
        CHECK(am.GetUnlockedCount() >= 2);

        // Step 2: Confirming reset performs a complete factory wipe & persists to disk
        state.OpenResetModal();
        state.ConfirmResetData();

        CHECK_FALSE(state.IsResetModalOpen());
        CHECK_FALSE(state.GetToastText().empty());
        CHECK(state.GetNicknameBuffer() == "PLAYER");

        // Verify in-memory state across all managers
        CHECK(pm.GetUsername() == "PLAYER");
        CHECK(pm.GetLifetimeScore() == 0u);
        CHECK(pm.GetLifetimeCredits() == 0u);
        CHECK(pm.GetEndlessHighScore() == 0u);
        CHECK(pm.GetEndlessBestWaves() == 0);
        CHECK(pm.GetEndlessTotalRuns() == 0);
        CHECK(pm.GetEndlessPerkLevel(EndlessPerkType::StartingLives) == 0);
        CHECK(pm.GetEquippedUltimate() == UltimateAbilityType::None);
        CHECK_FALSE(pm.HasEquippedUltimate());
        CHECK(pm.GetUltimateLevel(UltimateAbilityType::PlasmaOrb) == 1);
        CHECK_FALSE(pm.IsCosmeticUnlocked("paddle_steampunk"));
        CHECK(pm.GetEquippedCosmetic(CosmeticSlot::PaddleSkin) == ProfileManager::GetDefaultCosmeticId(CosmeticSlot::PaddleSkin));
        CHECK(pm.GetEquippedCosmetic(CosmeticSlot::PrimaryColor) == ProfileManager::GetDefaultCosmeticId(CosmeticSlot::PrimaryColor));

        CHECK(pum.GetCoins() == 0);
        CHECK(pum.GetPersistedLevel(PowerUpType::MultiBall) == 1);

        CHECK(am.GetUnlockedCount() == 0);
        CHECK(am.GetCompletionPercentage() == doctest::Approx(0.0f));
        CHECK(am.GetTotalBricksDestroyed() == 0);
        CHECK_FALSE(am.IsUnlocked("secret_konami"));
        CHECK_FALSE(am.HasPendingToast());

        CHECK(lore.GetUnlockedCount() == 0);

        LevelManager lmAfter;
        lmAfter.LoadFromPrefs();
        CHECK(lmAfter.GetUnlockedLevel() == 1);
        CHECK(lmAfter.GetHighestClearedLevel() == 0);
        CHECK(lmAfter.GetHighScoreForLevel(1) == 0u);

        LeaderboardManager lbAfter;
        lbAfter.Load();
        REQUIRE_FALSE(lbAfter.GetEntries().empty());
        CHECK(lbAfter.GetEntries().front().Name == "---");
        CHECK(lbAfter.GetEntries().front().Score == 0u);

        CHECK(PlayerPrefs::GetInt("HighScore", 0) == 0);
        CHECK(PlayerPrefs::GetInt("Story_CompletedChapter", 0) == 0);

        // Verify disk persistence survives a full cold reload from PlayerPrefs & profile.json
        PlayerPrefs::Load();
        pm.LoadProfile();
        CHECK(pm.GetUsername() == "PLAYER");
        CHECK(pm.GetLifetimeScore() == 0u);
        CHECK_FALSE(pm.IsCosmeticUnlocked("paddle_steampunk"));
        CHECK(am.GetUnlockedCount() == 0);
        CHECK_FALSE(am.IsUnlocked("secret_konami"));
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "Customized username survives stale default profile.json and matches 16-char leaderboard limit")
    {
        auto& pm = ProfileManager::Get();
        pm.ResetToDefaults();
        pm.SaveProfile(); // profile.json now has username = "PLAYER"

        // Simulate PlayerPrefs having a newer customized username while profile.json still holds "PLAYER"
        PlayerPrefs::SetString("PlayerProfile_Username", "COMMANDER_NOA_16");
        PlayerPrefs::Save();

        pm.LoadProfile();
        CHECK(pm.GetUsername() == "COMMANDER_NOA_16");
        CHECK(LeaderboardManager::SanitizeName(pm.GetUsername()) == "COMMANDER_NOA_16");
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "ConfirmResetData preserves hardware and comfort settings while wiping progression")
    {
        PlayerPrefs::SetBool("FirstLaunchInitialized", true);
        PlayerPrefs::SetString("KeyboardLayout", "AZERTY");
        PlayerPrefs::SetString("DisplayMode", "Borderless");
        PlayerPrefs::SetInt("ResolutionWidth", 2560);
        PlayerPrefs::SetInt("ResolutionHeight", 1440);
        PlayerPrefs::SetFloat("MasterVolume", 55.0f);
        PlayerPrefs::Save();

        ProfileManager::Get().SetUsername("ACE_PILOT");
        ProfileGarageState state;
        state.Initialize();
        state.OpenResetModal();
        state.ConfirmResetData();

        // Progression & profile wiped
        CHECK(ProfileManager::Get().GetUsername() == "PLAYER");

        // Hardware & comfort preferences preserved
        CHECK(PlayerPrefs::GetBool("FirstLaunchInitialized", false));
        CHECK(PlayerPrefs::GetString("KeyboardLayout", "") == "AZERTY");
        CHECK(PlayerPrefs::GetString("DisplayMode", "") == "Borderless");
        CHECK(PlayerPrefs::GetInt("ResolutionWidth", 0) == 2560);
        CHECK(PlayerPrefs::GetInt("ResolutionHeight", 0) == 1440);
        CHECK(PlayerPrefs::GetFloat("MasterVolume", 0.0f) == doctest::Approx(55.0f));
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "Gamepad navigation works end-to-end across Profile Garage and InputManager triggers/sticks")
    {
        InputManager input;
        input.SetJoystickConnected(0, true);

        // 1. Right stick X/Y and LT/RT trigger edge detection
        input.Update();
        input.SetJoystickAxis(0, 4, 80.0f);  // Right stick X right
        input.SetJoystickAxis(0, 5, -80.0f); // Right stick Y up
        input.SetJoystickAxis(0, 2, 75.0f);  // RT pressed
        CHECK(input.GetGamepadRightStickX(0) > 0.5f);
        CHECK(input.GetGamepadRightStickY(0) < -0.5f);
        CHECK(input.IsGamepadRightStickRightTriggered(0));
        CHECK(input.IsGamepadRightStickUpTriggered(0));
        CHECK(input.IsGamepadRightTriggerActive(0));
        CHECK(input.IsGamepadRightTriggerTriggered(0));
        CHECK_FALSE(input.IsGamepadLeftTriggerActive(0));

        // Next frame still held -> edge triggers must clear
        input.Update();
        CHECK_FALSE(input.IsGamepadRightTriggerTriggered(0));
        CHECK(input.IsGamepadRightTriggerActive(0));

        // 2. ProfileGarageInput gamepad tab switching (RB), item selection (D-Pad/Stick Right + A), Color Modal (Y + B), Return (B)
        ProfileGarageState state;
        state.Initialize();
        const Vector2f viewSize{1920.0f, 1080.0f};
        const Vector2f offscreenMouse{-5000.0f, -5000.0f};

        // Reset axes
        input.SetJoystickAxis(0, 4, 0.0f);
        input.SetJoystickAxis(0, 5, 0.0f);
        input.SetJoystickAxis(0, 2, 0.0f);
        input.Update();

        // Press RB (button 5) -> switch from Paddle tab (0) to Ball tab (1)
        input.SetJoystickButton(0, 5, true);
        auto res = ProfileGarageInput::Process(state, input, viewSize, offscreenMouse);
        CHECK(state.GetActiveTab() == 1);
        CHECK(res.PlaySwitchSfx);

        // Release RB, press Y (button 3) -> open Color Picker modal
        input.Update();
        input.SetJoystickButton(0, 5, false);
        input.SetJoystickButton(0, 3, true);
        res = ProfileGarageInput::Process(state, input, viewSize, offscreenMouse);
        CHECK(state.IsColorModalOpen());

        // Release Y, press B (button 1) -> close Color Picker modal
        input.Update();
        input.SetJoystickButton(0, 3, false);
        input.SetJoystickButton(0, 1, true);
        res = ProfileGarageInput::Process(state, input, viewSize, offscreenMouse);
        CHECK_FALSE(state.IsColorModalOpen());

        // Release B, press B again -> return to Main Menu
        input.Update();
        input.SetJoystickButton(0, 1, false);
        input.Update();
        input.SetJoystickButton(0, 1, true);
        res = ProfileGarageInput::Process(state, input, viewSize, offscreenMouse);
        CHECK(res.ReturnToMenu);
    }

    TEST_CASE_FIXTURE(ProfileCustomizationFixture, "Secret Mini-Games unlock persistence round-trips cleanly through profile.json and resets on wipe")
    {
        auto& pm = ProfileManager::Get();
        pm.ResetToDefaults();

        CHECK_FALSE(pm.IsMiniGameUnlocked(MiniGameId::SurvivorBricks));
        CHECK_FALSE(pm.IsMiniGameUnlocked(MiniGameId::CrashBall));
        CHECK(pm.GetUnlockedMiniGameCount() == 0);

        // Unlock NOEL26-ETHAN (Survivor Bricks)
        CHECK(pm.UnlockMiniGame(MiniGameId::SurvivorBricks));
        CHECK_FALSE(pm.UnlockMiniGame(MiniGameId::SurvivorBricks)); // idempotent
        CHECK(pm.IsMiniGameUnlocked(MiniGameId::SurvivorBricks));
        CHECK_FALSE(pm.IsMiniGameUnlocked(MiniGameId::CrashBall));
        CHECK(pm.GetUnlockedMiniGameCount() == 1);

        // Reload from profile.json + PlayerPrefs -> Survivor Bricks stays unlocked, Crash Ball stays locked
        pm.LoadProfile();
        CHECK(pm.IsMiniGameUnlocked(MiniGameId::SurvivorBricks));
        CHECK_FALSE(pm.IsMiniGameUnlocked(MiniGameId::CrashBall));
        CHECK(pm.GetUnlockedMiniGameCount() == 1);

        // Unlock NOEL26-TRISTAN (Crash Ball)
        CHECK(pm.UnlockMiniGame(MiniGameId::CrashBall));
        CHECK(pm.GetUnlockedMiniGameCount() == 2);

        pm.LoadProfile();
        CHECK(pm.IsMiniGameUnlocked(MiniGameId::SurvivorBricks));
        CHECK(pm.IsMiniGameUnlocked(MiniGameId::CrashBall));
        CHECK(pm.GetUnlockedMiniGameCount() == 2);

        // Full save reset locks both cartridges again
        pm.ResetToDefaults();
        CHECK_FALSE(pm.IsMiniGameUnlocked(MiniGameId::SurvivorBricks));
        CHECK_FALSE(pm.IsMiniGameUnlocked(MiniGameId::CrashBall));
        CHECK(pm.GetUnlockedMiniGameCount() == 0);
    }
}
