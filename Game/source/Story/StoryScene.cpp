#include "Scenes/StoryScene.h"
#include "Scenes/StoryMapScene.h"
#include "Story/StoryCampaignManager.h"
#include "Story/StoryRenderHelpers.h"
#include "Story/Boss/BossArchetypes.h"
#include "Core/LoreManager.h"
#include "Core/ProfileManager.h"
#include "Core/AchievementManager.h"
#include "Core/PlayerPrefs.h"
#include "Core/GameRules.h"
#include "Core/SceneManager.h"
#include "PowerUps/PowerUpConfig.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/BrickComponent.h"
#include "ECS/Components/HazardZoneComponent.h"
#include "ECS/Systems/DynamicEventSystem.h"
#include "AudioMixer.h"
#include "TweenEffects/TweenEffects.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

using namespace StoryHelpers;

int StoryScene::s_launchNodeIndex = -1;

StoryScene::StoryScene()
{
    InitChapters();
}

void StoryScene::InitChapters()
{
    m_chapters = StoryData::GetDefaultChapters();
    m_nodes = StoryData::GetCampaignNodes();
    m_currentNodeIndex = 0;
    m_currentChapterIndex = 0;
}

void StoryScene::OnInit(GameContext& context)
{
    // Suppress GameScene::OnInit's generic countdown so LoadNode(startNode) plays "Ready" only once!
    SetCountdownSuppressed(true);
    GameScene::OnInit(context);
    SetCountdownSuppressed(false);

    // Disable generic arcade playlist so Story Mode drives chapter & boss soundtracks directly
    m_playlist.Clear();

    // Equip paddle with durability & fracture mechanics
    if (m_registry.IsAlive(m_paddle) && !m_registry.HasComponent<PaddleDurabilityComponent>(m_paddle))
    {
        m_registry.AddComponent<PaddleDurabilityComponent>(m_paddle, PaddleDurabilityComponent{});
    }

    // Crisp body font for UI & Recap
    m_bodyFontId = context.Resources.LoadResource("Resources/font/arial.ttf");
    if (m_bodyFontId == 0)
    {
        m_bodyFontId = m_fontId;
    }

    // Pre-reserve combat scratch buffers (zero per-frame heap allocations during boss fights)
    m_ballPhysicsScratch.reserve(16);
    m_bossUltimatePlasmaOrbs.reserve(16);
    m_bossCombatScratch.ProjectilesToSpawn.reserve(16);
    m_bossCombatScratch.UltimatePlasmaOrbsToSpawn.reserve(8);
    m_bossCombatScratch.MeteorsToSpawn.reserve(12);
    m_bossCombatScratch.AudioCues.reserve(16);
    m_bossCombatScratch.VisualFeedbacks.reserve(16);

    // Bespoke Plasma Boss Spaceship & Space Arena Sprite Assets
    m_plasmaShipHullTexId = context.Resources.LoadResource("Resources/sprite/boss/plasma_ship_hull.png");
    m_uiRecapFrameTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_recap_frame.png");
    m_uiBtnPrimaryTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_btn_primary.png");
    m_uiBtnPrimaryHoverTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_btn_primary_hover.png");
    m_uiBtnSecondaryTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_btn_secondary.png");
    m_uiBtnSecondaryHoverTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_btn_secondary_hover.png");
    m_uiStarFilledTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_star_filled.png");
    m_uiStarEmptyTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_star_empty.png");
    m_plasmaShipWingLeftTexId = context.Resources.LoadResource("Resources/sprite/boss/plasma_ship_wing_left.png");
    m_plasmaShipWingRightTexId = context.Resources.LoadResource("Resources/sprite/boss/plasma_ship_wing_right.png");
    m_plasmaShipCannonTexId = context.Resources.LoadResource("Resources/sprite/boss/plasma_ship_cannon.png");
    m_plasmaShipCoreTexId = context.Resources.LoadResource("Resources/sprite/boss/plasma_ship_core.png");
    m_plasmaBossOrbTexId = context.Resources.LoadResource("Resources/sprite/boss/plasma_boss_orb.png");
    m_plasmaArena.LoadAssets(context.Resources);

    // Zone 1 Dedicated Animated Mob-Brick, Obstacle, Backdrop & SFX Assets
    for (size_t i = 0; i < m_z1DroneFrames.size(); ++i)
    {
        m_z1DroneFrames[i] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f" + std::to_string(i) + ".png");
        m_z1PlasmaCellFrames[i] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_plasma_cell_f" + std::to_string(i) + ".png");
    }
    m_z1BumperTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_bumper_node.png");
    m_zone1Env.LoadAssets(context.Resources);
    m_act3Encounter.LoadAssets(context.Resources);
    m_z1WaveAdvanceSfxId = context.Resources.LoadResource("Resources/audio/sfx/story/z1_wave_advance.wav");
    m_z1DroneHitSfxId = context.Resources.LoadResource("Resources/audio/sfx/story/z1_drone_hit.wav");
    m_z1PlasmaCellSfxId = context.Resources.LoadResource("Resources/audio/sfx/story/z1_plasma_cell_pop.wav");
    m_z1BumperSfxId = context.Resources.LoadResource("Resources/audio/sfx/story/z1_bumper_bounce.wav");

    // Combat & Boss-specific Audio SFX
    m_bossLaserSfxId = context.Resources.LoadResource("Resources/audio/sfx/powerup_laser.wav");
    m_bossWarningSfxId = context.Resources.LoadResource("Resources/audio/sfx/countdown_ready.wav");
    m_bossHitSfxId = context.Resources.LoadResource("Resources/audio/sfx/plasma_explode.wav");
    m_bossDefeatSfxId = context.Resources.LoadResource("Resources/audio/sfx/fireball_explode.wav");
    m_bossPlasmaLaunchSfxId = context.Resources.LoadResource("Resources/audio/sfx/plasma_launch.wav");
    m_bossLightningSfxId = context.Resources.LoadResource("Resources/audio/sfx/lightning.wav");
    m_bossConductionSfxId = context.Resources.LoadResource("Resources/audio/sfx/conduction.wav");
    m_bossFireBurnSfxId = context.Resources.LoadResource("Resources/audio/sfx/fireball_burn.wav");
    m_shieldAbsorbSfxId = context.Resources.LoadResource("Resources/audio/sfx/ball_hit.wav");
    m_repairSfxId = context.Resources.LoadResource("Resources/audio/sfx/powerup.wav");

    // Dedicated Plasma Boss Space Combat Sound Design SFX
    m_sfxCannonCharge = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_cannon_charge.wav");
    m_sfxPlasmaFire = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_plasma_fire.wav");
    m_sfxGravityActivate = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_gravity_activate.wav");
    m_sfxGravityAttract = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_gravity_attract.wav");
    m_sfxGravityExpel = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_gravity_expel.wav");
    m_sfxShipCharge = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_ship_charge.wav");
    m_sfxPaddleImpact = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_paddle_impact.wav");
    m_sfxMeteorTrigger = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_meteor_trigger.wav");
    m_sfxGravityShift = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_gravity_shift.wav");
    m_sfxHullHit = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_hull_hit.wav");
    m_sfxCoreHit = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_core_hit.wav");
    m_sfxInvincibleHit = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_invincible_hit.wav");
    m_sfxPhaseShift = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_phase_shift.wav");
    m_sfxShipDestroy = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_ship_destroy.wav");
    m_sfxBumperHit = context.Resources.LoadResource("Resources/audio/sfx/boss/space_bumper_hit.wav");
    m_sfxPowerUpSpawn = context.Resources.LoadResource("Resources/audio/sfx/boss/boss_powerup_spawn.wav");

    // Results Screen Sound Design SFX
    m_resultsRevealSfxId = context.Resources.LoadResource("Resources/audio/sfx/countdown_whoosh.wav");
    m_resultsScoreTickSfxId = context.Resources.LoadResource("Resources/audio/sfx/ui_hover.wav");
    m_resultsObjCheckSfxId = context.Resources.LoadResource("Resources/audio/sfx/combo.wav");
    m_resultsStarSfxId = context.Resources.LoadResource("Resources/audio/sfx/powerup_buff.wav");
    m_resultsAllStarsSfxId = context.Resources.LoadResource("Resources/audio/sfx/achievement_unlock.wav");
    m_resultsContinueSfxId = context.Resources.LoadResource("Resources/audio/sfx/intro_start_confirm.wav");
    m_resultsBackSfxId = context.Resources.LoadResource("Resources/audio/sfx/ui_click.wav");
    m_resultsHoverSfxId = context.Resources.LoadResource("Resources/audio/sfx/ui_hover.wav");

    // Disable old generic Level Clear canvas (StoryScene renders its dedicated Game Recap Screen)
    // and override Quit buttons to return cleanly to the Story World Map.
    if (m_uiController)
    {
        m_uiController->SetDisableLevelClearUI(true);
        m_uiController->SetOnQuitOverride([this]() {
            ReturnToStoryMap();
        });
    }

    auto& campaign = StoryCampaignManager::Get();
    campaign.LoadFromPrefs();

    int startNode = s_launchNodeIndex;
    s_launchNodeIndex = -1;
    const int playableCount = std::max(1, StoryData::GetPlayableNodeCount());
    if (startNode < 0 || startNode >= playableCount)
    {
        startNode = campaign.GetSelectedNodeIndex();
    }
    startNode = std::clamp(startNode, 0, std::min(playableCount, static_cast<int>(m_nodes.size())) - 1);

    LoadNode(startNode);
}

