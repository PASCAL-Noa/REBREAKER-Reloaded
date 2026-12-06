#include <doctest/doctest.h>
#include "UI/IntroSequenceState.h"
#include "Core/InputManager.h"
#include "Core/PlayerPrefs.h"
#include <filesystem>

namespace
{
    struct IntroPrefsTestScope
    {
        std::filesystem::path TempPrefs;

        IntroPrefsTestScope()
        {
            TempPrefs = std::filesystem::temp_directory_path() / "rebreaker_test_intro_prefs.json";
            std::error_code ec;
            std::filesystem::remove(TempPrefs, ec);
            PlayerPrefs::SetCustomFilePath(TempPrefs.string());
            PlayerPrefs::DeleteAll();
        }

        ~IntroPrefsTestScope()
        {
            PlayerPrefs::DeleteAll();
            PlayerPrefs::SetCustomFilePath("");
            std::error_code ec;
            std::filesystem::remove(TempPrefs, ec);
        }
    };

    void StepTime(IntroSequenceState& state, float totalSeconds, bool input = false, IntroStepEvents* accum = nullptr)
    {
        constexpr float kDt = 0.02f;
        float remaining = totalSeconds;
        while (remaining > 0.0f)
        {
            const float step = (remaining < kDt) ? remaining : kDt;
            const IntroStepEvents ev = state.Update(step, input);
            if (accum)
            {
                accum->PlayCreatorStingSfx |= ev.PlayCreatorStingSfx;
                accum->PlayCrtPowerOnSfx |= ev.PlayCrtPowerOnSfx;
                accum->StartMenuMusic |= ev.StartMenuMusic;
                accum->SkippedToTitle |= ev.SkippedToTitle;
                accum->StartConfirmed |= ev.StartConfirmed;
                accum->ShouldLoadMenu |= ev.ShouldLoadMenu;
            }
            remaining -= step;
        }
    }
}

