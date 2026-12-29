#include "CheatManager.h"

#include "AudioMixer.h"
#include "Core/GameRules.h"
#include "Data/Color.h"
#include "Events/CheatSubmitEvent.h"
#include "Events/GameplayEvents.h"
#include "Events/EventDispatcher.h"
#include "Math/EasingFunctions.h"
#include "ECS/Components/Transform2D.h"
#include "PowerUps/PowerUpConfig.h"
#include "Core/ProfileManager.h"
#include "Core/AchievementManager.h"
#include "Story/StoryCampaignManager.h"
#include "Scenes/SurvivorBricksScene.h"
#include "Scenes/CrashBallScene.h"
#include "Core/SceneManager.h"
#include <optional>

CheatManager::CheatManager(GameContext& context)
{
    m_konamiSequence = {
        KonamiCodeStep::Up, KonamiCodeStep::Up,
        KonamiCodeStep::Down, KonamiCodeStep::Down,
        KonamiCodeStep::Left, KonamiCodeStep::Right,
        KonamiCodeStep::Left, KonamiCodeStep::Right,
        KonamiCodeStep::B, KonamiCodeStep::A
    };
    
    m_sfxId = context.Resources.LoadResource("Resources/audio/sfx/powerup.wav");
    m_errorSfxId = context.Resources.LoadResource("Resources/audio/sfx/ball_despawn.wav");
    m_fontId = context.Resources.LoadResource("Resources/font/vt323.ttf");
    m_scannerShaderId = context.Resources.LoadResource("Resources/shaders/scanner.frag");

    m_cheatSub = context.Events.SubscribeScoped<CheatSubmitEvent>([this, &context](const CheatSubmitEvent& e) {
        TryCheat(e.CheatCode, context);
    });
}

void CheatManager::Update(float dt, const GameContext& context)
{
    if (m_cheatTimer > 0.0f)
        m_cheatTimer -= dt;

    if (!m_konamiSequence.empty())
    {
        bool isUp = context.Input.IsMenuUpTriggered();
        bool isDown = context.Input.IsMenuDownTriggered();
        bool isLeft = context.Input.IsMenuLeftTriggered();
        bool isRight = context.Input.IsMenuRightTriggered();
        bool isB = context.Input.IsKeyPress(KeyCode::B) || context.Input.IsJoystickButtonPress(0, 1);
        bool isA = context.Input.IsKeyPress(KeyCode::A) || context.Input.IsJoystickButtonPress(0, 0);

        bool anyOtherJoyButton = false;
        for (unsigned int b = 2; b < 16; ++b)
        {
            if (context.Input.IsJoystickButtonPress(0, b))
            {
                anyOtherJoyButton = true;
                break;
            }
        }

        bool anyKeyPressed = (context.Input.GetLastKeyPressed() != KeyCode::Count);

        std::optional<KonamiCodeStep> detectedStep = std::nullopt;
        if (isUp) detectedStep = KonamiCodeStep::Up;
        else if (isDown) detectedStep = KonamiCodeStep::Down;
        else if (isLeft) detectedStep = KonamiCodeStep::Left;
        else if (isRight) detectedStep = KonamiCodeStep::Right;
        else if (isB) detectedStep = KonamiCodeStep::B;
        else if (isA) detectedStep = KonamiCodeStep::A;

        if (detectedStep.has_value())
        {
            if (detectedStep.value() == m_konamiSequence[m_konamiIndex])
            {
                m_konamiIndex++;
                if (static_cast<size_t>(m_konamiIndex) >= m_konamiSequence.size())
                {
                    m_konamiIndex = 0;
                    AchievementManager::Get().NotifyKonamiCodeActivated();
                    if (!m_cheatTabUnlocked)
                    {
                        m_cheatTabUnlocked = true;
                        context.Rules.SetRule(Rule::Gameplay::CheatsUnlocked, true);
                        m_activeCheatName = "CHEATS UNLOCKED";
                        m_cheatWasActivated = true;
                        m_cheatTimer = 5.0f;
                        if (m_sfxId != 0) context.Audio.PlaySfx(m_sfxId, 100.0f);
                    }
                }
            }
            else
            {
                m_konamiIndex = (detectedStep.value() == KonamiCodeStep::Up) ? 1 : 0;
            }
        }
        else if (anyKeyPressed || anyOtherJoyButton)
        {
            m_konamiIndex = 0;
        }
    }
}