void StoryScene::OnDestroy(GameContext& context)
{
    if (m_lives > 0)
    {
        StoryCampaignManager::Get().SetCurrentRunLives(m_lives);
    }
    context.Audio.ResetMusicPitch();
    m_bossBullets.clear();
    m_bossUltimatePlasmaOrbs.clear();
    m_bossPlasmaOverlayTimer = 0.0f;
    m_bossShieldBricks.clear();
    m_resultsSparkles.clear();
    GameScene::OnDestroy(context);
}

uint32_t StoryScene::GetPostProcessShader() const
{
    const int curState = mp_state_machine
        ? mp_state_machine->GetCurrentState()
        : static_cast<int>(SceneState::Playing);

    // Separate UI shaders from gameplay shaders:
    // - Story UI screens (Game Recap, Pause, Victory, Dialogue): shader disabled for crystal-clear typography
    // - Story gameplay levels (Playing, Countdown, GameOver): preserve the existing level CRT shader!
    if (curState == static_cast<int>(SceneState::LevelTransition) ||
        curState == static_cast<int>(SceneState::Paused) ||
        curState == static_cast<int>(SceneState::Victory) ||
        m_isDialogueActive)
    {
        return 0;
    }

    return GameScene::GetPostProcessShader();
}

PostProcessParams StoryScene::GetPostProcessParams() const
{
    const int curState = mp_state_machine
        ? mp_state_machine->GetCurrentState()
        : static_cast<int>(SceneState::Playing);

    if (curState == static_cast<int>(SceneState::LevelTransition) ||
        curState == static_cast<int>(SceneState::Paused) ||
        curState == static_cast<int>(SceneState::Victory) ||
        m_isDialogueActive)
    {
        return PostProcessParams{};
    }

    return GameScene::GetPostProcessParams();
}

void StoryScene::ReturnToStoryMap()
{
    if (!mp_context || m_returningToMap) return;
    m_returningToMap = true;
    mp_context->Audio.ResetMusicPitch();
    StoryCampaignManager::Get().SetSelectedNodeIndex(m_currentNodeIndex);
    mp_context->Scenes.LoadSceneWithTransition<StoryMapScene>(SceneTransitionType::StaticSnow, 0.55f);
}

bool StoryScene::IsBossEncounter() const noexcept
{
    if (m_currentNodeIndex < 0 || m_currentNodeIndex >= static_cast<int>(m_nodes.size()))
    {
        return false;
    }
    return m_nodes[static_cast<size_t>(m_currentNodeIndex)].IsBossNode;
}

bool StoryScene::IsPlasmaDreadnoughtEncounter() const noexcept
{
    return IsBossEncounter() && m_bossFsm.GetRuntime().UsesSpaceDreadnoughtMode;
}

int StoryScene::GetMaxSimultaneousBalls() const
{
    return 0; // No boss-specific ball limit
}

bool StoryScene::RenderCustomArenaBackground(GameContext& context, const Color& /*bgColor*/,
                                             const Vector2f& camPos, const Vector2f& paddlePos)
{
    if (IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.RenderBackground(context.Render, m_bossFsm.GetRuntime(), camPos, paddlePos);
        return true;
    }

    if (m_currentNodeIndex >= 0 && m_currentNodeIndex < static_cast<int>(m_nodes.size()))
    {
        const auto& node = m_nodes[static_cast<size_t>(m_currentNodeIndex)];
        if (node.ChapterIndex == 0 && !node.IsBossNode)
        {
            m_zone1Env.Render(context.Render, node.SubBiome, node.StageInChapter, camPos, paddlePos);
            return true;
        }
    }
    return false;
}

void StoryScene::RenderCustomLights(GameContext& context, const Vector2f& camPos, const Vector2f& paddlePos) const
{
    if (IsPlasmaDreadnoughtEncounter())
    {
        return;
    }

    if (m_currentNodeIndex >= 0 && m_currentNodeIndex < static_cast<int>(m_nodes.size()))
    {
        const auto& node = m_nodes[static_cast<size_t>(m_currentNodeIndex)];
        if (node.ChapterIndex == 0 && !node.IsBossNode)
        {
            m_zone1Env.RenderLights(context.Render, node.SubBiome, node.StageInChapter, camPos, paddlePos);
            for (const auto& b : m_stageBumpers)
            {
                const float flash = std::clamp(b.FlashTimer / 0.25f, 0.0f, 1.0f);
                context.Render.DrawPointLight(b.Position, 115.0f + flash * 95.0f, b.Accent,
                                              0.65f + flash * 0.95f, BlendMode::Add);
            }
            if (m_act3Encounter.IsActive())
            {
                m_act3Encounter.RenderLights(context.Render);
            }
        }
    }
}

