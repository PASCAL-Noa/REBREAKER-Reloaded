#include "UI/IntroSequenceState.h"
#include "Core/PlayerPrefs.h"
#include <algorithm>
#include <cmath>

void IntroSequenceState::Init()
{
    m_phase = IntroPhase::CreatorSplash;
    m_phaseTime = 0.0f;
    m_totalTime = 0.0f;
    m_creatorSplashDuration = kCreatorSplashDuration;
    m_inputCooldown = kStartupSkipGuard;
    m_postSkipStatic = 0.0f;
    m_canSkipSplash = PlayerPrefs::GetBool(kCompletedOncePrefKey, false);
    m_creatorStingPlayed = false;
    m_musicStarted = false;
    m_menuLoadSignaled = false;
}

void IntroSequenceState::SetCreatorSplashDuration(float durationSeconds) noexcept
{
    if (durationSeconds > 0.1f)
    {
        m_creatorSplashDuration = durationSeconds;
    }
}

void IntroSequenceState::CompleteCreatorSplash()
{
    if (m_phase == IntroPhase::CreatorSplash)
    {
        MarkIntroCompletedOnce();
        TransitionToPhase(IntroPhase::CrtPowerOffStandby);
    }
}

IntroStepEvents IntroSequenceState::Update(float dt, bool anyInputTriggered)
{
    IntroStepEvents events{};
    const float clampedDt = std::clamp(dt, 0.0f, 0.05f);

    if (m_phase == IntroPhase::CreatorSplash && !m_creatorStingPlayed)
    {
        m_creatorStingPlayed = true;
        events.PlayCreatorStingSfx = true;
    }

    m_totalTime += clampedDt;
    m_phaseTime += clampedDt;

    if (m_inputCooldown > 0.0f)
    {
        m_inputCooldown = std::max(0.0f, m_inputCooldown - clampedDt);
    }

    if (m_postSkipStatic > 0.0f)
    {
        m_postSkipStatic = std::max(0.0f, m_postSkipStatic - clampedDt * 2.2f);
    }

    switch (m_phase)
    {
        case IntroPhase::CreatorSplash:
        {
            if (m_canSkipSplash && anyInputTriggered && m_inputCooldown <= 0.0f)
            {
                TransitionToPhase(IntroPhase::TitleAttract);
                m_inputCooldown = kTitleInputCooldown;
                m_postSkipStatic = 0.55f;
                events.SkippedToTitle = true;
                if (!m_musicStarted)
                {
                    m_musicStarted = true;
                    events.StartMenuMusic = true;
                }
                break;
            }

            if (m_phaseTime >= m_creatorSplashDuration)
            {
                MarkIntroCompletedOnce();
                TransitionToPhase(IntroPhase::CrtPowerOffStandby);
            }
            break;
        }

        case IntroPhase::CrtPowerOffStandby:
        {
            if (m_canSkipSplash && anyInputTriggered && m_inputCooldown <= 0.0f)
            {
                TransitionToPhase(IntroPhase::TitleAttract);
                m_inputCooldown = kTitleInputCooldown;
                m_postSkipStatic = 0.55f;
                events.SkippedToTitle = true;
                if (!m_musicStarted)
                {
                    m_musicStarted = true;
                    events.StartMenuMusic = true;
                }
                break;
            }

            if (m_phaseTime >= kStandbyDuration)
            {
                TransitionToPhase(IntroPhase::CrtPowerOn);
                events.PlayCrtPowerOnSfx = true;
            }
            break;
        }

        case IntroPhase::CrtPowerOn:
        {
            if (m_canSkipSplash && anyInputTriggered && m_inputCooldown <= 0.0f)
            {
                TransitionToPhase(IntroPhase::TitleAttract);
                m_inputCooldown = kTitleInputCooldown;
                m_postSkipStatic = 0.45f;
                events.SkippedToTitle = true;
                if (!m_musicStarted)
                {
                    m_musicStarted = true;
                    events.StartMenuMusic = true;
                }
                break;
            }

            if (!m_musicStarted && m_phaseTime >= kCrtPowerOnDuration * 0.50f)
            {
                m_musicStarted = true;
                events.StartMenuMusic = true;
            }

            if (m_phaseTime >= kCrtPowerOnDuration)
            {
                TransitionToPhase(IntroPhase::TitleAttract);
                m_inputCooldown = 0.12f;
                if (!m_musicStarted)
                {
                    m_musicStarted = true;
                    events.StartMenuMusic = true;
                }
            }
            break;
        }

        case IntroPhase::TitleAttract:
        {
            if (anyInputTriggered && m_inputCooldown <= 0.0f)
            {
                TransitionToPhase(IntroPhase::TransitionToMenu);
                events.StartConfirmed = true;
            }
            break;
        }

        case IntroPhase::TransitionToMenu:
        {
            if (!m_menuLoadSignaled && m_phaseTime >= kTransitionToMenuDuration)
            {
                m_menuLoadSignaled = true;
                events.ShouldLoadMenu = true;
            }
            break;
        }
    }

    return events;
}