TEST_SUITE("Intro Boot Sequence & Any-Input Trigger")
{
    TEST_CASE("First launch plays full creator splash, CRT power-on, and persists completion flag")
    {
        IntroPrefsTestScope scope;
        IntroSequenceState intro;
        intro.Init();

        CHECK(intro.GetPhase() == IntroPhase::CreatorSplash);
        CHECK_FALSE(intro.CanSkipSplash());
        CHECK_FALSE(intro.IsPowerLedGreen());

        // Initial tick plays creator sting
        const IntroStepEvents firstTick = intro.Update(0.016f, false);
        CHECK(firstTick.PlayCreatorStingSfx);
        CHECK_FALSE(firstTick.SkippedToTitle);

        // Input during first-launch splash must NOT skip
        StepTime(intro, 0.50f, false);
        const IntroStepEvents pressDuringFirstLaunch = intro.Update(0.016f, true);
        CHECK_FALSE(pressDuringFirstLaunch.SkippedToTitle);
        CHECK(intro.GetPhase() == IntroPhase::CreatorSplash);

        // Finish CreatorSplash -> enters CrtPowerOffStandby and persists skip flag
        StepTime(intro, IntroSequenceState::kCreatorSplashDuration - 0.45f, false);
        CHECK(intro.GetPhase() == IntroPhase::CrtPowerOffStandby);
        CHECK(intro.CanSkipSplash());
        CHECK(PlayerPrefs::GetBool(IntroSequenceState::kCompletedOncePrefKey, false));
        CHECK_FALSE(intro.IsPowerLedGreen());

        // Finish Standby -> enters CrtPowerOn with power-on SFX & green LED
        IntroStepEvents powerEvents{};
        StepTime(intro, IntroSequenceState::kStandbyDuration + 0.05f, false, &powerEvents);
        CHECK(intro.GetPhase() == IntroPhase::CrtPowerOn);
        CHECK(powerEvents.PlayCrtPowerOnSfx);
        CHECK(intro.IsPowerLedGreen());

        // Finish CrtPowerOn -> enters TitleAttract and starts menu music
        IntroStepEvents attractEvents{};
        StepTime(intro, IntroSequenceState::kCrtPowerOnDuration + 0.05f, false, &attractEvents);
        CHECK(intro.GetPhase() == IntroPhase::TitleAttract);
        CHECK(attractEvents.StartMenuMusic);
        CHECK(intro.HasMusicStarted());
        CHECK(intro.IsPowerLedGreen());
    }

    TEST_CASE("Repeat launch allows skipping splash straight to TitleAttract with cooldown protection")
    {
        IntroPrefsTestScope scope;
        PlayerPrefs::SetBool(IntroSequenceState::kCompletedOncePrefKey, true);
        PlayerPrefs::Save();

        IntroSequenceState intro;
        intro.Init();

        CHECK(intro.GetPhase() == IntroPhase::CreatorSplash);
        CHECK(intro.CanSkipSplash());

        // Advance past startup skip guard
        StepTime(intro, IntroSequenceState::kStartupSkipGuard + 0.05f, false);

        // Press any key -> skips immediately to TitleAttract
        const IntroStepEvents skipEvents = intro.Update(0.016f, true);
        CHECK(skipEvents.SkippedToTitle);
        CHECK(skipEvents.StartMenuMusic);
        CHECK(intro.GetPhase() == IntroPhase::TitleAttract);
        CHECK(intro.IsPowerLedGreen());
        CHECK_FALSE(intro.IsAcceptingStartInput());

        // Pressing again immediately inside cooldown must NOT trigger TransitionToMenu
        const IntroStepEvents tooSoon = intro.Update(0.016f, true);
        CHECK_FALSE(tooSoon.StartConfirmed);
        CHECK(intro.GetPhase() == IntroPhase::TitleAttract);

        // Once cooldown elapses, pressing any key starts TransitionToMenu
        StepTime(intro, IntroSequenceState::kTitleInputCooldown + 0.04f, false);
        CHECK(intro.IsAcceptingStartInput());

        const IntroStepEvents confirmEvents = intro.Update(0.016f, true);
        CHECK(confirmEvents.StartConfirmed);
        CHECK(intro.GetPhase() == IntroPhase::TransitionToMenu);
        CHECK(intro.GetCrtStaticIntensity() > 0.1f);

        // Complete channel-switch transition -> signals ShouldLoadMenu exactly once
        IntroStepEvents finishEvents{};
        StepTime(intro, IntroSequenceState::kTransitionToMenuDuration + 0.05f, false, &finishEvents);
        CHECK(finishEvents.ShouldLoadMenu);

        const IntroStepEvents afterFinish = intro.Update(0.016f, false);
        CHECK_FALSE(afterFinish.ShouldLoadMenu);
    }

    TEST_CASE("Dynamic video splash duration and early CompleteCreatorSplash transition cleanly to CRT standby")
    {
        IntroPrefsTestScope scope;
        IntroSequenceState intro;
        intro.Init();
        intro.SetCreatorSplashDuration(6.0f);

        CHECK(intro.GetCreatorSplashDuration() == doctest::Approx(6.0f));
        StepTime(intro, 1.0f, false);
        CHECK(intro.GetPhase() == IntroPhase::CreatorSplash);

        // Video finishing signals CompleteCreatorSplash -> enters CrtPowerOffStandby & marks first-launch complete
        intro.CompleteCreatorSplash();
        CHECK(intro.GetPhase() == IntroPhase::CrtPowerOffStandby);
        CHECK(intro.CanSkipSplash());
        CHECK(PlayerPrefs::GetBool(IntroSequenceState::kCompletedOncePrefKey, false));
    }

    TEST_CASE("InputManager::IsAnyInputTriggered detects edge-triggered keyboard, mouse, and gamepad inputs")
    {
        InputManager input;
        CHECK_FALSE(input.IsAnyInputTriggered());

        // 1. Keyboard press (edge-triggered)
        input.SetKeyState(KeyCode::Space, true);
        CHECK(input.IsAnyInputTriggered());
        input.Update(); // Space still held
        CHECK_FALSE(input.IsAnyInputTriggered());
        input.SetKeyState(KeyCode::Space, false);
        input.Update();

        // 2. Mouse button press (edge-triggered)
        input.SetMouseButtonState(MouseButton::Left, true);
        CHECK(input.IsAnyInputTriggered());
        input.Update();
        CHECK_FALSE(input.IsAnyInputTriggered());
        input.SetMouseButtonState(MouseButton::Left, false);
        input.Update();

        // 3. Disconnected gamepad should not trigger
        input.SetJoystickConnected(0, false);
        input.SetJoystickButton(0, 0, true);
        CHECK_FALSE(input.IsAnyInputTriggered());
        input.SetJoystickButton(0, 0, false);
        input.Update();

        // 4. Connected gamepad button press (edge-triggered)
        input.SetJoystickConnected(0, true);
        input.SetJoystickButton(0, 2, true);
        CHECK(input.IsAnyInputTriggered());
        input.Update();
        CHECK_FALSE(input.IsAnyInputTriggered());
    }
}