bool StoryScene::IsGameOver() const
{
    return GameScene::IsGameOver();
}

bool StoryScene::IsLevelCleared() const
{
    if (m_currentNodeIndex < 0 || m_currentNodeIndex >= static_cast<int>(m_nodes.size()))
    {
        return false;
    }
    if (IsBossEncounter())
    {
        return m_bossDefeated;
    }
    return m_brickCount <= 0 && m_stageCurrentWave >= m_stageTotalWaves && !IsCountdownActive();
}

bool StoryScene::HasNextLevel() const
{
    return (m_currentNodeIndex + 1 < static_cast<int>(m_nodes.size())) &&
           StoryData::IsNodePlayable(m_currentNodeIndex + 1);
}

bool StoryScene::IsLevelTransitionComplete() const
{
    // Never auto-advance: only proceed when the player explicitly chooses Continue
    return m_resultsState.IsActive() && m_resultsState.IsContinueRequested() && HasNextLevel();
}

void StoryScene::AdvanceToNextLevel()
{
    GrantChapterRewards();
    if (HasNextLevel())
    {
        LoadNode(m_currentNodeIndex + 1);
    }
}

void StoryScene::StartLevelTransition()
{
    ClearActiveUltimates();
    ClearVisualMalus();
    RestoreTemporalAudio(0.08f);
    if (mp_eventSystem)
    {
        mp_eventSystem->StopActiveEvent();
    }
    m_scoreManager.BreakCombo();
    m_triangleProjectiles.clear();

    // Capture pre-save records BEFORE persisting so improvements & first-time unlocks are highlighted accurately
    auto& campaign = StoryCampaignManager::Get();
    const uint32_t previousBest = campaign.GetNodeBestScore(m_currentNodeIndex);
    const int previousStars = campaign.GetNodeStars(m_currentNodeIndex);
    const auto& node = m_nodes[static_cast<size_t>(m_currentNodeIndex)];
    const bool hadUltimateBefore = (node.UnlockedUltimateIndex >= 0) &&
        ProfileManager::Get().IsUltimateUnlocked(static_cast<UltimateAbilityType>(node.UnlockedUltimateIndex));
    const bool hadCosmeticBefore = !node.UnlockedCosmeticId.empty() &&
        ProfileManager::Get().IsCosmeticUnlocked(node.UnlockedCosmeticId);
    const bool hadLoreBefore = !node.UnlockedLoreId.empty() &&
        LoreManager::Get().IsLoreUnlocked(node.UnlockedLoreId);

    float durabilityRatio = 1.0f;
    if (m_registry.IsAlive(m_paddle) && m_registry.HasComponent<PaddleDurabilityComponent>(m_paddle))
    {
        durabilityRatio = m_registry.GetComponent<PaddleDurabilityComponent>(m_paddle).GetDurabilityRatio();
    }

    const StoryStarEvaluation starEval = StoryCampaignManager::EvaluateStars(m_lives, durabilityRatio);
    if (m_lives > 0)
    {
        StoryCampaignManager::Get().SetCurrentRunLives(m_lives);
    }
    const uint32_t runScore = m_scoreManager.GetScore();
    const uint32_t maxCombo = m_scoreManager.GetMaxCombo();
    const bool unlockedNext = GrantChapterRewards();

    const auto& theme = StoryData::GetThemeForChapter(node.ChapterIndex);

    StoryResultsSnapshot snap{};
    snap.NodeIndex = m_currentNodeIndex;
    snap.NodeCode = node.Code;
    snap.NodeName = node.Name;
    snap.SectorName = theme.SectorName;
    snap.PrimaryAccent = theme.PrimaryAccent;
    snap.SecondaryAccent = theme.SecondaryAccent;
    snap.IsBossNode = node.IsBossNode;
    snap.IsCampaignFinal = !HasNextLevel();
    snap.RunScore = runScore;
    snap.PreviousBestScore = previousBest;
    snap.IsNewBestScore = (runScore > previousBest);
    snap.ScoreImprovement = (runScore > previousBest && previousBest > 0) ? (runScore - previousBest) : 0u;
    snap.PreviousStars = previousStars;
    snap.IsNewStarRecord = (starEval.EarnedStars > previousStars);
    snap.RemainingLives = std::max(0, m_lives);
    snap.DurabilityRatio = std::clamp(durabilityRatio, 0.0f, 1.0f);
    snap.MaxCombo = maxCombo;
    snap.ClearTimeSeconds = m_stageElapsedTime;
    snap.CurrencyReward = node.CurrencyReward;
    snap.UnlockedNextNode = unlockedNext;

    if (HasNextLevel())
    {
        const auto& nextNode = m_nodes[static_cast<size_t>(m_currentNodeIndex + 1)];
        snap.NextNodeLabel = nextNode.Code + " " + nextNode.Name;
    }

    // Build staggered reward cards with distinct visual & audio cues
    if (node.CurrencyReward > 0)
    {
        snap.Rewards.push_back(StoryRewardItem{
            "+" + std::to_string(node.CurrencyReward) + " CREDITS",
            Color{255, 220, 96, 255},
            false
        });
    }
    if (node.UnlockedUltimateIndex == 0)
    {
        snap.UnlockedBonusLabel = "PLASMA LVL 1 UNLOCKED (WORKSHOP)";
        snap.Rewards.push_back(StoryRewardItem{
            hadUltimateBefore ? "WORKSHOP: PLASMA LVL 1" : "WORKSHOP UNLOCK: PLASMA LVL 1",
            Color{72, 232, 255, 255},
            true
        });
    }
    if (!node.UnlockedCosmeticId.empty())
    {
        snap.UnlockedBonusLabel = "VOID OBSIDIAN HULL UNLOCKED";
        snap.Rewards.push_back(StoryRewardItem{
            hadCosmeticBefore ? "VOID OBSIDIAN HULL" : "NEW SKIN: VOID OBSIDIAN HULL",
            Color{218, 120, 255, 255},
            true
        });
    }
    if (!node.UnlockedLoreId.empty() && !hadLoreBefore)
    {
        snap.Rewards.push_back(StoryRewardItem{
            "CODEX ENTRY UNLOCKED",
            Color{135, 210, 255, 255},
            false
        });
    }
    if (unlockedNext && !snap.NextNodeLabel.empty())
    {
        snap.Rewards.push_back(StoryRewardItem{
            "UNLOCKED: " + snap.NextNodeLabel,
            Color{76, 236, 162, 255},
            true
        });
    }

    snap.StarEval = starEval;
    snap.StarConditions = StoryData::GetStarConditionsForNode(node);

    m_resultsState.Begin(snap);
    m_resultsSparkles.clear();
    m_resultsContinueHovered = false;
    m_resultsBackHovered = false;

    ResetBallAndPaddle();
    if (mp_paddleSystem)
    {
        mp_paddleSystem->SetInputEnabled(false);
    }

    if (mp_context)
    {
        mp_context->Audio.ResetMusicPitch();
        // Always fade out current stage music cleanly when a level is completed
        if (m_musicEnabled)
        {
            mp_context->Audio.FadeOutMusic(0.75f);
        }
        if (m_audioEnabled && m_levelClearSfxId != 0)
        {
            mp_context->Audio.PlaySfx(m_levelClearSfxId, 58.0f);
        }
    }

    m_levelTransitionTimer = 0.0f;
}

