#include "UI/GameUIController.h"
#include "Scenes/GameScene.h"
#include "Scenes/MenuScene.h"
#include "Scenes/LevelSelectScene.h"
#include "Core/SceneManager.h"
#include "UI/UIFactory.h"
#include "ECS/Components/UI/CanvasComponent.h"
#include "ECS/Components/UI/PanelComponent.h"
#include "ECS/Components/UI/ButtonComponent.h"
#include "ECS/Components/UI/TextComponent.h"
#include "ECS/Components/UI/TextInputComponent.h"
#include "ECS/Components/UI/RectTransform.h"
#include "ECS/Systems/UISystem.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/TweenComponent.h"
#include "Math/EasingFunctions.h"
#include "Core/PlayerPrefs.h"
#include "Core/InputRemapManager.h"
#include "Core/GameRules.h"
#include "AudioMixer.h"
#include "Graphics/Renderer.h"
#include "Data/PostProcessParams.h"
#include "Data/Vertex.h"
#include "Events/CheatSubmitEvent.h"
#include "PowerUps/PowerUpConfig.h"
#include "Core/ProfileManager.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>

GameUIController::GameUIController(Registry& registry, GameContext& context, GameScene& scene)
    : m_registry(registry),
      m_context(context),
      m_scene(scene)
{
}

GameUIController::~GameUIController()
{
    m_livesSub.Reset();
    m_scoreSub.Reset();
    m_stateSub.Reset();
    m_textFeedback.reset();
}

void GameUIController::OnInit(uint32_t fontId, uint32_t heartTexId, uint32_t fireTexId, uint32_t bounceSfxId, uint32_t scoreRecordedSfxId)
{
    m_fontId = fontId;
    m_heartTexId = heartTexId;
    m_heartYellowTexId = m_context.Resources.LoadResource("Resources/sprite/heart_yellow.png");
    m_heartGreenTexId = m_context.Resources.LoadResource("Resources/sprite/heart_green.png");
    m_fireTexId = fireTexId;
    m_bounceSfxId = bounceSfxId;
    m_scoreRecordedSfxId = scoreRecordedSfxId;
    m_gameOverVoiceSfxId = m_context.Resources.LoadResource("Resources/audio/sfx/game_over_voice.wav");
    m_tvStaticSfxId = m_context.Resources.LoadResource("Resources/audio/sfx/tv_static.wav");
    m_tvSwitchSfxId = m_context.Resources.LoadResource("Resources/audio/sfx/tv_switch.wav");
    m_summaryTickSfxId = m_context.Resources.LoadResource("Resources/audio/sfx/ui_click.wav");
    m_summaryRowSfxId = m_context.Resources.LoadResource("Resources/audio/sfx/ui_hover.wav");
    m_summaryRankSfxId = m_context.Resources.LoadResource("Resources/audio/sfx/powerup_buff.wav");
    m_summaryHighScoreSfxId = m_context.Resources.LoadResource("Resources/audio/sfx/achievement_unlock.wav");
    m_summaryFinalizeSfxId = m_context.Resources.LoadResource("Resources/audio/sfx/combo.wav");

    CreateHUD();
    m_textFeedback = std::make_unique<TextFeedback>(m_registry, m_context, m_fontId, m_fireTexId);
    m_textFeedback->OnInit(m_uiCanvas);

    CreatePauseMenu();
    CreateLevelSelectModal();
    m_settingsController.Create(m_registry, m_context, m_fontId, m_bounceSfxId, [this]() {
        CloseSettingsLayout();
    });
    CreatePowerUpTesterUI();
    CreateGameOverMenu();
    CreateLevelClearMenu();
    CreateVictoryMenu();

    SetupSubscriptions();
}

void GameUIController::SetupSubscriptions()
{
    m_stateSub = m_context.Events.SubscribeScoped<GameStateChangedEvent>([this](const GameStateChangedEvent& e) {
        ShowState(e.State);
    });

    m_scoreSub = m_context.Events.SubscribeScoped<ScoreChangedEvent>([this](const ScoreChangedEvent& e) {
        if (m_scoreTextEntity != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_scoreTextEntity) && m_registry.HasComponent<RectTransform>(m_scoreTextEntity))
        {
            auto& textComp = m_registry.GetComponent<TextComponent>(m_scoreTextEntity);
            auto& textRect = m_registry.GetComponent<RectTransform>(m_scoreTextEntity);
            textComp.Text = "Score : " + std::to_string(e.Score);

            Vector2f textSize = m_context.Render.GetTextSize(textComp.Text, textComp.FontId, textComp.FontSize);
            if (m_textFeedback)
            {
                m_textFeedback->SetFlamePosition(textRect, textSize.X + 40.0f, 50.0f);
            }
        }
    });

    m_livesSub = m_context.Events.SubscribeScoped<LivesChangedEvent>([this](const LivesChangedEvent& e) {
        UpdateHearts(e.Lives);
    });
}

void GameUIController::ShowState(GameUIState state)
{
    if (state != GameUIState::GameOver && state != GameUIState::Victory && m_gameOverStagingActive)
    {
        ResetGameOverStaging();
    }
    if (state != GameUIState::GameOver && state != GameUIState::Victory && state != GameUIState::LevelTransition)
    {
        m_summaryState.Reset();
        m_summaryPendingForGameOver = false;
    }

    m_currentState = state;

    bool isSettingsOpen = m_settingsController.IsOpen();

    bool isLevelSelectOpen = false;
    if (m_levelSelectCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelSelectCanvas))
    {
        isLevelSelectOpen = m_registry.GetComponent<CanvasComponent>(m_levelSelectCanvas).IsEnabled;
    }

    if (m_pauseCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_pauseCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_pauseCanvas).IsEnabled = (state == GameUIState::Paused && !isSettingsOpen && !isLevelSelectOpen);
    }

    if (m_uiCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_uiCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_uiCanvas).IsEnabled =
            (state == GameUIState::Playing || state == GameUIState::Countdown || (state == GameUIState::Paused && !isSettingsOpen && !isLevelSelectOpen));
    }

    if (state != GameUIState::Paused)
    {
        if (m_levelSelectCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelSelectCanvas))
        {
            m_registry.GetComponent<CanvasComponent>(m_levelSelectCanvas).IsEnabled = false;
            ClearLevelSelectCards();
        }

        if (m_settingsController.IsOpen())
        {
            m_settingsController.Close();
        }
    }

    if (m_powerUpTesterCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_powerUpTesterCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_powerUpTesterCanvas).IsEnabled = (m_powerUpTesterActive && state == GameUIState::Playing);
    }

    if (m_gameOverCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_gameOverCanvas))
    {
        const bool showDashboard = !m_disableGameOverUI &&
            (state == GameUIState::GameOver || state == GameUIState::Victory) &&
            !IsGameOverIntroActive();
        m_registry.GetComponent<CanvasComponent>(m_gameOverCanvas).IsEnabled = showDashboard;
    }

    if (m_levelClearCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelClearCanvas))
    {
        bool isLevelClear = !m_disableLevelClearUI && (state == GameUIState::LevelTransition);
        m_registry.GetComponent<CanvasComponent>(m_levelClearCanvas).IsEnabled = isLevelClear;
        if (isLevelClear)
        {
            SyncSummaryWidgetsToState();
        }
    }

    if (m_victoryCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_victoryCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_victoryCanvas).IsEnabled = false;
    }
}

void GameUIController::OnUpdate(float dt)
{
    m_summaryJustSkippedThisFrame = false;

    // 0. Settings / Rebinding update
    m_settingsController.Update(dt);
    if (m_settingsController.IsRebinding())
    {
        return;
    }

    // 1. Escape or Gamepad B navigation for submenus / modals
    if (m_context.Input.IsMenuCancelTriggered())
    {
        if (m_levelSelectCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelSelectCanvas) &&
            m_registry.GetComponent<CanvasComponent>(m_levelSelectCanvas).IsEnabled)
        {
            if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 80.0f);
            CloseLevelSelectModal();
            return;
        }
        if (m_settingsController.IsOpen())
        {
            CloseSettingsLayout();
            return;
        }
    }

    // 2. Active Level Select modal updates
    if (m_levelSelectCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelSelectCanvas) &&
        m_registry.GetComponent<CanvasComponent>(m_levelSelectCanvas).IsEnabled)
    {
        m_levelSelectAnimTime += dt;

        auto& levelManager = m_scene.GetLevelManager();
        const int totalLevels = levelManager.GetLevelCount();
        constexpr int kInGameCardsPerPage = 5;
        constexpr float kInGameCardW = 250.0f;
        constexpr float kInGameCardH = 430.0f;
        constexpr float kInGameCardGap = 35.0f;
        constexpr float kInGameCardCenterY = 0.0f;
        const int totalPages = std::max(1, (totalLevels + kInGameCardsPerPage - 1) / kInGameCardsPerPage);

        // Page flip
        if ((m_context.Input.IsKeyPress(KeyCode::Left) || m_context.Input.IsJoystickButtonPress(0, 4) || m_context.Input.IsJoystickButtonPress(0, 100)) && m_levelSelectPage > 0)
        {
            if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 80.0f);
            m_levelSelectPage--;
            m_selectedLevelCard = m_levelSelectPage * kInGameCardsPerPage;
        }
        else if ((m_context.Input.IsKeyPress(KeyCode::Right) || m_context.Input.IsJoystickButtonPress(0, 5) || m_context.Input.IsJoystickButtonPress(0, 101)) && m_levelSelectPage < totalPages - 1)
        {
            if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 80.0f);
            m_levelSelectPage++;
            m_selectedLevelCard = m_levelSelectPage * kInGameCardsPerPage;
        }

        const int startLevelIndex = m_levelSelectPage * kInGameCardsPerPage;
        for (int slot = 0; slot < 5; ++slot)
        {
            KeyCode key = static_cast<KeyCode>(static_cast<int>(KeyCode::Num1) + slot);
            KeyCode numpadKey = static_cast<KeyCode>(static_cast<int>(KeyCode::Numpad1) + slot);
            if (m_context.Input.IsKeyPress(key) || m_context.Input.IsKeyPress(numpadKey))
            {
                int lvlIdx = startLevelIndex + slot;
                if (lvlIdx < totalLevels && levelManager.IsLevelUnlocked(lvlIdx + 1))
                {
                    if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 80.0f);
                    CloseLevelSelectModal();
                    m_scene.LoadLevel(lvlIdx, /*preserveStats=*/false);
                    m_scene.StartCountdown();
                    return;
                }
            }
        }

        // Enter / Space / Gamepad A to launch selected
        if (m_context.Input.IsKeyPress(KeyCode::Enter) || m_context.Input.IsKeyPress(KeyCode::Space) || m_context.Input.IsJoystickButtonPress(0, 0))
        {
            int lvlIdx = m_selectedLevelCard;
            if (lvlIdx >= 0 && lvlIdx < totalLevels && levelManager.IsLevelUnlocked(lvlIdx + 1))
            {
                if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 80.0f);
                CloseLevelSelectModal();
                m_scene.LoadLevel(lvlIdx, /*preserveStats=*/false);
                m_scene.StartCountdown();
                return;
            }
        }

        // Hover tracking and mouse click
        auto [mouseX, mouseY] = m_context.Input.GetMousePosition();
        const Vector2f viewSize = m_context.Render.GetLogicalViewSize();
        const float screenCenterX = viewSize.X * 0.5f;
        const float screenCenterY = viewSize.Y * 0.5f;
        const Vector2f centeredMouse{ mouseX - screenCenterX, mouseY - screenCenterY };

        constexpr float totalSpan = static_cast<float>(kInGameCardsPerPage) * kInGameCardW + static_cast<float>(kInGameCardsPerPage - 1) * kInGameCardGap;
        constexpr float startX = -(totalSpan - kInGameCardW) * 0.5f;
        constexpr float stepX = kInGameCardW + kInGameCardGap;

        m_hoveredLevelCard = -1;
        const int levelsOnThisPage = std::clamp(totalLevels - startLevelIndex, 0, kInGameCardsPerPage);
        const bool mouseClicked = m_context.Input.IsMouseButtonPress(MouseButton::Left);

        for (int slot = 0; slot < levelsOnThisPage; ++slot)
        {
            const float cX = startX + static_cast<float>(slot) * stepX;
            const float cY = kInGameCardCenterY;

            if (centeredMouse.X >= cX - kInGameCardW * 0.5f && centeredMouse.X <= cX + kInGameCardW * 0.5f &&
                centeredMouse.Y >= cY - kInGameCardH * 0.5f && centeredMouse.Y <= cY + kInGameCardH * 0.5f)
            {
                m_hoveredLevelCard = startLevelIndex + slot;
                if (mouseClicked)
                {
                    m_selectedLevelCard = m_hoveredLevelCard;
                    int lvlIdx = m_selectedLevelCard;
                    if (lvlIdx < totalLevels && levelManager.IsLevelUnlocked(lvlIdx + 1))
                    {
                        if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 80.0f);
                        CloseLevelSelectModal();
                        m_scene.LoadLevel(lvlIdx, /*preserveStats=*/false);
                        m_scene.StartCountdown();
                        return;
                    }
                }
                break;
            }
        }

        // Navigation arrows click
        if (totalPages > 1 && mouseClicked)
        {
            constexpr float arrowX = (totalSpan * 0.5f) + 60.0f;
            if (centeredMouse.X >= -arrowX - 27.0f && centeredMouse.X <= -arrowX + 27.0f &&
                centeredMouse.Y >= kInGameCardCenterY - 37.0f && centeredMouse.Y <= kInGameCardCenterY + 37.0f)
            {
                if (m_levelSelectPage > 0)
                {
                    if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 80.0f);
                    m_levelSelectPage--;
                    m_selectedLevelCard = m_levelSelectPage * kInGameCardsPerPage;
                }
            }
            else if (centeredMouse.X >= arrowX - 27.0f && centeredMouse.X <= arrowX + 27.0f &&
                     centeredMouse.Y >= kInGameCardCenterY - 37.0f && centeredMouse.Y <= kInGameCardCenterY + 37.0f)
            {
                if (m_levelSelectPage < totalPages - 1)
                {
                    if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 80.0f);
                    m_levelSelectPage++;
                    m_selectedLevelCard = m_levelSelectPage * kInGameCardsPerPage;
                }
            }
        }

        // Back button click
        constexpr float backY = 330.0f;
        constexpr float backW = 300.0f;
        constexpr float backH = 52.0f;
        if (mouseClicked &&
            centeredMouse.X >= -backW * 0.5f && centeredMouse.X <= backW * 0.5f &&
            centeredMouse.Y >= backY - backH * 0.5f && centeredMouse.Y <= backY + backH * 0.5f)
        {
            if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 80.0f);
            CloseLevelSelectModal();
            return;
        }
    }

    if (m_currentState == GameUIState::GameOver && m_gameOverStagingActive && !m_disableGameOverUI)
    {
        m_gameOverAnimTime += dt;

        if (!m_gameOverVoicePlayed && m_gameOverAnimTime >= kGameOverVoiceTime)
        {
            m_gameOverVoicePlayed = true;
            if (m_scene.IsAudioEnabled() && m_gameOverVoiceSfxId != 0)
            {
                m_context.Audio.PlaySfx(m_gameOverVoiceSfxId, 100.0f);
            }
        }

        // Allow skipping straight to the dashboard once the voice slam has played
        if (m_gameOverAnimTime >= 0.85f && m_gameOverAnimTime < kGameOverCardRevealTime)
        {
            if (m_context.Input.IsMouseButtonPress(MouseButton::Left) || m_context.Input.IsKeyPress(KeyCode::Enter))
            {
                m_gameOverAnimTime = kGameOverCardRevealTime;
            }
        }

        if (m_gameOverAnimTime >= kGameOverCardRevealTime &&
            m_gameOverCanvas != NULL_ENTITY &&
            m_registry.HasComponent<CanvasComponent>(m_gameOverCanvas))
        {
            m_registry.GetComponent<CanvasComponent>(m_gameOverCanvas).IsEnabled = true;
            if (m_summaryPendingForGameOver)
            {
                m_summaryPendingForGameOver = false;
                m_summaryState.Begin(m_pendingSummaryData);
                SyncSummaryWidgetsToState();
            }
        }
    }

    if ((m_currentState == GameUIState::GameOver && !m_disableGameOverUI && !IsGameOverIntroActive()) ||
        (m_currentState == GameUIState::Victory && !m_disableGameOverUI) ||
        (m_currentState == GameUIState::LevelTransition && !m_disableLevelClearUI))
    {
        UpdatePostMatchSummary(dt);
    }

    if (m_currentState == GameUIState::Playing && m_textFeedback)
    {
        m_textFeedback->OnUpdate(dt, m_scene.GetScoreManager().GetComboMultiplier(), m_scene.GetScoreManager().GetScore());
    }
}

void GameUIController::TriggerQuitToMenu()
{
    if (m_onQuitOverride)
    {
        m_onQuitOverride();
        return;
    }
    m_context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 1.0f, AudioMixer::kNominalMusicLevel, true);
    MenuScene::SetReturnWithDezoom(true);
    m_context.Scenes.LoadSceneWithTransition<MenuScene>(SceneTransitionType::StaticSnow, 0.65f);
}

void GameUIController::SetUseExternalHudFrame(bool enabled)
{
    m_useExternalHudFrame = enabled;
    if (m_scoreTextEntity != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_scoreTextEntity))
    {
        m_registry.GetComponent<RectTransform>(m_scoreTextEntity).IsActive = !enabled;
    }
    for (Entity heart : m_heartEntities)
    {
        if (m_registry.IsAlive(heart) && m_registry.HasComponent<RectTransform>(heart))
        {
            m_registry.GetComponent<RectTransform>(heart).IsActive = !enabled;
        }
    }
    if (m_textFeedback)
    {
        m_textFeedback->SetFlameVisible(!enabled);
    }
    if (!enabled)
    {
        UpdateHearts(m_scene.GetLives());
    }
}

void GameUIController::UpdateHearts(int lives)
{
    for (int i = 0; i < 3; ++i)
    {
        if (static_cast<size_t>(i) >= m_heartEntities.size()) continue;
        Entity heart = m_heartEntities[i];
        if (!m_registry.IsAlive(heart)) continue;

        int tier = 0;
        if (lives > 0)
        {
            if (lives <= 3)
            {
                tier = (i < lives) ? 1 : 0;
            }
            else
            {
                int extra = lives - 3;
                tier = 1;
                if (extra >= i + 1) tier++;
                if (extra >= i + 4) tier++;
            }
        }

        if (m_registry.HasComponent<RectTransform>(heart))
        {
            m_registry.GetComponent<RectTransform>(heart).IsActive = (!m_useExternalHudFrame && tier > 0);
        }

        if (tier > 0 && m_registry.HasComponent<SpriteComponent>(heart))
        {
            auto& sprite = m_registry.GetComponent<SpriteComponent>(heart);
            if (tier == 3 && m_heartGreenTexId != 0)
            {
                sprite.TextureId = m_heartGreenTexId;
            }
            else if (tier == 2 && m_heartYellowTexId != 0)
            {
                sprite.TextureId = m_heartYellowTexId;
            }
            else
            {
                sprite.TextureId = m_heartTexId;
            }
            sprite.Tint = Colors::White;
        }
    }
}

