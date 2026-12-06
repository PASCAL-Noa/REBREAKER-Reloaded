#pragma once

#include <cstdint>

enum class IntroPhase : uint8_t
{
    CreatorSplash = 0,
    CrtPowerOffStandby = 1,
    CrtPowerOn = 2,
    TitleAttract = 3,
    TransitionToMenu = 4
};

struct IntroStepEvents
{
    bool PlayCreatorStingSfx = false;
    bool PlayCrtPowerOnSfx = false;
    bool StartMenuMusic = false;
    bool SkippedToTitle = false;
    bool StartConfirmed = false;
    bool ShouldLoadMenu = false;
};

class IntroSequenceState
{
public:
    static constexpr const char* kCompletedOncePrefKey = "Intro_HasCompletedOnce";

    static constexpr float kCreatorSplashDuration = 4.00f;
    static constexpr float kStandbyDuration = 0.50f;
    static constexpr float kCrtPowerOnDuration = 1.25f;
    static constexpr float kTransitionToMenuDuration = 0.46f;
    static constexpr float kStartupSkipGuard = 0.18f;
    static constexpr float kTitleInputCooldown = 0.28f;

    void Init();
    void SetCreatorSplashDuration(float durationSeconds) noexcept;
    void CompleteCreatorSplash();
    IntroStepEvents Update(float dt, bool anyInputTriggered);

    [[nodiscard]] IntroPhase GetPhase() const noexcept { return m_phase; }
    [[nodiscard]] float GetPhaseTime() const noexcept { return m_phaseTime; }
    [[nodiscard]] float GetTotalTime() const noexcept { return m_totalTime; }
    [[nodiscard]] float GetCreatorSplashDuration() const noexcept { return m_creatorSplashDuration; }
    [[nodiscard]] bool CanSkipSplash() const noexcept { return m_canSkipSplash; }
    [[nodiscard]] bool HasMusicStarted() const noexcept { return m_musicStarted; }
    [[nodiscard]] bool IsPowerLedGreen() const noexcept;

    // Normalized [0..1] helpers for rendering
    [[nodiscard]] float GetSplashProgress() const noexcept;
    [[nodiscard]] float GetStandbyProgress() const noexcept;
    [[nodiscard]] float GetPowerOnProgress() const noexcept;
    [[nodiscard]] float GetTransitionProgress() const noexcept;
    [[nodiscard]] float GetCrtStaticIntensity() const noexcept;
    [[nodiscard]] bool IsAcceptingStartInput() const noexcept;

private:
    void MarkIntroCompletedOnce();
    void TransitionToPhase(IntroPhase next);

    IntroPhase m_phase = IntroPhase::CreatorSplash;
    float m_phaseTime = 0.0f;
    float m_totalTime = 0.0f;
    float m_creatorSplashDuration = kCreatorSplashDuration;
    float m_inputCooldown = 0.0f;
    float m_postSkipStatic = 0.0f;
    bool m_canSkipSplash = false;
    bool m_creatorStingPlayed = false;
    bool m_musicStarted = false;
    bool m_menuLoadSignaled = false;
};