void StoryScene::CompleteLevelTransition()
{
    m_resultsState.Reset();
    m_resultsSparkles.clear();
    m_hudFrame.Reset();
    m_levelTransitionTimer = 0.0f;

    if (HasNextLevel())
    {
        LoadNode(m_currentNodeIndex + 1);
    }
    else
    {
        ReturnToStoryMap();
    }
}

void StoryScene::OnGameOverEnter()
{
    StoryCampaignManager::Get().ResetRunLives();
    ClearActiveUltimates();
    ClearVisualMalus();
    RestoreTemporalAudio(0.05f);
    if (mp_eventSystem)
    {
        mp_eventSystem->StopActiveEvent();
    }
    m_scoreManager.BreakCombo();

    uint32_t finalScore = m_scoreManager.GetScore();
    uint32_t earnedCredits = ProfileManager::ConvertScoreToCredits(finalScore);
    PowerUpManager::Get().AddCoins(static_cast<int>(earnedCredits));
    ProfileManager::Get().AddLifetimeScore(finalScore);
    ProfileManager::Get().AddLifetimeCredits(earnedCredits);

    if (mp_context)
    {
        mp_context->Audio.ResetMusicPitch();
        if (m_musicEnabled)
        {
            mp_context->Audio.FadeToMusic("Resources/audio/music/Game-death.ogg", 0.6f, AudioMixer::kNominalMusicLevel, true);
        }
        if (!m_uiController && m_audioEnabled && m_gameOverSfxId != 0)
        {
            mp_context->Audio.PlaySfx(m_gameOverSfxId, 100.0f);
        }
    }

    if (m_uiController)
    {
        const uint32_t previousBest = StoryCampaignManager::Get().GetNodeBestScore(m_currentNodeIndex);
        m_uiController->SetupGameOver(
            finalScore,
            m_currentNodeIndex + 1,
            previousBest,
            m_runBricksDestroyed,
            static_cast<int>(m_scoreManager.GetMaxCombo()),
            m_runElapsedTime);
    }
}

void StoryScene::OnGameOverExit()
{
    StoryCampaignManager::Get().ResetRunLives();
    if (m_uiController)
    {
        m_uiController->ResetGameOverStaging();
    }
    FullReset();
}

void StoryScene::OnVictoryEnter()
{
    GrantChapterRewards();
    if (mp_context)
    {
        mp_context->Audio.ResetMusicPitch();
    }
    GameScene::OnVictoryEnter();
}

void StoryScene::OnVictoryExit()
{
    m_currentNodeIndex = 0;
    m_currentChapterIndex = 0;
    FullReset();
}

void StoryScene::RestorePostUltimateMusic()
{
    if (!mp_context || !m_musicEnabled || m_activeMusicPath.empty())
    {
        return;
    }
    mp_context->Audio.FadeToMusic(m_activeMusicPath, 0.7f, AudioMixer::kNominalMusicLevel, true);
    mp_context->Audio.FadeMusicPitch(m_activeMusicPitch, 0.35f);
}

void StoryScene::FullReset()
{
    ClearVisualMalus();
    RestoreTemporalAudio(0.1f);
    if (mp_eventSystem)
    {
        mp_eventSystem->ResetLifecycle();
    }

    m_triangleProjectiles.clear();
    for (Entity b : m_bossBullets)
    {
        if (m_registry.IsAlive(b))
        {
            m_registry.DestroyEntityDeferred(b);
        }
    }
    m_bossBullets.clear();

    LoadNode(m_currentNodeIndex);
}

float StoryScene::GetBasePaddleScaleX() const
{
    return 1.0f;
}

void StoryScene::LoadChapter(int chapterIndex)
{
    const int clampedChapter = std::clamp(chapterIndex, 0, static_cast<int>(m_chapters.size()) - 1);
    int targetNode = clampedChapter * 3;
    if (clampedChapter == 2)
    {
        targetNode = 8; // Preserve legacy direct Chapter 3 boss load
    }
    LoadNode(targetNode);
}