void GameUIController::TriggerLifeLostAnimation(int currentLives)
{
    if (currentLives <= 0) return;

    int heartIndex = 0;
    uint32_t hitTextureId = m_heartTexId;
    int previousTier = 1;

    if (currentLives <= 3)
    {
        heartIndex = currentLives - 1;
        hitTextureId = m_heartTexId;
        previousTier = 1;
    }
    else
    {
        int extra = currentLives - 3;
        heartIndex = (extra - 1) % 3;
        if (extra > 3)
        {
            hitTextureId = (m_heartGreenTexId != 0) ? m_heartGreenTexId : m_heartTexId;
            previousTier = 3;
        }
        else
        {
            hitTextureId = (m_heartYellowTexId != 0) ? m_heartYellowTexId : m_heartTexId;
            previousTier = 2;
        }
    }

    if (heartIndex >= 0 && static_cast<size_t>(heartIndex) < m_heartEntities.size())
    {
        Entity actualHeart = m_heartEntities[heartIndex];

        if (m_registry.HasComponent<RectTransform>(actualHeart) &&
            m_registry.HasComponent<RectTransform>(m_explodingHeart) &&
            m_registry.HasComponent<SpriteComponent>(m_explodingHeart) &&
            m_registry.HasComponent<TweenComponent>(m_explodingHeart))
        {
            auto& actualTransform = m_registry.GetComponent<RectTransform>(actualHeart);
            auto& t = m_registry.GetComponent<RectTransform>(m_explodingHeart);
            auto& s = m_registry.GetComponent<SpriteComponent>(m_explodingHeart);
            auto& tweenComp = m_registry.GetComponent<TweenComponent>(m_explodingHeart);

            t.Position = actualTransform.Position;
            t.AnchorPoint = actualTransform.AnchorPoint;
            t.Parent = actualTransform.Parent;
            t.Size = actualTransform.Size;
            s.TextureId = hitTextureId;
            s.Tint = Colors::White;

            TweenConfig<float> config;
            config.Start = 0.0f;
            config.End = 1.0f;
            config.Duration = 0.5f;
            config.Ease = EasingFunctions::EasingType::EaseOutQuad;

            Entity heartEntity = m_explodingHeart;
            Vector2f baseSize = t.Size;

            config.Setter = [this, heartEntity, baseSize](float val) {
                if (m_registry.HasComponent<RectTransform>(heartEntity) && m_registry.HasComponent<SpriteComponent>(heartEntity)) {
                    auto& transform = m_registry.GetComponent<RectTransform>(heartEntity);
                    auto& sprite = m_registry.GetComponent<SpriteComponent>(heartEntity);

                    transform.Size = Vector2f{baseSize.X + baseSize.X * 1.5f * val, baseSize.Y + baseSize.Y * 1.5f * val};
                    sprite.Tint.a = static_cast<uint8_t>(255.0f * (1.0f - val));
                }
            };

            tweenComp.AddTween(config);

            if (previousTier == 1)
            {
                actualTransform.IsActive = false;
            }
            else if (previousTier == 2)
            {
                if (m_registry.HasComponent<SpriteComponent>(actualHeart))
                {
                    m_registry.GetComponent<SpriteComponent>(actualHeart).TextureId = m_heartTexId;
                }
            }
            else if (previousTier == 3)
            {
                if (m_registry.HasComponent<SpriteComponent>(actualHeart))
                {
                    m_registry.GetComponent<SpriteComponent>(actualHeart).TextureId = (m_heartYellowTexId != 0) ? m_heartYellowTexId : m_heartTexId;
                }
            }
        }
    }
}

void GameUIController::SetHeartActive(int index, bool active)
{
    if (index >= 0 && static_cast<size_t>(index) < m_heartEntities.size())
    {
        Entity heart = m_heartEntities[index];
        if (m_registry.HasComponent<RectTransform>(heart))
        {
            m_registry.GetComponent<RectTransform>(heart).IsActive = active;
        }
    }
}

void GameUIController::ResetGameOverStaging()
{
    m_gameOverStagingActive = false;
    m_gameOverVoicePlayed = false;
    m_gameOverAnimTime = 0.0f;
    m_summaryPendingForGameOver = false;
    m_summaryState.Reset();
}

bool GameUIController::IsGameOverIntroActive() const noexcept
{
    return m_gameOverStagingActive && !m_isVictoryScreen && (m_gameOverAnimTime < kGameOverCardRevealTime);
}

bool GameUIController::IsSummaryAnimationActive() const noexcept
{
    return m_summaryJustSkippedThisFrame || (m_summaryState.IsActive() && !m_summaryState.IsFinished());
}

void GameUIController::ApplyGameOverPostProcess(PostProcessParams& params) const
{
    if (!m_gameOverStagingActive || m_isVictoryScreen || m_disableGameOverUI)
    {
        return;
    }

    const float t = m_gameOverAnimTime;
    if (t < kGameOverVoiceTime)
    {
        // Phase 1: CRT glass impact shatter, heavy tearing, chromatic split & electrical flash
        const float p = std::clamp(t / kGameOverVoiceTime, 0.0f, 1.0f);
        params.GlitchIntensity = std::max(params.GlitchIntensity, 1.35f * (1.0f - 0.30f * p));
        params.ChromaticAberration = std::max(
            params.ChromaticAberration,
            0.044f * (1.0f - 0.45f * p) + 0.010f * std::abs(std::sin(t * 52.0f)));
        params.ScanlineFlicker = std::max(params.ScanlineFlicker, 0.95f);

        if (t < 0.20f)
        {
            const float f = 1.0f - (t / 0.20f);
            params.FlashIntensity = std::max(params.FlashIntensity, f * f * 0.52f);
            params.FlashColor = Color{255, 225, 230, 255};
        }
        else if (t > kGameOverVoiceTime - 0.08f)
        {
            // Sharp cathode collapse flash right before "GAME OVER" slam
            const float f = std::clamp((t - (kGameOverVoiceTime - 0.08f)) / 0.08f, 0.0f, 1.0f);
            params.FlashIntensity = std::max(params.FlashIntensity, f * 0.35f);
            params.FlashColor = Color{255, 70, 90, 255};
        }

        params.VignetteIntensity = std::max(params.VignetteIntensity, 0.38f + 0.46f * p);
        params.VignetteColor = Color{40, 4, 10, 255};
    }
    else if (t < kGameOverCardRevealTime)
    {
        // Phase 2: "GAME OVER" vocal slam decaying into crisp CRT framing
        const float dtVoice = t - kGameOverVoiceTime;
        const float p = std::clamp(dtVoice / (kGameOverCardRevealTime - kGameOverVoiceTime), 0.0f, 1.0f);
        const float slamDecay = std::exp(-6.5f * dtVoice);

        params.GlitchIntensity = std::max(params.GlitchIntensity, 0.55f * slamDecay);
        params.ChromaticAberration = std::max(params.ChromaticAberration, 0.006f + 0.024f * slamDecay);
        params.ScanlineFlicker = std::max(params.ScanlineFlicker, 0.40f * slamDecay);
        params.VignetteIntensity = std::max(params.VignetteIntensity, 0.68f - 0.22f * p);
        params.VignetteColor = m_isEndlessGameOver ? Color{26, 8, 22, 255} : Color{36, 5, 10, 255};
    }
    else
    {
        // Phase 3: Settled readable dashboard with subtle dark CRT vignette
        params.GlitchIntensity = 0.0f;
        params.ScanlineFlicker = 0.0f;
        params.ChromaticAberration = 0.005f;
        params.VignetteIntensity = std::max(params.VignetteIntensity, 0.44f);
        params.VignetteColor = m_isEndlessGameOver ? Color{12, 20, 34, 255} : Color{28, 6, 12, 255};
    }
}

void GameUIController::ConfigureGameOverStatTiles(
    uint32_t finalScore,
    uint32_t earnedCredits,
    int stageOrWave,
    bool isEndless,
    bool isVictory,
    float survivalTime,
    int maxCombo,
    uint32_t bricksDestroyed)
{
    struct TileSpec
    {
        const char* Label;
        std::string Value;
        Color ValueColor;
    };

    std::vector<TileSpec> specs;
    if (isEndless)
    {
        specs.push_back({"SCORE", std::to_string(finalScore), Colors::White});
        specs.push_back({"WAVE", std::to_string(std::max(1, stageOrWave)), Color{255, 215, 95, 255}});
        specs.push_back({"TIME", LeaderboardManager::FormatSurvivalTime(survivalTime), Color{110, 235, 255, 255}});
        specs.push_back({"MAX COMBO", "x" + std::to_string(std::max(1, maxCombo)), Color{255, 130, 195, 255}});
        specs.push_back({"CREDITS", "+" + std::to_string(earnedCredits) + " CR", Color{110, 255, 175, 255}});
    }
    else
    {
        specs.push_back({"SCORE", std::to_string(finalScore), Colors::White});
        specs.push_back({
            "STAGE",
            isVictory ? ("ALL " + std::to_string(std::max(1, stageOrWave))) : std::to_string(std::max(1, stageOrWave)),
            isVictory ? Colors::Gold : Color{110, 235, 255, 255}
        });
        specs.push_back({"BRICKS", std::to_string(bricksDestroyed), Color{130, 225, 255, 255}});
        specs.push_back({"MAX COMBO", "x" + std::to_string(std::max(1, maxCombo)), Color{255, 130, 195, 255}});
        specs.push_back({"CREDITS", "+" + std::to_string(earnedCredits) + " CR", Color{255, 215, 95, 255}});
    }

    const size_t count = specs.size();
    constexpr float totalSpan = 960.0f;
    const float gap = (count > 3) ? 16.0f : 28.0f;
    const float tileW = (totalSpan - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
    const float startX = -(totalSpan - tileW) * 0.5f;
    constexpr float tileY = -242.0f;
    constexpr float tileH = 82.0f;

    for (size_t i = 0; i < m_gameOverStatTiles.size(); ++i)
    {
        const auto& tile = m_gameOverStatTiles[i];
        const bool active = (i < count);

        auto setActive = [this](Entity e, bool on) {
            if (e != NULL_ENTITY && m_registry.HasComponent<RectTransform>(e))
            {
                m_registry.GetComponent<RectTransform>(e).IsActive = on;
            }
        };

        setActive(tile.Bg, active);
        setActive(tile.LabelText, active);
        setActive(tile.ValueText, active);
        if (!active) continue;

        const float cx = startX + static_cast<float>(i) * (tileW + gap);

        if (tile.Bg != NULL_ENTITY)
        {
            if (m_registry.HasComponent<RectTransform>(tile.Bg))
            {
                auto& rt = m_registry.GetComponent<RectTransform>(tile.Bg);
                rt.Position = {cx, tileY};
                rt.Size = {tileW, tileH};
            }
            if (m_registry.HasComponent<PanelComponent>(tile.Bg))
            {
                m_registry.GetComponent<PanelComponent>(tile.Bg).Tint =
                    isVictory ? Color{32, 26, 16, 230}
                              : (isEndless ? Color{16, 26, 42, 232} : Color{24, 18, 34, 232});
            }
        }

        if (tile.LabelText != NULL_ENTITY)
        {
            if (m_registry.HasComponent<RectTransform>(tile.LabelText))
            {
                m_registry.GetComponent<RectTransform>(tile.LabelText).Position = {cx, tileY - 21.0f};
            }
            if (m_registry.HasComponent<TextComponent>(tile.LabelText))
            {
                auto& lbl = m_registry.GetComponent<TextComponent>(tile.LabelText);
                lbl.Text = specs[i].Label;
                lbl.FontSize = (count > 3) ? 16.0f : 18.0f;
                lbl.Tint = Color{155, 175, 205, 220};
            }
        }

        if (tile.ValueText != NULL_ENTITY)
        {
            if (m_registry.HasComponent<RectTransform>(tile.ValueText))
            {
                m_registry.GetComponent<RectTransform>(tile.ValueText).Position = {cx, tileY + 12.0f};
            }
            if (m_registry.HasComponent<TextComponent>(tile.ValueText))
            {
                auto& val = m_registry.GetComponent<TextComponent>(tile.ValueText);
                val.Text = specs[i].Value;
                val.FontSize = (count > 3) ? 28.0f : 34.0f;
                val.Tint = specs[i].ValueColor;
            }
        }
    }
}

void GameUIController::SetupStageClear(
    uint32_t currentScore,
    uint32_t previousBest,
    uint32_t bricksDestroyed,
    int maxCombo,
    float stageTime,
    int stageNumber,
    int livesRemaining)
{
    if (m_disableLevelClearUI) return;

    const uint32_t timeBonus = (stageTime > 0.0f && stageTime < 120.0f)
        ? static_cast<uint32_t>((120.0f - stageTime) * 10.0f)
        : 0u;
    const uint32_t livesBonus = static_cast<uint32_t>(std::max(0, livesRemaining)) * 500u;
    const uint32_t earnedCredits = ProfileManager::ConvertScoreToCredits(currentScore);

    PostMatchSummaryData data{};
    data.Mode = PostMatchMode::StageClear;
    data.Title = "STAGE " + std::to_string(std::max(1, stageNumber)) + " CLEARED";
    data.FinalScore = currentScore;
    data.PreviousBestScore = previousBest;
    data.IsNewHighScore = (currentScore > 0 && currentScore > previousBest);
    data.BricksDestroyed = bricksDestroyed;
    data.MaxCombo = std::max(1, maxCombo);
    data.ElapsedSeconds = std::max(0.0f, stageTime);
    data.StageOrWave = std::max(1, stageNumber);
    data.LivesRemaining = std::max(0, livesRemaining);
    data.TimeOrWaveBonus = timeBonus;
    data.LivesBonus = livesBonus;
    data.EarnedCredits = earnedCredits;
    data.RankGrade = PostMatchSummaryState::ComputeRankGrade(data);

    m_summaryPendingForGameOver = false;
    m_summaryState.Begin(data);
    SyncSummaryWidgetsToState();
}

void GameUIController::SetupGameOver(
    uint32_t finalScore,
    int finalLevel,
    uint32_t previousBest,
    uint32_t bricksDestroyed,
    int maxCombo,
    float runTime)
{
    if (m_disableGameOverUI) return;

    m_isEndlessGameOver = false;
    m_isVictoryScreen = false;
    m_activeLeaderboardCategory = LeaderboardCategory::Campaign;
    m_gameOverStagingActive = true;
    m_gameOverVoicePlayed = false;
    m_gameOverAnimTime = 0.0f;

    if (m_gameOverCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_gameOverCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_gameOverCanvas).IsEnabled = false;
    }

    if (m_scene.IsAudioEnabled())
    {
        if (m_tvSwitchSfxId != 0) m_context.Audio.PlaySfx(m_tvSwitchSfxId, 95.0f);
        if (m_tvStaticSfxId != 0) m_context.Audio.PlaySfx(m_tvStaticSfxId, 82.0f);
    }

    std::string defaultName = ProfileManager::Get().GetUsername();
    m_enteredPlayerName.clear();

    const uint32_t earnedCredits = ProfileManager::ConvertScoreToCredits(finalScore);

    if (m_gameOverTitleText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverTitleText))
    {
        auto& titleComp = m_registry.GetComponent<TextComponent>(m_gameOverTitleText);
        titleComp.Text = "GAME OVER";
        titleComp.Tint = Color{245, 55, 68, 255};
    }

    if (m_gameOverBorderPanel != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(m_gameOverBorderPanel))
    {
        m_registry.GetComponent<PanelComponent>(m_gameOverBorderPanel).Tint = Color{220, 48, 62, 185};
    }
    if (m_gameOverTopAccent != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(m_gameOverTopAccent))
    {
        m_registry.GetComponent<PanelComponent>(m_gameOverTopAccent).Tint = Color{245, 55, 68, 235};
    }
    if (m_gameOverTableDivider != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(m_gameOverTableDivider))
    {
        m_registry.GetComponent<PanelComponent>(m_gameOverTableDivider).Tint = Color{255, 200, 55, 180};
    }

    ConfigureGameOverStatTiles(finalScore, earnedCredits, finalLevel, /*isEndless=*/false, /*isVictory=*/false, runTime, maxCombo, bricksDestroyed);

    if (m_replayBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_replayBtn))
    {
        m_registry.GetComponent<TextComponent>(m_replayBtn).Text = "RETRY";
    }
    if (m_gameOverMainMenuBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverMainMenuBtn))
    {
        m_registry.GetComponent<TextComponent>(m_gameOverMainMenuBtn).Text = "MAIN MENU";
    }

    m_pendingSummaryData = PostMatchSummaryData{};
    m_pendingSummaryData.Mode = PostMatchMode::GameOver;
    m_pendingSummaryData.Title = "GAME OVER";
    m_pendingSummaryData.FinalScore = finalScore;
    m_pendingSummaryData.PreviousBestScore = previousBest;
    m_pendingSummaryData.IsNewHighScore = (finalScore > 0 && finalScore > previousBest);
    m_pendingSummaryData.BricksDestroyed = bricksDestroyed;
    m_pendingSummaryData.MaxCombo = std::max(1, maxCombo);
    m_pendingSummaryData.ElapsedSeconds = std::max(0.0f, runTime);
    m_pendingSummaryData.StageOrWave = std::max(1, finalLevel);
    m_pendingSummaryData.EarnedCredits = earnedCredits;
    m_pendingSummaryData.RankGrade = PostMatchSummaryState::ComputeRankGrade(m_pendingSummaryData);
    m_summaryPendingForGameOver = true;
    m_summaryState.Reset();

    if (m_gameOverStatusText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverStatusText))
    {
        auto& statusComp = m_registry.GetComponent<TextComponent>(m_gameOverStatusText);
        statusComp.Text.clear();
        statusComp.Tint = Color{110, 255, 190, 255};
    }

    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_nameInputEntity))
    {
        m_registry.GetComponent<RectTransform>(m_nameInputEntity).IsActive = true;
    }
    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<TextInputComponent>(m_nameInputEntity))
    {
        auto& input = m_registry.GetComponent<TextInputComponent>(m_nameInputEntity);
        input.Text = defaultName;
        input.Placeholder = "NAME";
        input.IsFocused = false;
    }
    if (m_submitNameBtn != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_submitNameBtn))
    {
        m_registry.GetComponent<RectTransform>(m_submitNameBtn).IsActive = true;
    }
    if (m_submitNameBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_submitNameBtn))
    {
        m_registry.GetComponent<TextComponent>(m_submitNameBtn).Text = "SAVE";
    }

    if (!defaultName.empty())
    {
        // Auto-record silently without clashing with CRT shatter audio
        const uint32_t savedSfx = m_scoreRecordedSfxId;
        m_scoreRecordedSfxId = 0;
        SubmitHighScore(defaultName, finalScore, finalLevel);
        m_scoreRecordedSfxId = savedSfx;
    }
    else
    {
        RefreshLeaderboardUI();
    }
}

