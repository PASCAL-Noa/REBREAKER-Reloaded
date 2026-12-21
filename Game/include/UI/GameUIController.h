#pragma once

#include "ECS/Registry.hpp"
#include "Core/GameContext.h"
#include "Events/ScopedSubscription.h"
#include "Events/GameplayEvents.h"
#include "UI/TextFeedback.h"
#include "UI/PostMatchSummaryState.h"
#include "LeaderboardManager.h"
#include "LevelThumbnail.h"
#include "Core/InputActions.h"
#include "UI/SettingsUIController.h"
#include <vector>
#include <array>
#include <string>
#include <memory>
#include <functional>

class GameScene;
struct PostProcessParams;

class GameUIController
{
public:
    GameUIController(Registry& registry, GameContext& context, GameScene& scene);
    ~GameUIController();

    GameUIController(const GameUIController&) = delete;
    GameUIController& operator=(const GameUIController&) = delete;

    void OnInit(uint32_t fontId, uint32_t heartTexId, uint32_t fireTexId, uint32_t bounceSfxId, uint32_t scoreRecordedSfxId);
    void OnUpdate(float dt);

    void ShowState(GameUIState state);

    // Callbacks from StateMachine actions
    void SetupStageClear(uint32_t currentScore, uint32_t previousBest, uint32_t bricksDestroyed, int maxCombo, float stageTime, int stageNumber, int livesRemaining);
    void SetupGameOver(uint32_t finalScore, int finalLevel, uint32_t previousBest = 0, uint32_t bricksDestroyed = 0, int maxCombo = 0, float runTime = 0.0f);
    void SetupEndlessGameOver(uint32_t finalScore, int highestWave, float survivalTime, int maxCombo, uint32_t previousBest = 0, uint32_t bricksDestroyed = 0);
    void SetupVictory(uint32_t finalScore, uint32_t previousBest = 0, uint32_t bricksDestroyed = 0, int maxCombo = 0, float runTime = 0.0f, int livesRemaining = 0);
    void ResetGameOverStaging();
    [[nodiscard]] bool IsGameOverIntroActive() const noexcept;
    [[nodiscard]] bool IsSummaryAnimationActive() const noexcept;
    void ApplyGameOverPostProcess(PostProcessParams& params) const;

    // Multi-tier heart HUD (Green, Yellow, Red)
    void UpdateHearts(int lives);
    void TriggerLifeLostAnimation(int currentLives);
    void SetHeartActive(int index, bool active);
    size_t GetHeartCount() const noexcept { return m_heartEntities.size(); }

    // Leaderboard UI
    void RefreshLeaderboardUI();
    void SubmitHighScore(const std::string& name, uint32_t score, int levelNumber);
    void SubmitEndlessHighScore(const std::string& name, uint32_t score, int highestWave, float survivalTime, int maxCombo);
    [[nodiscard]] bool IsTypingName() const;
    [[nodiscard]] bool HasEnteredPlayerName() const { return !m_enteredPlayerName.empty(); }
    bool TryConfirmNameBeforeProceeding();
    void PromptEnterName();

    // Power-Up Tester
    void SetPowerUpTesterActive(bool active);
    [[nodiscard]] bool IsPowerUpTesterActive() const noexcept { return m_powerUpTesterActive; }
    void TogglePowerUpTester();
    void UpdatePowerUpTesterStatus(const std::string& statusText);
    void NavigatePowerUpTester(int delta);
    void ActivatePowerUpTesterSelected();
    [[nodiscard]] int GetPowerUpTesterIndex() const noexcept { return m_powerUpTesterIndex; }
    void SetOnQuitOverride(std::function<void()> callback) { m_onQuitOverride = std::move(callback); }
    [[nodiscard]] bool HasQuitOverride() const noexcept { return static_cast<bool>(m_onQuitOverride); }
    void TriggerQuitOverride() { if (m_onQuitOverride) m_onQuitOverride(); }
    void TriggerQuitToMenu();
    void SetUseExternalHudFrame(bool enabled);
    [[nodiscard]] bool UsesExternalHudFrame() const noexcept { return m_useExternalHudFrame; }
    [[nodiscard]] uint32_t GetHeartYellowTexId() const noexcept { return m_heartYellowTexId; }
    [[nodiscard]] uint32_t GetHeartGreenTexId() const noexcept { return m_heartGreenTexId; }
    void SetDisableGameOverUI(bool disable) noexcept { m_disableGameOverUI = disable; }
    void SetDisableLevelClearUI(bool disable) noexcept { m_disableLevelClearUI = disable; }