void StoryScene::LoadNode(int nodeIndex)
{
    if (m_nodes.empty())
    {
        InitChapters();
    }

    m_currentNodeIndex = std::clamp(nodeIndex, 0, static_cast<int>(m_nodes.size()) - 1);
    const auto& node = m_nodes[static_cast<size_t>(m_currentNodeIndex)];
    m_currentChapterIndex = std::clamp(node.ChapterIndex, 0, static_cast<int>(m_chapters.size()) - 1);
    StoryCampaignManager::Get().SetSelectedNodeIndex(m_currentNodeIndex);

    m_triangleProjectiles.clear();
    m_turretBricks.clear();
    m_patrolDrones.clear();
    m_plasmaCellBricks.clear();
    m_stageBumpers.clear();
    m_act3Encounter.ClearAll();
    m_stageCurrentWave = 1;
    m_stageTotalWaves = 1;
    m_waveTransitionTimer = 0.0f;
    m_resultsState.Reset();
    m_resultsSparkles.clear();
    m_hudFrame.Reset();
    m_returningToMap = false;
    m_stageElapsedTime = 0.0f;
    m_isDialogueActive = false;
    m_chapterRewardsGranted = false;
    m_bossDefeated = false;
    m_stageBannerTimer = 3.2f;

    // Apply bespoke world visual theme & dynamic lighting
    const auto& theme = StoryData::GetThemeForChapter(m_currentChapterIndex);
    const bool isPlasmaBossNode = (node.IsBossNode && node.BossType == BossArchetype::PlasmaCore);
    if (isPlasmaBossNode)
    {
        LevelTheme spaceTheme = theme.VisualTheme;
        spaceTheme.Name = "ORBITAL PLASMA SECTOR";
        spaceTheme.BgBase1 = Color{6, 6, 20, 255};
        spaceTheme.BgBase2 = Color{14, 10, 34, 255};
        spaceTheme.VignetteBaseColor = Color{14, 6, 30, 255};
        spaceTheme.VignetteBaseIntensity = 0.28f;
        spaceTheme.AmbientLight = Color{242, 240, 255, 255};
        ApplyCustomLighting(spaceTheme, Color{135, 195, 255, 255}, 105.0f, 520.0f, 1.35f);
        m_plasmaArena.Initialize(PlasmaArenaConfig{}, 1337u);
        if (mp_context)
        {
            m_plasmaArena.LoadAssets(mp_context->Resources);
        }
    }
    else if (node.ChapterIndex == 0)
    {
        LevelTheme z1Theme = theme.VisualTheme;
        if (node.SubBiome == 0)
        {
            // Act I (1-1..1-3): Atmospheric cyber-night lighting so searchlights & city glow pop while bricks stay bright
            z1Theme.AmbientLight = (node.StageInChapter == 1)
                ? Color{206, 214, 232, 255}
                : ((node.StageInChapter == 2) ? Color{202, 210, 234, 255} : Color{210, 216, 236, 255});
            ApplyCustomLighting(z1Theme, Color{105, 228, 255, 255}, 96.0f, 440.0f, 0.72f);
        }
        else if (node.SubBiome == 1)
        {
            z1Theme.AmbientLight = Color{216, 222, 240, 255};
            ApplyCustomLighting(z1Theme, Color{120, 215, 255, 255}, 100.0f, 460.0f, 0.65f);
        }
        else
        {
            z1Theme.AmbientLight = Color{220, 214, 240, 255};
            ApplyCustomLighting(z1Theme, Color{175, 130, 255, 255}, 102.0f, 480.0f, 0.72f);
        }
    }
    else
    {
        ApplyCustomLighting(theme.VisualTheme, theme.PaddleLightColor,
                            theme.PaddleLightConeDeg, theme.PaddleLightRange, theme.PaddleLightIntensity);
    }
    InitChapterAmbience();

    // Apply dedicated chapter or boss soundtrack
    ApplyStoryNodeAudio(node);

    // Preserve the player's Story Mode hearts across levels until they lose (Game Over)
    const int persistedLives = StoryCampaignManager::Get().GetCurrentRunLives();
    m_lives = (persistedLives > 0) ? persistedLives : std::max(3, PlayerPrefs::GetInt("Lives", 3));
    m_scoreManager.Reset();
    SetUltimateCharge(0.0f);
    if (mp_context)
    {
        mp_context->Events.Publish(LivesChangedEvent(m_lives));
        mp_context->Events.Publish(ScoreChangedEvent(m_scoreManager.GetScore(), m_scoreManager.GetComboMultiplier()));
    }

    ResetPaddleDurability(0.0f);

    if (mp_context)
    {
        const bool manualOverride = mp_context->Rules.GetRule(Rule::Gameplay::ManualOverride);
        if (!manualOverride)
        {
            // During Plasma Boss, environmental events are 100% triggered & controlled by the Boss State Machine!
            mp_context->Rules.SetRule(Rule::Gameplay::ArenaEventsEnabled, !isPlasmaBossNode);
            mp_context->Rules.SetRule(Rule::Gameplay::HazardZonesEnabled, m_currentChapterIndex >= 1);
            mp_context->Rules.SetRule(Rule::Gameplay::InfiniteLives, false);
            mp_context->Rules.SetRule(Rule::Gameplay::InfiniteUltimate, false);
        }
    }

    if (mp_eventSystem)
    {
        if (isPlasmaBossNode)
        {
            mp_eventSystem->SetEnabled(false);
        }
        else if (mp_context)
        {
            mp_eventSystem->SetEnabled(mp_context->Rules.GetRule(Rule::Gameplay::ArenaEventsEnabled));
        }
        mp_eventSystem->SetIntervalRange(16.0f, 26.0f);
        mp_eventSystem->ResetLifecycle();
    }

    SetupNodePlayfield(m_currentNodeIndex);
    ResetBallAndPaddle();
    StartCountdown();
}

float StoryScene::GetStageTrackPlayDuration(const std::string& path)
{
    // Tracks shorter than 20s loop twice before advancing; longer tracks play once then crossfade to next!
    float baseSec = 60.0f;
    if (path.find("Game-1.ogg") != std::string::npos) baseSec = 18.0f;
    else if (path.find("Game-2.ogg") != std::string::npos) baseSec = 18.0f;
    else if (path.find("Game-3.ogg") != std::string::npos) baseSec = 18.0f;
    else if (path.find("z1_ascent_orbital.wav") != std::string::npos) baseSec = 88.0f;
    else if (path.find("z1_deep_space_approach.wav") != std::string::npos) baseSec = 116.0f;
    return (baseSec < 20.0f) ? (baseSec * 2.0f) : baseSec;
}

void StoryScene::ApplyStoryNodeAudio(const StoryNode& node)
{
    m_stagePlaylist.clear();
    m_stagePlaylistIndex = 0;
    m_stageTrackElapsed = 0.0f;
    m_activeMusicPitch = 1.0f;

    if (!mp_context || !m_musicEnabled)
    {
        return;
    }

    // Build per-stage playlist (each stage starts fresh from track 0; Boss keeps only plasma_ultimate.wav!)
    if (node.ChapterIndex == 0 && !node.IsBossNode)
    {
        switch (node.NodeIndex)
        {
        case 0: m_stagePlaylist = {"Resources/audio/music/Game-1.ogg", "Resources/audio/music/z1_ascent_orbital.wav"}; break;
        case 1: m_stagePlaylist = {"Resources/audio/music/Game-1.ogg", "Resources/audio/music/Game-2.ogg", "Resources/audio/music/z1_ascent_orbital.wav"}; break;
        case 2: m_stagePlaylist = {"Resources/audio/music/Game-2.ogg", "Resources/audio/music/z1_ascent_orbital.wav", "Resources/audio/music/Game-1.ogg"}; break;
        case 3: m_stagePlaylist = {"Resources/audio/music/z1_ascent_orbital.wav", "Resources/audio/music/Game-1.ogg"}; break;
        case 4: m_stagePlaylist = {"Resources/audio/music/z1_ascent_orbital.wav", "Resources/audio/music/Game-2.ogg", "Resources/audio/music/z1_deep_space_approach.wav"}; break;
        case 5: m_stagePlaylist = {"Resources/audio/music/z1_ascent_orbital.wav", "Resources/audio/music/z1_deep_space_approach.wav"}; break;
        case 6: m_stagePlaylist = {"Resources/audio/music/z1_deep_space_approach.wav", "Resources/audio/music/z1_ascent_orbital.wav"}; break;
        case 7: m_stagePlaylist = {"Resources/audio/music/z1_deep_space_approach.wav", "Resources/audio/music/Game-3.ogg", "Resources/audio/music/z1_ascent_orbital.wav"}; break;
        default: m_stagePlaylist = {"Resources/audio/music/z1_deep_space_approach.wav", "Resources/audio/music/z1_ascent_orbital.wav", "Resources/audio/music/Game-3.ogg"}; break;
        }
    }
    else if (!node.MusicPath.empty())
    {
        m_stagePlaylist.push_back(node.MusicPath);
    }

    if (m_stagePlaylist.empty()) return;

    m_activeMusicPath = m_stagePlaylist[0];
    m_stageTrackDuration = GetStageTrackPlayDuration(m_activeMusicPath);
    mp_context->Audio.ResetMusicPitch();
    mp_context->Audio.FadeToMusic(m_activeMusicPath, 0.65f, AudioMixer::kNominalMusicLevel, true);
}