void GameUIController::SetupEndlessGameOver(
    uint32_t finalScore,
    int highestWave,
    float survivalTime,
    int maxCombo,
    uint32_t previousBest,
    uint32_t bricksDestroyed)
{
    if (m_disableGameOverUI) return;

    m_isEndlessGameOver = true;
    m_isVictoryScreen = false;
    m_endlessFinalWave = std::max(1, highestWave);
    m_endlessFinalSurvivalTime = std::max(0.0f, survivalTime);
    m_endlessFinalMaxCombo = std::max(0, maxCombo);
    m_activeLeaderboardCategory = LeaderboardCategory::Endless;
    m_gameOverStagingActive = true;
    m_gameOverVoicePlayed = false;
    m_gameOverAnimTime = 0.0f;

    if (m_gameOverCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_gameOverCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_gameOverCanvas).IsEnabled = false;
    }

    if (m_scene.IsAudioEnabled())
    {
        if (m_tvSwitchSfxId != 0) m_context.Audio.PlaySfx(m_tvSwitchSfxId, 95.0f);
        if (m_tvStaticSfxId != 0) m_context.Audio.PlaySfx(m_tvStaticSfxId, 82.0f);
    }

    std::string defaultName = ProfileManager::Get().GetUsername();
    m_enteredPlayerName.clear();

    const uint32_t earnedCredits = ProfileManager::ConvertScoreToCredits(finalScore);

    if (m_gameOverTitleText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverTitleText))
    {
        auto& titleComp = m_registry.GetComponent<TextComponent>(m_gameOverTitleText);
        titleComp.Text = "GAME OVER";
        titleComp.Tint = Color{255, 65, 118, 255};
    }

    if (m_gameOverBorderPanel != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(m_gameOverBorderPanel))
    {
        m_registry.GetComponent<PanelComponent>(m_gameOverBorderPanel).Tint = Color{65, 200, 245, 185};
    }
    if (m_gameOverTopAccent != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(m_gameOverTopAccent))
    {
        m_registry.GetComponent<PanelComponent>(m_gameOverTopAccent).Tint = Color{255, 65, 118, 235};
    }
    if (m_gameOverTableDivider != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(m_gameOverTableDivider))
    {
        m_registry.GetComponent<PanelComponent>(m_gameOverTableDivider).Tint = Color{75, 215, 255, 195};
    }

    ConfigureGameOverStatTiles(
        finalScore, earnedCredits, m_endlessFinalWave,
        /*isEndless=*/true, /*isVictory=*/false,
        m_endlessFinalSurvivalTime, m_endlessFinalMaxCombo, bricksDestroyed);

    if (m_replayBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_replayBtn))
    {
        m_registry.GetComponent<TextComponent>(m_replayBtn).Text = "RETRY";
    }
    if (m_gameOverMainMenuBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverMainMenuBtn))
    {
        m_registry.GetComponent<TextComponent>(m_gameOverMainMenuBtn).Text = "MAIN MENU";
    }

    m_pendingSummaryData = PostMatchSummaryData{};
    m_pendingSummaryData.Mode = PostMatchMode::EndlessGameOver;
    m_pendingSummaryData.Title = "GAME OVER";
    m_pendingSummaryData.FinalScore = finalScore;
    m_pendingSummaryData.PreviousBestScore = previousBest;
    m_pendingSummaryData.IsNewHighScore = (finalScore > 0 && finalScore > previousBest);
    m_pendingSummaryData.BricksDestroyed = bricksDestroyed;
    m_pendingSummaryData.MaxCombo = std::max(1, m_endlessFinalMaxCombo);
    m_pendingSummaryData.ElapsedSeconds = m_endlessFinalSurvivalTime;
    m_pendingSummaryData.StageOrWave = m_endlessFinalWave;
    m_pendingSummaryData.TimeOrWaveBonus = static_cast<uint32_t>(m_endlessFinalWave) * 250u;
    m_pendingSummaryData.EarnedCredits = earnedCredits;
    m_pendingSummaryData.RankGrade = PostMatchSummaryState::ComputeRankGrade(m_pendingSummaryData);
    m_summaryPendingForGameOver = true;
    m_summaryState.Reset();

    if (m_gameOverStatusText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverStatusText))
    {
        auto& statusComp = m_registry.GetComponent<TextComponent>(m_gameOverStatusText);
        statusComp.Text.clear();
        statusComp.Tint = Color{85, 255, 195, 255};
    }

    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_nameInputEntity))
    {
        m_registry.GetComponent<RectTransform>(m_nameInputEntity).IsActive = true;
    }
    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<TextInputComponent>(m_nameInputEntity))
    {
        auto& input = m_registry.GetComponent<TextInputComponent>(m_nameInputEntity);
        input.Text = defaultName;
        input.Placeholder = "NAME";
        input.IsFocused = false;
    }
    if (m_submitNameBtn != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_submitNameBtn))
    {
        m_registry.GetComponent<RectTransform>(m_submitNameBtn).IsActive = true;
    }
    if (m_submitNameBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_submitNameBtn))
    {
        m_registry.GetComponent<TextComponent>(m_submitNameBtn).Text = "SAVE";
    }

    if (!defaultName.empty())
    {
        const uint32_t savedSfx = m_scoreRecordedSfxId;
        m_scoreRecordedSfxId = 0;
        SubmitEndlessHighScore(defaultName, finalScore, m_endlessFinalWave, m_endlessFinalSurvivalTime, m_endlessFinalMaxCombo);
        m_scoreRecordedSfxId = savedSfx;
    }
    else
    {
        RefreshLeaderboardUI();
    }
}

void GameUIController::SetupVictory(
    uint32_t finalScore,
    uint32_t previousBest,
    uint32_t bricksDestroyed,
    int maxCombo,
    float runTime,
    int livesRemaining)
{
    m_isEndlessGameOver = false;
    m_isVictoryScreen = true;
    m_activeLeaderboardCategory = LeaderboardCategory::Campaign;
    m_gameOverStagingActive = false;
    m_gameOverVoicePlayed = true;
    m_gameOverAnimTime = kGameOverCardRevealTime;

    std::string defaultName = ProfileManager::Get().GetUsername();
    m_enteredPlayerName.clear();

    const uint32_t earnedCredits = ProfileManager::ConvertScoreToCredits(finalScore);

    if (m_gameOverTitleText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverTitleText))
    {
        auto& titleComp = m_registry.GetComponent<TextComponent>(m_gameOverTitleText);
        titleComp.Text = "VICTORY";
        titleComp.Tint = Colors::Gold;
    }

    if (m_gameOverBorderPanel != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(m_gameOverBorderPanel))
    {
        m_registry.GetComponent<PanelComponent>(m_gameOverBorderPanel).Tint = Color{255, 205, 50, 200};
    }
    if (m_gameOverTopAccent != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(m_gameOverTopAccent))
    {
        m_registry.GetComponent<PanelComponent>(m_gameOverTopAccent).Tint = Color{255, 215, 0, 235};
    }
    if (m_gameOverTableDivider != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(m_gameOverTableDivider))
    {
        m_registry.GetComponent<PanelComponent>(m_gameOverTableDivider).Tint = Color{255, 215, 60, 195};
    }

    ConfigureGameOverStatTiles(finalScore, earnedCredits, m_scene.GetLevelCount(), /*isEndless=*/false, /*isVictory=*/true, runTime, maxCombo, bricksDestroyed);

    if (m_replayBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_replayBtn))
    {
        m_registry.GetComponent<TextComponent>(m_replayBtn).Text = "PLAY AGAIN";
    }
    if (m_gameOverMainMenuBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverMainMenuBtn))
    {
        m_registry.GetComponent<TextComponent>(m_gameOverMainMenuBtn).Text = "MAIN MENU";
    }

    PostMatchSummaryData data{};
    data.Mode = PostMatchMode::Victory;
    data.Title = "VICTORY";
    data.FinalScore = finalScore;
    data.PreviousBestScore = previousBest;
    data.IsNewHighScore = (finalScore > 0 && finalScore > previousBest);
    data.BricksDestroyed = bricksDestroyed;
    data.MaxCombo = std::max(1, maxCombo);
    data.ElapsedSeconds = std::max(0.0f, runTime);
    data.StageOrWave = m_scene.GetLevelCount();
    data.LivesRemaining = std::max(0, livesRemaining);
    data.LivesBonus = static_cast<uint32_t>(std::max(0, livesRemaining)) * 500u;
    data.EarnedCredits = earnedCredits;
    data.RankGrade = PostMatchSummaryState::ComputeRankGrade(data);
    m_summaryPendingForGameOver = false;
    m_summaryState.Begin(data);
    SyncSummaryWidgetsToState();

    if (m_gameOverStatusText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverStatusText))
    {
        auto& statusComp = m_registry.GetComponent<TextComponent>(m_gameOverStatusText);
        statusComp.Text.clear();
        statusComp.Tint = Colors::Gold;
    }

    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_nameInputEntity))
    {
        m_registry.GetComponent<RectTransform>(m_nameInputEntity).IsActive = true;
    }
    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<TextInputComponent>(m_nameInputEntity))
    {
        auto& input = m_registry.GetComponent<TextInputComponent>(m_nameInputEntity);
        input.Text = defaultName;
        input.Placeholder = "NAME";
        input.IsFocused = false;
    }
    if (m_submitNameBtn != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_submitNameBtn))
    {
        m_registry.GetComponent<RectTransform>(m_submitNameBtn).IsActive = true;
    }
    if (m_submitNameBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_submitNameBtn))
    {
        m_registry.GetComponent<TextComponent>(m_submitNameBtn).Text = "SAVE";
    }

    if (m_victoryStatsText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_victoryStatsText))
    {
        m_registry.GetComponent<TextComponent>(m_victoryStatsText).Text =
            "SCORE: " + std::to_string(finalScore) + "   +" + std::to_string(earnedCredits) + " CR";
    }

    if (!defaultName.empty())
    {
        SubmitHighScore(defaultName, finalScore, m_scene.GetLevelCount());
    }
    else
    {
        RefreshLeaderboardUI();
    }
}

bool GameUIController::IsTypingName() const
{
    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<TextInputComponent>(m_nameInputEntity))
    {
        return m_registry.GetComponent<TextInputComponent>(m_nameInputEntity).IsFocused;
    }
    return false;
}

void GameUIController::PromptEnterName()
{
    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<TextInputComponent>(m_nameInputEntity))
    {
        m_registry.GetComponent<TextInputComponent>(m_nameInputEntity).IsFocused = true;
    }

    if (m_gameOverStatusText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverStatusText))
    {
        auto& statusComp = m_registry.GetComponent<TextComponent>(m_gameOverStatusText);
        statusComp.Text = "ENTER NAME";
        statusComp.Tint = Color{255, 85, 85, 255};
    }

    if (m_bounceSfxId != 0 && m_scene.IsAudioEnabled())
    {
        m_context.Audio.PlaySfx(m_bounceSfxId, 90.0f);
    }
}

bool GameUIController::TryConfirmNameBeforeProceeding()
{
    if (!m_enteredPlayerName.empty())
    {
        return true;
    }

    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<TextInputComponent>(m_nameInputEntity))
    {
        auto& input = m_registry.GetComponent<TextInputComponent>(m_nameInputEntity);
        std::string trimmed = input.Text;
        trimmed.erase(0, trimmed.find_first_not_of(" \t\n\r"));
        if (trimmed.find_last_not_of(" \t\n\r") != std::string::npos)
            trimmed.erase(trimmed.find_last_not_of(" \t\n\r") + 1);

        if (!trimmed.empty())
        {
            if (m_isEndlessGameOver)
            {
                SubmitEndlessHighScore(trimmed, m_scene.GetScoreManager().GetScore(), m_endlessFinalWave, m_endlessFinalSurvivalTime, m_endlessFinalMaxCombo);
            }
            else
            {
                SubmitHighScore(trimmed, m_scene.GetScoreManager().GetScore(), m_scene.GetCurrentLevel());
            }
            return true;
        }
    }

    PromptEnterName();
    return false;
}

void GameUIController::RefreshLeaderboardUI()
{
    const bool isEndless = (m_activeLeaderboardCategory == LeaderboardCategory::Endless);
    const auto& entries = m_scene.GetLeaderboard().GetEntries(m_activeLeaderboardCategory);
    const std::string activePlayer = ProfileManager::Get().GetUsername();
    const int playerBestIdx = m_scene.GetLeaderboard().FindPlayerRankIndex(activePlayer, m_activeLeaderboardCategory);

    // Column X alignment matching MenuScene's structured table
    const float colX[5] = {
        isEndless ? -415.0f : -385.0f,
        isEndless ? -215.0f : -130.0f,
        isEndless ?   15.0f :  155.0f,
        isEndless ?  185.0f :  365.0f,
        isEndless ?  375.0f :  375.0f
    };
    const char* headers[5] = {
        "RANK",
        "PLAYER",
        isEndless ? "WAVE" : "STAGE",
        "SCORE",
        "TIME / COMBO"
    };

    for (size_t c = 0; c < 5; ++c)
    {
        Entity hdr = m_leaderboardColHeaders[c];
        if (hdr == NULL_ENTITY) continue;
        const bool showCol = (c < 4) || isEndless;
        if (m_registry.HasComponent<RectTransform>(hdr))
        {
            auto& rt = m_registry.GetComponent<RectTransform>(hdr);
            rt.Position.X = colX[c];
            rt.IsActive = showCol;
        }
        if (m_registry.HasComponent<TextComponent>(hdr))
        {
            auto& txt = m_registry.GetComponent<TextComponent>(hdr);
            txt.Text = headers[c];
            txt.Tint = isEndless ? Color{130, 228, 255, 255} : Color{255, 222, 130, 255};
        }
    }

    for (size_t i = 0; i < LeaderboardManager::MAX_ENTRIES; ++i)
    {
        const auto& row = m_leaderboardRows[i];
        const bool hasEntry = (i < entries.size() && entries[i].Name != "---");
        const bool isPersonalBest = hasEntry && (static_cast<int>(i) == playerBestIdx);

        if (row.RowBg != NULL_ENTITY && m_registry.HasComponent<PanelComponent>(row.RowBg))
        {
            auto& bg = m_registry.GetComponent<PanelComponent>(row.RowBg);
            if (isPersonalBest)
            {
                bg.Tint = isEndless ? Color{20, 78, 108, 235} : Color{90, 68, 22, 230};
            }
            else
            {
                bg.Tint = (i % 2 == 0) ? Color{20, 26, 42, 200} : Color{26, 33, 52, 200};
            }
        }

        Color rowColor = (i == 0) ? Colors::Gold
                       : ((i == 1) ? Color{225, 232, 248, 255}
                       : ((i == 2) ? Color{220, 148, 84, 255} : Color{190, 200, 220, 255}));
        if (!hasEntry)
        {
            rowColor = Color{110, 120, 140, 180};
        }
        else if (isPersonalBest)
        {
            rowColor = Color{105, 255, 200, 255};
        }

        auto updateCell = [this](Entity entity, float xPos, const std::string& text, Color tint, float fontSize, bool active = true) {
            if (entity == NULL_ENTITY) return;
            if (m_registry.HasComponent<RectTransform>(entity))
            {
                auto& rt = m_registry.GetComponent<RectTransform>(entity);
                rt.Position.X = xPos;
                rt.IsActive = active;
            }
            if (m_registry.HasComponent<TextComponent>(entity))
            {
                auto& txt = m_registry.GetComponent<TextComponent>(entity);
                txt.Text = text;
                txt.Tint = tint;
                txt.FontSize = fontSize;
            }
        };

        const std::string rankStr = "#" + std::to_string(i + 1);
        const std::string nameStr = hasEntry ? entries[i].Name : "---";
        const std::string scoreStr = hasEntry ? std::to_string(entries[i].Score) : "0";

        if (isEndless)
        {
            const std::string waveStr = hasEntry ? ("WAVE " + std::to_string(std::max(1, entries[i].WaveReached))) : "---";
            const std::string metricsStr = hasEntry
                ? (LeaderboardManager::FormatSurvivalTime(entries[i].SurvivalTime) + "  x" + std::to_string(entries[i].MaxCombo))
                : "--:--  x0";

            updateCell(row.RankText, colX[0], rankStr, rowColor, 24.0f);
            updateCell(row.PlayerText, colX[1], nameStr, rowColor, 24.0f);
            updateCell(row.Col3Text, colX[2], waveStr, hasEntry ? Color{255, 215, 95, 255} : rowColor, 22.0f);
            updateCell(row.Col4Text, colX[3], scoreStr, rowColor, 24.0f);
            updateCell(row.Col5Text, colX[4], metricsStr, hasEntry ? Color{145, 235, 255, 255} : rowColor, 20.0f, true);
        }
        else
        {
            const std::string stageStr = hasEntry ? ("STAGE " + std::to_string(std::max(1, entries[i].Level))) : "---";

            updateCell(row.RankText, colX[0], rankStr, rowColor, 25.0f);
            updateCell(row.PlayerText, colX[1], nameStr, rowColor, 25.0f);
            updateCell(row.Col3Text, colX[2], stageStr, rowColor, 23.0f);
            updateCell(row.Col4Text, colX[3], scoreStr, rowColor, 25.0f);
            updateCell(row.Col5Text, colX[4], "", rowColor, 20.0f, false);
        }
    }
}

void GameUIController::SubmitHighScore(const std::string& name, uint32_t score, int levelNumber)
{
    std::string safeName = name.empty() ? "PLAYER" : name;
    ProfileManager::Get().SetUsername(safeName);
    int rank = m_scene.GetLeaderboard().AddOrUpdateEntry(m_enteredPlayerName, safeName, score, levelNumber);
    m_enteredPlayerName = safeName;

    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<TextInputComponent>(m_nameInputEntity))
    {
        auto& input = m_registry.GetComponent<TextInputComponent>(m_nameInputEntity);
        input.IsFocused = false;
        input.Text = safeName;
    }
    if (m_submitNameBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_submitNameBtn))
    {
        m_registry.GetComponent<TextComponent>(m_submitNameBtn).Text = "SAVED";
    }

    if (m_gameOverStatusText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverStatusText))
    {
        auto& statusComp = m_registry.GetComponent<TextComponent>(m_gameOverStatusText);
        if (rank > 0 && rank <= 5)
        {
            statusComp.Text = "RANK #" + std::to_string(rank);
            statusComp.Tint = Colors::Gold;
        }
        else
        {
            statusComp.Text = "SAVED";
            statusComp.Tint = Color{95, 245, 165, 255};
        }
    }

    if (m_scoreRecordedSfxId != 0 && m_scene.IsAudioEnabled())
    {
        m_context.Audio.PlaySfx(m_scoreRecordedSfxId, 100.0f);
    }

    m_activeLeaderboardCategory = LeaderboardCategory::Campaign;
    RefreshLeaderboardUI();
}

