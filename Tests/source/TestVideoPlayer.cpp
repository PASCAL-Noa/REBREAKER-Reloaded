#include <doctest/doctest.h>
#include "Graphics/VideoPlayer.h"
#include <chrono>
#include <filesystem>
#include <iostream>

namespace
{
    std::string FindStudioIntroVideo()
    {
        const char* candidates[] = {
            "Resources/video/studio_intro.mpg",
            "../Resources/video/studio_intro.mpg",
            "../../Resources/video/studio_intro.mpg"
        };
        for (const char* path : candidates)
        {
            if (std::filesystem::exists(path))
            {
                return std::string(path);
            }
        }
        return {};
    }
}

TEST_SUITE("Cross-Platform VideoPlayer")
{
    TEST_CASE("Opening missing or invalid files fails gracefully without crashing")
    {
        VideoPlayer player;
        CHECK_FALSE(player.IsLoaded());
        CHECK_FALSE(player.IsPlaying());
        CHECK_FALSE(player.Open(""));
        CHECK_FALSE(player.Open("Resources/video/does_not_exist_12345.mpg"));
        CHECK_FALSE(player.IsLoaded());
        CHECK(player.GetWidth() == 0u);
        CHECK(player.GetHeight() == 0u);
        CHECK(player.GetProgress() == doctest::Approx(0.0f));

        // Safe no-ops when unloaded
        player.Play();
        player.Update(0.016f);
        player.Pause();
        player.Stop();
        player.Rewind();
        CHECK_FALSE(player.IsPlaying());
    }

    TEST_CASE("Studio intro MPEG-1 video loads, decodes frames end-to-end, rewinds, and loops cleanly")
    {
        const std::string videoPath = FindStudioIntroVideo();
        REQUIRE_MESSAGE(!videoPath.empty(), "Resources/video/studio_intro.mpg must exist");

        VideoPlayer player;
        // Headless decode test (enableAudio = false avoids audio device dependency in CI)
        REQUIRE(player.Open(videoPath, false, false));

        CHECK(player.IsLoaded());
        CHECK(player.GetWidth() == 1920u);
        CHECK(player.GetHeight() == 1080u);
        CHECK(player.GetFramerate() == doctest::Approx(24.0).epsilon(0.05));
        CHECK(player.GetDuration() > 3.0);
        CHECK(player.GetDuration() < 5.0);
        CHECK_FALSE(player.IsPlaying());
        CHECK_FALSE(player.HasEnded());

        player.Play();
        CHECK(player.IsPlaying());
        CHECK(player.HasVideoFrame());

        // Pause freezes decoding progression
        player.Pause();
        CHECK(player.IsPaused());
        CHECK_FALSE(player.IsPlaying());
        const double pausedTime = player.GetTime();
        player.Update(0.05f);
        CHECK(player.GetTime() == doctest::Approx(pausedTime));

        // Resume and decode through the full video
        player.Play();
        CHECK(player.IsPlaying());
        CHECK_FALSE(player.IsPaused());

        const auto t0 = std::chrono::steady_clock::now();
        int ticks = 0;
        while (!player.HasEnded() && ticks < 400)
        {
            player.Update(1.0f / 60.0f);
            ++ticks;
        }
        const auto t1 = std::chrono::steady_clock::now();
        const double elapsedMs = std::chrono::duration<double, std::milli>(t1 - t0).count();

        CHECK(player.HasEnded());
        CHECK_FALSE(player.IsPlaying());
        CHECK(player.GetProgress() > 0.90f);
        MESSAGE("Decoded full 4s 1080p studio_intro.mpg in " << elapsedMs << " ms over " << ticks << " ticks");

        // Rewind resets playback cleanly
        player.Rewind();
        CHECK_FALSE(player.HasEnded());
        CHECK(player.GetTime() == doctest::Approx(0.0).epsilon(0.05));

        // Looping mode prevents ending
        player.SetLooping(true);
        player.Play();
        for (int i = 0; i < 300; ++i)
        {
            player.Update(1.0f / 60.0f);
        }
        CHECK_FALSE(player.HasEnded());
        CHECK(player.IsPlaying());

        player.Stop();
        CHECK_FALSE(player.IsPlaying());
        player.Close();
        CHECK_FALSE(player.IsLoaded());
    }
}
