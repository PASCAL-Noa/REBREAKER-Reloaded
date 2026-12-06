#include <doctest/doctest.h>
#include "Core/PlayerPrefs.h"
#include "Core/ProfileManager.h"
#include "Core/SaveNotifier.h"
#include "LeaderboardManager.h"
#include "UI/SaveIndicatorOverlay.h"
#include <cmath>
#include <filesystem>

namespace
{
    struct SaveIndicatorTestScope
    {
        std::filesystem::path TempPrefs;
        std::filesystem::path TempProfile;

        SaveIndicatorTestScope()
        {
            const auto tmp = std::filesystem::temp_directory_path();
            TempPrefs = tmp / "rebreaker_test_save_indicator_prefs.json";
            TempProfile = tmp / "rebreaker_test_save_indicator_profile.json";
            CleanupFiles();

            PlayerPrefs::SetCustomFilePath(TempPrefs.string());
            ProfileManager::SetCustomProfilePath(TempProfile.string());
            PlayerPrefs::DeleteAll();
            SaveNotifier::ResetForTests();
        }

        ~SaveIndicatorTestScope()
        {
            PlayerPrefs::SetCustomFilePath("");
            ProfileManager::SetCustomProfilePath("");
            SaveNotifier::ResetForTests();
            CleanupFiles();
        }

        void CleanupFiles() const
        {
            std::error_code ec;
            std::filesystem::remove(TempPrefs, ec);
            std::filesystem::remove(TempPrefs.string() + ".tmp", ec);
            std::filesystem::remove(TempProfile, ec);
            std::filesystem::remove(TempProfile.string() + ".tmp", ec);
        }
    };
}