void GameUIController::SubmitEndlessHighScore(const std::string& name, uint32_t score, int highestWave, float survivalTime, int maxCombo)
{
    std::string safeName = name.empty() ? "PLAYER" : name;
    ProfileManager::Get().SetUsername(safeName);
    int rank = m_scene.GetLeaderboard().AddOrUpdateEndlessEntry(m_enteredPlayerName, safeName, score, highestWave, survivalTime, maxCombo);
    m_enteredPlayerName = safeName;

    if (m_nameInputEntity != NULL_ENTITY && m_registry.HasComponent<TextInputComponent>(m_nameInputEntity))
    {
        auto& input = m_registry.GetComponent<TextInputComponent>(m_nameInputEntity);
        input.IsFocused = false;
        input.Text = safeName;
    }
    if (m_submitNameBtn != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_submitNameBtn))
    {
        m_registry.GetComponent<TextComponent>(m_submitNameBtn).Text = "SAVED";
    }

    if (m_gameOverStatusText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_gameOverStatusText))
    {
        auto& statusComp = m_registry.GetComponent<TextComponent>(m_gameOverStatusText);
        if (rank > 0 && rank <= 5)
        {
            statusComp.Text = "RANK #" + std::to_string(rank);
            statusComp.Tint = Color{90, 240, 255, 255};
        }
        else
        {
            statusComp.Text = "SAVED";
            statusComp.Tint = Color{95, 245, 165, 255};
        }
    }

    if (m_scoreRecordedSfxId != 0 && m_scene.IsAudioEnabled())
    {
        m_context.Audio.PlaySfx(m_scoreRecordedSfxId, 100.0f);
    }

    m_activeLeaderboardCategory = LeaderboardCategory::Endless;
    RefreshLeaderboardUI();
}

void GameUIController::SetPowerUpTesterActive(bool active)
{
    m_powerUpTesterActive = active;
    if (m_powerUpTesterCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_powerUpTesterCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_powerUpTesterCanvas).IsEnabled = (active && m_currentState == GameUIState::Playing);
    }
}

void GameUIController::TogglePowerUpTester()
{
    SetPowerUpTesterActive(!m_powerUpTesterActive);
}

void GameUIController::UpdatePowerUpTesterStatus(const std::string& statusText)
{
    if (m_powerUpStatusText != NULL_ENTITY && m_registry.HasComponent<TextComponent>(m_powerUpStatusText))
    {
        m_registry.GetComponent<TextComponent>(m_powerUpStatusText).Text = statusText;
    }
}

void GameUIController::NavigatePowerUpTester(int delta)
{
    if (m_powerUpTesterButtons.empty()) return;
    int count = static_cast<int>(m_powerUpTesterButtons.size());
    m_powerUpTesterIndex = (m_powerUpTesterIndex + delta + count) % count;
    if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 60.0f, 1.2f);
}

void GameUIController::ActivatePowerUpTesterSelected()
{
    if (m_powerUpTesterButtons.empty()) return;
    if (m_powerUpTesterIndex < 0 || m_powerUpTesterIndex >= static_cast<int>(m_powerUpTesterButtons.size())) return;
    Entity btn = m_powerUpTesterButtons[static_cast<size_t>(m_powerUpTesterIndex)];
    if (m_registry.IsAlive(btn) && m_registry.HasComponent<ButtonComponent>(btn))
    {
        auto& bc = m_registry.GetComponent<ButtonComponent>(btn);
        if (bc.OnClick)
        {
            bc.OnClick();
            if (m_bounceSfxId != 0) m_context.Audio.PlaySfx(m_bounceSfxId, 85.0f, 1.0f);
        }
    }
}

void GameUIController::SpawnComboText(const Vector2f& worldPos, int comboMultiplier, const Camera2D& camera)
{
    if (m_textFeedback && m_uiCanvas != NULL_ENTITY)
    {
        m_textFeedback->SpawnComboText(m_uiCanvas, worldPos, comboMultiplier, camera);
    }
}

void GameUIController::SpawnPowerUpText(PowerUpType type, const Vector2f& worldPos, const Camera2D& camera)
{
    if (m_textFeedback && m_uiCanvas != NULL_ENTITY)
    {
        m_textFeedback->SpawnPowerUpText(m_uiCanvas, worldPos, type, camera);
    }
}


// -------------------------------------------------------------------------------------------------
// UI Builders
// -------------------------------------------------------------------------------------------------

void GameUIController::CreateHUD()
{
    m_uiCanvas = m_registry.CreateEntity();
    m_registry.AddComponent<CanvasComponent>(m_uiCanvas, CanvasComponent{.IsEnabled = true});

    // Score Text
    m_scoreTextEntity = UIFactory::CreateText(m_registry, m_uiCanvas, TextDescriptor{
        .Text = "Score : 0",
        .Position = {330.0f, 130.0f},
        .FontId = m_fontId,
        .FontSize = 48.0f,
        .AnchorPoint = Anchor::TopLeft,
        .TextCenter = false
    });

    // Hearts UI
    m_heartEntities.clear();
    for (int i = 0; i < 3; ++i)
    {
        Entity heart = m_registry.CreateEntity();
        m_registry.AddComponent<RectTransform>(heart, RectTransform{
            .Position = {-380.0f - i * 100.0f, 130.0f},
            .Size = {80.0f, 80.0f},
            .AnchorPoint = Anchor::TopRight,
            .Parent = m_uiCanvas
        });
        m_registry.AddComponent<SpriteComponent>(heart, SpriteComponent{m_heartTexId, Colors::White});
        m_heartEntities.push_back(heart);
    }

    m_explodingHeart = m_registry.CreateEntity();
    m_registry.AddComponent<RectTransform>(m_explodingHeart, RectTransform{
        .Position = {0.0f, 0.0f},
        .Size = {40.0f, 40.0f},
        .AnchorPoint = Anchor::TopRight,
        .Parent = m_uiCanvas
    });
    m_registry.AddComponent<SpriteComponent>(m_explodingHeart, SpriteComponent{m_heartTexId, Colors::Transparent});
    m_registry.AddComponent<TweenComponent>(m_explodingHeart, TweenComponent{});

    UpdateHearts(m_scene.GetLives());
}

void GameUIController::CreatePauseMenu()
{
    m_pauseCanvas = m_registry.CreateEntity();
    m_registry.AddComponent<CanvasComponent>(m_pauseCanvas, CanvasComponent{.IsEnabled = false});

    // Title
    UIFactory::CreateText(m_registry, m_pauseCanvas, TextDescriptor{
        .Text = "PAUSE",
        .Position = {0, -200.0f},
        .FontId = m_fontId,
        .FontSize = 80.0f
    });

    // Continue Button
    UIFactory::CreateButton(m_registry, m_pauseCanvas, ButtonDescriptor{
        .Text = "CONTINUE",
        .OnClick = [this]() {
            m_scene.ResumeGame();
        },
        .Position = {0, -60.0f},
        .FontId = m_fontId
    });

    // Options Button
    UIFactory::CreateButton(m_registry, m_pauseCanvas, ButtonDescriptor{
        .Text = "OPTIONS",
        .OnClick = [this]() {
            auto& pauseCanvas = m_registry.GetComponent<CanvasComponent>(m_pauseCanvas);
            pauseCanvas.IsEnabled = false;
            if (m_uiCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_uiCanvas))
            {
                m_registry.GetComponent<CanvasComponent>(m_uiCanvas).IsEnabled = false;
            }
            m_settingsController.Open();
        },
        .Position = {0, 20.0f},
        .FontId = m_fontId
    });

    // Quit Button
    UIFactory::CreateButton(m_registry, m_pauseCanvas, ButtonDescriptor{
        .Text = "QUIT",
        .OnClick = [this]() {
            TriggerQuitToMenu();
        },
        .Position = {0, 100.0f},
        .FontId = m_fontId
    });

    // Dark overlay background to dim the active gameplay
    UIFactory::CreatePanel(m_registry, m_pauseCanvas, PanelDescriptor{
        .Position = {0, 0},
        .Size = {m_context.Render.GetLogicalViewSize().X * 2.0f, m_context.Render.GetLogicalViewSize().Y * 2.0f},
        .Tint = Color{0, 0, 0, 160},
        .AnchorPoint = Anchor::Center,
        .ZOrder = -1
    });
}