void CheatManager::Render(Renderer& renderer) const
{
    if (m_cheatTimer > 0.0f)
    {
        renderer.ResetCamera();
        Vector2f viewSize = renderer.GetLogicalViewSize();

        Color scannerColor = m_cheatWasActivated ? Color{0, 255, 0, 255} : Color{255, 0, 0, 255};
        Transform2D bgTransform{{viewSize.X / 2.0f, viewSize.Y / 2.0f}};
        
        float elapsedTime = 5.0f - m_cheatTimer;
        if (elapsedTime <= 2.5f)
        {
            float p = std::min(elapsedTime / 2.5f, 1.0f);
            float progress = EasingFunctions::GetFunction(EasingFunctions::EasingType::EaseOutQuart)(p);
            
            if (m_scannerShaderId != 0)
            {
                renderer.DrawScannerEffect(viewSize.X, viewSize.Y, bgTransform, scannerColor, progress, m_scannerShaderId);
            }
            else
            {
                const float alpha = (1.0f - progress) * 100.0f;
                renderer.DrawRectangle(viewSize.X, viewSize.Y, bgTransform, Color{scannerColor.r, scannerColor.g, scannerColor.b, static_cast<uint8_t>(alpha)});
            }
        }
        
        Vector2f textSize = renderer.GetTextSize(m_activeCheatName, m_fontId, 80.0f);
        const Transform2D textTransform{{viewSize.X / 2.0f - textSize.X / 2.0f, viewSize.Y * 0.2f}};
        renderer.DrawText(m_activeCheatName, m_fontId, 80.0f, textTransform, Colors::Yellow);
    }
}