bool IntroSequenceState::IsPowerLedGreen() const noexcept
{
    return m_phase == IntroPhase::CrtPowerOn ||
           m_phase == IntroPhase::TitleAttract ||
           m_phase == IntroPhase::TransitionToMenu;
}

float IntroSequenceState::GetSplashProgress() const noexcept
{
    if (m_phase != IntroPhase::CreatorSplash) return 1.0f;
    return std::clamp(m_phaseTime / m_creatorSplashDuration, 0.0f, 1.0f);
}

float IntroSequenceState::GetStandbyProgress() const noexcept
{
    if (m_phase != IntroPhase::CrtPowerOffStandby) return (m_phase > IntroPhase::CrtPowerOffStandby) ? 1.0f : 0.0f;
    return std::clamp(m_phaseTime / kStandbyDuration, 0.0f, 1.0f);
}

float IntroSequenceState::GetPowerOnProgress() const noexcept
{
    if (m_phase != IntroPhase::CrtPowerOn) return (m_phase > IntroPhase::CrtPowerOn) ? 1.0f : 0.0f;
    return std::clamp(m_phaseTime / kCrtPowerOnDuration, 0.0f, 1.0f);
}

float IntroSequenceState::GetTransitionProgress() const noexcept
{
    if (m_phase != IntroPhase::TransitionToMenu) return 0.0f;
    return std::clamp(m_phaseTime / kTransitionToMenuDuration, 0.0f, 1.0f);
}

float IntroSequenceState::GetCrtStaticIntensity() const noexcept
{
    if (m_phase == IntroPhase::CrtPowerOn)
    {
        const float p = GetPowerOnProgress();
        if (p < 0.36f) return 0.0f;
        if (p < 0.56f) return 1.0f;
        const float clearT = (p - 0.56f) / 0.44f;
        return std::clamp((1.0f - clearT) * (1.0f - clearT), 0.0f, 1.0f);
    }
    if (m_phase == IntroPhase::TitleAttract)
    {
        return m_postSkipStatic;
    }
    if (m_phase == IntroPhase::TransitionToMenu)
    {
        const float p = GetTransitionProgress();
        return std::clamp(0.15f + p * 0.80f, 0.0f, 0.95f);
    }
    return 0.0f;
}

bool IntroSequenceState::IsAcceptingStartInput() const noexcept
{
    return m_phase == IntroPhase::TitleAttract && m_inputCooldown <= 0.0f;
}

void IntroSequenceState::MarkIntroCompletedOnce()
{
    if (!m_canSkipSplash)
    {
        m_canSkipSplash = true;
        PlayerPrefs::SetBool(kCompletedOncePrefKey, true);
        PlayerPrefs::Save();
    }
}

void IntroSequenceState::TransitionToPhase(IntroPhase next)
{
    m_phase = next;
    m_phaseTime = 0.0f;
}