void GameUIController::CreatePowerUpTesterUI()
{
    m_powerUpTesterCanvas = m_registry.CreateEntity();
    m_registry.AddComponent<CanvasComponent>(m_powerUpTesterCanvas, CanvasComponent{.IsEnabled = m_powerUpTesterActive});

    // Dark semi-transparent panel on right side of the screen
    UIFactory::CreatePanel(m_registry, m_powerUpTesterCanvas, PanelDescriptor{
        .Position = {-155.0f, 0.0f},
        .Size = {290.0f, 960.0f},
        .Tint = Color{15, 20, 30, 225},
        .AnchorPoint = Anchor::MiddleRight
    });

    // Title
    UIFactory::CreateText(m_registry, m_powerUpTesterCanvas, TextDescriptor{
        .Text = "POWER-UP TESTER",
        .Position = {-155.0f, -440.0f},
        .FontId = m_fontId,
        .FontSize = 28.0f,
        .Tint = Colors::Yellow,
        .AnchorPoint = Anchor::MiddleRight,
        .TextCenter = true
    });

    // Helper hint text
    UIFactory::CreateText(m_registry, m_powerUpTesterCanvas, TextDescriptor{
        .Text = "[TAB]/[R3] Hide | [RS/LB-RB] Nav | [Y] Apply",
        .Position = {-155.0f, -408.0f},
        .FontId = m_fontId,
        .FontSize = 16.0f,
        .Tint = Color{180, 210, 255, 240},
        .AnchorPoint = Anchor::MiddleRight,
        .TextCenter = true
    });

    // Active power-up indicators
    m_powerUpStatusText = UIFactory::CreateText(m_registry, m_powerUpTesterCanvas, TextDescriptor{
        .Text = "",
        .Position = {-155.0f, -380.0f},
        .FontId = m_fontId,
        .FontSize = 16.0f,
        .Tint = Color{255, 230, 100, 255},
        .AnchorPoint = Anchor::MiddleRight,
        .TextCenter = true
    });

    m_powerUpTesterButtons.clear();
    m_powerUpTesterIndex = 0;

    struct PowerUpBtnDef {
        const char* text;
        PowerUpType type;
        Color normalColor;
        Color hoverColor;
    };

    PowerUpBtnDef buttons[] = {
        {"1. Multi-Ball", PowerUpType::MultiBall, Color{0, 120, 160, 255}, Color{0, 180, 220, 255}},
        {"2. Expand Paddle", PowerUpType::ExpandPaddle, Color{30, 130, 50, 255}, Color{50, 180, 80, 255}},
        {"3. Shrink Paddle", PowerUpType::ShrinkPaddle, Color{150, 40, 40, 255}, Color{200, 60, 60, 255}},
        {"4. Storm", PowerUpType::Storm, Color{180, 140, 20, 255}, Color{240, 200, 30, 255}},
        {"5. Tempo Ball", PowerUpType::TempoBall, Color{110, 40, 160, 255}, Color{150, 60, 210, 255}},
        {"6. Extra Life", PowerUpType::ExtraLife, Color{160, 50, 110, 255}, Color{210, 70, 150, 255}},
        {"7. Big Ball", PowerUpType::BigBall, Color{180, 80, 15, 255}, Color{230, 110, 25, 255}},
        {"8. Fire Ball", PowerUpType::FireBall, Color{190, 40, 10, 255}, Color{240, 80, 15, 255}},
        {"9. Sticky Paddle", PowerUpType::StickyPaddle, Color{160, 110, 20, 255}, Color{215, 155, 30, 255}},
        {"0. Bottom Barrier", PowerUpType::BottomBarrier, Color{0, 140, 180, 255}, Color{0, 195, 240, 255}},
        {"M. Magnet Paddle", PowerUpType::MagnetPaddle, Color{140, 35, 170, 255}, Color{190, 50, 230, 255}},
        {"H. Ghost Ball", PowerUpType::GhostBall, Color{70, 140, 170, 255}, Color{110, 190, 225, 255}}
    };

    float startY = -350.0f;
    float stepY = 31.0f;

    for (size_t i = 0; i < 12; ++i)
    {
        PowerUpType pType = buttons[i].type;
        Entity b = UIFactory::CreateButton(m_registry, m_powerUpTesterCanvas, ButtonDescriptor{
            .Text = buttons[i].text,
            .OnClick = [this, pType]() { m_scene.ApplyPowerUp(pType); },
            .Position = {-155.0f, startY + i * stepY},
            .Size = {260.0f, 27.0f},
            .DefaultColor = buttons[i].normalColor,
            .HoverColor = buttons[i].hoverColor,
            .PressedColor = Color{20, 20, 20, 255},
            .TextColor = Colors::White,
            .FontId = m_fontId,
            .FontSize = 17.0f,
            .AnchorPoint = Anchor::MiddleRight,
            .IgnoreMenuNavigation = true
        });
        m_powerUpTesterButtons.push_back(b);
    }

    float actionY = startY + 12 * stepY + 8.0f;
    float actionStepY = 31.0f;

    // Drop capsule button
    Entity btnDrop = UIFactory::CreateButton(m_registry, m_powerUpTesterCanvas, ButtonDescriptor{
        .Text = "Drop Capsule [P]",
        .OnClick = [this]() {
            m_scene.SpawnPowerUpAtPaddle();
        },
        .Position = {-155.0f, actionY},
        .Size = {260.0f, 27.0f},
        .DefaultColor = Color{60, 60, 80, 255},
        .HoverColor = Color{90, 90, 120, 255},
        .PressedColor = Color{30, 30, 40, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 17.0f,
        .AnchorPoint = Anchor::MiddleRight,
        .IgnoreMenuNavigation = true
    });
    m_powerUpTesterButtons.push_back(btnDrop);

    // Drop all 12 capsules button
    Entity btnDropAll = UIFactory::CreateButton(m_registry, m_powerUpTesterCanvas, ButtonDescriptor{
        .Text = "Drop All 12 [O]",
        .OnClick = [this]() { m_scene.SpawnAllPowerUps(); },
        .Position = {-155.0f, actionY + actionStepY},
        .Size = {260.0f, 27.0f},
        .DefaultColor = Color{60, 60, 80, 255},
        .HoverColor = Color{90, 90, 120, 255},
        .PressedColor = Color{30, 30, 40, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 17.0f,
        .AnchorPoint = Anchor::MiddleRight,
        .IgnoreMenuNavigation = true
    });
    m_powerUpTesterButtons.push_back(btnDropAll);

    // Reset paddle / ball button
    Entity btnReset = UIFactory::CreateButton(m_registry, m_powerUpTesterCanvas, ButtonDescriptor{
        .Text = "Reset Ball [R]",
        .OnClick = [this]() { m_scene.ResetBallAndPaddle(true); },
        .Position = {-155.0f, actionY + actionStepY * 2},
        .Size = {260.0f, 27.0f},
        .DefaultColor = Color{70, 70, 70, 255},
        .HoverColor = Color{100, 100, 100, 255},
        .PressedColor = Color{30, 30, 30, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 17.0f,
        .AnchorPoint = Anchor::MiddleRight,
        .IgnoreMenuNavigation = true
    });
    m_powerUpTesterButtons.push_back(btnReset);

    // Respawn bricks button
    Entity btnRespawn = UIFactory::CreateButton(m_registry, m_powerUpTesterCanvas, ButtonDescriptor{
        .Text = "Refill Bricks [B]",
        .OnClick = [this]() { m_scene.RespawnBricks(); },
        .Position = {-155.0f, actionY + actionStepY * 3},
        .Size = {260.0f, 27.0f},
        .DefaultColor = Color{70, 70, 70, 255},
        .HoverColor = Color{100, 100, 100, 255},
        .PressedColor = Color{30, 30, 30, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 17.0f,
        .AnchorPoint = Anchor::MiddleRight,
        .IgnoreMenuNavigation = true
    });
    m_powerUpTesterButtons.push_back(btnRespawn);

    // Level +1 / Cycle button
    Entity btnCycle = UIFactory::CreateButton(m_registry, m_powerUpTesterCanvas, ButtonDescriptor{
        .Text = "Level +1 / Cycle [U]",
        .OnClick = [this]() {
            int curLvl = PowerUpManager::Get().GetLevel(PowerUpType::MultiBall);
            int nextLvl = (curLvl % 5) + 1;
            PowerUpManager::Get().SetLevel(PowerUpType::MultiBall, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::ExpandPaddle, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::ShrinkPaddle, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::Storm, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::TempoBall, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::ExtraLife, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::BigBall, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::FireBall, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::StickyPaddle, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::BottomBarrier, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::MagnetPaddle, nextLvl);
            PowerUpManager::Get().SetLevel(PowerUpType::GhostBall, nextLvl);
        },
        .Position = {-155.0f, actionY + actionStepY * 4},
        .Size = {260.0f, 29.0f},
        .DefaultColor = Color{110, 70, 25, 255},
        .HoverColor = Color{150, 100, 35, 255},
        .PressedColor = Color{40, 25, 10, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 17.0f,
        .AnchorPoint = Anchor::MiddleRight,
        .IgnoreMenuNavigation = true
    });
    m_powerUpTesterButtons.push_back(btnCycle);

    // Hazard Zone button
    Entity btnHazard = UIFactory::CreateButton(m_registry, m_powerUpTesterCanvas, ButtonDescriptor{
        .Text = "Hazard Zone [J]",
        .OnClick = [this]() {
            m_scene.SpawnHazardZone(Vector2f{0.0f, -100.0f}, Vector2f{240.0f, 70.0f}, HazardEffectType::AllMaluses, 4.0f);
        },
        .Position = {-155.0f, actionY + actionStepY * 5},
        .Size = {260.0f, 27.0f},
        .DefaultColor = Color{120, 30, 60, 255},
        .HoverColor = Color{170, 45, 85, 255},
        .PressedColor = Color{40, 15, 25, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 17.0f,
        .AnchorPoint = Anchor::MiddleRight,
        .IgnoreMenuNavigation = true
    });
    m_powerUpTesterButtons.push_back(btnHazard);

    // Next Level button
    Entity btnNext = UIFactory::CreateButton(m_registry, m_powerUpTesterCanvas, ButtonDescriptor{
        .Text = "Next Level [N]",
        .OnClick = [this]() { m_scene.AdvanceToNextLevel(); },
        .Position = {-155.0f, actionY + actionStepY * 6},
        .Size = {260.0f, 32.0f},
        .DefaultColor = Color{50, 80, 120, 255},
        .HoverColor = Color{70, 110, 160, 255},
        .PressedColor = Color{30, 50, 80, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 20.0f,
        .AnchorPoint = Anchor::MiddleRight,
        .IgnoreMenuNavigation = true
    });
    m_powerUpTesterButtons.push_back(btnNext);
}

void GameUIController::CreateGameOverMenu()
{
    m_gameOverCanvas = m_registry.CreateEntity();
    m_registry.AddComponent<CanvasComponent>(m_gameOverCanvas, CanvasComponent{.IsEnabled = false});

    const float viewX = m_context.Render.GetLogicalViewSize().X;
    const float viewY = m_context.Render.GetLogicalViewSize().Y;

    // --- BACKDROP & CARD FRAME ---
    UIFactory::CreatePanel(m_registry, m_gameOverCanvas, PanelDescriptor{
        .Position = {0.0f, 0.0f},
        .Size = {viewX * 2.0f, viewY * 2.0f},
        .Tint = Color{4, 6, 12, 224},
        .AnchorPoint = Anchor::Center,
        .ZOrder = -3
    });

    m_gameOverBorderPanel = UIFactory::CreatePanel(m_registry, m_gameOverCanvas, PanelDescriptor{
        .Position = {0.0f, 0.0f},
        .Size = {1086.0f, 766.0f},
        .Tint = Color{220, 48, 62, 185},
        .AnchorPoint = Anchor::Center,
        .ZOrder = -2
    });

    UIFactory::CreatePanel(m_registry, m_gameOverCanvas, PanelDescriptor{
        .Position = {0.0f, 0.0f},
        .Size = {1080.0f, 760.0f},
        .Tint = Color{11, 14, 24, 248},
        .AnchorPoint = Anchor::Center,
        .ZOrder = -1
    });

    m_gameOverTopAccent = UIFactory::CreatePanel(m_registry, m_gameOverCanvas, PanelDescriptor{
        .Position = {0.0f, -378.0f},
        .Size = {1080.0f, 4.0f},
        .Tint = Color{245, 55, 68, 235},
        .AnchorPoint = Anchor::Center,
        .ZOrder = 0
    });

    // --- HEADER TITLE ---
    m_gameOverTitleText = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
        .Text = "GAME OVER",
        .Position = {0.0f, -332.0f},
        .FontId = m_fontId,
        .FontSize = 62.0f,
        .Tint = Color{245, 55, 68, 255},
        .AnchorPoint = Anchor::Center,
        .ZOrder = 2
    });

    // --- RUN RECAP STAT TILES (3 for Campaign, 5 for Endless) ---
    for (size_t i = 0; i < m_gameOverStatTiles.size(); ++i)
    {
        auto& tile = m_gameOverStatTiles[i];
        tile.Bg = UIFactory::CreatePanel(m_registry, m_gameOverCanvas, PanelDescriptor{
            .Position = {0.0f, -242.0f},
            .Size = {180.0f, 82.0f},
            .Tint = Color{20, 22, 36, 232},
            .AnchorPoint = Anchor::Center,
            .ZOrder = 0
        });
        tile.LabelText = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
            .Text = "",
            .Position = {0.0f, -263.0f},
            .FontId = m_fontId,
            .FontSize = 17.0f,
            .Tint = Color{155, 175, 205, 220},
            .AnchorPoint = Anchor::Center,
            .ZOrder = 2
        });
        tile.ValueText = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
            .Text = "0",
            .Position = {0.0f, -230.0f},
            .FontId = m_fontId,
            .FontSize = 30.0f,
            .Tint = Colors::White,
            .AnchorPoint = Anchor::Center,
            .ZOrder = 2
        });
    }

    // --- LEADERBOARD TABLE CONTAINER (Active mode only) ---
    UIFactory::CreatePanel(m_registry, m_gameOverCanvas, PanelDescriptor{
        .Position = {0.0f, -34.0f},
        .Size = {980.0f, 292.0f},
        .Tint = Color{15, 19, 32, 238},
        .AnchorPoint = Anchor::Center,
        .ZOrder = 0
    });

    m_gameOverTableDivider = UIFactory::CreatePanel(m_registry, m_gameOverCanvas, PanelDescriptor{
        .Position = {0.0f, -136.0f},
        .Size = {940.0f, 2.0f},
        .Tint = Color{255, 200, 55, 180},
        .AnchorPoint = Anchor::Center,
        .ZOrder = 1
    });

    const char* defaultHeaders[5] = {"RANK", "PLAYER", "STAGE", "SCORE", "TIME / COMBO"};
    const float defaultColX[5] = {-385.0f, -130.0f, 155.0f, 365.0f, 375.0f};
    for (size_t c = 0; c < 5; ++c)
    {
        m_leaderboardColHeaders[c] = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
            .Text = defaultHeaders[c],
            .Position = {defaultColX[c], -158.0f},
            .FontId = m_fontId,
            .FontSize = 20.0f,
            .Tint = Color{255, 222, 130, 255},
            .AnchorPoint = Anchor::Center,
            .ZOrder = 2
        });
    }

    // 5 Structured Ranked Rows
    constexpr float rowStartY = -106.0f;
    constexpr float rowStepY = 46.0f;
    for (size_t i = 0; i < LeaderboardManager::MAX_ENTRIES; ++i)
    {
        const float rowY = rowStartY + static_cast<float>(i) * rowStepY;
        auto& row = m_leaderboardRows[i];

        row.RowBg = UIFactory::CreatePanel(m_registry, m_gameOverCanvas, PanelDescriptor{
            .Position = {0.0f, rowY},
            .Size = {940.0f, 38.0f},
            .Tint = (i % 2 == 0) ? Color{20, 26, 42, 200} : Color{26, 33, 52, 200},
            .AnchorPoint = Anchor::Center,
            .ZOrder = 1
        });

        row.RankText = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
            .Text = "#" + std::to_string(i + 1),
            .Position = {defaultColX[0], rowY},
            .FontId = m_fontId,
            .FontSize = 24.0f,
            .Tint = Colors::White,
            .AnchorPoint = Anchor::Center,
            .ZOrder = 2
        });

        row.PlayerText = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
            .Text = "---",
            .Position = {defaultColX[1], rowY},
            .FontId = m_fontId,
            .FontSize = 24.0f,
            .Tint = Colors::White,
            .AnchorPoint = Anchor::Center,
            .ZOrder = 2
        });

        row.Col3Text = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
            .Text = "---",
            .Position = {defaultColX[2], rowY},
            .FontId = m_fontId,
            .FontSize = 23.0f,
            .Tint = Colors::White,
            .AnchorPoint = Anchor::Center,
            .ZOrder = 2
        });

        row.Col4Text = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
            .Text = "0",
            .Position = {defaultColX[3], rowY},
            .FontId = m_fontId,
            .FontSize = 24.0f,
            .Tint = Colors::White,
            .AnchorPoint = Anchor::Center,
            .ZOrder = 2
        });

        row.Col5Text = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
            .Text = "",
            .Position = {defaultColX[4], rowY},
            .FontId = m_fontId,
            .FontSize = 20.0f,
            .Tint = Colors::White,
            .AnchorPoint = Anchor::Center,
            .ZOrder = 2
        });
    }

    // --- NAME INPUT & SAVE ROW ---
    m_nameInputEntity = UIFactory::CreateTextInput(m_registry, m_gameOverCanvas, TextInputDescriptor{
        .Placeholder = "NAME",
        .OnSubmit = [this](const std::string& name) {
            std::string trimmed = name;
            trimmed.erase(0, trimmed.find_first_not_of(" \t\n\r"));
            if (trimmed.find_last_not_of(" \t\n\r") != std::string::npos)
                trimmed.erase(trimmed.find_last_not_of(" \t\n\r") + 1);

            if (trimmed.empty())
            {
                PromptEnterName();
                return;
            }
            if (m_isEndlessGameOver)
            {
                SubmitEndlessHighScore(trimmed, m_scene.GetScoreManager().GetScore(), m_endlessFinalWave, m_endlessFinalSurvivalTime, m_endlessFinalMaxCombo);
            }
            else
            {
                SubmitHighScore(trimmed, m_scene.GetScoreManager().GetScore(), m_scene.GetCurrentLevel());
            }
        },
        .Position = {-110.0f, 176.0f},
        .Size = {340.0f, 52.0f},
        .DefaultColor = Color{24, 28, 46, 255},
        .FocusedColor = Color{42, 50, 82, 255},
        .TextColor = Colors::Gold,
        .FontId = m_fontId,
        .FontSize = 28.0f,
        .AnchorPoint = Anchor::Center,
        .MaxLength = 10,
        .ZOrder = 3
    });

    m_submitNameBtn = UIFactory::CreateButton(m_registry, m_gameOverCanvas, ButtonDescriptor{
        .Text = "SAVE",
        .OnClick = [this]() {
            if (m_registry.HasComponent<TextInputComponent>(m_nameInputEntity))
            {
                auto& input = m_registry.GetComponent<TextInputComponent>(m_nameInputEntity);
                std::string trimmed = input.Text;
                trimmed.erase(0, trimmed.find_first_not_of(" \t\n\r"));
                if (trimmed.find_last_not_of(" \t\n\r") != std::string::npos)
                    trimmed.erase(trimmed.find_last_not_of(" \t\n\r") + 1);

                if (trimmed.empty())
                {
                    PromptEnterName();
                    return;
                }
                if (m_isEndlessGameOver)
                {
                    SubmitEndlessHighScore(trimmed, m_scene.GetScoreManager().GetScore(), m_endlessFinalWave, m_endlessFinalSurvivalTime, m_endlessFinalMaxCombo);
                }
                else
                {
                    SubmitHighScore(trimmed, m_scene.GetScoreManager().GetScore(), m_scene.GetCurrentLevel());
                }
            }
        },
        .Position = {145.0f, 176.0f},
        .Size = {140.0f, 52.0f},
        .DefaultColor = Color{36, 132, 78, 255},
        .HoverColor = Color{52, 176, 106, 255},
        .PressedColor = Color{24, 92, 52, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 24.0f,
        .AnchorPoint = Anchor::Center,
        .ZOrder = 3
    });

    m_gameOverStatusText = UIFactory::CreateText(m_registry, m_gameOverCanvas, TextDescriptor{
        .Text = "",
        .Position = {315.0f, 176.0f},
        .FontId = m_fontId,
        .FontSize = 22.0f,
        .Tint = Colors::Gold,
        .AnchorPoint = Anchor::Center,
        .ZOrder = 2
    });

    // --- ACTION BUTTONS ---
    m_replayBtn = UIFactory::CreateButton(m_registry, m_gameOverCanvas, ButtonDescriptor{
        .Text = "RETRY",
        .OnClick = [this]() {
            if (!TryConfirmNameBeforeProceeding())
            {
                return;
            }
            m_scene.OnReplayRequested();
        },
        .Position = {-290.0f, 294.0f},
        .Size = {245.0f, 56.0f},
        .DefaultColor = Color{45, 92, 150, 255},
        .HoverColor = Color{65, 130, 205, 255},
        .PressedColor = Color{30, 62, 105, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 25.0f,
        .AnchorPoint = Anchor::Center,
        .ZOrder = 3
    });

    m_gameOverStageSelectBtn = UIFactory::CreateButton(m_registry, m_gameOverCanvas, ButtonDescriptor{
        .Text = "STAGE SELECT",
        .OnClick = [this]() {
            if (!TryConfirmNameBeforeProceeding())
            {
                return;
            }
            OpenLevelSelectModal(m_gameOverCanvas);
        },
        .Position = {0.0f, 294.0f},
        .Size = {265.0f, 56.0f},
        .DefaultColor = Color{46, 68, 105, 255},
        .HoverColor = Color{68, 102, 155, 255},
        .PressedColor = Color{32, 48, 76, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 24.0f,
        .AnchorPoint = Anchor::Center,
        .ZOrder = 3
    });

    m_gameOverMainMenuBtn = UIFactory::CreateButton(m_registry, m_gameOverCanvas, ButtonDescriptor{
        .Text = "MAIN MENU",
        .OnClick = [this]() {
            if (!TryConfirmNameBeforeProceeding())
            {
                return;
            }
            if (m_onQuitOverride)
            {
                m_onQuitOverride();
                return;
            }
            m_context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 1.0f, AudioMixer::kNominalMusicLevel, true);
            MenuScene::SetReturnWithDezoom(true);
            m_context.Scenes.LoadSceneWithTransition<MenuScene>(SceneTransitionType::StaticSnow, 0.65f);
        },
        .Position = {290.0f, 294.0f},
        .Size = {245.0f, 56.0f},
        .DefaultColor = Color{115, 42, 48, 255},
        .HoverColor = Color{160, 58, 66, 255},
        .PressedColor = Color{78, 26, 32, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 25.0f,
        .AnchorPoint = Anchor::Center,
        .ZOrder = 3
    });
}

void GameUIController::CreateLevelClearMenu()
{
    m_levelClearCanvas = m_registry.CreateEntity();
    m_registry.AddComponent<CanvasComponent>(m_levelClearCanvas, CanvasComponent{.IsEnabled = false});

    // Interactive navigation buttons (revealed cleanly once the kinetic summary finishes)
    m_levelClearNextBtn = UIFactory::CreateButton(m_registry, m_levelClearCanvas, ButtonDescriptor{
        .Text = "NEXT LEVEL",
        .OnClick = [this]() {
            m_scene.SetTransitionTimer(0.0f);
        },
        .Position = {-285.0f, 296.0f},
        .Size = {245.0f, 58.0f},
        .DefaultColor = Color{40, 128, 72, 255},
        .HoverColor = Color{58, 176, 98, 255},
        .PressedColor = Color{28, 88, 48, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 25.0f,
        .AnchorPoint = Anchor::Center,
        .ZOrder = 4
    });

    m_levelClearStageSelectBtn = UIFactory::CreateButton(m_registry, m_levelClearCanvas, ButtonDescriptor{
        .Text = "STAGE SELECT",
        .OnClick = [this]() {
            OpenLevelSelectModal(m_levelClearCanvas);
        },
        .Position = {0.0f, 296.0f},
        .Size = {265.0f, 58.0f},
        .DefaultColor = Color{46, 68, 105, 255},
        .HoverColor = Color{68, 102, 155, 255},
        .PressedColor = Color{32, 48, 76, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 24.0f,
        .AnchorPoint = Anchor::Center,
        .ZOrder = 4
    });

    m_levelClearMainMenuBtn = UIFactory::CreateButton(m_registry, m_levelClearCanvas, ButtonDescriptor{
        .Text = "MAIN MENU",
        .OnClick = [this]() {
            if (m_onQuitOverride)
            {
                m_onQuitOverride();
                return;
            }
            m_context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 1.0f, AudioMixer::kNominalMusicLevel, true);
            MenuScene::SetReturnWithDezoom(true);
            m_context.Scenes.LoadSceneWithTransition<MenuScene>(SceneTransitionType::StaticSnow, 0.65f);
        },
        .Position = {285.0f, 296.0f},
        .Size = {245.0f, 58.0f},
        .DefaultColor = Color{115, 42, 48, 255},
        .HoverColor = Color{160, 58, 66, 255},
        .PressedColor = Color{78, 26, 32, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 25.0f,
        .AnchorPoint = Anchor::Center,
        .ZOrder = 4
    });

    m_levelClearTitleText = NULL_ENTITY;
    m_levelClearStatsText = NULL_ENTITY;
    m_levelClearTimerText = NULL_ENTITY;
}

void GameUIController::CreateVictoryMenu()
{
    m_victoryCanvas = m_registry.CreateEntity();
    m_registry.AddComponent<CanvasComponent>(m_victoryCanvas, CanvasComponent{.IsEnabled = false});

    float viewX = m_context.Render.GetLogicalViewSize().X;
    float viewY = m_context.Render.GetLogicalViewSize().Y;

    // --- FOREGROUND: Buttons, Texts ---
    UIFactory::CreateButton(m_registry, m_victoryCanvas, ButtonDescriptor{
        .Text = "PLAY AGAIN",
        .OnClick = [this]() {
            m_scene.OnReplayRequested();
        },
        .Position = {-160.0f, 175.0f},
        .Size = {240.0f, 56.0f},
        .DefaultColor = Color{50, 110, 160, 255},
        .HoverColor = Color{75, 145, 205, 255},
        .PressedColor = Color{35, 75, 110, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 26.0f,
        .AnchorPoint = Anchor::Center
    });

    UIFactory::CreateButton(m_registry, m_victoryCanvas, ButtonDescriptor{
        .Text = "MAIN MENU",
        .OnClick = [this]() {
            if (m_onQuitOverride)
            {
                m_onQuitOverride();
                return;
            }
            m_context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 1.0f, AudioMixer::kNominalMusicLevel, true);
            MenuScene::SetReturnWithDezoom(true);
            m_context.Scenes.LoadSceneWithTransition<MenuScene>(SceneTransitionType::StaticSnow, 0.65f);
        },
        .Position = {160.0f, 175.0f},
        .Size = {240.0f, 56.0f},
        .DefaultColor = Color{80, 80, 80, 255},
        .HoverColor = Color{115, 115, 115, 255},
        .PressedColor = Color{45, 45, 45, 255},
        .TextColor = Colors::White,
        .FontId = m_fontId,
        .FontSize = 26.0f,
        .AnchorPoint = Anchor::Center
    });

    m_victoryStatsText = UIFactory::CreateText(m_registry, m_victoryCanvas, TextDescriptor{
        .Text = "SCORE: 0",
        .Position = {0.0f, -30.0f},
        .FontId = m_fontId,
        .FontSize = 42.0f,
        .Tint = Colors::White,
        .AnchorPoint = Anchor::Center
    });

    UIFactory::CreateText(m_registry, m_victoryCanvas, TextDescriptor{
        .Text = "ALL STAGES COMPLETED",
        .Position = {0.0f, -135.0f},
        .FontId = m_fontId,
        .FontSize = 32.0f,
        .Tint = Color{120, 230, 255, 255},
        .AnchorPoint = Anchor::Center
    });

    UIFactory::CreateText(m_registry, m_victoryCanvas, TextDescriptor{
        .Text = "VICTORY",
        .Position = {0.0f, -210.0f},
        .FontId = m_fontId,
        .FontSize = 80.0f,
        .Tint = Color{255, 225, 50, 255},
        .AnchorPoint = Anchor::Center
    });

    // --- MIDGROUND: Inner Stats panel & accent line ---
    UIFactory::CreatePanel(m_registry, m_victoryCanvas, PanelDescriptor{
        .Position = {0.0f, -30.0f},
        .Size = {1000.0f, 130.0f},
        .Tint = Color{35, 30, 55, 230},
        .AnchorPoint = Anchor::Center
    });

    UIFactory::CreatePanel(m_registry, m_victoryCanvas, PanelDescriptor{
        .Position = {0.0f, -280.0f},
        .Size = {1080.0f, 4.0f},
        .Tint = Color{255, 215, 0, 220},
        .AnchorPoint = Anchor::Center
    });

    // --- BACKGROUND: Main card & Backdrop overlay ---
    UIFactory::CreatePanel(m_registry, m_victoryCanvas, PanelDescriptor{
        .Position = {0.0f, 0.0f},
        .Size = {1140.0f, 680.0f},
        .Tint = Color{22, 18, 34, 245},
        .AnchorPoint = Anchor::Center
    });

    UIFactory::CreatePanel(m_registry, m_victoryCanvas, PanelDescriptor{
        .Position = {0.0f, 0.0f},
        .Size = {1148.0f, 688.0f},
        .Tint = Color{255, 215, 0, 180},
        .AnchorPoint = Anchor::Center
    });

    UIFactory::CreatePanel(m_registry, m_victoryCanvas, PanelDescriptor{
        .Position = {0.0f, 0.0f},
        .Size = {viewX * 2.0f, viewY * 2.0f},
        .Tint = Color{0, 0, 0, 210},
        .AnchorPoint = Anchor::Center
    });
}

bool GameUIController::IsModalOrSubMenuOpen() const
{
    if (m_levelSelectCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelSelectCanvas) &&
        m_registry.GetComponent<CanvasComponent>(m_levelSelectCanvas).IsEnabled)
    {
        return true;
    }
    if (m_settingsController.IsOpen())
    {
        return true;
    }
    return false;
}

void GameUIController::CloseSettingsLayout()
{
    if (m_settingsController.IsOpen())
    {
        m_settingsController.Close();
    }
    if (m_pauseCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_pauseCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_pauseCanvas).IsEnabled = true;
    }
    if (m_uiCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_uiCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_uiCanvas).IsEnabled = (m_currentState == GameUIState::Playing || m_currentState == GameUIState::Countdown || m_currentState == GameUIState::Paused);
    }
}

constexpr int kInGameCardsPerPage = 5;
constexpr float kInGameCardW = 250.0f;
constexpr float kInGameCardH = 430.0f;
constexpr float kInGameCardGap = 35.0f;
constexpr float kInGameCardCenterY = 0.0f;

void GameUIController::CreateLevelSelectModal()
{
    m_levelSelectCanvas = m_registry.CreateEntity();
    m_registry.AddComponent<CanvasComponent>(m_levelSelectCanvas, CanvasComponent{.IsEnabled = false});
}

void GameUIController::OpenLevelSelectModal(Entity sourceCanvas)
{
    m_levelSelectSourceCanvas = sourceCanvas;
    if (sourceCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(sourceCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(sourceCanvas).IsEnabled = false;
    }
    if (m_uiCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_uiCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_uiCanvas).IsEnabled = false;
    }
    if (m_levelSelectCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelSelectCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_levelSelectCanvas).IsEnabled = true;
    }
    m_levelThumbnails = LoadAllLevelThumbnails(m_scene.GetLevelManager());
    m_levelSelectPage = 0;
    m_hoveredLevelCard = -1;
    m_selectedLevelCard = 0;
    RebuildLevelSelectCards();
}