    // Text feedback
    void SpawnComboText(const Vector2f& worldPos, int comboMultiplier, const Camera2D& camera);
    void SpawnPowerUpText(PowerUpType type, const Vector2f& worldPos, const Camera2D& camera);


    void OnRender(GameContext& context);
    void RenderCountdown(GameContext& context);

    [[nodiscard]] bool IsModalOrSubMenuOpen() const;
    [[nodiscard]] bool IsRebinding() const noexcept { return m_settingsController.IsRebinding(); }
    void CloseSettingsLayout();
    void OpenLevelSelectModal(Entity sourceCanvas);
    void CloseLevelSelectModal();

    // Access to UI canvas
    [[nodiscard]] Entity GetMainUICanvas() const noexcept { return m_uiCanvas; }

private:
    struct GameOverStatTile
    {
        Entity Bg        = NULL_ENTITY;
        Entity LabelText = NULL_ENTITY;
        Entity ValueText = NULL_ENTITY;
    };

    struct GameOverLeaderboardRow
    {
        Entity RowBg      = NULL_ENTITY;
        Entity RankText   = NULL_ENTITY;
        Entity PlayerText = NULL_ENTITY;
        Entity Col3Text   = NULL_ENTITY; // Campaign: Stage | Endless: Wave
        Entity Col4Text   = NULL_ENTITY; // Score
        Entity Col5Text   = NULL_ENTITY; // Campaign: hidden | Endless: Time / Combo
    };

    static constexpr float kGameOverVoiceTime      = 0.56f;
    static constexpr float kGameOverSlideStartTime = 1.12f;
    static constexpr float kGameOverCardRevealTime = 1.48f;

    void SetupSubscriptions();
    void ConfigureGameOverStatTiles(uint32_t finalScore, uint32_t earnedCredits, int stageOrWave, bool isEndless, bool isVictory, float survivalTime, int maxCombo, uint32_t bricksDestroyed = 0);
    void UpdatePostMatchSummary(float dt);
    void SyncSummaryWidgetsToState();
    void RenderGameOverStaging(GameContext& context);
    void RenderPostMatchOverlay(GameContext& context);
    void RenderStageClearSummary(GameContext& context);
    void RenderRankAndHighScoreBadges(GameContext& context, const Vector2f& cardCenter, float cardHalfW, float cardHalfH);
    void RenderSummaryParticles(GameContext& context);

    // UI Builders
    void CreateHUD();
    void CreatePauseMenu();
    void CreateLevelSelectModal();
    void RebuildLevelSelectCards();
    void ClearLevelSelectCards();
    void CreatePowerUpTesterUI();
    void CreateGameOverMenu();
    void CreateLevelClearMenu();
    void CreateVictoryMenu();

    Registry&       m_registry;
    GameContext&    m_context;
    GameScene&      m_scene;

    SettingsUIController m_settingsController;

    uint32_t        m_fontId = 0;
    uint32_t        m_heartTexId = 0;
    uint32_t        m_heartYellowTexId = 0;
    uint32_t        m_heartGreenTexId = 0;
    uint32_t        m_fireTexId = 0;
    uint32_t        m_bounceSfxId = 0;
    uint32_t        m_scoreRecordedSfxId = 0;
    uint32_t        m_gameOverVoiceSfxId = 0;
    uint32_t        m_tvStaticSfxId = 0;
    uint32_t        m_tvSwitchSfxId = 0;
    uint32_t        m_summaryTickSfxId = 0;
    uint32_t        m_summaryRowSfxId = 0;
    uint32_t        m_summaryRankSfxId = 0;
    uint32_t        m_summaryHighScoreSfxId = 0;
    uint32_t        m_summaryFinalizeSfxId = 0;