TEST_SUITE("Global Save Indicator Overlay")
{
    TEST_CASE("PlayerPrefs, ProfileManager, and LeaderboardManager saves all trigger SaveNotifier and overlay")
    {
        SaveIndicatorTestScope scope;
        SaveIndicatorOverlay overlay;
        overlay.SyncToCurrentSequence();

        CHECK_FALSE(overlay.IsActive());
        CHECK(SaveNotifier::GetSequence() == 0u);

        // 1. PlayerPrefs::Save()
        PlayerPrefs::SetInt("TestSaveIndicatorKey", 42);
        PlayerPrefs::Save();
        const uint64_t seqAfterPrefs = SaveNotifier::GetSequence();
        CHECK(seqAfterPrefs >= 1u);
        CHECK(SaveNotifier::GetLastSource() == SaveSource::PlayerPrefs);

        overlay.Update(1.0f / 60.0f);
        CHECK(overlay.IsActive());
        CHECK(overlay.GetAlpha() > 0.0f);

        // 2. ProfileManager::SaveProfile()
        ProfileManager::Get().SaveProfile();
        const uint64_t seqAfterProfile = SaveNotifier::GetSequence();
        CHECK(seqAfterProfile > seqAfterPrefs);
        CHECK(SaveNotifier::GetLastSource() == SaveSource::Profile);

        overlay.Update(1.0f / 60.0f);
        CHECK(overlay.IsActive());
        CHECK(overlay.GetCoalescedSaveCount() == 2u);

        // 3. LeaderboardManager::Save()
        LeaderboardManager lb;
        lb.Save();
        const uint64_t seqAfterLeaderboard = SaveNotifier::GetSequence();
        CHECK(seqAfterLeaderboard > seqAfterProfile);
        CHECK(SaveNotifier::GetLastSource() == SaveSource::Leaderboard);

        overlay.Update(1.0f / 60.0f);
        CHECK(overlay.IsActive());
        CHECK(overlay.GetCoalescedSaveCount() == 3u);
    }

    TEST_CASE("Smooth 60fps bouncing ball animation holds for ~1.5-2.0s and fades out cleanly")
    {
        SaveIndicatorTestScope scope;
        SaveIndicatorOverlay overlay;
        overlay.SyncToCurrentSequence();

        overlay.TriggerSave();
        CHECK(overlay.IsActive());
        CHECK(overlay.GetAlpha() == doctest::Approx(0.0f));

        const float dt = 1.0f / 60.0f;
        float maxBounceH = 0.0f;
        float minBounceH = 1.0f;

        // Step through fade-in (~0.2s)
        for (int i = 0; i < 12; ++i)
        {
            overlay.Update(dt);
            const float h = overlay.GetBallBounceHeight();
            CHECK(std::isfinite(h));
            CHECK(h >= 0.0f);
            CHECK(h <= 1.0f);
            maxBounceH = std::max(maxBounceH, h);
            minBounceH = std::min(minBounceH, h);
        }
        CHECK(overlay.IsActive());
        CHECK_FALSE(overlay.IsFadingOut());
        CHECK(overlay.GetAlpha() == doctest::Approx(1.0f));

        // Step across a full bounce cycle while holding (~1.0s)
        for (int i = 0; i < 60; ++i)
        {
            overlay.Update(dt);
            const float h = overlay.GetBallBounceHeight();
            maxBounceH = std::max(maxBounceH, h);
            minBounceH = std::min(minBounceH, h);
        }
        CHECK(overlay.IsActive());
        CHECK(overlay.GetAlpha() == doctest::Approx(1.0f));
        CHECK(maxBounceH > 0.95f);
        CHECK(minBounceH < 0.08f);

        // Step until fade-out begins and completes (~1.0s more -> total ~2.2s)
        bool observedFadeOut = false;
        float prevAlpha = overlay.GetAlpha();
        for (int i = 0; i < 65; ++i)
        {
            overlay.Update(dt);
            if (overlay.IsFadingOut())
            {
                observedFadeOut = true;
                CHECK(overlay.GetAlpha() <= prevAlpha + 0.0001f);
                prevAlpha = overlay.GetAlpha();
            }
        }
        CHECK(observedFadeOut);
        CHECK_FALSE(overlay.IsActive());
        CHECK(overlay.GetAlpha() == doctest::Approx(0.0f));
    }

    TEST_CASE("Rapid consecutive and mid-fade-out saves coalesce smoothly without flickering or snapping bounce phase")
    {
        SaveIndicatorTestScope scope;
        SaveIndicatorOverlay overlay;
        overlay.SyncToCurrentSequence();

        const float dt = 1.0f / 60.0f;
        overlay.TriggerSave();

        // Advance 0.5s into active hold
        for (int i = 0; i < 30; ++i)
        {
            overlay.Update(dt);
        }
        const float animTimeBeforeBurst = overlay.GetAnimTime();
        CHECK(overlay.GetAlpha() == doctest::Approx(1.0f));

        // Fire 5 rapid consecutive saves on back-to-back ticks
        for (int s = 0; s < 5; ++s)
        {
            SaveNotifier::Notify(SaveSource::PlayerPrefs);
            overlay.Update(dt);
            CHECK(overlay.IsActive());
            CHECK(overlay.GetAlpha() == doctest::Approx(1.0f));
            CHECK(overlay.GetAnimTime() > animTimeBeforeBurst);
        }
        CHECK(overlay.GetCoalescedSaveCount() == 6u);
        CHECK(overlay.GetHoldRemaining() > SaveIndicatorOverlay::kHoldDuration - 0.05f);

        // Advance into the middle of fade-out
        for (int i = 0; i < 102; ++i) // 1.70s -> mid fade-out
        {
            overlay.Update(dt);
        }
        REQUIRE(overlay.IsActive());
        REQUIRE(overlay.IsFadingOut());
        const float alphaMidFade = overlay.GetAlpha();
        const float animTimeMidFade = overlay.GetAnimTime();
        CHECK(alphaMidFade > 0.1f);
        CHECK(alphaMidFade < 0.95f);

        // New save arrives mid fade-out: alpha must smoothly recover without dropping or resetting animTime
        SaveNotifier::Notify(SaveSource::Profile);
        overlay.Update(dt);
        CHECK(overlay.IsActive());
        CHECK_FALSE(overlay.IsFadingOut());
        CHECK(overlay.GetAlpha() > alphaMidFade);
        CHECK(overlay.GetAnimTime() == doctest::Approx(animTimeMidFade + dt).epsilon(0.001f));
    }

    TEST_CASE("Indicator stays compact and cleanly anchored in the bottom-right corner across resolutions")
    {
        const Vector2f size = SaveIndicatorOverlay::GetIndicatorSize();
        CHECK(size.X <= 160.0f);
        CHECK(size.Y <= 72.0f);

        for (const Vector2f view : {Vector2f{1920.0f, 1080.0f}, Vector2f{1280.0f, 720.0f}})
        {
            const Vector2f center = SaveIndicatorOverlay::GetIndicatorCenter(view);
            const float left = center.X - size.X * 0.5f;
            const float right = center.X + size.X * 0.5f;
            const float top = center.Y - size.Y * 0.5f;
            const float bottom = center.Y + size.Y * 0.5f;

            // Strictly in the bottom-right quadrant with comfortable screen margins
            CHECK(left > view.X * 0.75f);
            CHECK(top > view.Y * 0.80f);
            CHECK(right < view.X - 10.0f);
            CHECK(bottom < view.Y - 10.0f);
        }
    }
}