void GameUIController::CloseLevelSelectModal()
{
    if (m_levelSelectCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelSelectCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_levelSelectCanvas).IsEnabled = false;
    }
    ClearLevelSelectCards();
    if (m_levelSelectSourceCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelSelectSourceCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_levelSelectSourceCanvas).IsEnabled = true;
    }
    if (m_uiCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_uiCanvas))
    {
        m_registry.GetComponent<CanvasComponent>(m_uiCanvas).IsEnabled = (m_currentState == GameUIState::Playing || m_currentState == GameUIState::Countdown || m_currentState == GameUIState::Paused);
    }
}

void GameUIController::ClearLevelSelectCards()
{
    for (Entity e : m_levelSelectEntities)
    {
        if (m_registry.IsAlive(e))
        {
            m_registry.DestroyEntity(e);
        }
    }
    m_levelSelectEntities.clear();
}

void GameUIController::RebuildLevelSelectCards()
{
    ClearLevelSelectCards();

    auto& levelManager = m_scene.GetLevelManager();
    const int totalLevels = levelManager.GetLevelCount();
    const int totalPages = std::max(1, (totalLevels + kInGameCardsPerPage - 1) / kInGameCardsPerPage);
    if (m_levelSelectPage >= totalPages) m_levelSelectPage = totalPages - 1;
    if (m_levelSelectPage < 0) m_levelSelectPage = 0;
}

void GameUIController::OnRender(GameContext& context)
{
    if (m_levelSelectCanvas != NULL_ENTITY && m_registry.HasComponent<CanvasComponent>(m_levelSelectCanvas) &&
        m_registry.GetComponent<CanvasComponent>(m_levelSelectCanvas).IsEnabled)
    {
        const Vector2f viewSize = context.Render.GetLogicalViewSize();
        const float screenCenterX = viewSize.X * 0.5f;
        const float screenCenterY = viewSize.Y * 0.5f;

        // --- 0. SOLID DARK BACKDROP ---
        context.Render.DrawRectangle(viewSize.X * 2.0f, viewSize.Y * 2.0f,
            Transform2D{Vector2f{screenCenterX, screenCenterY}}, Color{10, 14, 24, 245});

        // --- 1. SCREEN HEADER ---
        const float titleY = screenCenterY - 370.0f;
        context.Render.DrawTextCentered("LEVEL SELECT", m_fontId, 56.0f,
            Transform2D{Vector2f{screenCenterX, titleY}},
            Color{255, 220, 80, 255});

        // Accent line with generous gap below title
        context.Render.DrawRectangle(720.0f, 3.0f,
            Transform2D{Vector2f{screenCenterX, titleY + 52.0f}},
            Color{60, 210, 255, 230});

        // --- 2. CARDS ---
        auto& levelManager = m_scene.GetLevelManager();
        const int totalLevels = levelManager.GetLevelCount();
        const int totalPages = std::max(1, (totalLevels + kInGameCardsPerPage - 1) / kInGameCardsPerPage);
        const int startLevelIndex = m_levelSelectPage * kInGameCardsPerPage;
        const int levelsOnThisPage = std::clamp(totalLevels - startLevelIndex, 0, kInGameCardsPerPage);

        constexpr float totalSpan = static_cast<float>(kInGameCardsPerPage) * kInGameCardW + static_cast<float>(kInGameCardsPerPage - 1) * kInGameCardGap;
        constexpr float startX = -(totalSpan - kInGameCardW) * 0.5f;
        constexpr float stepX = kInGameCardW + kInGameCardGap;

        for (int slot = 0; slot < levelsOnThisPage; ++slot)
        {
            const int levelIndex = startLevelIndex + slot;
            const int levelNum = levelIndex + 1;
            const bool isUnlocked = levelManager.IsLevelUnlocked(levelNum);
            const uint32_t highScore = levelManager.GetHighScoreForLevel(levelNum);
            const bool isCleared = (levelNum <= levelManager.GetHighestClearedLevel()) || (highScore > 0);
            const bool isSelected = (levelIndex == m_selectedLevelCard);
            const bool isHovered = (levelIndex == m_hoveredLevelCard);

            const float cX = screenCenterX + startX + static_cast<float>(slot) * stepX;
            const float cY = screenCenterY + kInGameCardCenterY;

            // Card Base Panel (opaque dark background with subtle tint)
            const Color bgTint = isCleared
                ? Color{20, 32, 52, 245}
                : (isUnlocked ? Color{16, 26, 42, 245} : Color{12, 14, 20, 245});
            context.Render.DrawRectangle(kInGameCardW, kInGameCardH, Transform2D{Vector2f{cX, cY}}, bgTint);

            // Card Header Bar
            const Color headerTint = isCleared
                ? Color{32, 54, 86, 255}
                : (isUnlocked ? Color{26, 42, 68, 255} : Color{18, 22, 32, 255});
            context.Render.DrawRectangle(kInGameCardW - 8.0f, 50.0f, Transform2D{Vector2f{cX, cY - 165.0f}}, headerTint);

            // Stage Title (cleanly centered in header bar, no redundant badge)
            const std::string stageNumStr = (levelNum < 10) ? ("STAGE 0" + std::to_string(levelNum)) : ("STAGE " + std::to_string(levelNum));
            const Color stageColor = isUnlocked ? Color{255, 230, 90, 255} : Color{130, 135, 150, 255};
            context.Render.DrawTextCentered(stageNumStr, m_fontId, 32.0f,
                Transform2D{Vector2f{cX, cY - 165.0f}},
                stageColor);

            // Thumbnail Frame Background
            const float thumbBoxX = cX;
            const float thumbBoxY = cY - 50.0f;
            context.Render.DrawRectangle(214.0f, 100.0f, Transform2D{Vector2f{thumbBoxX, thumbBoxY}},
                isUnlocked ? Color{6, 10, 16, 255} : Color{6, 6, 8, 255});

            // Level Pattern Miniature (Brick layout preview)
            if (static_cast<size_t>(levelIndex) < m_levelThumbnails.size())
            {
                const auto& thumb = m_levelThumbnails[static_cast<size_t>(levelIndex)];
                for (const auto& b : thumb.Bricks)
                {
                    Color brickTint = b.Tint;
                    if (!isUnlocked)
                    {
                        uint8_t gray = static_cast<uint8_t>(b.Tint.r * 0.15f + b.Tint.g * 0.15f + b.Tint.b * 0.15f);
                        brickTint = Color{gray, gray, gray, 120};
                    }
                    context.Render.DrawRectangle(b.W, b.H, Transform2D{Vector2f{thumbBoxX + b.RelX, thumbBoxY + b.RelY}}, brickTint);
                }
            }

            // Thumbnail Frame Outline
            const Color frameColor = isSelected ? Color{255, 215, 0, 220} : (isUnlocked ? Color{70, 140, 210, 180} : Color{50, 55, 70, 140});
            context.Render.DrawRectangleOutline(214.0f, 100.0f, Transform2D{Vector2f{thumbBoxX, thumbBoxY}}, frameColor, 1.8f);

            // High score label
            context.Render.DrawTextCentered("BEST SCORE", m_fontId, 22.0f,
                Transform2D{Vector2f{cX, cY + 30.0f}},
                isUnlocked ? Color{190, 215, 255, 255} : Color{130, 135, 150, 255});

            // High score value
            const std::string scoreStr = (highScore > 0) ? std::to_string(highScore) : "---";
            const Color scoreColor = (highScore > 0) ? Colors::White : (isUnlocked ? Color{160, 175, 200, 255} : Color{110, 115, 130, 255});
            context.Render.DrawTextCentered(scoreStr, m_fontId, 32.0f,
                Transform2D{Vector2f{cX, cY + 68.0f}},
                scoreColor);

            // Action Button
            const float btnW = 200.0f;
            const float btnH = 48.0f;
            const float btnY = cY + 150.0f;
            if (isUnlocked)
            {
                const Color btnBg = (isSelected || isHovered) ? Color{45, 190, 115, 255} : Color{25, 135, 80, 255};
                context.Render.DrawRectangle(btnW, btnH, Transform2D{Vector2f{cX, btnY}}, btnBg);
                context.Render.DrawTextCentered("PLAY", m_fontId, 26.0f,
                    Transform2D{Vector2f{cX, btnY}},
                    Colors::White);
            }
            else
            {
                context.Render.DrawRectangle(btnW, btnH, Transform2D{Vector2f{cX, btnY}}, Color{35, 40, 50, 200});
                context.Render.DrawTextCentered("LOCKED", m_fontId, 22.0f,
                    Transform2D{Vector2f{cX, btnY}},
                    Color{120, 125, 140, 255});
            }

            // Hover & Selection Outline Feedbacks
            if (isSelected)
            {
                const float pulse = (std::sin(m_levelSelectAnimTime * 6.0f) + 1.0f) * 0.5f;
                const uint8_t alpha = static_cast<uint8_t>(200 + pulse * 55.0f);
                context.Render.DrawRectangleOutline(kInGameCardW + 6.0f, kInGameCardH + 6.0f, Transform2D{Vector2f{cX, cY}}, Color{255, 215, 0, alpha}, 3.0f);
            }
            else if (isHovered && isUnlocked)
            {
                context.Render.DrawRectangleOutline(kInGameCardW + 4.0f, kInGameCardH + 4.0f, Transform2D{Vector2f{cX, cY}}, Color{80, 220, 255, 230}, 2.5f);
            }
            else if (isHovered && !isUnlocked)
            {
                context.Render.DrawRectangleOutline(kInGameCardW + 4.0f, kInGameCardH + 4.0f, Transform2D{Vector2f{cX, cY}}, Color{220, 60, 70, 180}, 2.0f);
            }
            else
            {
                const Color borderCol = isUnlocked ? Color{60, 95, 140, 140} : Color{45, 50, 65, 120};
                context.Render.DrawRectangleOutline(kInGameCardW, kInGameCardH, Transform2D{Vector2f{cX, cY}}, borderCol, 1.5f);
            }
        }

        // --- 3. PAGE NAVIGATION ARROWS ---
        if (totalPages > 1)
        {
            constexpr float arrowX = (totalSpan * 0.5f) + 60.0f;
            const bool canGoPrev = m_levelSelectPage > 0;
            const bool canGoNext = m_levelSelectPage < (totalPages - 1);

            // Left Arrow
            const Color leftBg = canGoPrev ? Color{40, 65, 100, 240} : Color{25, 28, 36, 120};
            context.Render.DrawRectangle(54.0f, 74.0f, Transform2D{Vector2f{screenCenterX - arrowX, screenCenterY + kInGameCardCenterY}}, leftBg);
            context.Render.DrawTextCentered("<", m_fontId, 46.0f,
                Transform2D{Vector2f{screenCenterX - arrowX, screenCenterY + kInGameCardCenterY}},
                canGoPrev ? Colors::White : Color{75, 80, 95, 160});

            // Right Arrow
            const Color rightBg = canGoNext ? Color{40, 65, 100, 240} : Color{25, 28, 36, 120};
            context.Render.DrawRectangle(54.0f, 74.0f, Transform2D{Vector2f{screenCenterX + arrowX, screenCenterY + kInGameCardCenterY}}, rightBg);
            context.Render.DrawTextCentered(">", m_fontId, 46.0f,
                Transform2D{Vector2f{screenCenterX + arrowX, screenCenterY + kInGameCardCenterY}},
                canGoNext ? Colors::White : Color{75, 80, 95, 160});

            // Page Indicator
            const std::string pageStr = "PAGE " + std::to_string(m_levelSelectPage + 1) + " / " + std::to_string(totalPages);
            context.Render.DrawTextCentered(pageStr, m_fontId, 24.0f,
                Transform2D{Vector2f{screenCenterX, screenCenterY + 255.0f}},
                Color{180, 200, 230, 220});
        }

        // --- 4. BACK BUTTON ---
        const float backY = screenCenterY + 330.0f;
        const float backW = 300.0f;
        const float backH = 52.0f;
        context.Render.DrawRectangle(backW, backH, Transform2D{Vector2f{screenCenterX, backY}}, Color{95, 35, 42, 255});
        context.Render.DrawRectangleOutline(backW, backH, Transform2D{Vector2f{screenCenterX, backY}}, Color{180, 60, 70, 200}, 2.0f);
        context.Render.DrawTextCentered("BACK", m_fontId, 28.0f,
            Transform2D{Vector2f{screenCenterX, backY}},
            Colors::White);
    }

    // 2. Power-Up Tester Gamepad Highlight Cursor
    if (m_powerUpTesterActive && m_powerUpTesterCanvas != NULL_ENTITY &&
        m_registry.HasComponent<CanvasComponent>(m_powerUpTesterCanvas) &&
        m_registry.GetComponent<CanvasComponent>(m_powerUpTesterCanvas).IsEnabled)
    {
        if (m_powerUpTesterIndex >= 0 && m_powerUpTesterIndex < static_cast<int>(m_powerUpTesterButtons.size()))
        {
            Entity btn = m_powerUpTesterButtons[static_cast<size_t>(m_powerUpTesterIndex)];
            if (m_registry.IsAlive(btn) && m_registry.HasComponent<RectTransform>(btn))
            {
                const auto& rt = m_registry.GetComponent<RectTransform>(btn);
                const Vector2f viewSize = context.Render.GetLogicalViewSize();
                const Vector2f absPos = UISystem::GetAbsolutePosition(m_registry, btn, rt, viewSize);
                const float pulse = (std::sin(m_levelSelectAnimTime * 8.0f) + 1.0f) * 0.5f;
                const uint8_t alpha = static_cast<uint8_t>(200 + pulse * 55.0f);
                context.Render.DrawRectangleOutline(rt.Size.X + 8.0f, rt.Size.Y + 8.0f, Transform2D{absPos}, Color{255, 230, 80, alpha}, 3.0f);
            }
        }
    }

    // 3. Game Over CRT TV-Break Staging & Ambient Shattered Frame
    RenderGameOverStaging(context);

    // 4. Kinetic Post-Match Summary Overlay (Stage Clear card, Rank badge, High Score stamp, particles)
    RenderPostMatchOverlay(context);
}