void StoryScene::InitChapterAmbience()
{
    m_ambientSparks.clear();
    m_ambientSparks.reserve(28);
    for (int i = 0; i < 28; ++i)
    {
        AmbientSpark sp;
        sp.Pos = Vector2f{
            -560.0f + static_cast<float>(std::rand() % 1120),
            -380.0f + static_cast<float>(std::rand() % 760)
        };
        if (m_currentChapterIndex == 1)
        {
            sp.Vel = Vector2f{-14.0f + static_cast<float>(std::rand() % 29), -38.0f - static_cast<float>(std::rand() % 45)};
            sp.Size = 2.0f + static_cast<float>(i % 3);
        }
        else if (m_currentChapterIndex == 2)
        {
            sp.Vel = Vector2f{-10.0f + static_cast<float>(std::rand() % 21), -12.0f - static_cast<float>(std::rand() % 16)};
            sp.Size = 2.2f + static_cast<float>(i % 2) * 1.4f;
        }
        else
        {
            sp.Vel = Vector2f{0.0f, -24.0f - static_cast<float>(std::rand() % 26)};
            sp.Size = 2.0f;
        }
        sp.Phase = static_cast<float>(i) * 0.45f;
        m_ambientSparks.push_back(sp);
    }
}

void StoryScene::UpdateChapterAmbience(float dt)
{
    m_storyAnimTime += dt;
    if (m_stageBannerTimer > 0.0f)
    {
        m_stageBannerTimer = std::max(0.0f, m_stageBannerTimer - dt);
    }

    for (auto& sp : m_ambientSparks)
    {
        sp.Pos += sp.Vel * dt;
        if (m_currentChapterIndex == 1)
        {
            sp.Pos.X += std::sin(m_storyAnimTime * 2.5f + sp.Phase) * 18.0f * dt;
        }
        if (sp.Pos.Y < -410.0f)
        {
            sp.Pos.Y = 410.0f;
            sp.Pos.X = -560.0f + static_cast<float>(std::rand() % 1120);
        }
        if (sp.Pos.X < -600.0f) sp.Pos.X = 600.0f;
        if (sp.Pos.X > 600.0f) sp.Pos.X = -600.0f;
    }
}

void StoryScene::RenderChapterAmbience(GameContext& context) const
{
    // Zone 1 (Chapter 0) ambience, lighting, and particles are fully driven by Zone1EnvironmentRenderer inside the TV playfield.
    if (m_currentChapterIndex == 0)
    {
        return;
    }

    const auto& theme = StoryData::GetThemeForChapter(m_currentChapterIndex);
    const float pulse = 0.5f + 0.5f * std::sin(m_storyAnimTime * 2.6f);

    if (m_currentChapterIndex == 1)
    {
        const Color magmaGlow{255, 95, 25, static_cast<uint8_t>(22 + pulse * 18)};
        context.Render.DrawRectangle(1580.0f, 90.0f, Transform2D{Vector2f{0.0f, 395.0f}}, magmaGlow);
    }
    else if (m_currentChapterIndex == 2)
    {
        const float ringR = 115.0f + pulse * 14.0f;
        context.Render.DrawCircleOutline(ringR, Transform2D{Vector2f{0.0f, -210.0f}},
                                         Color{theme.PrimaryAccent.r, theme.PrimaryAccent.g, theme.PrimaryAccent.b, 42}, 1.8f);
    }

    for (const auto& sp : m_ambientSparks)
    {
        const float shimmer = 0.45f + 0.55f * std::sin(m_storyAnimTime * 3.8f + sp.Phase);
        const uint8_t alpha = static_cast<uint8_t>(45 + shimmer * 95);
        if (m_currentChapterIndex == 1)
        {
            context.Render.DrawCircle(sp.Size, Transform2D{sp.Pos}, Color{255, 165, 65, alpha});
        }
        else
        {
            context.Render.DrawCircle(sp.Size, Transform2D{sp.Pos}, Color{215, 110, 255, alpha});
        }
    }
}

void StoryScene::SetupNodePlayfield(int nodeIndex)
{
    if (m_bossEntity != NULL_ENTITY && m_registry.IsAlive(m_bossEntity))
    {
        m_registry.DestroyEntity(m_bossEntity);
        m_bossEntity = NULL_ENTITY;
    }
    for (Entity b : m_bossBullets)
    {
        if (m_registry.IsAlive(b)) m_registry.DestroyEntity(b);
    }
    m_bossBullets.clear();
    m_bossUltimatePlasmaOrbs.clear();
    m_bossPlasmaOverlayTimer = 0.0f;
    m_bossShieldBricks.clear();
    m_triangleProjectiles.clear();
    m_turretBricks.clear();
    m_patrolDrones.clear();
    m_plasmaCellBricks.clear();
    m_stageBumpers.clear();
    m_act3Encounter.ClearAll();
    m_stageCurrentWave = 1;
    m_stageTotalWaves = 1;
    m_waveTransitionTimer = 0.0f;

    std::vector<Entity> toRemove;
    m_registry.View<BrickComponent>([&](Entity e, BrickComponent&) {
        toRemove.push_back(e);
    });
    m_registry.View<HazardZoneComponent>([&](Entity e, HazardZoneComponent&) {
        toRemove.push_back(e);
    });
    for (Entity e : toRemove)
    {
        if (m_registry.IsAlive(e))
        {
            m_registry.DestroyEntity(e);
        }
    }
    m_brickCount = 0;

    const auto& node = m_nodes[static_cast<size_t>(nodeIndex)];
    const auto& theme = StoryData::GetThemeForChapter(node.ChapterIndex);

    // Progressive launch speed curve so early stages (1-1 to 1-4) are approachable and ramp smoothly
    if (mp_paddleSystem)
    {
        float stageLaunchSpeed = 620.0f;
        if (!node.IsBossNode)
        {
            static constexpr float kStageSpeeds[] = {
                520.0f, 540.0f, 560.0f, 580.0f, 595.0f, 610.0f, 620.0f, 630.0f, 640.0f
            };
            const int idx = std::clamp(node.StageInChapter - 1, 0, 8);
            stageLaunchSpeed = kStageSpeeds[idx];
        }
        mp_paddleSystem->SetLaunchSpeed(stageLaunchSpeed);
    }

    if (node.IsBossNode)
    {
        SpawnBoss(Vector2f{0.0f, -230.0f}, node.BossType, node.BossMaxHealth);
        // Plasma Boss uses pure state-driven vulnerability & division (no blocking shield bricks in Phase 1)
        if (node.BossType != BossArchetype::PlasmaCore)
        {
            const int shieldCount = (node.BossType == BossArchetype::PyroCore) ? 4 : 6;
            const uint8_t shieldArmor = (node.BossType == BossArchetype::OmegaArchitect) ? 2 : 1;
            SpawnBossShieldBricks(shieldCount, -135.0f, shieldArmor);
        }
        AchievementManager::Get().NotifyBossEncounterStarted();
    }
    else
    {
        if (node.ChapterIndex == 0)
        {
            m_zone1Env.Reset();
        }
        BuildStageLayout(node, theme);
    }
}