    // Canvases
    Entity          m_uiCanvas = NULL_ENTITY;
    Entity          m_pauseCanvas = NULL_ENTITY;
    Entity          m_gameOverCanvas = NULL_ENTITY;
    Entity          m_levelClearCanvas = NULL_ENTITY;
    Entity          m_victoryCanvas = NULL_ENTITY;
    Entity          m_powerUpTesterCanvas = NULL_ENTITY;

    // HUD Entities
    Entity          m_scoreTextEntity = NULL_ENTITY;
    Entity          m_explodingHeart = NULL_ENTITY;
    std::vector<Entity> m_heartEntities;

    // PowerUp tester widgets
    bool            m_powerUpTesterActive = false;
    Entity          m_powerUpStatusText = NULL_ENTITY;
    std::vector<Entity> m_powerUpTesterButtons;
    int             m_powerUpTesterIndex = 0;

    // Game Over & Victory widgets
    Entity          m_gameOverBorderPanel = NULL_ENTITY;
    Entity          m_gameOverTopAccent = NULL_ENTITY;
    Entity          m_gameOverTableDivider = NULL_ENTITY;
    Entity          m_gameOverTitleText = NULL_ENTITY;
    Entity          m_gameOverStatusText = NULL_ENTITY;
    Entity          m_nameInputEntity = NULL_ENTITY;
    Entity          m_submitNameBtn = NULL_ENTITY;
    Entity          m_replayBtn = NULL_ENTITY;
    Entity          m_gameOverStageSelectBtn = NULL_ENTITY;
    Entity          m_gameOverMainMenuBtn = NULL_ENTITY;
    std::array<GameOverStatTile, 5> m_gameOverStatTiles{};
    std::array<Entity, 5> m_leaderboardColHeaders{};
    std::array<GameOverLeaderboardRow, LeaderboardManager::MAX_ENTRIES> m_leaderboardRows{};
    std::string     m_enteredPlayerName = "PLAYER";
    LeaderboardCategory m_activeLeaderboardCategory = LeaderboardCategory::Campaign;
    bool            m_isEndlessGameOver = false;
    bool            m_isVictoryScreen = false;
    int             m_endlessFinalWave = 1;
    float           m_endlessFinalSurvivalTime = 0.0f;
    int             m_endlessFinalMaxCombo = 0;

    // Game Over CRT TV-Break Staging
    bool            m_gameOverStagingActive = false;
    bool            m_gameOverVoicePlayed = false;
    float           m_gameOverAnimTime = 0.0f;

    // Kinetic Post-Match Summary (#111)
    PostMatchSummaryState m_summaryState;
    PostMatchSummaryData  m_pendingSummaryData{};
    bool                  m_summaryPendingForGameOver = false;
    bool                  m_summaryJustSkippedThisFrame = false;

    // Level Clear widgets
    Entity          m_levelClearTitleText = NULL_ENTITY;
    Entity          m_levelClearStatsText = NULL_ENTITY;
    Entity          m_levelClearTimerText = NULL_ENTITY;
    Entity          m_levelClearNextBtn = NULL_ENTITY;
    Entity          m_levelClearStageSelectBtn = NULL_ENTITY;
    Entity          m_levelClearMainMenuBtn = NULL_ENTITY;
    Entity          m_victoryStatsText = NULL_ENTITY;

    // Level Select Modal widgets
    Entity          m_levelSelectCanvas = NULL_ENTITY;
    Entity          m_levelSelectSourceCanvas = NULL_ENTITY;
    std::vector<Entity> m_levelSelectEntities;
    std::vector<LevelThumbnailData> m_levelThumbnails;
    int             m_levelSelectPage = 0;
    int             m_hoveredLevelCard = -1;
    int             m_selectedLevelCard = 0;
    float           m_levelSelectAnimTime = 0.0f;

    // Text Feedback
    std::unique_ptr<TextFeedback> m_textFeedback;

    // State Tracking
    GameUIState     m_currentState = GameUIState::Playing;

    // Scoped event subscriptions
    ScopedSubscription m_stateSub;
    ScopedSubscription m_scoreSub;
    ScopedSubscription m_livesSub;
    std::function<void()> m_onQuitOverride;
    bool m_disableGameOverUI = false;
    bool m_disableLevelClearUI = false;
    bool m_useExternalHudFrame = false;
};