bool CheatManager::TryCheat(const std::string& code, const GameContext& context)
{
    std::string upperCode = code;
    for (char& c : upperCode) c = static_cast<char>(toupper(c));

    bool success = false;

    if (upperCode == "GOD")
    {
        const bool inv = context.Rules.GetRule(Rule::Gameplay::Invincible);
        context.Rules.SetRule(Rule::Gameplay::Invincible, !inv);
        m_activeCheatName = inv ? "GODMODE OFF" : "GODMODE ON";
        m_cheatWasActivated = !inv;
        success = true;
    }
    else if (upperCode == "VIEW")
    {
        const bool show = context.Rules.GetRule(Rule::Debug::ShowCollider);
        context.Rules.SetRule(Rule::Debug::ShowCollider, !show);
        m_activeCheatName = show ? "HITBOXES HIDDEN" : "HITBOXES SHOWN";
        m_cheatWasActivated = !show;
        success = true;
    }
    else if (upperCode == "SUPER")
    {
        const bool inf = context.Rules.GetRule(Rule::Gameplay::InfiniteLives);
        context.Rules.SetRule(Rule::Gameplay::InfiniteLives, !inf);
        m_activeCheatName = inf ? "INFINITE LIVES OFF" : "INFINITE LIVES ON";
        m_cheatWasActivated = !inf;
        success = true;
    }
    else if (upperCode == "MULTI")
    {
        context.Events.Publish(PowerUpEvent(NULL_ENTITY, PowerUpType::MultiBall));
        m_activeCheatName = "MULTIBALL ACTIVATED";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "EXPAND")
    {
        context.Events.Publish(PowerUpEvent(NULL_ENTITY, PowerUpType::ExpandPaddle));
        m_activeCheatName = "EXPAND PADDLE";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "SHRINK")
    {
        context.Events.Publish(PowerUpEvent(NULL_ENTITY, PowerUpType::ShrinkPaddle));
        m_activeCheatName = "SHRINK PADDLE";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "STORM")
    {
        context.Events.Publish(PowerUpEvent(NULL_ENTITY, PowerUpType::Storm));
        m_activeCheatName = "THUNDERSTORM";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "TEMPO")
    {
        context.Events.Publish(PowerUpEvent(NULL_ENTITY, PowerUpType::TempoBall));
        m_activeCheatName = "TEMPO BALL";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "LIFE")
    {
        context.Events.Publish(PowerUpEvent(NULL_ENTITY, PowerUpType::ExtraLife));
        m_activeCheatName = "EXTRA LIFE";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "BIG")
    {
        context.Events.Publish(PowerUpEvent(NULL_ENTITY, PowerUpType::BigBall));
        m_activeCheatName = "BIG BALL";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "FIRE")
    {
        context.Events.Publish(PowerUpEvent(NULL_ENTITY, PowerUpType::FireBall));
        m_activeCheatName = "FIRE BALL";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "NEXT")
    {
        context.Events.Publish(NextLevelEvent());
        m_activeCheatName = "NEXT LEVEL";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "CREDITS" || upperCode == "MONEY" || upperCode == "CASH" || upperCode == "RICH")
    {
        PowerUpManager::Get().AddCoins(50000);
        m_activeCheatName = "+50000 CREDITS";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "ULTIMATE" || upperCode == "ULT" || upperCode == "FULLULTIMATE" || upperCode == "INFULTIMATE")
    {
        const bool infUlt = context.Rules.GetRule(Rule::Gameplay::InfiniteUltimate);
        context.Rules.SetRule(Rule::Gameplay::InfiniteUltimate, !infUlt);
        m_activeCheatName = infUlt ? "INFINITE ULTIMATE OFF" : "INFINITE ULTIMATE ON";
        m_cheatWasActivated = !infUlt;
        success = true;
    }
    else if (upperCode == "MAXALL" || upperCode == "MAXITEMS" || upperCode == "MAX" || upperCode == "ALLMAX" || upperCode == "UNLOCKALL")
    {
        const PowerUpType allTypes[] = {
            PowerUpType::MultiBall, PowerUpType::ExpandPaddle, PowerUpType::ShrinkPaddle,
            PowerUpType::Storm, PowerUpType::TempoBall, PowerUpType::ExtraLife,
            PowerUpType::BigBall, PowerUpType::FireBall, PowerUpType::StickyPaddle,
            PowerUpType::BottomBarrier, PowerUpType::MagnetPaddle, PowerUpType::GhostBall,
            PowerUpType::ItemRegen
        };
        for (PowerUpType pt : allTypes)
        {
            PowerUpManager::Get().SetLevel(pt, 5);
        }
        for (int i = 0; i < static_cast<int>(UltimateAbilityType::Count); ++i)
        {
            ProfileManager::Get().SetUltimateLevel(static_cast<UltimateAbilityType>(i), 5);
        }
        m_activeCheatName = "ALL ITEMS MAXED OUT";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "STORY100" || upperCode == "CAMPAIGN100" || upperCode == "STORY" || upperCode == "CAMPAIGN" || upperCode == "ALLSTARS")
    {
        StoryCampaignManager::Get().CompleteAllNodes();
        if (ProfileManager::Get().GetUltimateLevel(UltimateAbilityType::PlasmaOrb) < 1)
        {
            ProfileManager::Get().SetUltimateLevel(UltimateAbilityType::PlasmaOrb, 1);
        }
        m_activeCheatName = "CAMPAIGN 100% COMPLETE";
        m_cheatWasActivated = true;
        success = true;
    }
    else if (upperCode == "DEBUG" || upperCode == "DEBUGMODE" || upperCode == "DEVMODE")
    {
        const bool dbg = context.Rules.GetRule(Rule::Debug::ShowCollider);
        context.Rules.SetRule(Rule::Debug::ShowCollider, !dbg);
        m_activeCheatName = dbg ? "DEBUG MODE OFF" : "DEBUG MODE ON (NUMPAD / SANDBOX / TAB)";
        m_cheatWasActivated = !dbg;
        success = true;
    }
    else if (upperCode == "NOEL26-ETHAN" || upperCode == "NOEL26ETHAN")
    {
        // Secret Easter Egg: permanently unlock in Mini-Games channel & launch SURVIVOR BRICKS.io!
        ProfileManager::Get().UnlockMiniGame(MiniGameId::SurvivorBricks);
        m_cheatTimer = 0.0f;
        context.Audio.StopMusic();
        context.Scenes.LoadScene<SurvivorBricksScene>(false);
        return true;
    }
    else if (upperCode == "NOEL26-TRISTAN" || upperCode == "NOEL26TRISTAN")
    {
        // Secret Easter Egg #2: permanently unlock in Mini-Games channel & launch MULTI PLAYER ?!
        ProfileManager::Get().UnlockMiniGame(MiniGameId::CrashBall);
        m_cheatTimer = 0.0f;
        context.Audio.StopMusic();
        context.Scenes.LoadScene<CrashBallScene>(false);
        return true;
    }

    if (success)
    {
        if (m_sfxId != 0) context.Audio.PlaySfx(m_sfxId, 100.0f);
        m_cheatTimer = 5.0f;
    }
    else
    {
        if (m_errorSfxId != 0) context.Audio.PlaySfx(m_errorSfxId, 100.0f);
    }

    return success;
}