void StoryScene::StartChapterDialogue(bool isIntro)
{
    m_isDialogueActive = true;
    m_isIntroDialogue = isIntro;
    m_dialogueCardIndex = 0;
    m_dialogueCharTimer = 0.0f;
    m_dialogueVisibleChars = 0;

    if (mp_paddleSystem)
    {
        mp_paddleSystem->SetInputEnabled(false);
    }

    if (isIntro)
    {
        m_countdownActive = false;
        m_countdownTimer = 0.0f;
        m_countdownGoTimer = 0.0f;
    }
}

void StoryScene::AdvanceDialogue()
{
    if (!m_isDialogueActive) return;

    const auto& chapter = m_chapters[static_cast<size_t>(m_currentChapterIndex)];
    const auto& cards = m_isIntroDialogue ? chapter.IntroDialogue : chapter.OutroDialogue;

    if (m_dialogueCardIndex < cards.size())
    {
        const int fullLen = static_cast<int>(cards[m_dialogueCardIndex].Text.length());
        if (m_dialogueVisibleChars < fullLen)
        {
            m_dialogueVisibleChars = fullLen;
            return;
        }
    }

    m_dialogueCardIndex++;
    m_dialogueCharTimer = 0.0f;
    m_dialogueVisibleChars = 0;

    if (m_dialogueCardIndex >= cards.size())
    {
        m_isDialogueActive = false;

        if (m_isIntroDialogue)
        {
            StartCountdown();
        }
        else
        {
            if (mp_paddleSystem)
            {
                mp_paddleSystem->SetInputEnabled(true);
            }
            if (HasNextLevel())
            {
                AdvanceToNextLevel();
            }
            else
            {
                ReturnToStoryMap();
            }
        }
    }
}

void StoryScene::SkipDialogue()
{
    m_isDialogueActive = false;

    if (m_isIntroDialogue)
    {
        StartCountdown();
    }
    else
    {
        if (mp_paddleSystem)
        {
            mp_paddleSystem->SetInputEnabled(true);
        }
        if (HasNextLevel())
        {
            AdvanceToNextLevel();
        }
        else
        {
            ReturnToStoryMap();
        }
    }
}

bool StoryScene::GrantChapterRewards()
{
    if (m_chapterRewardsGranted)
    {
        return false;
    }
    m_chapterRewardsGranted = true;

    if (m_currentNodeIndex < 0 || m_currentNodeIndex >= static_cast<int>(m_nodes.size()))
    {
        return false;
    }

    const auto& node = m_nodes[static_cast<size_t>(m_currentNodeIndex)];

    float durabilityRatio = 1.0f;
    if (m_registry.IsAlive(m_paddle) && m_registry.HasComponent<PaddleDurabilityComponent>(m_paddle))
    {
        durabilityRatio = m_registry.GetComponent<PaddleDurabilityComponent>(m_paddle).GetDurabilityRatio();
    }
    const int earnedStars = StoryCampaignManager::CalculateStars(m_lives, durabilityRatio);
    const uint32_t runScore = m_scoreManager.GetScore();

    // Persist node clear, stars, best score, last-cleared & next node unlock
    const bool unlockedNext = StoryCampaignManager::Get().CompleteNode(m_currentNodeIndex, runScore, earnedStars);

    ProfileManager::Get().AddLifetimeScore(runScore);

    // Permanent Workshop Ultimate unlock (e.g. Plasma Boss 1-B unlocks Plasma Level 1!)
    if (node.UnlockedUltimateIndex >= 0 &&
        node.UnlockedUltimateIndex < static_cast<int>(UltimateAbilityType::Count))
    {
        ProfileManager::Get().UnlockUltimate(static_cast<UltimateAbilityType>(node.UnlockedUltimateIndex));
    }

    if (!node.UnlockedLoreId.empty())
    {
        LoreManager::Get().UnlockLore(node.UnlockedLoreId);
    }

    if (node.CurrencyReward > 0)
    {
        ProfileManager::Get().AddLifetimeCredits(static_cast<uint32_t>(node.CurrencyReward));
        PowerUpManager::Get().AddCoins(node.CurrencyReward);
    }

    if (!node.UnlockedCosmeticId.empty())
    {
        ProfileManager::Get().GrantCosmetic(node.UnlockedCosmeticId);
        LoreManager::Get().UnlockLore("lore_boss_clear");
    }

    AchievementManager::Get().NotifyStageCleared(m_currentNodeIndex + 1, m_lives);
    return unlockedNext;
}

void StoryScene::CompleteChapter()
{
    GrantChapterRewards();

    if (HasNextLevel())
    {
        AdvanceToNextLevel();
    }
    else
    {
        ReturnToStoryMap();
    }
}


void StoryScene::OnUpdate(float dt, GameContext& context)
{
    UpdateChapterAmbience(dt);
    if (IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.UpdateVisuals(dt, m_bossFsm.GetRuntime());
    }
    else if (m_currentNodeIndex >= 0 && m_currentNodeIndex < static_cast<int>(m_nodes.size()))
    {
        const auto& activeNode = m_nodes[static_cast<size_t>(m_currentNodeIndex)];
        if (activeNode.ChapterIndex == 0 && !activeNode.IsBossNode)
        {
            m_zone1Env.Update(dt, activeNode.SubBiome, activeNode.StageInChapter);
        }
    }

    // Base Gameplay & StateMachine Update
    GameScene::OnUpdate(dt, context);

    const int curState = mp_state_machine
        ? mp_state_machine->GetCurrentState()
        : static_cast<int>(SceneState::Playing);

    if (curState == static_cast<int>(SceneState::LevelTransition))
    {
        UpdateResultsScreen(dt, context);
        return;
    }

    if (curState != static_cast<int>(SceneState::Playing) || m_isDialogueActive)
    {
        return;
    }

    m_stageElapsedTime += dt;

    if (IsPaddleExploding() || IsBallDying())
    {
        return;
    }

    CheckHazardPaddleCollisions(context);
    if (IsPaddleExploding())
    {
        return;
    }

    UpdateTurretBricks(dt, context);
    UpdateTriangleProjectiles(dt, context);
    UpdateZone1Mechanics(dt, context);

    if (IsBossEncounter())
    {
        // Debug Mode shortcut: press 'H' to set Boss HP to 1 (triggers Plasma Boss 1-HP Final Stand!)
        if (context.Rules.GetRule(Rule::Debug::ShowCollider) &&
            context.Input.IsKeyPress(KeyCode::H) && !m_bossFsm.GetRuntime().DefeatCinematicComplete)
        {
            auto& rt = m_bossFsm.GetRuntime();
            rt.CurrentHealth = 1.0f;
            if (IsPlasmaDreadnoughtEncounter() && m_bossFsm.GetCurrentStateId() != BossBehaviorState::Defeated)
            {
                m_bossCombatScratch.ResetFrameCommands();
                m_bossFsm.TransitionTo(BossBehaviorState::Defeated, m_bossCombatScratch);
                ProcessBossCombatOutput(m_bossCombatScratch, context);
            }
            SyncBossEntityFromRuntime();
        }

        UpdateBoss(dt, context);
        UpdateBossLasers(dt, context);
        UpdateBossProjectiles(dt, context);
        UpdateBossUltimatePlasmaOrbs(dt, context);
        CheckBossCollisions(context);
    }
}