void GameUIController::UpdatePostMatchSummary(float dt)
{
    if (!m_summaryState.IsActive()) return;

    // Allow instant-skip to final numbers on click or Space/Enter (when not typing a leaderboard name)
    if (!m_summaryState.IsFinished() && !IsTypingName() && !IsModalOrSubMenuOpen())
    {
        const bool skipPressed =
            m_context.Input.IsKeyPress(KeyCode::Space) ||
            m_context.Input.IsKeyPress(KeyCode::Enter) ||
            m_context.Input.IsMouseButtonPress(MouseButton::Left) ||
            m_context.Input.IsJoystickButtonPress(0, 0);

        if (skipPressed && m_summaryState.GetElapsed() > 0.08f)
        {
            const bool hadRank = m_summaryState.IsRankRevealed();
            const bool hadHighScore = m_summaryState.IsHighScoreRevealed();
            m_summaryState.SkipToEnd();
            m_summaryJustSkippedThisFrame = true;

            const Vector2f viewSize = m_context.Render.GetLogicalViewSize();
            const float cx = viewSize.X * 0.5f;
            const float cy = viewSize.Y * 0.5f;
            const bool isStageClear = (m_summaryState.GetData().Mode == PostMatchMode::StageClear);
            const float cardHalfW = isStageClear ? 510.0f : 540.0f;
            const float cardHalfH = isStageClear ? 350.0f : 380.0f;

            if (!hadRank)
            {
                const Color rCol = PostMatchSummaryState::GetRankColor(m_summaryState.GetData().RankGrade);
                m_summaryState.SpawnBurst({cx + cardHalfW - 86.0f, cy - cardHalfH + 74.0f}, rCol, Colors::White, 28);
            }
            if (!hadHighScore && m_summaryState.GetData().IsNewHighScore)
            {
                m_summaryState.SpawnBurst({cx - cardHalfW + 148.0f, cy - cardHalfH + 62.0f}, Colors::Gold, Color{255, 140, 50, 255}, 34);
            }
            if (m_scene.IsAudioEnabled() && m_summaryFinalizeSfxId != 0)
            {
                m_context.Audio.PlaySfx(m_summaryFinalizeSfxId, 82.0f, 1.05f);
            }
            SyncSummaryWidgetsToState();
            return;
        }
    }

    const PostMatchUpdateEvents ev = m_summaryState.Update(dt);

    const Vector2f viewSize = m_context.Render.GetLogicalViewSize();
    const float cx = viewSize.X * 0.5f;
    const float cy = viewSize.Y * 0.5f;
    const bool isStageClear = (m_summaryState.GetData().Mode == PostMatchMode::StageClear);
    const float cardHalfW = isStageClear ? 510.0f : 540.0f;
    const float cardHalfH = isStageClear ? 350.0f : 380.0f;

    if (m_scene.IsAudioEnabled())
    {
        if (ev.ScoreTick && m_summaryTickSfxId != 0)
        {
            const float progress = (m_summaryState.GetData().FinalScore > 0)
                ? static_cast<float>(m_summaryState.GetDisplayedScore()) / static_cast<float>(m_summaryState.GetData().FinalScore)
                : 1.0f;
            m_context.Audio.PlaySfx(m_summaryTickSfxId, 52.0f, 0.92f + progress * 0.42f);
        }
        if (ev.CreditTick && m_summaryTickSfxId != 0)
        {
            m_context.Audio.PlaySfx(m_summaryTickSfxId, 48.0f, 1.32f);
        }
        if (ev.NewlyRevealedRow >= 0 && m_summaryRowSfxId != 0)
        {
            m_context.Audio.PlaySfx(m_summaryRowSfxId, 68.0f, 0.95f + static_cast<float>(ev.NewlyRevealedRow) * 0.08f);
        }
        if (ev.ScoreFinalized && m_summaryFinalizeSfxId != 0)
        {
            m_context.Audio.PlaySfx(m_summaryFinalizeSfxId, 82.0f, 1.05f);
        }
        if (ev.RankRevealed && m_summaryRankSfxId != 0)
        {
            const float rankPitch = (m_summaryState.GetData().RankGrade == 'S') ? 1.22f
                                  : (m_summaryState.GetData().RankGrade == 'A') ? 1.12f : 1.0f;
            m_context.Audio.PlaySfx(m_summaryRankSfxId, 88.0f, rankPitch);
        }
        if (ev.HighScoreRevealed && m_summaryHighScoreSfxId != 0)
        {
            m_context.Audio.PlaySfx(m_summaryHighScoreSfxId, 95.0f, 1.0f);
        }
    }

    if (ev.RankRevealed)
    {
        const Color rCol = PostMatchSummaryState::GetRankColor(m_summaryState.GetData().RankGrade);
        m_summaryState.SpawnBurst({cx + cardHalfW - 86.0f, cy - cardHalfH + 74.0f}, rCol, Colors::White, 32);
    }
    if (ev.HighScoreRevealed)
    {
        m_summaryState.SpawnBurst({cx - cardHalfW + 148.0f, cy - cardHalfH + 62.0f}, Colors::Gold, Color{255, 145, 55, 255}, 42);
    }

    SyncSummaryWidgetsToState();
}

void GameUIController::SyncSummaryWidgetsToState()
{
    if (!m_summaryState.IsActive()) return;

    const auto& data = m_summaryState.GetData();
    const bool buttonsVisible = m_summaryState.AreButtonsVisible();

    auto setEntityActive = [this](Entity e, bool on) {
        if (e != NULL_ENTITY && m_registry.HasComponent<RectTransform>(e))
        {
            m_registry.GetComponent<RectTransform>(e).IsActive = on;
        }
    };

    if (data.Mode == PostMatchMode::StageClear)
    {
        const bool showStageSelect = !m_onQuitOverride && (m_scene.GetLevelCount() > 1);
        setEntityActive(m_levelClearNextBtn, buttonsVisible);
        setEntityActive(m_levelClearStageSelectBtn, buttonsVisible && showStageSelect);
        setEntityActive(m_levelClearMainMenuBtn, buttonsVisible);

        if (m_levelClearNextBtn != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_levelClearNextBtn) &&
            m_levelClearMainMenuBtn != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_levelClearMainMenuBtn))
        {
            if (showStageSelect)
            {
                m_registry.GetComponent<RectTransform>(m_levelClearNextBtn).Position = {-285.0f, 296.0f};
                m_registry.GetComponent<RectTransform>(m_levelClearMainMenuBtn).Position = {285.0f, 296.0f};
            }
            else
            {
                m_registry.GetComponent<RectTransform>(m_levelClearNextBtn).Position = {-155.0f, 296.0f};
                m_registry.GetComponent<RectTransform>(m_levelClearMainMenuBtn).Position = {155.0f, 296.0f};
            }
        }
        return;
    }

    // GameOver / EndlessGameOver / Victory dashboard live sync
    const int revealed = m_summaryState.GetRevealedRowCount();
    for (size_t i = 0; i < m_gameOverStatTiles.size(); ++i)
    {
        const auto& tile = m_gameOverStatTiles[i];
        const bool tileVisible = (i == 0) || (static_cast<int>(i) <= revealed);
        setEntityActive(tile.Bg, tileVisible);
        setEntityActive(tile.LabelText, tileVisible);
        setEntityActive(tile.ValueText, tileVisible);
    }

    // Tile 0: Animated Score Ticker
    if (m_gameOverStatTiles[0].ValueText != NULL_ENTITY &&
        m_registry.HasComponent<TextComponent>(m_gameOverStatTiles[0].ValueText))
    {
        auto& val = m_registry.GetComponent<TextComponent>(m_gameOverStatTiles[0].ValueText);
        val.Text = std::to_string(m_summaryState.GetDisplayedScore());
        const float flash = m_summaryState.GetScoreFlashAlpha();
        val.Tint = (flash > 0.05f) ? Colors::Gold : Colors::White;
    }

    // Tile 4: Animated Credits Earned Ticker
    if (m_gameOverStatTiles[4].ValueText != NULL_ENTITY &&
        m_registry.HasComponent<TextComponent>(m_gameOverStatTiles[4].ValueText))
    {
        auto& val = m_registry.GetComponent<TextComponent>(m_gameOverStatTiles[4].ValueText);
        val.Text = "+" + std::to_string(m_summaryState.GetDisplayedCredits()) + " CR";
    }

    // Action buttons appear cleanly once the summary finishes
    const bool showStageSelect = !m_isEndlessGameOver && !m_onQuitOverride && (m_scene.GetLevelCount() > 1);
    setEntityActive(m_replayBtn, buttonsVisible);
    setEntityActive(m_gameOverStageSelectBtn, buttonsVisible && showStageSelect);
    setEntityActive(m_gameOverMainMenuBtn, buttonsVisible);

    if (m_replayBtn != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_replayBtn) &&
        m_gameOverMainMenuBtn != NULL_ENTITY && m_registry.HasComponent<RectTransform>(m_gameOverMainMenuBtn))
    {
        if (showStageSelect)
        {
            m_registry.GetComponent<RectTransform>(m_replayBtn).Position = {-290.0f, 294.0f};
            m_registry.GetComponent<RectTransform>(m_gameOverMainMenuBtn).Position = {290.0f, 294.0f};
        }
        else
        {
            m_registry.GetComponent<RectTransform>(m_replayBtn).Position = {-155.0f, 294.0f};
            m_registry.GetComponent<RectTransform>(m_gameOverMainMenuBtn).Position = {155.0f, 294.0f};
        }
    }
}

void GameUIController::RenderPostMatchOverlay(GameContext& context)
{
    if (!m_summaryState.IsActive() || IsModalOrSubMenuOpen()) return;

    const auto mode = m_summaryState.GetData().Mode;
    if (mode == PostMatchMode::StageClear)
    {
        if (m_currentState == GameUIState::LevelTransition && !m_disableLevelClearUI)
        {
            RenderStageClearSummary(context);
        }
        return;
    }

    if ((m_currentState == GameUIState::GameOver || m_currentState == GameUIState::Victory) &&
        !m_disableGameOverUI && !IsGameOverIntroActive())
    {
        const Vector2f viewSize = context.Render.GetLogicalViewSize();
        const Vector2f shake = m_summaryState.GetShakeOffset();
        const Vector2f cardCenter{viewSize.X * 0.5f + shake.X, viewSize.Y * 0.5f + shake.Y};

        // Celebratory flash around the Score tile when it hits the final value
        const float scoreFlash = m_summaryState.GetScoreFlashAlpha();
        if (scoreFlash > 0.01f && m_gameOverStatTiles[0].Bg != NULL_ENTITY &&
            m_registry.HasComponent<RectTransform>(m_gameOverStatTiles[0].Bg))
        {
            const auto& rt = m_registry.GetComponent<RectTransform>(m_gameOverStatTiles[0].Bg);
            const Vector2f absPos = UISystem::GetAbsolutePosition(m_registry, m_gameOverStatTiles[0].Bg, rt, viewSize);
            const float expand = (1.0f - scoreFlash) * 18.0f;
            context.Render.DrawRectangleOutline(
                rt.Size.X + expand, rt.Size.Y + expand,
                Transform2D{absPos},
                Color{255, 225, 90, static_cast<uint8_t>(scoreFlash * 240.0f)},
                3.0f);
        }

        RenderRankAndHighScoreBadges(context, cardCenter, 540.0f, 380.0f);
        RenderSummaryParticles(context);
    }
}

void GameUIController::RenderStageClearSummary(GameContext& context)
{
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const Vector2f shake = m_summaryState.GetShakeOffset();
    const float cx = viewSize.X * 0.5f + shake.X;
    const float cy = viewSize.Y * 0.5f + shake.Y;
    const auto& data = m_summaryState.GetData();

    const float cardScale = m_summaryState.GetCardSlamScale();
    const float cardW = 1020.0f * cardScale;
    const float cardH = 700.0f * cardScale;

    // Dark CRT backdrop veil
    context.Render.DrawRectangle(viewSize.X, viewSize.Y, Transform2D{Vector2f{viewSize.X * 0.5f, viewSize.Y * 0.5f}}, Color{4, 7, 14, 212});

    // Outer neon border + main retro card
    context.Render.DrawRectangle(cardW + 8.0f, cardH + 8.0f, Transform2D{Vector2f{cx, cy}}, Color{55, 220, 125, 195});
    context.Render.DrawRectangle(cardW, cardH, Transform2D{Vector2f{cx, cy}}, Color{11, 18, 24, 248});
    context.Render.DrawRectangle(cardW, 5.0f, Transform2D{Vector2f{cx, cy - cardH * 0.5f + 2.5f}}, Color{80, 255, 155, 240});

    // Header Title
    context.Render.DrawTextCentered(
        data.Title, m_fontId, 58.0f,
        Transform2D{Vector2f{cx, cy - 282.0f}},
        Color{85, 250, 145, 255});

    // Animated Score Hero Box
    const float scoreBoxY = cy - 176.0f;
    const float scoreFlash = m_summaryState.GetScoreFlashAlpha();
    context.Render.DrawRectangle(640.0f, 108.0f, Transform2D{Vector2f{cx, scoreBoxY}}, Color{16, 28, 36, 238});
    context.Render.DrawRectangleOutline(
        640.0f, 108.0f, Transform2D{Vector2f{cx, scoreBoxY}},
        (scoreFlash > 0.05f) ? Color{255, 225, 95, 255} : Color{75, 215, 145, 195},
        2.5f);

    if (scoreFlash > 0.01f)
    {
        const float expand = (1.0f - scoreFlash) * 26.0f;
        context.Render.DrawRectangleOutline(
            640.0f + expand, 108.0f + expand,
            Transform2D{Vector2f{cx, scoreBoxY}},
            Color{255, 225, 95, static_cast<uint8_t>(scoreFlash * 220.0f)},
            3.0f);
    }

    context.Render.DrawTextCentered(
        "FINAL SCORE", m_fontId, 20.0f,
        Transform2D{Vector2f{cx, scoreBoxY - 32.0f}},
        Color{150, 195, 215, 225});

    const float scoreScale = 1.0f + scoreFlash * 0.16f;
    context.Render.DrawTextCentered(
        std::to_string(m_summaryState.GetDisplayedScore()), m_fontId, 54.0f * scoreScale,
        Transform2D{Vector2f{cx, scoreBoxY + 14.0f}},
        (scoreFlash > 0.05f) ? Colors::Gold : Colors::White);

    // Sequential Breakdown Rows
    const auto& rows = m_summaryState.GetRows();
    const float rowStartY = cy - 72.0f;
    const float rowStepY = 58.0f;
    const float rowW = 860.0f;
    const float rowH = 46.0f;

    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
    {
        const float prog = m_summaryState.GetRowRevealProgress(i);
        if (prog <= 0.001f) continue;

        const auto& row = rows[static_cast<size_t>(i)];
        const float slideX = (1.0f - prog) * -68.0f;
        const float rowY = rowStartY + static_cast<float>(i) * rowStepY;
        const auto alpha = static_cast<uint8_t>(std::clamp(prog * 255.0f, 0.0f, 255.0f));

        const Color bgCol = row.IsCreditsRow
            ? Color{32, 28, 16, static_cast<uint8_t>(alpha * 0.92f)}
            : ((i % 2 == 0) ? Color{18, 25, 38, static_cast<uint8_t>(alpha * 0.9f)}
                            : Color{22, 31, 46, static_cast<uint8_t>(alpha * 0.9f)});

        context.Render.DrawRectangle(rowW, rowH, Transform2D{Vector2f{cx + slideX, rowY}}, bgCol);
        context.Render.DrawRectangle(
            6.0f, rowH,
            Transform2D{Vector2f{cx + slideX - rowW * 0.5f + 3.0f, rowY}},
            Color{row.AccentColor.r, row.AccentColor.g, row.AccentColor.b, alpha});

        context.Render.DrawText(
            row.Label, m_fontId, 24.0f,
            Transform2D{Vector2f{cx + slideX - rowW * 0.5f + 26.0f, rowY - 12.0f}},
            Color{195, 212, 232, alpha});

        const std::string valText = row.IsCreditsRow
            ? ("+" + std::to_string(m_summaryState.GetDisplayedCredits()) + " CR")
            : row.ValueText;

        context.Render.DrawTextCentered(
            valText, m_fontId, row.IsCreditsRow ? 30.0f : 27.0f,
            Transform2D{Vector2f{cx + slideX + rowW * 0.5f - 140.0f, rowY}},
            Color{row.AccentColor.r, row.AccentColor.g, row.AccentColor.b, alpha});
    }

    // Draw interactive navigation buttons on top of the card once revealed
    if (m_summaryState.AreButtonsVisible())
    {
        const std::array<Entity, 3> btns = {
            m_levelClearNextBtn,
            m_levelClearStageSelectBtn,
            m_levelClearMainMenuBtn
        };
        for (Entity btn : btns)
        {
            if (btn == NULL_ENTITY || !m_registry.IsAlive(btn) ||
                !m_registry.HasComponent<RectTransform>(btn) ||
                !m_registry.HasComponent<ButtonComponent>(btn))
            {
                continue;
            }
            const auto& rt = m_registry.GetComponent<RectTransform>(btn);
            if (!rt.IsActive) continue;

            const auto& bComp = m_registry.GetComponent<ButtonComponent>(btn);
            const Vector2f absPos = UISystem::GetAbsolutePosition(m_registry, btn, rt, viewSize);
            Color fillCol = bComp.DefaultColor;
            Color borderCol{195, 225, 245, 190};
            if (bComp.State == ButtonState::Pressed)
            {
                fillCol = bComp.PressedColor;
                borderCol = Colors::White;
            }
            else if (bComp.State == ButtonState::Hovered)
            {
                fillCol = bComp.HoverColor;
                borderCol = Colors::Gold;
            }

            context.Render.DrawRectangle(rt.Size.X, rt.Size.Y, Transform2D{absPos}, fillCol);
            context.Render.DrawRectangleOutline(rt.Size.X, rt.Size.Y, Transform2D{absPos}, borderCol, bComp.State == ButtonState::Hovered ? 2.5f : 1.5f);

            if (m_registry.HasComponent<TextComponent>(btn))
            {
                const auto& txt = m_registry.GetComponent<TextComponent>(btn);
                context.Render.DrawTextCentered(txt.Text, txt.FontId, txt.FontSize, Transform2D{absPos}, txt.Tint);
            }
        }
    }

    RenderRankAndHighScoreBadges(context, Vector2f{cx, cy}, 510.0f, 350.0f);
    RenderSummaryParticles(context);
}

void GameUIController::RenderRankAndHighScoreBadges(
    GameContext& context,
    const Vector2f& cardCenter,
    float cardHalfW,
    float cardHalfH)
{
    const auto& data = m_summaryState.GetData();

    // 1. Rank Badge (S / A / B / C) — top-right corner of card
    if (m_summaryState.IsRankRevealed())
    {
        const float slam = m_summaryState.GetRankSlamScale();
        const Vector2f badgePos{cardCenter.X + cardHalfW - 86.0f, cardCenter.Y - cardHalfH + 74.0f};
        const Color rankCol = PostMatchSummaryState::GetRankColor(data.RankGrade);
        const float boxSize = 86.0f * slam;

        context.Render.DrawRectangle(boxSize + 8.0f, boxSize + 8.0f, Transform2D{badgePos}, Color{rankCol.r, rankCol.g, rankCol.b, 210});
        context.Render.DrawRectangle(boxSize, boxSize, Transform2D{badgePos}, Color{14, 18, 28, 248});
        context.Render.DrawTextCentered(
            "RANK", m_fontId, 16.0f * slam,
            Transform2D{Vector2f{badgePos.X, badgePos.Y - 24.0f * slam}},
            Color{185, 200, 225, 230});
        context.Render.DrawTextCentered(
            std::string(1, data.RankGrade), m_fontId, 48.0f * slam,
            Transform2D{Vector2f{badgePos.X, badgePos.Y + 10.0f * slam}},
            rankCol);
    }

    // 2. "NEW HIGH SCORE!" Stamp — top-left corner of card
    if (data.IsNewHighScore && m_summaryState.IsHighScoreRevealed())
    {
        const float slam = m_summaryState.GetHighScoreSlamScale();
        const Vector2f stampPos{cardCenter.X - cardHalfW + 148.0f, cardCenter.Y - cardHalfH + 62.0f};
        const float pulse = 0.85f + 0.15f * std::sin(m_summaryState.GetElapsed() * 7.5f);
        const float w = 236.0f * slam;
        const float h = 44.0f * slam;

        context.Render.DrawRectangle(w + 6.0f, h + 6.0f, Transform2D{stampPos, -6.0f, Vector2f{1.0f, 1.0f}},
            Color{255, 215, 60, static_cast<uint8_t>(220.0f * pulse)});
        context.Render.DrawRectangle(w, h, Transform2D{stampPos, -6.0f, Vector2f{1.0f, 1.0f}}, Color{32, 22, 8, 245});
        context.Render.DrawTextCentered(
            "NEW HIGH SCORE!", m_fontId, 24.0f * slam,
            Transform2D{stampPos, -6.0f, Vector2f{1.0f, 1.0f}},
            Colors::Gold);
    }
}