void StoryScene::OnRender(GameContext& context)
{
    GameScene::OnRender(context);
}

void StoryScene::RenderSceneWorldOverlay(GameContext& context)
{
    if (!IsPlasmaDreadnoughtEncounter())
    {
        RenderChapterAmbience(context);
    }
    RenderTurretBricks(context);
    RenderZone1Obstacles(context);
    RenderTriangleProjectiles(context);

    if (IsBossEncounter())
    {
        if (IsPlasmaDreadnoughtEncounter())
        {
            RenderPlasmaAttackEffects(context);
            RenderPlasmaSpaceship(context);
            m_plasmaArena.RenderForeground(context.Render, m_bossFsm.GetRuntime());
            RenderBossBullets(context);
            RenderBossUltimatePlasmaOrbs(context);
        }
        else
        {
            RenderBossLasers(context);
            RenderBossHull(context);
            RenderBossWeakPoint(context);
            RenderBossSubEntities(context);
            RenderBossBullets(context);
        }
    }
}

void StoryScene::RenderSceneSpecificHUD(GameContext& context)
{
    const int curState = mp_state_machine
        ? mp_state_machine->GetCurrentState()
        : static_cast<int>(SceneState::Playing);

    if (curState == static_cast<int>(SceneState::LevelTransition))
    {
        RenderResultsScreen(context);
        return;
    }

    if (m_isDialogueActive)
    {
        RenderDialogueModal(context);
    }
}

void StoryScene::PopulateHudFrameState(GameplayHudState& out) const
{
    GameScene::PopulateHudFrameState(out);

    const auto& theme = StoryData::GetThemeForChapter(m_currentChapterIndex);
    out.AccentColor = theme.PrimaryAccent;

    if (m_currentNodeIndex >= 0 && m_currentNodeIndex < static_cast<int>(m_nodes.size()))
    {
        const auto& node = m_nodes[static_cast<size_t>(m_currentNodeIndex)];
        out.StageCode = node.Code; // Strictly concise "1-1" .. "1-9", "1-B"

        const uint32_t savedBest = StoryCampaignManager::Get().GetNodeBestScore(m_currentNodeIndex);
        out.BestScore = savedBest;
    }

    if (IsBossEncounter() && m_bossEntity != NULL_ENTITY && m_registry.IsAlive(m_bossEntity))
    {
        const auto& rt = m_bossFsm.GetRuntime();
        out.IsBossBar = true;
        out.BossHealthRatio = rt.GetHealthRatio();
        out.BossRemainingPhases = (rt.Phase == BossPhase::Phase1) ? 3
                                  : ((rt.Phase == BossPhase::Phase2) ? 2
                                     : ((rt.Phase == BossPhase::Phase3) ? 1 : 0));
        out.BossVulnerable = m_bossFsm.IsVulnerableWindow();
        out.BossInvincible = m_bossFsm.IsInvincible();
        out.BossDamageFlash = (rt.DamageFlashTimer > 0.0f);
        out.BossPrimaryColor = rt.PrimaryColor;
        out.BossAccentColor = rt.AccentColor;
        out.BossGravityShiftActive = (IsPlasmaDreadnoughtEncounter() && rt.IsGravityShiftActive());
        out.BossGravityDir = rt.ActiveGravityForce;

        // Surface up to 3 simultaneous boss-controlled environmental hazards right in the 3 Event Visualizer bays!
        if (IsPlasmaDreadnoughtEncounter())
        {
            size_t slotIdx = 0;
            if (rt.MeteorAlertActive && rt.MeteorAlertTimer > 0.0f && slotIdx < GameplayHudState::kMaxEventSlots)
            {
                auto& s = out.Events[slotIdx++];
                s.Active = true;
                s.Warning = true;
                s.Name = "METEOR SHOWER";
                s.TimeRemaining = rt.MeteorAlertTimer;
                s.Duration = 3.5f;
                s.Tint = Color{255, 85, 165, 255};
            }
            if (rt.IsGravityShiftActive() && slotIdx < GameplayHudState::kMaxEventSlots)
            {
                auto& s = out.Events[slotIdx++];
                s.Active = true;
                s.Warning = false;
                s.Name = "GRAVITY SHIFT";
                s.TimeRemaining = rt.GravityShiftTimer;
                s.Duration = std::max(0.5f, rt.GravityShiftDuration);
                s.Tint = Color{195, 110, 255, 255};
            }
            if (rt.GravityFieldActive && slotIdx < GameplayHudState::kMaxEventSlots)
            {
                auto& s = out.Events[slotIdx++];
                s.Active = true;
                s.Warning = false;
                s.Name = "GRAVITY FIELD";
                s.TimeRemaining = std::max(0.1f, (1.0f - std::clamp(rt.GravityFieldCharge, 0.0f, 1.0f)) * 2.4f);
                s.Duration = 2.4f;
                s.Tint = Color{90, 225, 255, 255};
            }
        }
    }
    else
    {
        out.IsBossBar = false;
        out.CurrentWave = std::max(1, m_stageCurrentWave);
        out.TotalWaves = std::max(1, m_stageTotalWaves);

        const float waveClearedFrac = (m_initialBrickCount > 0)
            ? std::clamp(static_cast<float>(std::max(0, m_initialBrickCount - m_brickCount)) /
                         static_cast<float>(m_initialBrickCount), 0.0f, 1.0f)
            : 1.0f;
        const float completedWaves = static_cast<float>(std::max(0, out.CurrentWave - 1));
        out.LevelProgress = std::clamp((completedWaves + waveClearedFrac) / static_cast<float>(out.TotalWaves), 0.0f, 1.0f);
    }

    if (m_isDialogueActive)
    {
        out.AllowButtons = false;
    }
}

void StoryScene::RenderStageHeaderHUD(GameContext& /*context*/)
{
    // Pure-visual gameplay HUD: no intrusive stage title text banners over the playfield
}