void GameUIController::RenderSummaryParticles(GameContext& context)
{
    const auto& particles = m_summaryState.GetParticles();
    for (const auto& p : particles)
    {
        const float lifeRatio = 1.0f - std::clamp(p.Age / std::max(0.01f, p.Lifetime), 0.0f, 1.0f);
        const auto a = static_cast<uint8_t>(std::clamp(lifeRatio * 255.0f, 0.0f, 255.0f));
        const float sz = p.Size * (0.5f + 0.5f * lifeRatio);
        context.Render.DrawRectangle(
            sz, sz * 1.4f,
            Transform2D{p.Position, p.Rotation, Vector2f{1.0f, 1.0f}},
            Color{p.Tint.r, p.Tint.g, p.Tint.b, a});
    }
}

void GameUIController::RenderGameOverStaging(GameContext& context)
{
    if (m_disableGameOverUI || m_currentState != GameUIState::GameOver || !m_gameOverStagingActive || m_isVictoryScreen)
    {
        return;
    }

    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float cx = viewSize.X * 0.5f;
    const float cy = viewSize.Y * 0.5f;
    const float t = m_gameOverAnimTime;

    // Deterministic procedural crack web radiating from impact point
    const Vector2f impact{cx - 46.0f, cy - 28.0f};
    constexpr int kRayCount = 9;
    static constexpr float kRayAngles[kRayCount] = {
        -2.78f, -2.05f, -1.32f, -0.58f, 0.12f, 0.78f, 1.48f, 2.22f, 2.86f
    };
    static constexpr float kRayLengths[kRayCount] = {
        1180.0f, 920.0f, 840.0f, 1120.0f, 1140.0f, 1080.0f, 860.0f, 980.0f, 1160.0f
    };

    auto drawGlassCracks = [&](float reach, uint8_t specAlpha, bool outerOnly) {
        if (reach <= 0.01f || specAlpha == 0) return;

        const Color shadowCol{8, 12, 20, static_cast<uint8_t>(specAlpha * 0.85f)};
        const Color specCol{220, 240, 255, specAlpha};

        const float cardHalfW = 550.0f;
        const float cardHalfH = 390.0f;

        auto drawCrackSeg = [&](const Vector2f& a, const Vector2f& b, float thick) {
            if (outerOnly)
            {
                // Keep central dashboard pristine by skipping segments inside card bounds
                const bool aInside = (std::abs(a.X - cx) < cardHalfW && std::abs(a.Y - cy) < cardHalfH);
                const bool bInside = (std::abs(b.X - cx) < cardHalfW && std::abs(b.Y - cy) < cardHalfH);
                if (aInside && bInside) return;
            }
            context.Render.DrawLine(a + Vector2f{2.0f, 2.0f}, b + Vector2f{2.0f, 2.0f}, shadowCol, thick + 1.4f);
            context.Render.DrawLine(a, b, specCol, thick);
        };

        std::array<Vector2f, kRayCount> ring1Pts{};
        std::array<Vector2f, kRayCount> ring2Pts{};

        for (int r = 0; r < kRayCount; ++r)
        {
            const float baseAngle = kRayAngles[r];
            const float totalLen = kRayLengths[r] * reach;
            Vector2f prev = impact;

            constexpr int kSegments = 4;
            for (int s = 1; s <= kSegments; ++s)
            {
                const float frac = static_cast<float>(s) / static_cast<float>(kSegments);
                const float jitter = std::sin(static_cast<float>(r * 13 + s * 7)) * 0.14f;
                const float ang = baseAngle + jitter;
                const float segDist = totalLen * frac;
                const Vector2f next{impact.X + std::cos(ang) * segDist, impact.Y + std::sin(ang) * segDist};

                drawCrackSeg(prev, next, (s <= 2) ? 2.1f : 1.3f);

                if (s == 1) ring1Pts[static_cast<size_t>(r)] = next;
                if (s == 2) ring2Pts[static_cast<size_t>(r)] = next;

                // Secondary jagged fork branches
                if (s == 2 || s == 3)
                {
                    const float forkSign = ((r + s) % 2 == 0) ? 1.0f : -1.0f;
                    const float forkAng = ang + forkSign * (0.42f + 0.12f * static_cast<float>(r % 3));
                    const float forkLen = totalLen * (s == 2 ? 0.24f : 0.18f);
                    const Vector2f forkEnd{next.X + std::cos(forkAng) * forkLen, next.Y + std::sin(forkAng) * forkLen};
                    drawCrackSeg(next, forkEnd, 1.1f);
                }

                prev = next;
            }
        }

        // Concentric spiderweb fracture rings near impact
        if (!outerOnly && reach > 0.28f)
        {
            for (int r = 0; r < kRayCount; ++r)
            {
                const int nxt = (r + 1) % kRayCount;
                const Vector2f p1 = impact + (ring1Pts[static_cast<size_t>(r)] - impact) * 0.45f;
                const Vector2f p2 = impact + (ring1Pts[static_cast<size_t>(nxt)] - impact) * 0.48f;
                drawCrackSeg(p1, p2, 1.4f);

                if (reach > 0.55f && (r % 2 == 0))
                {
                    const Vector2f q1 = impact + (ring2Pts[static_cast<size_t>(r)] - impact) * 0.58f;
                    const Vector2f q2 = impact + (ring2Pts[static_cast<size_t>(nxt)] - impact) * 0.54f;
                    drawCrackSeg(q1, q2, 1.1f);
                }
            }
        }
    };

    auto drawPixelNoise = [&](int count, float intensity, uint32_t frameSeed) {
        if (count <= 0 || intensity <= 0.01f) return;

        std::vector<Vertex> verts;
        verts.reserve(static_cast<size_t>(count) * 6);
        uint32_t rng = frameSeed * 1664525u + 1013904223u;
        auto nextRand = [&rng]() -> float {
            rng = rng * 1664525u + 1013904223u;
            return static_cast<float>((rng >> 8) & 0xFFFFu) / 65535.0f;
        };

        for (int i = 0; i < count; ++i)
        {
            const bool isGlitchStrip = (i < count / 8);
            const float x = nextRand() * viewSize.X;
            const float y = nextRand() * viewSize.Y;
            const float w = isGlitchStrip ? (60.0f + nextRand() * 260.0f) : (4.0f + nextRand() * 14.0f);
            const float h = isGlitchStrip ? (3.0f + nextRand() * 9.0f) : (3.0f + nextRand() * 9.0f);

            const float roll = nextRand();
            Color col;
            const auto a = static_cast<uint8_t>(std::clamp(intensity * (isGlitchStrip ? 165.0f : 195.0f) * (0.45f + 0.55f * nextRand()), 0.0f, 255.0f));
            if (roll < 0.16f)
            {
                col = Color{255, 45, 75, a}; // Crimson phosphor corruption
            }
            else if (roll < 0.30f)
            {
                col = Color{55, 230, 255, a}; // Cyan chromatic spill
            }
            else if (roll < 0.45f)
            {
                col = Color{10, 12, 18, a}; // Dead pixel dropout
            }
            else
            {
                const auto lum = static_cast<uint8_t>(145 + nextRand() * 110.0f);
                col = Color{lum, lum, static_cast<uint8_t>(std::min(255.0f, lum * 1.06f)), a};
            }

            verts.push_back(Vertex{x, y, col});
            verts.push_back(Vertex{x + w, y, col});
            verts.push_back(Vertex{x + w, y + h, col});

            verts.push_back(Vertex{x, y, col});
            verts.push_back(Vertex{x + w, y + h, col});
            verts.push_back(Vertex{x, y + h, col});
        }

        context.Render.DrawVertices(verts, PrimitiveType::Triangles);
    };

    const uint32_t frameTick = static_cast<uint32_t>(t * 60.0f) + 17u;
    const Color accentColor = m_isEndlessGameOver ? Color{255, 65, 118, 255} : Color{245, 55, 68, 255};

    if (t < kGameOverVoiceTime)
    {
        // --- PHASE 1: CRT GLASS SHATTER, PIXEL NOISE & CATHODE TUBE COLLAPSE ---
        const float p = std::clamp(t / kGameOverVoiceTime, 0.0f, 1.0f);

        // Darkening static veil over frozen gameplay
        const auto veilAlpha = static_cast<uint8_t>(std::clamp(45.0f + p * 145.0f, 0.0f, 205.0f));
        context.Render.DrawRectangle(viewSize.X, viewSize.Y, Transform2D{Vector2f{cx, cy}}, Color{8, 10, 18, veilAlpha});

        // Heavy pixel snow & RGB corrupted tear blocks
        const float noiseStrength = std::clamp(1.0f - std::abs(p - 0.38f) * 1.15f, 0.35f, 1.0f);
        drawPixelNoise(230, noiseStrength, frameTick);

        // Radiating shattered CRT glass cracks expanding rapidly from impact
        const float crackP = std::clamp(t / 0.22f, 0.0f, 1.0f);
        const float crackReach = 1.0f - std::pow(1.0f - crackP, 3.0f);
        const auto crackAlpha = static_cast<uint8_t>(std::clamp(235.0f * (1.0f - 0.25f * p), 0.0f, 255.0f));
        drawGlassCracks(crackReach, crackAlpha, /*outerOnly=*/false);

        // CRT vertical shutter collapse into a razor horizontal phosphor beam
        if (t > 0.34f)
        {
            const float cp = std::clamp((t - 0.34f) / (kGameOverVoiceTime - 0.34f), 0.0f, 1.0f);
            const float easeCollapse = cp * cp * (3.0f - 2.0f * cp);
            const float openHalfH = std::max(3.0f, (viewSize.Y * 0.5f) * (1.0f - easeCollapse));
            const float shutterH = std::max(0.0f, (viewSize.Y * 0.5f) - openHalfH);

            context.Render.DrawRectangle(viewSize.X, shutterH, Transform2D{Vector2f{cx, shutterH * 0.5f}}, Color{4, 6, 12, 245});
            context.Render.DrawRectangle(viewSize.X, shutterH, Transform2D{Vector2f{cx, viewSize.Y - shutterH * 0.5f}}, Color{4, 6, 12, 245});

            // Glowing cathode pinch line
            const float beamAlpha = std::clamp(easeCollapse * 255.0f, 0.0f, 255.0f);
            context.Render.DrawRectangle(viewSize.X, 14.0f, Transform2D{Vector2f{cx, cy}}, Color{accentColor.r, accentColor.g, accentColor.b, static_cast<uint8_t>(beamAlpha * 0.45f)});
            context.Render.DrawRectangle(viewSize.X, 4.0f, Transform2D{Vector2f{cx, cy}}, Color{255, 245, 250, static_cast<uint8_t>(beamAlpha)});
        }
    }
    else if (t < kGameOverCardRevealTime)
    {
        // --- PHASE 2: DRAMATIC "GAME OVER" SLAM + ANNOUNCER VOICE + GLIDE TO HEADER ---
        const float dtVoice = t - kGameOverVoiceTime;
        const float slamDecay = std::exp(-6.5f * dtVoice);

        // Solid dark CRT backdrop
        context.Render.DrawRectangle(viewSize.X, viewSize.Y, Transform2D{Vector2f{cx, cy}}, Color{5, 7, 13, 232});

        // Subtle decaying pixel snow & lingering shattered glass
        drawPixelNoise(static_cast<int>(20 + 65 * slamDecay), 0.22f + 0.55f * slamDecay, frameTick);
        drawGlassCracks(1.0f, static_cast<uint8_t>(65 + 75 * slamDecay), /*outerOnly=*/false);

        // Smooth glide from dead center (cy, 124pt) up to card title slot (cy - 332, 62pt)
        float slideT = 0.0f;
        if (t > kGameOverSlideStartTime)
        {
            const float raw = std::clamp((t - kGameOverSlideStartTime) / (kGameOverCardRevealTime - kGameOverSlideStartTime), 0.0f, 1.0f);
            slideT = raw * raw * (3.0f - 2.0f * raw);
        }

        const float punch = 1.0f + 0.68f * std::exp(-6.8f * dtVoice) * std::cos(10.5f * dtVoice);
        const float wobbleDeg = 3.2f * std::exp(-7.0f * dtVoice) * std::cos(11.0f * dtVoice) * (1.0f - slideT);
        const float titleY = cy + (-332.0f) * slideT;
        const float baseSize = 124.0f * (1.0f - slideT) + 62.0f * slideT;
        const float fontSize = std::max(28.0f, baseSize * (1.0f + (punch - 1.0f) * (1.0f - slideT)));

        // Expanding crimson phosphor flare bar behind "GAME OVER" on vocal impact
        if (slideT < 0.85f)
        {
            const float barAlpha = (1.0f - slideT / 0.85f) * (0.35f + 0.65f * slamDecay);
            const float barW = 420.0f + 560.0f * std::clamp(dtVoice * 3.5f, 0.0f, 1.0f);
            context.Render.DrawRectangle(barW, 4.0f, Transform2D{Vector2f{cx, titleY + 56.0f * (1.0f - slideT * 0.5f)}},
                Color{accentColor.r, accentColor.g, accentColor.b, static_cast<uint8_t>(barAlpha * 230.0f)});
        }

        const Vector2f pos{cx, titleY};
        const float caShift = (4.5f + 9.0f * slamDecay) * (1.0f - slideT);

        // Chromatic cyan & dark-red echo ghost layers
        if (caShift > 0.35f)
        {
            context.Render.DrawTextCentered("GAME OVER", m_fontId, fontSize,
                Transform2D{pos + Vector2f{-caShift, -1.5f}, wobbleDeg, Vector2f{1.0f, 1.0f}},
                Color{60, 230, 255, static_cast<uint8_t>(115.0f * (1.0f - slideT))});
            context.Render.DrawTextCentered("GAME OVER", m_fontId, fontSize,
                Transform2D{pos + Vector2f{caShift, 2.0f}, wobbleDeg, Vector2f{1.0f, 1.0f}},
                Color{170, 18, 35, static_cast<uint8_t>(145.0f * (1.0f - slideT))});
        }

        // Main "GAME OVER" title
        context.Render.DrawTextCentered("GAME OVER", m_fontId, fontSize,
            Transform2D{pos, wobbleDeg, Vector2f{1.0f, 1.0f}},
            accentColor);
    }
    else
    {
        // --- PHASE 3: SETTLED DASHBOARD + SUBTLE BROKEN-TV OUTER FRAME ---
        drawGlassCracks(1.0f, 48, /*outerOnly=*/true);

        const float revealAge = t - kGameOverCardRevealTime;
        if (revealAge < 0.28f)
        {
            const float pulse = 1.0f - (revealAge / 0.28f);
            context.Render.DrawRectangleOutline(1088.0f, 768.0f, Transform2D{Vector2f{cx, cy}},
                Color{accentColor.r, accentColor.g, accentColor.b, static_cast<uint8_t>(pulse * 220.0f)}, 3.5f);
        }
    }
}

void GameUIController::RenderCountdown(GameContext& context)
{
    const bool isCountdown = m_scene.IsCountdownActive();
    const float goTimer = m_scene.GetCountdownGoTimer();

    if (!isCountdown && goTimer <= 0.0f) return;

    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float screenCenterX = viewSize.X * 0.5f;
    const float screenCenterY = viewSize.Y * 0.5f;

    if (isCountdown)
    {
        const float timer = m_scene.GetCountdownTimer();
        const int sec = std::clamp(static_cast<int>(std::ceil(timer)), 1, 4);
        float t = 1.0f - (timer - static_cast<float>(sec - 1));
        t = std::clamp(t, 0.0f, 1.0f);

        // 1. Scale punch with damped oscillation bounce
        const float punch = 1.0f + 0.85f * std::exp(-7.0f * t) * std::cos(11.0f * t);
        const float baseFontSize = (sec == 4) ? 130.0f : 160.0f;
        const float fontSize = std::max(20.0f, baseFontSize * punch);

        // 2. Rotation wobble: alternating slight tilt decaying to zero
        const float wobbleSign = (sec % 2 == 1) ? 1.0f : -1.0f;
        const float wobbleDeg = wobbleSign * 7.5f * std::exp(-6.0f * t) * std::cos(9.0f * t);

        // 3. Alpha fade per second: holds steady then fades smoothly near end of each second
        const float alphaRatio = (t < 0.70f) ? 1.0f : std::clamp((1.0f - t) / 0.30f, 0.0f, 1.0f);
        const auto alpha = static_cast<uint8_t>(255.0f * alphaRatio);

        // Color styling per phase tick
        Color mainColor = Color{0, 240, 255, alpha};
        Color glowColor = Color{0, 110, 240, static_cast<uint8_t>(alpha * 0.5f)};
        if (sec == 3)
        {
            mainColor = Color{0, 230, 255, alpha};
            glowColor = Color{0, 100, 220, static_cast<uint8_t>(alpha * 0.5f)};
        }
        else if (sec == 2)
        {
            mainColor = Color{255, 220, 60, alpha};
            glowColor = Color{255, 130, 20, static_cast<uint8_t>(alpha * 0.5f)};
        }
        else if (sec == 1)
        {
            mainColor = Color{255, 80, 50, alpha};
            glowColor = Color{200, 20, 20, static_cast<uint8_t>(alpha * 0.5f)};
        }

        const std::string displayText = (sec == 4) ? "READY" : std::to_string(sec);

        // --- NUMERAL / READY (Centered directly in viewport) ---
        const Vector2f numPos{screenCenterX, screenCenterY};

        // Drop shadow / glow offset
        context.Render.DrawTextCentered(displayText, m_fontId, fontSize,
            Transform2D{numPos + Vector2f{4.0f, 4.0f}, wobbleDeg, Vector2f{1.0f, 1.0f}},
            glowColor);

        // Main text
        context.Render.DrawTextCentered(displayText, m_fontId, fontSize,
            Transform2D{numPos, wobbleDeg, Vector2f{1.0f, 1.0f}},
            mainColor);
    }
    else if (goTimer > 0.0f)
    {
        const float t_go = std::clamp(1.0f - (goTimer / 0.65f), 0.0f, 1.0f);
        const float punchGo = 1.0f + 1.25f * std::exp(-6.5f * t_go) * std::cos(9.0f * t_go);
        const float goFontSize = std::max(20.0f, 160.0f * punchGo);

        const float wobbleDeg = 4.0f * std::exp(-5.0f * t_go) * std::cos(8.0f * t_go);

        const float alphaRatio = (t_go < 0.40f) ? 1.0f : std::clamp((1.0f - t_go) / 0.60f, 0.0f, 1.0f);
        const auto alphaGo = static_cast<uint8_t>(255.0f * alphaRatio);

        const Color goMain{50, 255, 120, alphaGo};
        const Color goGlow{20, 180, 70, static_cast<uint8_t>(alphaGo * 0.5f)};

        const Vector2f goPos{screenCenterX, screenCenterY};

        // Shadow / Glow
        context.Render.DrawTextCentered("GO!", m_fontId, goFontSize,
            Transform2D{goPos + Vector2f{4.0f, 4.0f}, wobbleDeg, Vector2f{1.0f, 1.0f}},
            goGlow);

        // Main "GO!"
        context.Render.DrawTextCentered("GO!", m_fontId, goFontSize,
            Transform2D{goPos, wobbleDeg, Vector2f{1.0f, 1.0f}},
            goMain);
    }
}
