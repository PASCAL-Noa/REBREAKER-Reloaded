#include "Scenes/StoryScene.h"
#include "Scenes/StoryMapScene.h"
#include "Story/StoryCampaignManager.h"
#include "Story/Boss/BossArchetypes.h"
#include "Core/LoreManager.h"
#include "Core/ProfileManager.h"
#include "Core/AchievementManager.h"
#include "Core/PlayerPrefs.h"
#include "Core/GameRules.h"
#include "Core/SceneManager.h"
#include "PowerUps/PowerUpConfig.h"
#include "ECS/Systems/PaddleSystem.h"
#include "ECS/Systems/BallSystem.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/BallComponent.h"
#include "ECS/Components/BoxCollider.h"
#include "ECS/Components/CircleCollider.h"
#include "ECS/Components/RigidBody.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/LightSourceComponent.h"
#include "ECS/Components/BrickComponent.h"
#include "ECS/Components/HazardZoneComponent.h"
#include "ECS/Components/EnvironmentalProjectileComponent.h"
#include "ECS/Systems/DynamicEventSystem.h"
#include "Factories/BrickFactory.h"
#include "Math/Physics.h"
#include "AudioMixer.h"
#include "TweenEffects/TweenEffects.h"
#include "Data/Vertex.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>

namespace
{
constexpr float kPi = 3.14159265359f;

Color WithAlpha(const Color& c, uint8_t a) noexcept
{
    return Color{c.r, c.g, c.b, a};
}

Color ScaleColor(const Color& c, float factor, uint8_t alpha) noexcept
{
    auto clampU8 = [](float v) -> uint8_t {
        return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f));
    };
    return Color{
        clampU8(static_cast<float>(c.r) * factor),
        clampU8(static_cast<float>(c.g) * factor),
        clampU8(static_cast<float>(c.b) * factor),
        alpha
    };
}

void ReflectVelocityAlongNormal(Vector2f& vel, const Vector2f& normal) noexcept
{
    const float dot = vel.X * normal.X + vel.Y * normal.Y;
    if (dot < 0.0f)
    {
        vel.X -= 2.0f * dot * normal.X;
        vel.Y -= 2.0f * dot * normal.Y;
    }
    const float speed = vel.Length();
    if (speed < 340.0f)
    {
        const float safeSpeed = std::max(speed, 1.0f);
        vel = (vel / safeSpeed) * 380.0f;
    }
}
}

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
    m_z1BgHorizonTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_bg_horizon.png");
    m_z1BgOrbitalRingTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_bg_orbital_ring.png");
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
    if (startNode < 0 || startNode >= static_cast<int>(m_nodes.size()))
    {
        startNode = campaign.GetSelectedNodeIndex();
    }
    startNode = std::clamp(startNode, 0, std::max(0, static_cast<int>(m_nodes.size()) - 1));

    LoadNode(startNode);
}

void StoryScene::OnDestroy(GameContext& context)
{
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

    // Zone 1 Progressive Atmospheric Backdrops (Act I Neon City -> Act II Orbital Ascent -> Act III Deep Space)
    if (m_currentNodeIndex >= 0 && m_currentNodeIndex < static_cast<int>(m_nodes.size()))
    {
        const auto& node = m_nodes[static_cast<size_t>(m_currentNodeIndex)];
        if (node.ChapterIndex == 0 && !node.IsBossNode)
        {
            const int biome = node.SubBiome;
            const Color topCol = (biome == 0) ? Color{8, 16, 36, 255}
                                 : ((biome == 1) ? Color{10, 12, 34, 255} : Color{8, 6, 22, 255});
            const Color botCol = (biome == 0) ? Color{16, 30, 58, 255}
                                 : ((biome == 1) ? Color{22, 16, 54, 255} : Color{22, 10, 44, 255});
            std::vector<Vertex> bg;
            bg.reserve(6);
            bg.push_back(Vertex{-1300.0f, -800.0f, topCol, 0.0f, 0.0f});
            bg.push_back(Vertex{ 1300.0f, -800.0f, topCol, 0.0f, 0.0f});
            bg.push_back(Vertex{ 1300.0f,  800.0f, botCol, 0.0f, 0.0f});
            bg.push_back(Vertex{-1300.0f, -800.0f, topCol, 0.0f, 0.0f});
            bg.push_back(Vertex{ 1300.0f,  800.0f, botCol, 0.0f, 0.0f});
            bg.push_back(Vertex{-1300.0f,  800.0f, botCol, 0.0f, 0.0f});
            context.Render.DrawVertices(bg, PrimitiveType::Triangles);

            // Scrolling starfield (gets denser & faster as player ascends toward deep space!)
            const int starCount = (biome == 0) ? 28 : ((biome == 1) ? 54 : 84);
            const float starSpeed = (biome == 0) ? 14.0f : ((biome == 1) ? 38.0f : 82.0f);
            for (int i = 0; i < starCount; ++i)
            {
                const float sx = std::fmod(static_cast<float>(i * 197 + 83), 1640.0f) - 820.0f - paddlePos.X * 0.03f;
                const float syBase = std::fmod(static_cast<float>(i * 131 + 41) + m_storyAnimTime * (starSpeed * (0.5f + (i % 3) * 0.35f)), 960.0f) - 480.0f;
                const float twinkle = 0.5f + 0.5f * std::sin(m_storyAnimTime * 3.0f + static_cast<float>(i));
                const Color stCol = (biome == 2 && i % 3 == 0) ? Color{215, 130, 255, static_cast<uint8_t>(110 + twinkle * 120)}
                                    : Color{165, 225, 255, static_cast<uint8_t>(95 + twinkle * 130)};
                context.Render.DrawCircle(1.4f + static_cast<float>(i % 3) * 0.7f, Transform2D{Vector2f{sx, syBase}}, stCol);
            }

            if (biome == 0)
            {
                // Act I (1-1..1-3): Retro Neon Cyber-City with continuous auto-scrolling synthwave grid + dual scrolling skyline!
                const float gridScroll = std::fmod(m_storyAnimTime * 52.0f, 64.0f);
                const Color gridCol{48, 175, 245, 36};
                for (float gy = -420.0f + gridScroll; gy <= 460.0f; gy += 64.0f)
                {
                    context.Render.DrawLine(Vector2f{-860.0f, gy}, Vector2f{860.0f, gy}, gridCol, 1.5f);
                }
                const float hScroll = std::fmod(m_storyAnimTime * 34.0f, 160.0f);
                for (float gx = -960.0f + hScroll; gx <= 960.0f; gx += 160.0f)
                {
                    context.Render.DrawLine(Vector2f{gx, -460.0f}, Vector2f{gx, 460.0f}, Color{48, 175, 245, 22}, 1.2f);
                }

                // Auto-scrolling neon skyline (wraps seamlessly across screen + subtle player parallax!)
                if (m_z1BgHorizonTexId != 0)
                {
                    const float tileW = 1280.0f * 1.25f;
                    const float autoX = -std::fmod(m_storyAnimTime * 38.0f, tileW) - paddlePos.X * 0.04f;
                    SpriteComponent sp{m_z1BgHorizonTexId, Color{255, 255, 255, 205}};
                    context.Render.DrawSprite(sp, Transform2D{Vector2f{autoX, 325.0f}, 0.0f, Vector2f{1.25f, 1.20f}}, BlendMode::Alpha);
                    context.Render.DrawSprite(sp, Transform2D{Vector2f{autoX + tileW, 325.0f}, 0.0f, Vector2f{1.25f, 1.20f}}, BlendMode::Alpha);
                }
                context.Render.DrawPointLight(Vector2f{0.0f, 340.0f}, 760.0f, Color{55, 210, 255, 255}, 0.35f, BlendMode::Add);
            }
            else if (biome == 1)
            {
                // Act II (1-4..1-6): Orbital Ascent — auto-scrolling stratosphere streaks + rising light beams + orbital ring!
                for (int i = 0; i < 14; ++i)
                {
                    const float bx = std::fmod(static_cast<float>(i * 239 + 110), 1600.0f) - 800.0f - paddlePos.X * 0.04f;
                    const float by = std::fmod(static_cast<float>(i * 157) + m_storyAnimTime * (115.0f + (i % 3) * 45.0f), 980.0f) - 490.0f;
                    const Color beamCol = (i % 2 == 0) ? Color{85, 225, 255, 42} : Color{185, 115, 255, 38};
                    context.Render.DrawLine(Vector2f{bx, by - 55.0f}, Vector2f{bx, by + 55.0f}, beamCol, 2.5f);
                }
                if (m_z1BgOrbitalRingTexId != 0)
                {
                    const float ringDriftY = 235.0f + std::sin(m_storyAnimTime * 0.45f) * 24.0f;
                    const float ringDriftX = std::sin(m_storyAnimTime * 0.25f) * 45.0f - paddlePos.X * 0.05f;
                    SpriteComponent sp{m_z1BgOrbitalRingTexId, Color{255, 255, 255, 215}};
                    context.Render.DrawSprite(sp, Transform2D{Vector2f{ringDriftX, ringDriftY}, 0.0f, Vector2f{1.35f, 1.25f}}, BlendMode::Alpha);
                }
                context.Render.DrawPointLight(Vector2f{0.0f, -240.0f}, 640.0f, Color{135, 110, 255, 255}, 0.42f, BlendMode::Add);
            }
            else if (biome == 2)
            {
                // Act III Deep Space: glowing plasma horizon wash + drifting orbital bricks
                context.Render.DrawPointLight(Vector2f{0.0f, -280.0f}, 620.0f, Color{185, 65, 255, 255}, 0.45f, BlendMode::Add);
                for (int i = 0; i < 6; ++i)
                {
                    const float bx = std::fmod(static_cast<float>(i * 283 + 120), 1440.0f) - 720.0f - paddlePos.X * 0.05f;
                    const float by = std::fmod(static_cast<float>(i * 190) + m_storyAnimTime * (26.0f + (i % 3) * 10.0f), 980.0f) - 490.0f;
                    const float rot = m_storyAnimTime * ((i % 2 == 0) ? 18.0f : -15.0f) + static_cast<float>(i * 40);
                    context.Render.DrawRectangle(54.0f, 20.0f, Transform2D{Vector2f{bx, by}, rot}, Color{30, 22, 62, 130});
                    context.Render.DrawRectangleOutline(54.0f, 20.0f, Transform2D{Vector2f{bx, by}, rot}, Color{190, 95, 255, 145}, 1.5f);
                }
            }
            return true;
        }
    }
    return false;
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
    return m_currentNodeIndex + 1 < static_cast<int>(m_nodes.size());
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
        m_uiController->SetupGameOver(finalScore, m_currentNodeIndex + 1);
    }
}

void StoryScene::OnGameOverExit()
{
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
    m_stageCurrentWave = 1;
    m_stageTotalWaves = 1;
    m_waveTransitionTimer = 0.0f;
    m_resultsState.Reset();
    m_resultsSparkles.clear();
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
    else
    {
        ApplyCustomLighting(theme.VisualTheme, theme.PaddleLightColor,
                            theme.PaddleLightConeDeg, theme.PaddleLightRange, theme.PaddleLightIntensity);
    }
    InitChapterAmbience();

    // Apply dedicated chapter or boss soundtrack
    ApplyStoryNodeAudio(node);

    // Every Story stage begins fresh so per-stage Best Score and 3-Star conditions are fair
    m_lives = std::max(3, PlayerPrefs::GetInt("Lives", 3));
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

static float GetStageTrackPlayDuration(const std::string& path)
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
    const auto& theme = StoryData::GetThemeForChapter(m_currentChapterIndex);
    const float pulse = 0.5f + 0.5f * std::sin(m_storyAnimTime * 2.6f);

    const Color railCol{theme.PrimaryAccent.r, theme.PrimaryAccent.g, theme.PrimaryAccent.b, static_cast<uint8_t>(45 + pulse * 45)};
    context.Render.DrawLine(Vector2f{-610.0f, -380.0f}, Vector2f{-610.0f, 380.0f}, railCol, 2.5f);
    context.Render.DrawLine(Vector2f{610.0f, -380.0f}, Vector2f{610.0f, 380.0f}, railCol, 2.5f);

    if (m_currentChapterIndex == 0)
    {
        for (int i = -4; i <= 4; ++i)
        {
            const float y = static_cast<float>(i) * 78.0f;
            const Color tickCol{theme.PrimaryAccent.r, theme.PrimaryAccent.g, theme.PrimaryAccent.b, 85};
            context.Render.DrawLine(Vector2f{-610.0f, y}, Vector2f{-594.0f, y}, tickCol, 2.0f);
            context.Render.DrawLine(Vector2f{594.0f, y}, Vector2f{610.0f, y}, tickCol, 2.0f);
        }
    }
    else if (m_currentChapterIndex == 1)
    {
        const Color magmaGlow{255, 95, 25, static_cast<uint8_t>(22 + pulse * 18)};
        context.Render.DrawRectangle(1220.0f, 90.0f, Transform2D{Vector2f{0.0f, 370.0f}}, magmaGlow);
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
        const Color col{
            theme.PrimaryAccent.r,
            theme.PrimaryAccent.g,
            theme.PrimaryAccent.b,
            static_cast<uint8_t>(45 + shimmer * 95)
        };
        if (m_currentChapterIndex == 1)
        {
            context.Render.DrawCircle(sp.Size, Transform2D{sp.Pos}, Color{255, 165, 65, col.a});
        }
        else if (m_currentChapterIndex == 2)
        {
            context.Render.DrawCircle(sp.Size, Transform2D{sp.Pos}, Color{215, 110, 255, col.a});
        }
        else
        {
            context.Render.DrawRectangle(sp.Size, sp.Size * 3.5f, Transform2D{sp.Pos}, col);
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
        BuildStageLayout(node, theme);
    }
}

void StoryScene::BuildStageLayout(const StoryNode& node, const StoryChapterTheme& theme)
{
    m_patrolDrones.clear();
    m_plasmaCellBricks.clear();
    m_stageBumpers.clear();
    m_stageCurrentWave = 1;
    m_stageTotalWaves = std::max(1, node.TotalWaves);
    m_waveTransitionTimer = 0.0f;

    BuildStageWave(node, theme, 1);
}

void StoryScene::BuildStageWave(const StoryNode& node, const StoryChapterTheme& theme, int waveIndex)
{
    const int rows = 7;
    const int cols = 10;
    const float brickWidth = 96.0f;
    const float brickHeight = 28.0f;
    const float spacing = 12.0f;
    const float totalW = cols * brickWidth + (cols - 1) * spacing;
    const float startX = -totalW * 0.5f + brickWidth * 0.5f;
    const float startY = -280.0f;

    // Zone 1 progressive color palette shifts from Neon Cyan (Act I) -> Indigo/Violet (Act II) -> Plasma Magenta (Act III)
    std::array<Color, 4> pal = theme.BrickPalette;
    if (node.ChapterIndex == 0 && node.SubBiome == 1)
    {
        pal = {Color{95, 225, 255, 255}, Color{125, 135, 255, 255}, Color{178, 105, 255, 255}, Color{210, 235, 255, 255}};
    }
    else if (node.ChapterIndex == 0 && node.SubBiome == 2)
    {
        pal = {Color{225, 95, 255, 255}, Color{110, 235, 255, 255}, Color{255, 78, 185, 255}, Color{165, 115, 255, 255}};
    }

    auto spawnBrickAt = [&](int r, int c, BrickType type, uint8_t armor, const Color& tint, bool isTurret, float turretCooldown = 3.2f) -> Entity
    {
        const Vector2f pos{startX + c * (brickWidth + spacing), startY + r * (brickHeight + spacing)};
        Entity brick = BrickFactory::Create(m_registry, pos.X, pos.Y, type, false, m_brickTexId, armor);
        if (m_registry.HasComponent<SpriteComponent>(brick))
        {
            m_registry.GetComponent<SpriteComponent>(brick).Tint = tint;
        }
        BeginBrickDescent(brick, pos.Y, 320.0f, 390.0f);
        if (isTurret)
        {
            m_turretBricks.push_back(TurretBrick{brick, 3.4f + static_cast<float>(c) * 0.65f, turretCooldown, tint});
        }
        m_brickCount++;
        return brick;
    };

    auto spawnDroneAt = [&](int r, float baseX, float amp, float speed, uint8_t armor = 1)
    {
        const float y = startY + r * (brickHeight + spacing);
        const uint32_t tex = (m_z1DroneFrames[0] != 0) ? m_z1DroneFrames[0] : m_brickTexId;
        Entity drone = BrickFactory::Create(m_registry, baseX, y, BrickType::Hard, false, tex, armor);
        if (m_registry.HasComponent<SpriteComponent>(drone))
        {
            m_registry.GetComponent<SpriteComponent>(drone).Tint = Colors::White;
        }
        BeginBrickDescent(drone, y, 300.0f, 380.0f);
        m_patrolDrones.push_back(PatrolDroneBrick{drone, baseX, amp, speed, static_cast<float>(m_patrolDrones.size()) * 1.4f});
        m_brickCount++;
    };

    auto spawnPlasmaCellAt = [&](int r, int c)
    {
        const Vector2f pos{startX + c * (brickWidth + spacing), startY + r * (brickHeight + spacing)};
        const uint32_t tex = (m_z1PlasmaCellFrames[0] != 0) ? m_z1PlasmaCellFrames[0] : m_brickTexId;
        Entity cell = BrickFactory::Create(m_registry, pos.X, pos.Y, BrickType::Bomb, false, tex, 0);
        if (m_registry.HasComponent<SpriteComponent>(cell))
        {
            m_registry.GetComponent<SpriteComponent>(cell).Tint = Colors::White;
        }
        BeginBrickDescent(cell, pos.Y, 320.0f, 390.0f);
        m_plasmaCellBricks.push_back(cell);
        m_brickCount++;
    };

    // Place moving orbital bumpers on Wave 1 for Zone 1 stages (dynamic obstacles starting from 1-2!)
    if (waveIndex == 1 && node.ChapterIndex == 0 && !node.IsBossNode)
    {
        auto addBumper = [&](Vector2f pos, float r, float ampX, float spd, float phase, Color col) {
            m_stageBumpers.push_back(StageOrbitalBumper{pos, pos, r, 0.0f, 0.0f, ampX, spd, phase, col});
        };
        if (node.NodeIndex == 1)
        {
            addBumper(Vector2f{0.0f, 70.0f}, 28.0f, 160.0f, 1.3f, 0.0f, Color{85, 236, 255, 255});
        }
        else if (node.NodeIndex == 2 || node.NodeIndex == 3)
        {
            addBumper(Vector2f{-320.0f, 55.0f}, 30.0f, 75.0f, 1.4f, 0.0f, Color{85, 236, 255, 255});
            addBumper(Vector2f{ 320.0f, 55.0f}, 30.0f, 75.0f, 1.4f, 3.14f, Color{85, 236, 255, 255});
        }
        else if (node.NodeIndex == 4 || node.NodeIndex == 5 || node.NodeIndex == 6)
        {
            addBumper(Vector2f{-370.0f, 35.0f}, 32.0f, 95.0f, 1.6f, 0.0f, Color{180, 105, 255, 255});
            addBumper(Vector2f{ 370.0f, 35.0f}, 32.0f, 95.0f, 1.6f, 3.14f, Color{180, 105, 255, 255});
            addBumper(Vector2f{   0.0f, 92.0f}, 28.0f, 150.0f, 1.8f, 1.57f, Color{85, 236, 255, 255});
        }
        else if (node.NodeIndex >= 7 && node.NodeIndex <= 8)
        {
            addBumper(Vector2f{-410.0f, 45.0f}, 32.0f, 80.0f, 1.8f, 0.0f, Color{230, 88, 255, 255});
            addBumper(Vector2f{ 410.0f, 45.0f}, 32.0f, 80.0f, 1.8f, 3.14f, Color{230, 88, 255, 255});
            addBumper(Vector2f{-175.0f, 98.0f}, 28.0f, 110.0f, 2.0f, 1.0f, Color{85, 236, 255, 255});
            addBumper(Vector2f{ 175.0f, 98.0f}, 28.0f, 110.0f, 2.0f, 4.14f, Color{85, 236, 255, 255});
        }
    }

    // Guarantee 2-3 bright Power-Up bricks on a clean dedicated lower row so they NEVER overlap other bricks!
    if (node.ChapterIndex == 0 && !node.IsBossNode)
    {
        auto spawnPowerUpBrickAt = [&](int r, int c, const Color& tint) {
            const Vector2f pos{startX + c * (brickWidth + spacing), startY + r * (brickHeight + spacing)};
            Entity b = BrickFactory::Create(m_registry, pos.X, pos.Y, BrickType::Light, true, m_brickTexId, 0);
            if (m_registry.HasComponent<SpriteComponent>(b))
            {
                m_registry.GetComponent<SpriteComponent>(b).Tint = tint;
            }
            BeginBrickDescent(b, pos.Y, 320.0f, 390.0f);
            m_brickCount++;
        };
        spawnPowerUpBrickAt(6, 1, Color{85, 255, 195, 255});
        spawnPowerUpBrickAt(6, 8, Color{255, 224, 78, 255});
        if (waveIndex >= 2)
        {
            spawnPowerUpBrickAt(6, 4, Color{110, 235, 255, 255});
        }
    }

    switch (node.NodeIndex)
    {
    case 0: // 1-1 PERIMETER GATE (Act I — 1 Wave)
        for (int r = 0; r < 5; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                if (r == 0 && (c == 0 || c == 9)) continue;
                if (r >= 3 && (c == 4 || c == 5)) continue;
                if (r == 4 && (c == 1 || c == 8)) continue; // Reserved for Power-Up bricks
                if (r == 2 && (c == 2 || c == 7))
                    spawnBrickAt(r, c, BrickType::Hard, 1, theme.TurretColor, true, 3.8f);
                else
                    spawnBrickAt(r, c, (r == 0) ? BrickType::Hard : ((r <= 2) ? BrickType::Medium : BrickType::Light),
                                 (r == 0) ? 1 : 0, pal[static_cast<size_t>(r % 4)], false);
            }
        }
        spawnDroneAt(5, 0.0f, 220.0f, 1.4f, 1);
        break;

    case 1: // 1-2 FIREWALL CORRIDOR (Act I — 2 Waves: Pylons -> Patrol Drone Ambush)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if (c == 4 || c == 5) continue;
                    if (r == 2 && (c == 1 || c == 8))
                        spawnBrickAt(r, c, BrickType::Hard, 1, theme.TurretColor, true, 3.4f);
                    else
                        spawnBrickAt(r, c, (r == 0) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 1 : 0, pal[static_cast<size_t>((r + c) % 4)], false);
                }
        }
        else
        {
            for (int c = 1; c < cols - 1; ++c)
                spawnBrickAt(0, c, BrickType::Medium, 1, pal[static_cast<size_t>(c % 4)], false);
            spawnDroneAt(2, -220.0f, 150.0f, 1.5f, 1);
            spawnDroneAt(2,  220.0f, 150.0f, 1.5f, 1);
            spawnDroneAt(4,    0.0f, 240.0f, 1.8f, 1);
        }
        break;

    case 2: // 1-3 RELAY OUTPOST (Act I — 2 Waves: Bumpers + Unstable Plasma Cells!)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 1; c < cols - 1; ++c)
                {
                    if (r == 2 && (c == 3 || c == 6)) spawnPlasmaCellAt(r, c);
                    else if (r == 1 && (c == 1 || c == 8)) spawnBrickAt(r, c, BrickType::Hard, 1, theme.TurretColor, true, 3.3f);
                    else spawnBrickAt(r, c, (r <= 1) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 1 : 0, pal[static_cast<size_t>(r % 4)], false);
                }
        }
        else
        {
            for (int c = 2; c <= 7; ++c)
                spawnBrickAt(1, c, BrickType::Hard, 1, pal[static_cast<size_t>(c % 4)], false);
            spawnPlasmaCellAt(2, 4);
            spawnPlasmaCellAt(2, 5);
            spawnDroneAt(4, -200.0f, 160.0f, 1.7f, 1);
            spawnDroneAt(4,  200.0f, 160.0f, 1.7f, 1);
        }
        break;

    case 3: // 1-4 SKYLINE ELEVATOR (Act II Orbital Ascent — 2 Waves: V-Formation + Drone Squadron)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if (c < r || c >= cols - r) continue;
                    if (r == 1 && (c == 2 || c == 7)) spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 3.0f);
                    else spawnBrickAt(r, c, (r <= 1) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 2 : 1, pal[static_cast<size_t>(r % 4)], false);
                }
        }
        else
        {
            spawnDroneAt(1, -240.0f, 140.0f, 1.8f, 1);
            spawnDroneAt(1,  240.0f, 140.0f, 1.8f, 1);
            spawnDroneAt(3, -140.0f, 220.0f, 2.0f, 1);
            spawnDroneAt(3,  140.0f, 220.0f, 2.0f, 1);
            spawnPlasmaCellAt(2, 4);
            spawnPlasmaCellAt(2, 5);
        }
        break;

    case 4: // 1-5 STRATO-TURRET ARRAY (Act II — 2 Waves: Turret Battery + Plasma Chain)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if ((r + c) % 2 == 1 && r >= 3) continue;
                    if (r == 2 && (c == 1 || c == 4 || c == 5 || c == 8))
                        spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.9f);
                    else if (r == 1 && (c == 3 || c == 6))
                        spawnPlasmaCellAt(r, c);
                    else
                        spawnBrickAt(r, c, (r == 0) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 2 : 1, pal[static_cast<size_t>((r + c) % 4)], false);
                }
        }
        else
        {
            for (int r = 0; r < 3; ++r)
                for (int c = 1; c < cols - 1; ++c)
                {
                    if (r == 1 && (c == 2 || c == 4 || c == 5 || c == 7)) spawnPlasmaCellAt(r, c);
                    else spawnBrickAt(r, c, BrickType::Hard, 1, pal[static_cast<size_t>(r % 4)], false);
                }
            spawnDroneAt(4, 0.0f, 320.0f, 2.1f, 2);
        }
        break;

    case 5: // 1-6 ORBITAL RING GATE (Act II Finale — 3 Waves!)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 4; ++r)
                for (int c = 1; c < cols - 1; ++c)
                    spawnBrickAt(r, c, (r == 0) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 2 : 1, pal[static_cast<size_t>(r % 4)], (r == 2 && (c == 2 || c == 7)), 2.9f);
        }
        else if (waveIndex == 2)
        {
            spawnDroneAt(1, -260.0f, 140.0f, 2.0f, 1);
            spawnDroneAt(1,  260.0f, 140.0f, 2.0f, 1);
            spawnDroneAt(3, -180.0f, 200.0f, 2.2f, 2);
            spawnDroneAt(3,  180.0f, 200.0f, 2.2f, 2);
        }
        else
        {
            for (int c = 2; c <= 7; ++c) spawnBrickAt(0, c, BrickType::Hard, 2, pal[2], false);
            spawnPlasmaCellAt(1, 3);
            spawnPlasmaCellAt(1, 6);
            spawnBrickAt(2, 4, BrickType::Hard, 2, theme.TurretColor, true, 2.6f);
            spawnBrickAt(2, 5, BrickType::Hard, 2, theme.TurretColor, true, 2.6f);
        }
        break;

    case 6: // 1-7 ASTEROID DRIFT (Act III Deep Space — 2 Waves + Distortion Hazard)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if ((r * 3 + c * 2) % 4 == 0) continue;
                    if (r == 2 && (c == 2 || c == 7)) spawnPlasmaCellAt(r, c);
                    else spawnBrickAt(r, c, (r <= 1) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 2 : 1, pal[static_cast<size_t>((r + c) % 4)], (r == 1 && (c == 4 || c == 5)), 2.8f);
                }
            SpawnHazardZone(Vector2f{0.0f, 165.0f}, Vector2f{195.0f, 52.0f}, HazardEffectType::ScreenGlitch, 1.25f);
        }
        else
        {
            spawnDroneAt(1, -260.0f, 160.0f, 2.2f, 2);
            spawnDroneAt(1,  260.0f, 160.0f, 2.2f, 2);
            spawnDroneAt(3,    0.0f, 340.0f, 2.4f, 2);
            spawnPlasmaCellAt(2, 3);
            spawnPlasmaCellAt(2, 6);
        }
        break;

    case 7: // 1-8 PLASMA CONDUIT (Act III — 3 Escalating Waves!)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if (r == 1 && (c == 2 || c == 4 || c == 5 || c == 7)) spawnPlasmaCellAt(r, c);
                    else spawnBrickAt(r, c, BrickType::Hard, (r == 0) ? 2 : 1, pal[static_cast<size_t>(r % 4)], false);
                }
        }
        else if (waveIndex == 2)
        {
            for (int c = 1; c < cols - 1; ++c)
                spawnBrickAt(0, c, BrickType::Hard, 2, pal[0], (c == 2 || c == 7), 2.7f);
            spawnDroneAt(2, -220.0f, 180.0f, 2.2f, 2);
            spawnDroneAt(2,  220.0f, 180.0f, 2.2f, 2);
            spawnPlasmaCellAt(3, 4);
            spawnPlasmaCellAt(3, 5);
        }
        else
        {
            spawnDroneAt(1, -240.0f, 180.0f, 2.4f, 2);
            spawnDroneAt(1,  240.0f, 180.0f, 2.4f, 2);
            spawnDroneAt(3, -150.0f, 240.0f, 2.5f, 2);
            spawnDroneAt(3,  150.0f, 240.0f, 2.5f, 2);
            spawnPlasmaCellAt(2, 4);
            spawnPlasmaCellAt(2, 5);
        }
        break;

    case 8: // 1-9 DREADNOUGHT VANGUARD (Act III Finale — 3 Waves in Spaceship Escort Formation!)
        if (waveIndex == 1)
        {
            // Winged vanguard hull shape
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    const int distCenter = std::abs(c - 4) + (c > 4 ? -1 : 0);
                    if (r == 4 && distCenter > 1) continue;
                    if (r == 3 && distCenter > 2) continue;
                    if (r == 2 && (c == 2 || c == 7)) spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.5f);
                    else if (r == 1 && (c == 4 || c == 5)) spawnPlasmaCellAt(r, c);
                    else spawnBrickAt(r, c, BrickType::Hard, (r == 0) ? 2 : 1, pal[static_cast<size_t>((r + distCenter) % 4)], false);
                }
        }
        else if (waveIndex == 2)
        {
            for (int c = 1; c < cols - 1; ++c)
                spawnBrickAt(0, c, BrickType::Hard, 2, pal[2], (c == 1 || c == 4 || c == 5 || c == 8), 2.5f);
            spawnDroneAt(2, -260.0f, 160.0f, 2.4f, 2);
            spawnDroneAt(2,  260.0f, 160.0f, 2.4f, 2);
            spawnPlasmaCellAt(3, 3);
            spawnPlasmaCellAt(3, 6);
        }
        else
        {
            spawnDroneAt(0,    0.0f, 360.0f, 2.6f, 2);
            spawnDroneAt(2, -240.0f, 180.0f, 2.5f, 2);
            spawnDroneAt(2,  240.0f, 180.0f, 2.5f, 2);
            spawnPlasmaCellAt(1, 3);
            spawnPlasmaCellAt(1, 4);
            spawnPlasmaCellAt(1, 5);
            spawnPlasmaCellAt(1, 6);
            spawnBrickAt(3, 4, BrickType::Hard, 2, theme.TurretColor, true, 2.4f);
            spawnBrickAt(3, 5, BrickType::Hard, 2, theme.TurretColor, true, 2.4f);
        }
        break;

    case 10: // 2-1 CORRUPTED CONDUIT
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const int dist = std::abs(r - 3) + std::abs(c - 4);
                if (dist > 6) continue;
                const bool isTurret = (r == 2 && (c == 2 || c == 5 || c == 7));
                if (isTurret)
                {
                    spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.9f);
                }
                else if (r == 3 && (c == 4 || c == 5))
                {
                    spawnBrickAt(r, c, BrickType::Bomb, 0, Color{255, 90, 30, 255}, false);
                }
                else
                {
                    const BrickType t = (r <= 1) ? BrickType::Hard : ((r <= 4) ? BrickType::Medium : BrickType::Light);
                    const uint8_t armor = (r == 0) ? 2 : 1;
                    spawnBrickAt(r, c, t, armor, theme.BrickPalette[static_cast<size_t>(r % 4)], false);
                }
            }
        }
        SpawnHazardZone(Vector2f{0.0f, 175.0f}, Vector2f{210.0f, 54.0f}, HazardEffectType::ScreenGlitch, 1.3f);
        break;

    case 11: // 2-2 SLAG REACTOR
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                if (r == 6 && (c == 0 || c == 9)) continue;
                const bool isBomb = (r == 3 && (c == 2 || c == 4 || c == 5 || c == 7));
                const bool isTurret = (r == 1 && (c == 1 || c == 8)) || (r == 4 && (c == 3 || c == 6));
                if (isTurret)
                {
                    spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.7f);
                }
                else if (isBomb)
                {
                    spawnBrickAt(r, c, BrickType::Bomb, 0, Color{255, 80, 25, 255}, false);
                }
                else
                {
                    const BrickType t = (r == 0 || r == 5) ? BrickType::Hard : BrickType::Medium;
                    const uint8_t armor = (r == 0) ? 2 : 1;
                    spawnBrickAt(r, c, t, armor, theme.BrickPalette[static_cast<size_t>((r + 1) % 4)], false);
                }
            }
        }
        SpawnHazardZone(Vector2f{-250.0f, 165.0f}, Vector2f{175.0f, 52.0f}, HazardEffectType::CameraTilt, 1.3f);
        SpawnHazardZone(Vector2f{250.0f, 165.0f}, Vector2f{175.0f, 52.0f}, HazardEffectType::CameraTilt, 1.3f);
        break;

    case 13: // 3-1 ABYSSAL RELAY
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const int edge = std::min(c, cols - 1 - c);
                if (r > edge + 2) continue;
                const bool isLantern = (r == 1 && (c == 2 || c == 7)) || (r == 3 && (c == 4 || c == 5));
                const bool isTurret = (r == 2 && (c == 1 || c == 5 || c == 8));
                if (isTurret)
                {
                    spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.6f);
                }
                else if (isLantern)
                {
                    spawnBrickAt(r, c, BrickType::Lantern, 0, Color{235, 165, 255, 255}, false);
                }
                else
                {
                    const BrickType t = (r <= 1) ? BrickType::Hard : BrickType::Medium;
                    const uint8_t armor = (r == 0) ? 2 : 1;
                    spawnBrickAt(r, c, t, armor, theme.BrickPalette[static_cast<size_t>(r % 4)], false);
                }
            }
        }
        SpawnHazardZone(Vector2f{0.0f, 155.0f}, Vector2f{220.0f, 56.0f}, HazardEffectType::AllMaluses, 1.35f);
        break;

    case 14: // 3-2 SINGULARITY SPIRE
    default:
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                if (c == 3 || c == 6)
                {
                    if (r == 0 || r == 6) continue;
                }
                const bool isLantern = (r == 2 && (c == 1 || c == 8)) || (r == 4 && (c == 4 || c == 5));
                const bool isBomb = (r == 2 && (c == 4 || c == 5));
                const bool isTurret = (r == 1 && (c == 2 || c == 7)) || (r == 4 && (c == 1 || c == 8));
                if (isTurret)
                {
                    spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.4f);
                }
                else if (isBomb)
                {
                    spawnBrickAt(r, c, BrickType::Bomb, 0, Color{255, 70, 145, 255}, false);
                }
                else if (isLantern)
                {
                    spawnBrickAt(r, c, BrickType::Lantern, 0, Color{230, 165, 255, 255}, false);
                }
                else
                {
                    const BrickType t = (r <= 1 || r == 5) ? BrickType::Hard : BrickType::Medium;
                    const uint8_t armor = (r == 0) ? 2 : 1;
                    spawnBrickAt(r, c, t, armor, theme.BrickPalette[static_cast<size_t>((r + c) % 4)], false);
                }
            }
        }
        SpawnHazardZone(Vector2f{-235.0f, 155.0f}, Vector2f{180.0f, 54.0f}, HazardEffectType::ScreenGlitch, 1.3f);
        SpawnHazardZone(Vector2f{235.0f, 155.0f}, Vector2f{180.0f, 54.0f}, HazardEffectType::CameraZoomPulse, 1.3f);
        break;
    }
}

Entity StoryScene::SpawnBoss(const Vector2f& position, BossArchetype archetype, float maxHealth)
{
    BossCombatContext initCtx{};
    initCtx.CombatActive = false;
    BossArchetypeFactory::BuildBoss(m_bossFsm, archetype, position, maxHealth, initCtx);
    const auto& rt = m_bossFsm.GetRuntime();

    m_bossEntity = m_registry.CreateEntity();
    m_registry.AddComponent<Transform2D>(m_bossEntity, Transform2D{rt.CurrentPosition, 0.0f, Vector2f{1.0f, 1.0f}});
    // Keep boss collider as trigger so PhysicsSystem doesn't double-bounce before our impact resolver separates it
    m_registry.AddComponent<BoxCollider>(m_bossEntity, BoxCollider{rt.HullSize, Vector2f{0.0f, 0.0f}, true, true});
    m_registry.AddComponent<RigidBody>(m_bossEntity, RigidBody{Vector2f{0.0f, 0.0f}, 1.0f, 1.0f, true});

    BossComponent boss{};
    boss.Archetype = rt.Archetype;
    boss.Name = rt.Name;
    boss.Title = rt.Title;
    boss.PrimaryColor = rt.PrimaryColor;
    boss.AccentColor = rt.AccentColor;
    boss.BasePosition = rt.BasePosition;
    boss.CurrentPosition = rt.CurrentPosition;
    boss.MaxHealth = rt.MaxHealth;
    boss.CurrentHealth = rt.CurrentHealth;
    boss.Phase = rt.Phase;
    boss.WeakPoint.RelativeOffset = rt.WeakPointOffset;
    boss.WeakPoint.Radius = rt.WeakPointRadius;
    m_registry.AddComponent<BossComponent>(m_bossEntity, boss);

    if (mp_context)
    {
        ProcessBossCombatOutput(initCtx, *mp_context);
    }
    return m_bossEntity;
}

void StoryScene::SyncBossEntityFromRuntime()
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    const auto& rt = m_bossFsm.GetRuntime();

    if (m_registry.HasComponent<Transform2D>(m_bossEntity))
    {
        m_registry.GetComponent<Transform2D>(m_bossEntity).Position =
            rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset};
    }
    if (m_registry.HasComponent<BossComponent>(m_bossEntity))
    {
        auto& bc = m_registry.GetComponent<BossComponent>(m_bossEntity);
        bc.CurrentPosition = rt.CurrentPosition;
        bc.MaxHealth = rt.MaxHealth;
        bc.CurrentHealth = rt.CurrentHealth;
        bc.Phase = rt.Phase;
        bc.DamageFlashTimer = rt.DamageFlashTimer;
        bc.ShieldBarrierActive = rt.ShieldBarrierActive;
        bc.ActiveShieldBricks = rt.ActiveShieldBricks;
        bc.PhaseBannerTimer = rt.PhaseBannerTimer;
        bc.PhaseBannerText = rt.PhaseBannerText;
        bc.DefeatTimer = rt.DefeatTimer;
        bc.DefeatCinematicComplete = rt.DefeatCinematicComplete;
    }
}

void StoryScene::SpawnBossShieldBricks(int count, float yPos, uint8_t armorTier)
{
    m_bossShieldBricks.clear();
    const auto& theme = StoryData::GetThemeForChapter(m_currentChapterIndex);
    const float brickW = 78.0f;
    const float spacing = 14.0f;
    const float startX = -((count - 1) * (brickW + spacing)) * 0.5f;

    for (int i = 0; i < count; ++i)
    {
        const Vector2f pos{startX + static_cast<float>(i) * (brickW + spacing), yPos};
        Entity b = BrickFactory::Create(m_registry, pos.X, pos.Y, BrickType::Hard, false, m_brickTexId, armorTier);
        if (m_registry.HasComponent<SpriteComponent>(b))
        {
            m_registry.GetComponent<SpriteComponent>(b).Tint = theme.PrimaryAccent;
        }
        BeginBrickDescent(b, pos.Y, 240.0f, 380.0f);
        m_bossShieldBricks.push_back(b);
        m_brickCount++;
    }

    auto& rt = m_bossFsm.GetRuntime();
    rt.ActiveShieldBricks = count;
    rt.ShieldBarrierActive = (count > 0);
}

void StoryScene::SpawnBossBullet(const Vector2f& pos, const Vector2f& vel, float damage, const Color& tint, float radius)
{
    Entity bullet = m_registry.CreateEntity();
    m_registry.AddComponent<Transform2D>(bullet, Transform2D{pos, 0.0f, Vector2f{1.0f, 1.0f}});
    m_registry.AddComponent<CircleCollider>(bullet, CircleCollider{radius, Vector2f{0.0f, 0.0f}, true, true});
    m_registry.AddComponent<RigidBody>(bullet, RigidBody{vel, 1.0f, 1.0f, true});

    BossProjectileComponent bpc{};
    bpc.Damage = damage;
    bpc.Radius = radius;
    bpc.Velocity = vel;
    bpc.IsDeflected = false;
    bpc.Lifetime = 6.0f;
    bpc.ColorTint = tint;

    m_registry.AddComponent<BossProjectileComponent>(bullet, bpc);
    m_bossBullets.push_back(bullet);
}

void StoryScene::TriggerBossLaser(float startX, float chargeDuration, float fireDuration, const Color& beamColor)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    if (!m_registry.HasComponent<BossComponent>(m_bossEntity)) return;

    auto& boss = m_registry.GetComponent<BossComponent>(m_bossEntity);
    BossLaserBeam beam{};
    beam.StartX = std::clamp(startX, -540.0f, 540.0f);
    beam.Width = 28.0f;
    beam.ChargeDuration = chargeDuration;
    beam.ChargeTimer = chargeDuration;
    beam.FireDuration = fireDuration;
    beam.FireTimer = 0.0f;
    beam.IsCharging = true;
    beam.IsFiring = false;
    beam.DamagePerSecond = 44.0f;
    beam.BeamColor = beamColor;

    boss.LaserBeams.push_back(beam);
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
        // Debug / test shortcut: press 'H' to set Boss HP to 1 (triggers Plasma Boss 1-HP Final Stand!)
        if (context.Input.IsKeyPress(KeyCode::H) && !m_bossFsm.GetRuntime().DefeatCinematicComplete)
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

// =============================================================================
// Boss State Machine Driver, Command Execution & True Impact Collision Resolver
// =============================================================================

void StoryScene::ProcessBossCombatOutput(const BossCombatContext& combatCtx, GameContext& context)
{
    for (const auto& proj : combatCtx.ProjectilesToSpawn)
    {
        SpawnBossBullet(proj.Position, proj.Velocity, proj.Damage, proj.ColorTint, proj.Radius);
    }
    for (const auto& ultOrb : combatCtx.UltimatePlasmaOrbsToSpawn)
    {
        SpawnBossUltimatePlasmaOrb(ultOrb);
    }
    if (!combatCtx.MeteorsToSpawn.empty() && IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.SpawnMeteors(combatCtx.MeteorsToSpawn);
    }
    for (const auto& beam : combatCtx.LasersToSpawn)
    {
        TriggerBossLaser(beam.StartX, beam.ChargeDuration, beam.FireDuration, beam.BeamColor);
    }
    for (const auto& hz : combatCtx.HazardsToSpawn)
    {
        SpawnHazardZone(hz.Position, hz.Size, hz.Effect, hz.Duration);
    }
    if (combatCtx.RequestShieldDeploy && combatCtx.ShieldCount > 0)
    {
        SpawnBossShieldBricks(combatCtx.ShieldCount, -135.0f, combatCtx.ShieldArmor);
    }
    if (combatCtx.RequestRepairDrop)
    {
        SpawnPowerUpCapsule(combatCtx.RepairDropPosition, PowerUpType::RepairKit);
    }
    if (combatCtx.RequestBonusMultiBallDrop)
    {
        const int liveBalls = mp_ballSystem ? static_cast<int>(mp_ballSystem->GetActiveBallCount()) : 1;
        const int cap = GetMaxSimultaneousBalls();
        const PowerUpType bonusType = (cap <= 0 || liveBalls < cap) ? PowerUpType::MultiBall : PowerUpType::FireBall;
        SpawnPowerUpCapsule(combatCtx.BonusDropPosition, bonusType);
        if (IsPlasmaDreadnoughtEncounter())
        {
            m_plasmaArena.EmitShockwave(combatCtx.BonusDropPosition, 12.0f, 84.0f, 0.40f, Color{110, 240, 255, 240}, 3.2f);
        }
    }
    if (combatCtx.RequestFormationShift && IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.TriggerFormationShift(-1);
    }
    if (combatCtx.TriggerChargeGroundSlam && IsPlasmaDreadnoughtEncounter())
    {
        const Vector2f slamPos = combatCtx.ChargeGroundSlamPos;
        // 1. Heavy screen shake + dual expanding ground-slam shockwaves + impact burst
        TweenEffects::Shake(m_registry, m_camera, 0.45f, 22.0f);
        TriggerPostProcessFlash(0.028f, 0.46f, Color{255, 75, 185, 255}, 0.20f, Color{95, 235, 255, 255});
        m_plasmaArena.EmitShockwave(slamPos, 24.0f, 420.0f, 0.52f, Color{255, 85, 195, 250}, 6.5f);
        m_plasmaArena.EmitShockwave(slamPos, 16.0f, 280.0f, 0.38f, Color{95, 240, 255, 245}, 4.5f);
        m_plasmaArena.EmitBurst(slamPos, Color{255, 110, 215, 255}, 36, 150.0f, 430.0f);

        // 2. Shake loose 4 tactical power-ups from the ceiling (5-item Plasma Boss pool!)
        static const PowerUpType kSlamDrops[5] = {
            PowerUpType::MultiBall, PowerUpType::ExpandPaddle, PowerUpType::BottomBarrier,
            PowerUpType::ExtraLife, PowerUpType::BigBall
        };
        const size_t baseIdx = static_cast<size_t>(std::abs(static_cast<int>(m_storyAnimTime * 7.0f))) % 5;
        const float dropXs[4] = {-440.0f, -155.0f, 155.0f, 440.0f};
        const float dropYs[4] = {-365.0f, -405.0f, -380.0f, -420.0f};
        SpawnPowerUpCapsule(Vector2f{dropXs[0], dropYs[0]}, PowerUpType::MultiBall);
        SpawnPowerUpCapsule(Vector2f{dropXs[1], dropYs[1]}, kSlamDrops[baseIdx]);
        SpawnPowerUpCapsule(Vector2f{dropXs[2], dropYs[2]}, PowerUpType::BigBall);
        SpawnPowerUpCapsule(Vector2f{dropXs[3], dropYs[3]}, kSlamDrops[(baseIdx + 2) % 5]);

        // 3. Dislodge 6 tumbling orbiting space bricks from the ceiling (explode on ball, paddle, or floor!)
        m_plasmaArena.SpawnFallingSpaceBricks(6);
    }
    if (combatCtx.TriggerPlasmaUltimateFlash && IsPlasmaDreadnoughtEncounter())
    {
        const Vector2f muzzle = m_bossFsm.GetRuntime().CurrentPosition + Vector2f{0.0f, 66.0f};
        m_plasmaArena.EmitShockwave(muzzle, 18.0f, 265.0f, 0.45f, Color{235, 85, 255, 250}, 6.0f);
        m_plasmaArena.EmitShockwave(muzzle, 12.0f, 185.0f, 0.34f, Color{95, 242, 255, 250}, 4.5f);
        m_plasmaArena.EmitShockwave(muzzle, 8.0f, 110.0f, 0.24f, Colors::White, 3.5f);
        m_plasmaArena.EmitBurst(muzzle, Color{105, 240, 255, 255}, 32, 160.0f, 410.0f);
        TweenEffects::Shake(m_registry, m_camera, 0.28f, 12.5f);
        TriggerPostProcessFlash(0.030f, 0.52f, Color{175, 55, 255, 255}, 0.22f, Color{95, 235, 255, 255});
    }
    if (combatCtx.HasMusicPitchChange)
    {
        m_activeMusicPitch = combatCtx.MusicPitchTarget;
        if (m_musicEnabled)
        {
            context.Audio.FadeMusicPitch(m_activeMusicPitch, 0.75f);
        }
    }
    for (const auto& vf : combatCtx.VisualFeedbacks)
    {
        SpawnExplosionParticles(vf.Position, vf.Tint, vf.ParticleCount);
        SpawnLightFlash(vf.Position, vf.Radius, vf.Tint, 2.1f, 0.35f);
        if (IsPlasmaDreadnoughtEncounter())
        {
            m_plasmaArena.EmitBurst(vf.Position, vf.Tint, std::min(22, vf.ParticleCount), 80.0f, 260.0f);
        }
        if (vf.CameraPulse)
        {
            TriggerCameraZoomPulse(0.35f, 3.8f, 0.055f);
        }
    }

    if (!m_audioEnabled)
    {
        return;
    }

    const BossArchetype arch = m_bossFsm.GetRuntime().Archetype;
    const bool isPlasma = (arch == BossArchetype::PlasmaCore);
    for (const auto& cue : combatCtx.AudioCues)
    {
        uint32_t sfxId = 0;
        switch (cue.Type)
        {
        case BossAudioCueType::IntroAppear:
            sfxId = (isPlasma && m_sfxGravityActivate != 0) ? m_sfxGravityActivate
                    : ((isPlasma && m_bossConductionSfxId != 0) ? m_bossConductionSfxId : m_bossWarningSfxId);
            break;
        case BossAudioCueType::PhaseShift:
            sfxId = (isPlasma && m_sfxPhaseShift != 0) ? m_sfxPhaseShift
                    : ((isPlasma && m_bossLightningSfxId != 0) ? m_bossLightningSfxId : m_bossWarningSfxId);
            break;
        case BossAudioCueType::TelegraphCharge:
        case BossAudioCueType::CannonCharge:
            sfxId = (isPlasma && m_sfxCannonCharge != 0) ? m_sfxCannonCharge
                    : ((isPlasma && m_bossConductionSfxId != 0) ? m_bossConductionSfxId : m_bossWarningSfxId);
            break;
        case BossAudioCueType::PlasmaShot:
            if (isPlasma && m_sfxPlasmaFire != 0) sfxId = m_sfxPlasmaFire;
            else if (isPlasma && m_bossPlasmaLaunchSfxId != 0) sfxId = m_bossPlasmaLaunchSfxId;
            else if (arch == BossArchetype::PyroCore && m_bossFireBurnSfxId != 0) sfxId = m_bossFireBurnSfxId;
            else sfxId = m_bossLaserSfxId;
            break;
        case BossAudioCueType::GravityFieldActivate:
            sfxId = (m_sfxGravityActivate != 0) ? m_sfxGravityActivate : m_bossConductionSfxId;
            break;
        case BossAudioCueType::GravityAttract:
            sfxId = (m_sfxGravityAttract != 0) ? m_sfxGravityAttract : m_bossConductionSfxId;
            break;
        case BossAudioCueType::GravityExpel:
            sfxId = (m_sfxGravityExpel != 0) ? m_sfxGravityExpel : m_bossHitSfxId;
            break;
        case BossAudioCueType::ShipCharge:
            sfxId = (m_sfxShipCharge != 0) ? m_sfxShipCharge : m_bossPlasmaLaunchSfxId;
            break;
        case BossAudioCueType::PaddleImpact:
            sfxId = (m_sfxPaddleImpact != 0) ? m_sfxPaddleImpact : m_bossHitSfxId;
            break;
        case BossAudioCueType::MeteorTrigger:
            sfxId = (m_sfxMeteorTrigger != 0) ? m_sfxMeteorTrigger : m_bossWarningSfxId;
            break;
        case BossAudioCueType::GravityShift:
            sfxId = (m_sfxGravityShift != 0) ? m_sfxGravityShift : m_bossConductionSfxId;
            break;
        case BossAudioCueType::LaserWarn:
            sfxId = m_bossWarningSfxId;
            break;
        case BossAudioCueType::SplitBurst:
            sfxId = (m_bossLightningSfxId != 0) ? m_bossLightningSfxId : m_bossHitSfxId;
            break;
        case BossAudioCueType::VulnerableOpen:
            sfxId = (m_repairSfxId != 0) ? m_repairSfxId : m_bossWarningSfxId;
            break;
        case BossAudioCueType::HitNormal:
            sfxId = (isPlasma && m_sfxHullHit != 0) ? m_sfxHullHit
                    : ((m_bounceSfxId != 0) ? m_bounceSfxId : m_bossHitSfxId);
            break;
        case BossAudioCueType::HitCritical:
            sfxId = (isPlasma && m_sfxCoreHit != 0) ? m_sfxCoreHit
                    : ((m_bossHitSfxId != 0) ? m_bossHitSfxId : m_explosionSfxId);
            break;
        case BossAudioCueType::HitInvincible:
            sfxId = (isPlasma && m_sfxInvincibleHit != 0) ? m_sfxInvincibleHit
                    : ((m_shieldAbsorbSfxId != 0) ? m_shieldAbsorbSfxId : m_bounceSfxId);
            break;
        case BossAudioCueType::SurvivalTick:
            sfxId = m_bossWarningSfxId;
            break;
        case BossAudioCueType::SelfDestructBoom:
            sfxId = (isPlasma && m_bossHitSfxId != 0) ? m_bossHitSfxId : m_bossDefeatSfxId;
            break;
        case BossAudioCueType::ShipDestruction:
        case BossAudioCueType::DefeatClimax:
            sfxId = (isPlasma && m_sfxShipDestroy != 0) ? m_sfxShipDestroy
                    : ((m_bossDefeatSfxId != 0) ? m_bossDefeatSfxId : m_explosionSfxId);
            break;
        case BossAudioCueType::BumperHit:
            sfxId = (m_sfxBumperHit != 0) ? m_sfxBumperHit : m_bounceSfxId;
            break;
        case BossAudioCueType::PowerUpSpawn:
            sfxId = (m_sfxPowerUpSpawn != 0) ? m_sfxPowerUpSpawn : m_repairSfxId;
            break;
        case BossAudioCueType::PowerUpPickup:
            sfxId = (m_repairSfxId != 0) ? m_repairSfxId : m_sfxPowerUpSpawn;
            break;
        case BossAudioCueType::None:
        default:
            break;
        }
        if (sfxId != 0)
        {
            context.Audio.PlaySfx(sfxId, cue.Volume, cue.Pitch);
        }
    }
}

void StoryScene::UpdateBoss(float dt, GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;

    // Update live shield brick tracking before ticking the State Machine
    int liveShields = 0;
    for (Entity sb : m_bossShieldBricks)
    {
        if (m_registry.IsAlive(sb) && m_registry.HasComponent<BrickComponent>(sb) &&
            m_registry.GetComponent<BrickComponent>(sb).HitPoints > 0)
        {
            liveShields++;
        }
    }
    auto& rt = m_bossFsm.GetRuntime();
    const bool hadBarrier = rt.ShieldBarrierActive;
    rt.ActiveShieldBricks = liveShields;
    rt.ShieldBarrierActive = (liveShields > 0);
    if (hadBarrier && !rt.ShieldBarrierActive)
    {
        SpawnExplosionParticles(rt.CurrentPosition + rt.WeakPointOffset, rt.PrimaryColor, 34);
        SpawnLightFlash(rt.CurrentPosition, 420.0f, rt.AccentColor, 2.0f, 0.3f);
        if (m_audioEnabled && m_bossHitSfxId != 0)
        {
            context.Audio.PlaySfx(m_bossHitSfxId, 78.0f, 1.3f);
        }
    }

    m_bossCombatScratch.ResetFrameCommands();
    m_bossCombatScratch.Dt = dt;
    m_bossCombatScratch.CombatActive = !IsCountdownActive() && !IsBallAttached() && !IsPaddleExploding() && !IsBallDying();
    if (m_registry.IsAlive(m_paddle) && m_registry.HasComponent<Transform2D>(m_paddle))
    {
        m_bossCombatScratch.PaddlePosition = m_registry.GetComponent<Transform2D>(m_paddle).Position;
    }

    m_bossFsm.Update(m_bossCombatScratch);
    const bool triggerExpel = m_bossCombatScratch.TriggerGravityExpel;
    auto& bossRt = m_bossFsm.GetRuntime();

    // Rising edge of Gravity Field Grab: IMMEDIATELY pull in 6 off-screen orbital bricks + 3 power-ups toward the boss!
    // Players can break the orbiting bricks or intercept Heart power-ups BEFORE the boss expels or absorbs them!
    static bool s_wasGravityAttracting = false;
    const bool isGravityAttracting = IsPlasmaDreadnoughtEncounter() && bossRt.GravityFieldActive && !bossRt.GravityFieldExpelling;
    if (isGravityAttracting && !s_wasGravityAttracting)
    {
        const Vector2f origin = bossRt.CurrentPosition;
        m_plasmaArena.SpawnFallingSpaceBricksRadial(origin, 6);
        static const PowerUpType kGrabDrops[5] = {
            PowerUpType::MultiBall, PowerUpType::ExpandPaddle, PowerUpType::BottomBarrier,
            PowerUpType::ExtraLife, PowerUpType::BigBall
        };
        const size_t idx = static_cast<size_t>(std::abs(static_cast<int>(m_storyAnimTime * 5.0f))) % 5;
        SpawnPowerUpCapsule(Vector2f{-760.0f, -260.0f}, PowerUpType::MultiBall);
        SpawnPowerUpCapsule(Vector2f{   0.0f, -490.0f}, PowerUpType::ExtraLife);
        SpawnPowerUpCapsule(Vector2f{ 760.0f, -260.0f}, kGrabDrops[idx]);
    }
    s_wasGravityAttracting = isGravityAttracting;

    // During Gravity Field attraction: pull active power-up capsules toward the boss!
    // If an ExtraLife (Heart) power-up reaches the boss, the boss absorbs it and REGENERATES HP with emerald VFX!
    if (isGravityAttracting)
    {
        const Vector2f bossPos = bossRt.CurrentPosition;
        m_registry.View<PowerUpComponent, Transform2D>([&](Entity e, PowerUpComponent& puc, Transform2D& tr) {
            if (!m_registry.IsAlive(e) || m_registry.IsPendingDestroy(e)) return;
            const Vector2f toBoss = bossPos - tr.Position;
            const float dist = toBoss.Length();
            if (dist > 1.0f)
            {
                tr.Position += (toBoss / dist) * (390.0f * dt);
            }
            if (dist < 68.0f && (puc.Type == PowerUpType::ExtraLife || puc.Type == PowerUpType::RepairKit))
            {
                m_registry.DestroyEntityDeferred(e);
                bossRt.CurrentHealth = std::min(bossRt.MaxHealth, bossRt.CurrentHealth + 25.0f);
                bossRt.RegenFlashTimer = 1.2f;
                bossRt.ArenaLightColor = Color{72, 255, 165, 255};
                bossRt.ArenaLightFlash = 0.75f;
                m_plasmaArena.EmitBurst(bossPos, Color{85, 255, 175, 255}, 28, 90.0f, 260.0f);
                m_plasmaArena.EmitShockwave(bossPos, 24.0f, 220.0f, 0.48f, Color{72, 255, 165, 245}, 5.0f);
                if (m_audioEnabled && m_repairSfxId != 0)
                {
                    context.Audio.PlaySfx(m_repairSfxId, 86.0f, 0.92f);
                }
            }
        });
    }
    const float expelSpeed = m_bossCombatScratch.GravityExpelSpeed;
    const bool checkShipCharge = m_bossCombatScratch.CheckShipChargePaddleHit;
    const float shipChargeDmg = m_bossCombatScratch.ShipChargeDamage;

    ProcessBossCombatOutput(m_bossCombatScratch, context);
    SyncBossEntityFromRuntime();

    if (IsPlasmaDreadnoughtEncounter() && !m_bossFsm.GetRuntime().IsDefeated())
    {
        UpdatePlasmaArenaCombat(dt, context, triggerExpel, expelSpeed, checkShipCharge, shipChargeDmg);
    }

    if (m_bossFsm.GetRuntime().DefeatCinematicComplete && !m_bossDefeated)
    {
        TriggerBossDefeat(context);
    }
}

void StoryScene::UpdatePlasmaArenaCombat(float dt, GameContext& context, bool triggerExpel, float expelSpeed,
                                         bool checkShipChargeHit, float shipChargeDamage)
{
    auto& rt = m_bossFsm.GetRuntime();
    const bool combatLive = !IsCountdownActive() && !IsBallAttached() && !IsPaddleExploding() && !IsBallDying();

    Vector2f paddlePos{0.0f, 300.0f};
    Vector2f paddleHalf{60.0f, 12.0f};
    float durabilityRatio = 1.0f;
    const bool hasPaddle = m_registry.IsAlive(m_paddle) &&
                           m_registry.HasComponent<Transform2D>(m_paddle) &&
                           m_registry.HasComponent<BoxCollider>(m_paddle);
    if (hasPaddle)
    {
        const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
        const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
        paddlePos = pTrans.Position;
        paddleHalf = pCol.GetEffectiveSize(pTrans.Scale) * 0.5f;
        if (m_registry.HasComponent<PaddleDurabilityComponent>(m_paddle))
        {
            durabilityRatio = m_registry.GetComponent<PaddleDurabilityComponent>(m_paddle).GetDurabilityRatio();
        }
    }

    // 1. Attack 3 (Paddle Charge + Phase 3 Deployed Mechanical Arm Swipe!) direct collision with paddle
    if (checkShipChargeHit && !rt.ChargeHitThisDive && hasPaddle && !IsPaddleExploding())
    {
        const Vector2f shipHitCenter = rt.CurrentPosition + Vector2f{0.0f, 12.0f};
        const float widthMult = (rt.ArmSwipeActive && rt.ArmSwipeDeploy > 0.35f) ? 0.88f : 0.50f;
        const Vector2f halfShip{rt.HullSize.X * widthMult, rt.HullSize.Y * 0.56f};
        const float dx = std::abs(shipHitCenter.X - paddlePos.X);
        const float dy = std::abs(shipHitCenter.Y - paddlePos.Y);
        if (dx <= (halfShip.X + paddleHalf.X) && dy <= (halfShip.Y + paddleHalf.Y))
        {
            rt.ChargeHitThisDive = true;
            m_plasmaArena.EmitBurst(paddlePos, Color{255, 85, 195, 255}, 36, 130.0f, 360.0f);
            m_plasmaArena.EmitShockwave(paddlePos, 18.0f, 165.0f, 0.40f, Color{255, 95, 195, 250}, 5.5f);
            TweenEffects::Shake(m_registry, m_camera, 0.36f, 17.0f);
            TriggerPostProcessFlash(0.032f, 0.58f, Color{255, 50, 145, 255}, 0.26f, Color{255, 180, 225, 255});
            if (m_audioEnabled && m_sfxPaddleImpact != 0)
            {
                context.Audio.PlaySfx(m_sfxPaddleImpact, 92.0f, 0.92f);
            }
            DamagePaddle(shipChargeDamage, paddlePos, context);
        }
    }

    // 2. Gather active free-flying balls into pre-reserved scratch buffer (zero allocations!)
    m_ballPhysicsScratch.clear();
    int activeBallCount = 0;
    if (mp_ballSystem)
    {
        for (Entity b : mp_ballSystem->GetBalls())
        {
            if (!m_registry.IsAlive(b) || m_registry.IsPendingDestroy(b)) continue;
            if (!m_registry.HasComponent<Transform2D>(b) || !m_registry.HasComponent<RigidBody>(b) ||
                !m_registry.HasComponent<CircleCollider>(b))
                continue;

            activeBallCount++;
            const auto& rb = m_registry.GetComponent<RigidBody>(b);
            if (rb.IsKinematic) continue; // Skip balls attached to paddle

            const auto& tr = m_registry.GetComponent<Transform2D>(b);
            const auto& cc = m_registry.GetComponent<CircleCollider>(b);
            m_ballPhysicsScratch.push_back(BallPhysicsProxy{
                static_cast<uint32_t>(b),
                tr.Position,
                rb.Velocity,
                cc.GetEffectiveRadius(tr.Scale),
                false
            });
        }
    }

    // 3. Apply real boss physics: Gravitational Field (Attract + Expel) & Gravity Shift
    if (combatLive)
    {
        m_plasmaArena.ApplyBossGravityToBalls(dt, rt, triggerExpel, expelSpeed, m_ballPhysicsScratch);
    }

    // 4. Resolve Space Bumpers, Relay Gates, Boss-Controlled Meteors & Strategic Power-Up Drops
    PlasmaArenaStepResult arenaRes{};
    if (combatLive)
    {
        m_plasmaArena.ResolveBallBumperCollisions(m_ballPhysicsScratch, arenaRes);
        m_plasmaArena.ResolveBallRelayGates(m_ballPhysicsScratch, rt.CurrentPosition + rt.WeakPointOffset, arenaRes);
        m_plasmaArena.UpdateMeteorsAndCollisions(dt, m_ballPhysicsScratch, paddlePos, paddleHalf,
                                                 hasPaddle && !IsPaddleExploding(), activeBallCount, durabilityRatio,
                                                 rt.Phase, arenaRes);
        if (rt.HostileBumpersActive && m_ballState == BallState::Active)
        {
            m_plasmaArena.UpdateHostileBumpers(dt, paddlePos, paddleHalf, hasPaddle && !IsPaddleExploding(), arenaRes);
        }
        m_plasmaArena.UpdatePowerUpSpawner(dt, rt.Phase, activeBallCount, durabilityRatio, arenaRes);
    }

    // 5. Commit modified ball positions & velocities back to ECS
    for (const auto& proxy : m_ballPhysicsScratch)
    {
        if (!proxy.Modified) continue;
        const Entity e = static_cast<Entity>(proxy.Key);
        if (!m_registry.IsAlive(e)) continue;
        if (m_registry.HasComponent<Transform2D>(e))
            m_registry.GetComponent<Transform2D>(e).Position = proxy.Position;
        if (m_registry.HasComponent<RigidBody>(e))
            m_registry.GetComponent<RigidBody>(e).Velocity = proxy.Velocity;
    }

    // 6. Execute arena feedback events (SFX, power-up spawn, meteor damage, bonus score)
    if (arenaRes.BonusScore > 0)
    {
        m_scoreManager.AddScore(static_cast<uint32_t>(arenaRes.BonusScore));
    }

    if (arenaRes.HasPowerUpSpawn)
    {
        SpawnPowerUpCapsule(arenaRes.SpawnedPowerUpPosition, arenaRes.SpawnedPowerUpType);
    }
    if (arenaRes.HasBonusDrop)
    {
        SpawnPowerUpCapsule(arenaRes.BonusDropPosition, arenaRes.BonusDropType);
    }

    if (arenaRes.PaddleHitByMeteor && !IsPaddleExploding())
    {
        TweenEffects::Shake(m_registry, m_camera, 0.28f, 12.0f);
        if (m_audioEnabled && m_sfxPaddleImpact != 0)
        {
            context.Audio.PlaySfx(m_sfxPaddleImpact, 84.0f, 1.04f);
        }
        DamagePaddle(arenaRes.MeteorPaddleDamage, arenaRes.MeteorPaddleHitPos, context);
    }

    if (m_audioEnabled)
    {
        m_bossCombatScratch.ResetFrameCommands();
        if (arenaRes.PlayBumperHitSfx)
        {
            m_bossFsm.EmitAudioCue(m_bossCombatScratch, BossAudioCueType::BumperHit, 74.0f, arenaRes.BumperHitPitch, 0.055f);
        }
        if (arenaRes.PlayRelayBoostSfx)
        {
            m_bossFsm.EmitAudioCue(m_bossCombatScratch, BossAudioCueType::PowerUpSpawn, 58.0f, 1.32f, 0.08f);
        }
        if (arenaRes.PlayMeteorShatterSfx)
        {
            m_bossFsm.EmitAudioCue(m_bossCombatScratch, BossAudioCueType::HitNormal, 72.0f, 0.78f, 0.07f);
        }
        if (arenaRes.PlayPowerUpSpawnSfx)
        {
            m_bossFsm.EmitAudioCue(m_bossCombatScratch, BossAudioCueType::PowerUpSpawn, 66.0f, 1.0f, 0.15f);
        }
        ProcessBossCombatOutput(m_bossCombatScratch, context);
    }

    // 7. Progressive Hull Deterioration Smoke & Sparks as Boss HP Drops (< 75%, < 50%, < 25%)
    if (IsPlasmaDreadnoughtEncounter() && !rt.DefeatCinematicComplete)
    {
        const float hpRatio = rt.GetHealthRatio();
        if (hpRatio < 0.75f)
        {
            static float s_damageVfxAccum = 0.0f;
            const float emitInterval = (hpRatio < 0.25f) ? 0.14f : ((hpRatio < 0.50f) ? 0.28f : 0.48f);
            s_damageVfxAccum += dt;
            if (s_damageVfxAccum >= emitInterval)
            {
                s_damageVfxAccum = 0.0f;
                const float side = (std::sin(m_storyAnimTime * 19.3f) >= 0.0f) ? 1.0f : -1.0f;
                const Vector2f damageOrigin = rt.CurrentPosition + Vector2f{
                    side * (34.0f + 56.0f * std::abs(std::cos(m_storyAnimTime * 11.7f))),
                    -22.0f + 42.0f * std::sin(m_storyAnimTime * 15.1f)
                };
                // Dark smoke puff from breached hull vents
                m_plasmaArena.EmitBurst(damageOrigin, Color{65, 58, 82, 185}, (hpRatio < 0.25f) ? 5 : 3, 28.0f, 88.0f);
                // Crackling plasma/electrical sparks
                const Color sparkCol = (hpRatio < 0.25f) ? Color{255, 115, 75, 255}
                                       : ((hpRatio < 0.50f) ? Color{255, 195, 85, 255} : Color{115, 235, 255, 255});
                m_plasmaArena.EmitBurst(damageOrigin, sparkCol, (hpRatio < 0.25f) ? 6 : 3, 95.0f, 220.0f);
            }
        }
    }
}

void StoryScene::UpdateBossLasers(float dt, GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    if (!m_registry.HasComponent<BossComponent>(m_bossEntity)) return;

    auto& boss = m_registry.GetComponent<BossComponent>(m_bossEntity);
    if (m_bossFsm.GetRuntime().IsDefeated())
    {
        boss.LaserBeams.clear();
        return;
    }

    for (auto it = boss.LaserBeams.begin(); it != boss.LaserBeams.end(); )
    {
        if (it->IsCharging)
        {
            it->ChargeTimer -= dt;
            if (it->ChargeTimer <= 0.0f)
            {
                it->IsCharging = false;
                it->IsFiring = true;
                it->FireTimer = it->FireDuration;
                if (m_audioEnabled && m_bossLaserSfxId != 0)
                {
                    context.Audio.PlaySfx(m_bossLaserSfxId, 82.0f, 0.88f);
                }
            }
            ++it;
        }
        else if (it->IsFiring)
        {
            it->FireTimer -= dt;
            if (!IsPaddleExploding() && m_registry.IsAlive(m_paddle) && m_registry.HasComponent<Transform2D>(m_paddle))
            {
                const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
                const float halfBeam = it->Width * 0.5f;
                if (pTrans.Position.X >= (it->StartX - halfBeam - 40.0f) &&
                    pTrans.Position.X <= (it->StartX + halfBeam + 40.0f))
                {
                    DamagePaddle(it->DamagePerSecond * dt, Vector2f{it->StartX, pTrans.Position.Y}, context, true);
                }
            }

            if (it->FireTimer <= 0.0f) it = boss.LaserBeams.erase(it);
            else ++it;
        }
        else
        {
            it = boss.LaserBeams.erase(it);
        }
    }
}

void StoryScene::UpdateBossProjectiles(float dt, GameContext& context)
{
    std::erase_if(m_bossBullets, [this](Entity e) { return !m_registry.IsAlive(e); });

    BossCombatContext combatCtx{};
    combatCtx.Dt = dt;
    combatCtx.CombatActive = true;

    for (Entity b : m_bossBullets)
    {
        if (!m_registry.IsAlive(b)) continue;
        if (!m_registry.HasComponent<Transform2D>(b) || !m_registry.HasComponent<BossProjectileComponent>(b)) continue;

        auto& bTrans = m_registry.GetComponent<Transform2D>(b);
        auto& bpc = m_registry.GetComponent<BossProjectileComponent>(b);

        bTrans.Position += bpc.Velocity * dt;
        bpc.Lifetime -= dt;

        if (bTrans.Position.Y > 500.0f || bTrans.Position.Y < -500.0f || bpc.Lifetime <= 0.0f)
        {
            m_registry.DestroyEntityDeferred(b);
            continue;
        }

        // Bullet vs Paddle Collision
        if (!IsPaddleExploding() && m_registry.IsAlive(m_paddle) && m_registry.HasComponent<Transform2D>(m_paddle) &&
            m_registry.HasComponent<BoxCollider>(m_paddle))
        {
            const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
            const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);

            CircleCollider bCol{bpc.Radius, Vector2f{0.0f, 0.0f}, true, true};
            if (!bpc.IsDeflected && bpc.Velocity.Y > 0.0f && Physics::IntersectCircleAABB(bCol, bTrans, pCol, pTrans).IsColliding)
            {
                if (IsPlasmaDreadnoughtEncounter())
                {
                    // Plasma Boss Cannon orbs are a genuine direct hazard to the paddle!
                    m_plasmaArena.EmitBurst(bTrans.Position, bpc.ColorTint, 22, 110.0f, 290.0f);
                    m_plasmaArena.EmitShockwave(bTrans.Position, 10.0f, 82.0f, 0.34f, bpc.ColorTint, 3.8f);
                    SpawnExplosionParticles(bTrans.Position, bpc.ColorTint, 16);
                    TweenEffects::Shake(m_registry, m_camera, 0.22f, 10.0f);
                    if (m_audioEnabled && m_sfxPaddleImpact != 0)
                    {
                        context.Audio.PlaySfx(m_sfxPaddleImpact, 82.0f, 1.06f);
                    }
                    DamagePaddle(bpc.Damage, bTrans.Position, context);
                    m_registry.DestroyEntityDeferred(b);
                    continue;
                }

                const float hitOffset = (bTrans.Position.X - pTrans.Position.X) / 60.0f;
                if (std::abs(hitOffset) <= 0.88f)
                {
                    bpc.IsDeflected = true;
                    bpc.Velocity.Y = -std::abs(bpc.Velocity.Y) * 1.25f;
                    bpc.Velocity.X += hitOffset * 150.0f;
                    bpc.ColorTint = Color{110, 245, 255, 255};
                    SpawnExplosionParticles(bTrans.Position, Color{120, 245, 255, 255}, 12);
                    if (m_audioEnabled && m_bounceSfxId != 0)
                    {
                        context.Audio.PlaySfx(m_bounceSfxId, 65.0f, 1.3f);
                    }
                }
                else
                {
                    DamagePaddle(bpc.Damage, bTrans.Position, context);
                    m_registry.DestroyEntityDeferred(b);
                    continue;
                }
            }
        }

        // Deflected bullet vs Boss (Main body or Split Clones)
        if (bpc.IsDeflected && !m_bossFsm.GetRuntime().IsDefeated())
        {
            const auto& rt = m_bossFsm.GetRuntime();
            bool hitBoss = false;

            if (rt.MainBodyVisible)
            {
                const Vector2f corePos = rt.CurrentPosition + rt.WeakPointOffset;
                if ((bTrans.Position - corePos).Length() <= (rt.WeakPointRadius + bpc.Radius + 10.0f))
                {
                    hitBoss = true;
                }
            }
            else
            {
                for (const auto& sub : rt.SubEntities)
                {
                    if ((bTrans.Position - sub.Position).Length() <= (sub.Radius + bpc.Radius))
                    {
                        hitBoss = true;
                        break;
                    }
                }
            }

            if (hitBoss)
            {
                const BossDamageResult res = m_bossFsm.ApplyBallImpact(0u, true, bpc.Damage, combatCtx, 0.05f);
                if (res.Accepted)
                {
                    m_scoreManager.AddScore(250);
                }
                m_registry.DestroyEntityDeferred(b);
            }
        }
    }

    ProcessBossCombatOutput(combatCtx, context);
    SyncBossEntityFromRuntime();
}

void StoryScene::SpawnBossUltimatePlasmaOrb(const BossUltimatePlasmaOrbSpawn& spawn)
{
    BossUltimatePlasmaOrb orb{};
    orb.Position = spawn.Position;
    orb.Velocity = spawn.Velocity;
    orb.Scale = spawn.Scale;
    orb.Radius = spawn.Radius;
    orb.Lifetime = spawn.Lifetime;
    orb.Generation = spawn.Generation;
    orb.ChildCount = spawn.ChildCount;
    orb.Damage = spawn.Damage;
    orb.AnimTime = 0.0f;
    orb.Trail.reserve(20);
    m_bossUltimatePlasmaOrbs.push_back(std::move(orb));

    m_bossPlasmaOverlayTimer = std::max(m_bossPlasmaOverlayTimer, 2.6f);
    if (mp_context && m_audioEnabled && m_bossPlasmaLaunchSfxId != 0)
    {
        mp_context->Audio.PlaySfx(m_bossPlasmaLaunchSfxId, 92.0f, 0.94f);
    }
}

void StoryScene::UpdateBossUltimatePlasmaOrbs(float dt, GameContext& context)
{
    if (m_bossPlasmaOverlayTimer > 0.0f)
    {
        m_bossPlasmaOverlayTimer = std::max(0.0f, m_bossPlasmaOverlayTimer - dt);
        m_bossPlasmaAnimTime += dt;
    }

    if (m_bossUltimatePlasmaOrbs.empty())
    {
        return;
    }

    const bool hasPaddle = !IsPaddleExploding() && m_registry.IsAlive(m_paddle) &&
                           m_registry.HasComponent<Transform2D>(m_paddle) &&
                           m_registry.HasComponent<BoxCollider>(m_paddle);
    Vector2f paddlePos{0.0f, 300.0f};
    Vector2f paddleHalf{60.0f, 12.0f};
    if (hasPaddle)
    {
        const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
        const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
        paddlePos = pTrans.Position;
        paddleHalf = pCol.GetEffectiveSize(pTrans.Scale) * 0.5f;
    }

    constexpr size_t kMaxBossOrbs = 32;
    std::vector<BossUltimatePlasmaOrb> spawnedChildren;

    for (auto it = m_bossUltimatePlasmaOrbs.begin(); it != m_bossUltimatePlasmaOrbs.end(); )
    {
        it->Position += it->Velocity * dt;
        it->AnimTime += dt;
        it->Lifetime -= dt;

        // Update trailing plasma ribbon history (identical to Workshop Plasma Ultimate!)
        for (auto& pt : it->Trail)
        {
            pt.Lifetime -= dt;
        }
        std::erase_if(it->Trail, [](const BossOrbTrailPoint& pt) { return pt.Lifetime <= 0.0f; });
        it->Trail.push_back(BossOrbTrailPoint{it->Position, 0.24f, 0.24f});

        // Trailing plasma spark particles
        if (m_particleSystem && context.Rules.GetRule(Rule::Graphics::EnableParticles))
        {
            const float jx = static_cast<float>((std::rand() % 13) - 6);
            const float jy = static_cast<float>((std::rand() % 13) - 6);
            const Vector2f pVel{-it->Velocity.X * 0.12f, -it->Velocity.Y * 0.12f};
            const Color pCol = (std::rand() % 2 == 0) ? Color{160, 60, 255, 225} : Color{80, 210, 255, 235};
            m_particleSystem->Spawn(it->Position + Vector2f{jx, jy}, pVel, 0.22f, 7.5f * it->Scale, pCol);
        }

        // Wall reflections (left, right, top)
        const float minX = -800.0f + it->Radius;
        const float maxX = 800.0f - it->Radius;
        const float minY = -450.0f + it->Radius;
        bool bounced = false;
        if (it->Position.X < minX) { it->Position.X = minX; it->Velocity.X = std::abs(it->Velocity.X); bounced = true; }
        else if (it->Position.X > maxX) { it->Position.X = maxX; it->Velocity.X = -std::abs(it->Velocity.X); bounced = true; }
        if (it->Position.Y < minY) { it->Position.Y = minY; it->Velocity.Y = std::abs(it->Velocity.Y); bounced = true; }

        if (bounced)
        {
            SpawnPlasmaExplosionParticles(it->Position, it->Radius * 1.5f, 10);
            if (m_audioEnabled && m_bounceSfxId != 0)
            {
                context.Audio.PlaySfx(m_bounceSfxId, 52.0f, 1.32f);
            }
        }

        // Direct hit against the player's paddle!
        if (hasPaddle && !IsPaddleExploding())
        {
            const float closestX = std::clamp(it->Position.X, paddlePos.X - paddleHalf.X, paddlePos.X + paddleHalf.X);
            const float closestY = std::clamp(it->Position.Y, paddlePos.Y - paddleHalf.Y, paddlePos.Y + paddleHalf.Y);
            const float dx = it->Position.X - closestX;
            const float dy = it->Position.Y - closestY;
            if (dx * dx + dy * dy <= it->Radius * it->Radius)
            {
                SpawnPlasmaExplosionParticles(it->Position, 95.0f, 26);
                SpawnLightFlash(it->Position, 340.0f, Color{120, 195, 255, 255}, 2.1f, 0.38f);
                m_plasmaArena.EmitShockwave(it->Position, 14.0f, 128.0f, 0.36f, Color{110, 230, 255, 250}, 4.8f);
                TweenEffects::Shake(m_registry, m_camera, 0.30f, 13.0f);
                TriggerPostProcessFlash(0.032f, 0.56f, Color{150, 45, 255, 255}, 0.25f, Color{80, 225, 255, 255});
                if (m_audioEnabled)
                {
                    if (m_bossHitSfxId != 0) context.Audio.PlaySfx(m_bossHitSfxId, 86.0f, 1.0f);
                    if (m_sfxPaddleImpact != 0) context.Audio.PlaySfx(m_sfxPaddleImpact, 84.0f, 1.0f);
                }
                const float dmg = it->Damage;
                const Vector2f impactPos = it->Position;
                it = m_bossUltimatePlasmaOrbs.erase(it);
                DamagePaddle(dmg, impactPos, context);
                if (IsPaddleExploding())
                {
                    return;
                }
                continue;
            }
        }

        // Exit bottom of screen or lifetime expire -> SPLIT into child Workshop Plasma Orbs or DETONATE!
        const bool offBottom = (it->Position.Y > 460.0f);
        if (offBottom)
        {
            it = m_bossUltimatePlasmaOrbs.erase(it);
            continue;
        }

        if (it->Lifetime <= 0.0f)
        {
            const bool canDivide = (it->Generation > 0 && it->ChildCount > 0 && it->Position.Y < 320.0f &&
                                    (m_bossUltimatePlasmaOrbs.size() + spawnedChildren.size() < kMaxBossOrbs));
            if (canDivide)
            {
                const int nextGen = it->Generation - 1;
                const float nextScale = it->Scale * 0.72f;
                const float nextRadius = std::max(12.0f, it->Radius * 0.72f);
                const float baseSpeed = 365.0f;
                const Vector2f toPaddle = paddlePos - it->Position;
                const float centerAng = (toPaddle.Length() > 1.0f) ? std::atan2(toPaddle.Y, toPaddle.X) : (kPi * 0.5f);

                for (int c = 0; c < it->ChildCount; ++c)
                {
                    const float offset = (static_cast<float>(c) - static_cast<float>(it->ChildCount - 1) * 0.5f) * 0.52f;
                    const float a = centerAng + offset;
                    BossUltimatePlasmaOrb child{};
                    child.Position = it->Position;
                    child.Velocity = Vector2f{std::cos(a) * baseSpeed, std::sin(a) * baseSpeed};
                    child.Scale = nextScale;
                    child.Radius = nextRadius;
                    child.Lifetime = (nextGen >= 1) ? 1.05f : 1.15f;
                    child.Generation = nextGen;
                    child.ChildCount = (nextGen >= 1) ? 2 : 0; // Level 4 splits twice (Gen 2 -> Gen 1 -> Gen 0)!
                    child.Damage = std::max(14.0f, it->Damage * 0.78f);
                    child.Trail.reserve(16);
                    spawnedChildren.push_back(std::move(child));
                }

                SpawnPlasmaExplosionParticles(it->Position, 52.0f, 14);
                m_plasmaArena.EmitShockwave(it->Position, 12.0f, 92.0f, 0.30f, Color{150, 90, 255, 240}, 3.6f);
                if (m_audioEnabled && m_bossPlasmaLaunchSfxId != 0)
                {
                    context.Audio.PlaySfx(m_bossPlasmaLaunchSfxId, 76.0f, 1.35f);
                }
            }
            else
            {
                SpawnPlasmaExplosionParticles(it->Position, 80.0f, 20);
                SpawnLightFlash(it->Position, 310.0f, Color{80, 180, 255, 255}, 1.9f, 0.35f);
                m_plasmaArena.EmitShockwave(it->Position, 14.0f, 118.0f, 0.34f, Color{90, 225, 255, 245}, 4.2f);
                if (m_audioEnabled && m_bossHitSfxId != 0)
                {
                    context.Audio.PlaySfx(m_bossHitSfxId, 78.0f, 1.05f);
                }
            }

            it = m_bossUltimatePlasmaOrbs.erase(it);
        }
        else
        {
            ++it;
        }
    }

    for (auto& c : spawnedChildren)
    {
        m_bossUltimatePlasmaOrbs.push_back(std::move(c));
    }
}

void StoryScene::CheckBossCollisions(GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    auto& rt = m_bossFsm.GetRuntime();
    if (rt.IsDefeated()) return;

    BossCombatContext combatCtx{};
    combatCtx.Dt = 0.0f;
    combatCtx.CombatActive = true;

    const auto& balls = mp_ballSystem ? mp_ballSystem->GetBalls() : std::vector<Entity>{};
    for (Entity b : balls)
    {
        if (!m_registry.IsAlive(b)) continue;
        if (!m_registry.HasComponent<Transform2D>(b) || !m_registry.HasComponent<RigidBody>(b) ||
            !m_registry.HasComponent<CircleCollider>(b))
            continue;

        auto& bTrans = m_registry.GetComponent<Transform2D>(b);
        auto& bRb = m_registry.GetComponent<RigidBody>(b);
        const auto& bCol = m_registry.GetComponent<CircleCollider>(b);
        const float ballRadius = bCol.GetEffectiveRadius(bTrans.Scale);
        const uint32_t ballKey = static_cast<uint32_t>(b) + 1u;

        // Case A: Main Boss Body visible (Phase 1 / Standard Bosses)
        if (rt.MainBodyVisible)
        {
            const Vector2f weakPointWorld = rt.CurrentPosition + rt.WeakPointOffset;
            const Vector2f deltaCore = bTrans.Position - weakPointWorld;
            const float distToCore = deltaCore.Length();
            const float minCoreDist = rt.WeakPointRadius + ballRadius;

            if (distToCore <= minCoreDist)
            {
                // True collision separation + normal reflection
                Vector2f normal = (distToCore > 0.001f) ? (deltaCore / distToCore) : Vector2f{0.0f, 1.0f};
                bTrans.Position = weakPointWorld + normal * (minCoreDist + 3.0f);
                ReflectVelocityAlongNormal(bRb.Velocity, normal);

                const float baseBallDmg = (m_bigBallDuration > 0.0f) ? 30.0f : 26.0f;
                const BossDamageResult res = m_bossFsm.ApplyBallImpact(ballKey, true, baseBallDmg, combatCtx);
                if (res.Accepted)
                {
                    m_scoreManager.AddScore(m_bossFsm.IsVulnerableWindow() ? 500 : 250);
                    if (IsPlasmaDreadnoughtEncounter())
                    {
                        m_plasmaArena.EmitShockwave(weakPointWorld, 18.0f, 95.0f, 0.32f,
                                                    m_bossFsm.IsVulnerableWindow() ? Color{255, 224, 80, 245} : rt.AccentColor, 3.6f);
                    }
                }
                // FireBall power-up detonates on boss impact for capped tactical AoE bonus!
                if (m_registry.HasComponent<BallComponent>(b) && m_registry.GetComponent<BallComponent>(b).IsFireBall)
                {
                    ExplodeFireBall(b, weakPointWorld);
                }
                continue;
            }

            // Armored Hull AABB collision with exact separation along minimum penetration axis
            const Vector2f halfHull = rt.HullSize * 0.5f;
            const float closestX = std::clamp(bTrans.Position.X, rt.CurrentPosition.X - halfHull.X, rt.CurrentPosition.X + halfHull.X);
            const float closestY = std::clamp(bTrans.Position.Y, rt.CurrentPosition.Y - halfHull.Y, rt.CurrentPosition.Y + halfHull.Y);
            const Vector2f diff{bTrans.Position.X - closestX, bTrans.Position.Y - closestY};
            const float distSq = diff.X * diff.X + diff.Y * diff.Y;

            if (distSq <= ballRadius * ballRadius)
            {
                Vector2f normal{0.0f, 1.0f};
                if (distSq > 0.0001f)
                {
                    const float dist = std::sqrt(distSq);
                    normal = diff / dist;
                    bTrans.Position = Vector2f{closestX, closestY} + normal * (ballRadius + 3.0f);
                }
                else
                {
                    // Ball center inside AABB: push cleanly out along nearest face
                    const float penLeft = std::abs(bTrans.Position.X - (rt.CurrentPosition.X - halfHull.X));
                    const float penRight = std::abs((rt.CurrentPosition.X + halfHull.X) - bTrans.Position.X);
                    const float penTop = std::abs(bTrans.Position.Y - (rt.CurrentPosition.Y - halfHull.Y));
                    const float penBottom = std::abs((rt.CurrentPosition.Y + halfHull.Y) - bTrans.Position.Y);
                    const float minPen = std::min({penLeft, penRight, penTop, penBottom});
                    if (minPen == penBottom)      { normal = Vector2f{0.0f, 1.0f};  bTrans.Position.Y = rt.CurrentPosition.Y + halfHull.Y + ballRadius + 3.0f; }
                    else if (minPen == penTop)    { normal = Vector2f{0.0f, -1.0f}; bTrans.Position.Y = rt.CurrentPosition.Y - halfHull.Y - ballRadius - 3.0f; }
                    else if (minPen == penLeft)   { normal = Vector2f{-1.0f, 0.0f}; bTrans.Position.X = rt.CurrentPosition.X - halfHull.X - ballRadius - 3.0f; }
                    else                          { normal = Vector2f{1.0f, 0.0f};  bTrans.Position.X = rt.CurrentPosition.X + halfHull.X + ballRadius + 3.0f; }
                }

                ReflectVelocityAlongNormal(bRb.Velocity, normal);
                const float hullDmg = (m_bigBallDuration > 0.0f) ? 20.0f : 16.0f;
                const BossDamageResult res = m_bossFsm.ApplyBallImpact(ballKey, false, hullDmg, combatCtx);
                if (res.Accepted)
                {
                    m_scoreManager.AddScore(120);
                }
                if (m_registry.HasComponent<BallComponent>(b) && m_registry.GetComponent<BallComponent>(b).IsFireBall)
                {
                    ExplodeFireBall(b, Vector2f{closestX, closestY});
                }
            }
        }
        else if (!rt.SubEntities.empty())
        {
            // Case B: Split Clones (Phase 2) or Dispersed Survival Fragments (Phase 3)
            for (const auto& sub : rt.SubEntities)
            {
                const Vector2f delta = bTrans.Position - sub.Position;
                const float dist = delta.Length();
                const float minDist = sub.Radius + ballRadius;
                if (dist <= minDist)
                {
                    Vector2f normal = (dist > 0.001f) ? (delta / dist) : Vector2f{0.0f, 1.0f};
                    bTrans.Position = sub.Position + normal * (minDist + 3.0f);
                    ReflectVelocityAlongNormal(bRb.Velocity, normal);

                    const BossDamageResult res = m_bossFsm.ApplyBallImpact(ballKey, sub.IsTargetable, 22.0f, combatCtx);
                    if (res.Accepted)
                    {
                        m_scoreManager.AddScore(m_bossFsm.IsVulnerableWindow() ? 500 : 250);
                    }
                    break; // At most one sub-entity hit per ball per frame
                }
            }
        }
    }

    // Check Paddle vs Hazardous Boss SubEntities (Phase 2 Dive Clones & Phase 3 Survival Fragments)
    if (!IsPaddleExploding() && m_registry.IsAlive(m_paddle) &&
        m_registry.HasComponent<Transform2D>(m_paddle) && m_registry.HasComponent<BoxCollider>(m_paddle))
    {
        const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
        const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
        for (auto& sub : rt.SubEntities)
        {
            if (!sub.IsHazard || IsPaddleExploding()) continue;
            CircleCollider sCol{sub.Radius * 0.85f, Vector2f{0.0f, 0.0f}, true, true};
            Transform2D sTrans{sub.Position, 0.0f, Vector2f{1.0f, 1.0f}};
            if (Physics::IntersectCircleAABB(sCol, sTrans, pCol, pTrans).IsColliding)
            {
                // Bounce survival fragment upward so it never pins the paddle
                if (sub.IsSurvivalFragment)
                {
                    sub.Velocity.Y = -std::abs(sub.Velocity.Y);
                    sub.Position.Y = pTrans.Position.Y - 46.0f;
                }
                DamagePaddle(24.0f, sub.Position, context);
                break;
            }
        }
    }

    // Check Player Ultimate Plasma Orbs vs Boss (strictly capped so no ultimate can one-shot or skip a phase!)
    if (!m_plasmaOrbs.empty() && rt.MainBodyVisible && !rt.IsDefeated())
    {
        const Vector2f halfHull = rt.HullSize * 0.5f;
        for (size_t i = 0; i < m_plasmaOrbs.size(); ++i)
        {
            const auto& orb = m_plasmaOrbs[i];
            const float dx = std::abs(orb.Position.X - rt.CurrentPosition.X);
            const float dy = std::abs(orb.Position.Y - rt.CurrentPosition.Y);
            if (dx <= (halfHull.X + orb.Radius) && dy <= (halfHull.Y + orb.Radius))
            {
                const BossDamageResult res = m_bossFsm.ApplyPowerUpDamage(300u, 18.0f, orb.Position, combatCtx, 0.45f);
                if (res.Accepted)
                {
                    m_scoreManager.AddScore(220);
                }
                break;
            }
        }
    }

    ProcessBossCombatOutput(combatCtx, context);
    SyncBossEntityFromRuntime();
}

void StoryScene::OnFireBallExploded(const Vector2f& center, float radius)
{
    if (!IsBossEncounter() || !mp_context) return;
    const auto& rt = m_bossFsm.GetRuntime();
    if (rt.IsDefeated() || !rt.MainBodyVisible) return;

    const float dist = (center - rt.CurrentPosition).Length();
    if (dist <= (radius + rt.HullSize.X * 0.5f))
    {
        m_bossCombatScratch.ResetFrameCommands();
        const BossDamageResult res = m_bossFsm.ApplyPowerUpDamage(101u, 22.0f, center, m_bossCombatScratch, 0.35f);
        if (res.Accepted)
        {
            m_scoreManager.AddScore(260);
            if (IsPlasmaDreadnoughtEncounter())
            {
                m_plasmaArena.EmitShockwave(center, 16.0f, 125.0f, 0.34f, Color{255, 165, 65, 240}, 4.2f);
            }
        }
        ProcessBossCombatOutput(m_bossCombatScratch, *mp_context);
        SyncBossEntityFromRuntime();
    }
}

void StoryScene::OnStormStrikePath(const std::vector<Vector2f>& nodes, float strikeRadius, int damage)
{
    if (!IsBossEncounter() || !mp_context || nodes.empty()) return;
    const auto& rt = m_bossFsm.GetRuntime();
    if (rt.IsDefeated() || !rt.MainBodyVisible) return;

    const Vector2f halfHull = rt.HullSize * 0.5f;
    for (const Vector2f& pt : nodes)
    {
        const float dx = std::abs(pt.X - rt.CurrentPosition.X);
        const float dy = std::abs(pt.Y - rt.CurrentPosition.Y);
        if (dx <= (halfHull.X + strikeRadius + 24.0f) && dy <= (halfHull.Y + strikeRadius + 24.0f))
        {
            m_bossCombatScratch.ResetFrameCommands();
            const float rawDmg = std::clamp(16.0f + static_cast<float>(damage) * 3.0f, 16.0f, 26.0f);
            const BossDamageResult res = m_bossFsm.ApplyPowerUpDamage(102u, rawDmg, pt, m_bossCombatScratch, 0.35f);
            if (res.Accepted)
            {
                m_scoreManager.AddScore(280);
                if (IsPlasmaDreadnoughtEncounter())
                {
                    m_plasmaArena.EmitShockwave(rt.CurrentPosition, 20.0f, 140.0f, 0.34f, Color{255, 240, 110, 240}, 4.0f);
                }
            }
            ProcessBossCombatOutput(m_bossCombatScratch, *mp_context);
            SyncBossEntityFromRuntime();
            break;
        }
    }
}

void StoryScene::OnPowerUpCollected(PowerUpType type)
{
    if (!IsPlasmaDreadnoughtEncounter() || !mp_context) return;
    if (m_registry.IsAlive(m_paddle) && m_registry.HasComponent<Transform2D>(m_paddle))
    {
        const Vector2f pPos = m_registry.GetComponent<Transform2D>(m_paddle).Position;
        m_plasmaArena.EmitShockwave(pPos, 16.0f, 92.0f, 0.32f, GetPowerUpColor(type), 3.4f);
        m_plasmaArena.EmitBurst(pPos, GetPowerUpColor(type), 14, 70.0f, 195.0f);
    }
}

void StoryScene::TriggerBossDefeat(GameContext& /*context*/)
{
    m_bossDefeated = true;
    AchievementManager::Get().NotifyBossDefeated();
}

// =============================================================================
// Post-Level Story Results Screen (Game Recap): Update, Layout, SFX & Rendering
// =============================================================================

StoryScene::ResultsRect StoryScene::ComputeResultsCardRect(const Vector2f& viewSize, float entranceT) const noexcept
{
    const float w = std::clamp(viewSize.X * 0.58f, 1220.0f, 1500.0f);
    const float h = std::clamp(viewSize.Y * 0.78f, 1140.0f, 1240.0f);
    const float slideOffset = (1.0f - entranceT) * 56.0f;
    return ResultsRect{viewSize.X * 0.5f, viewSize.Y * 0.5f + slideOffset, w, h};
}

StoryScene::ResultsRect StoryScene::ComputeResultsContinueButtonRect(const ResultsRect& cardRect) const noexcept
{
    const float btnW = 360.0f;
    const float btnH = 82.0f;
    const float bottomY = cardRect.Y + cardRect.H * 0.5f;
    const float btnY = bottomY - 76.0f;
    return ResultsRect{cardRect.X - 210.0f, btnY, btnW, btnH};
}

StoryScene::ResultsRect StoryScene::ComputeResultsBackButtonRect(const ResultsRect& cardRect) const noexcept
{
    const float btnW = 360.0f;
    const float btnH = 82.0f;
    const float bottomY = cardRect.Y + cardRect.H * 0.5f;
    const float btnY = bottomY - 76.0f;
    return ResultsRect{cardRect.X + 210.0f, btnY, btnW, btnH};
}

Vector2f StoryScene::ComputeResultsStarCenter(const ResultsRect& cardRect, int starIndex) const noexcept
{
    const float top = cardRect.Y - cardRect.H * 0.5f;
    const float baseY = top + 236.0f;
    const float spacing = 148.0f;
    const float arcLift = (starIndex == 1) ? -14.0f : 0.0f;
    return Vector2f{cardRect.X + static_cast<float>(starIndex - 1) * spacing, baseY + arcLift};
}

void StoryScene::SpawnResultsStarSparkles(const Vector2f& center, const Color& tint, int count)
{
    for (int i = 0; i < count; ++i)
    {
        const float angle = (static_cast<float>(i) / static_cast<float>(std::max(1, count))) * 2.0f * kPi +
                            static_cast<float>(std::rand() % 20) * 0.02f;
        const float speed = 135.0f + static_cast<float>(std::rand() % 180);
        ResultsSparkle sp{};
        sp.Pos = center;
        sp.Vel = Vector2f{std::cos(angle) * speed, std::sin(angle) * speed};
        sp.MaxLife = 0.45f + static_cast<float>(std::rand() % 25) * 0.01f;
        sp.Life = sp.MaxLife;
        sp.Size = 4.0f + static_cast<float>(std::rand() % 5);
        sp.Tint = (i % 3 == 0) ? Colors::White : tint;
        m_resultsSparkles.push_back(sp);
    }
}

void StoryScene::UpdateResultsScreen(float dt, GameContext& context)
{
    if (!m_resultsState.IsActive())
    {
        return;
    }

    const StoryResultsUpdateEvents ev = m_resultsState.Update(dt);

    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const ResultsRect cardRect = ComputeResultsCardRect(viewSize, m_resultsState.GetCardEntranceProgress());
    const ResultsRect contBtn = ComputeResultsContinueButtonRect(cardRect);
    const ResultsRect backBtn = ComputeResultsBackButtonRect(cardRect);

    // Sound Design & Sparkle Bursts for staggered animations
    if (ev.StarEarnedIndex >= 0)
    {
        const Vector2f starPos = ComputeResultsStarCenter(cardRect, ev.StarEarnedIndex);
        SpawnResultsStarSparkles(starPos, Color{255, 220, 82, 255}, 14);
    }
    if (ev.RewardRevealedIndex >= 0)
    {
        const auto& rewards = m_resultsState.GetSnapshot().Rewards;
        if (ev.RewardRevealedIndex < static_cast<int>(rewards.size()))
        {
            const float top = cardRect.Y - cardRect.H * 0.5f;
            const Vector2f rewardCenter{cardRect.X, top + 962.0f};
            SpawnResultsStarSparkles(rewardCenter, rewards[static_cast<size_t>(ev.RewardRevealedIndex)].Accent, ev.RewardIsSpecial ? 14 : 8);
        }
    }

    if (m_audioEnabled)
    {
        if (ev.PlayRevealSfx && m_resultsRevealSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsRevealSfxId, 38.0f, 1.15f);
        }
        if (ev.PlayScoreTickSfx && m_resultsScoreTickSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsScoreTickSfxId, 24.0f, ev.ScoreTickPitch);
        }
        if (ev.PlayScoreCompleteSfx && m_resultsObjCheckSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsObjCheckSfxId, 44.0f, 1.24f);
        }
        if (ev.PlayNewRecordSfx && m_resultsAllStarsSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsAllStarsSfxId, 48.0f, 1.15f);
        }
        if (ev.ObjectiveValidatedIndex >= 0 && m_resultsObjCheckSfxId != 0)
        {
            const float pitch = 1.00f + static_cast<float>(ev.ObjectiveValidatedIndex) * 0.12f;
            context.Audio.PlaySfx(m_resultsObjCheckSfxId, 46.0f, pitch);
        }
        if (ev.StarEarnedIndex >= 0 && m_resultsStarSfxId != 0)
        {
            const float pitch = 0.96f + static_cast<float>(ev.StarEarnedIndex) * 0.16f;
            context.Audio.PlaySfx(m_resultsStarSfxId, 66.0f, pitch);
        }
        if (ev.PlayAllStarsFanfare && m_resultsAllStarsSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsAllStarsSfxId, 58.0f, 1.04f);
        }
        if (ev.RewardRevealedIndex >= 0)
        {
            if (ev.RewardIsSpecial && m_resultsAllStarsSfxId != 0)
            {
                context.Audio.PlaySfx(m_resultsAllStarsSfxId, 56.0f, 1.12f);
            }
            else if (m_repairSfxId != 0)
            {
                context.Audio.PlaySfx(m_repairSfxId, 52.0f, 1.05f + 0.08f * static_cast<float>(ev.RewardRevealedIndex));
            }
        }
    }

    // Update celebration sparkle particles
    for (auto it = m_resultsSparkles.begin(); it != m_resultsSparkles.end(); )
    {
        it->Pos += it->Vel * dt;
        it->Vel *= std::max(0.0f, 1.0f - dt * 2.8f);
        it->Life -= dt;
        if (it->Life <= 0.0f) it = m_resultsSparkles.erase(it);
        else ++it;
    }

    if (!m_resultsState.AreButtonsInteractive() || m_returningToMap || m_resultsState.IsContinueRequested())
    {
        return;
    }

    auto triggerContinue = [&]() {
        if (m_audioEnabled && m_resultsContinueSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsContinueSfxId, 72.0f, 1.02f);
        }
        if (HasNextLevel())
        {
            m_resultsState.RequestContinue();
        }
        else
        {
            m_resultsState.RequestBack();
            ReturnToStoryMap();
        }
    };

    auto triggerBack = [&]() {
        if (m_audioEnabled && m_resultsBackSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsBackSfxId, 64.0f, 0.94f);
        }
        m_resultsState.RequestBack();
        ReturnToStoryMap();
    };

    if (context.Input.IsMenuCancelTriggered() || context.Input.IsJoystickButtonPress(0, 1))
    {
        triggerBack();
        return;
    }

    if (context.Input.IsKeyPress(KeyCode::Left) || context.Input.IsKeyPress(KeyCode::A) ||
        context.Input.IsKeyPress(KeyCode::Right) || context.Input.IsKeyPress(KeyCode::D) ||
        context.Input.IsKeyPress(KeyCode::Tab) ||
        context.Input.IsJoystickButtonPress(0, 100) || context.Input.IsJoystickButtonPress(0, 101))
    {
        m_resultsState.SetFocusedButton(m_resultsState.GetFocusedButton() == 0 ? 1 : 0);
        if (m_audioEnabled && m_resultsHoverSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsHoverSfxId, 42.0f, 1.08f);
        }
    }

    if (context.Input.IsKeyPress(KeyCode::Enter) || context.Input.IsKeyPress(KeyCode::Space) ||
        context.Input.IsJoystickButtonPress(0, 0))
    {
        if (!m_resultsState.IsRevealComplete())
        {
            m_resultsState.FastForwardReveal();
            if (m_audioEnabled && m_resultsBackSfxId != 0)
            {
                context.Audio.PlaySfx(m_resultsBackSfxId, 48.0f, 1.15f);
            }
            return;
        }

        if (m_resultsState.GetFocusedButton() == 0) triggerContinue();
        else triggerBack();
        return;
    }

    auto [mx, my] = context.Input.GetMousePosition();
    const Vector2f mousePos{mx, my};
    const bool prevContHover = m_resultsContinueHovered;
    const bool prevBackHover = m_resultsBackHovered;

    m_resultsContinueHovered = contBtn.Contains(mousePos);
    m_resultsBackHovered = backBtn.Contains(mousePos);

    if (m_resultsContinueHovered) m_resultsState.SetFocusedButton(0);
    else if (m_resultsBackHovered) m_resultsState.SetFocusedButton(1);

    if (((m_resultsContinueHovered && !prevContHover) || (m_resultsBackHovered && !prevBackHover)) &&
        m_audioEnabled && m_resultsHoverSfxId != 0)
    {
        context.Audio.PlaySfx(m_resultsHoverSfxId, 42.0f, 1.12f);
    }

    if (context.Input.IsMouseButtonPress(MouseButton::Left))
    {
        if (m_resultsContinueHovered)
        {
            triggerContinue();
            return;
        }
        if (m_resultsBackHovered)
        {
            triggerBack();
            return;
        }
        if (!m_resultsState.IsRevealComplete())
        {
            m_resultsState.FastForwardReveal();
            if (m_audioEnabled && m_resultsBackSfxId != 0)
            {
                context.Audio.PlaySfx(m_resultsBackSfxId, 45.0f, 1.15f);
            }
        }
    }
}

void StoryScene::DrawResultsStar(GameContext& context, const Vector2f& center, float radius,
                                 const Color& fillCol, const Color& outlineCol) const
{
    if (radius <= 0.5f) return;

    const float innerR = radius * 0.45f;
    Vector2f pts[10];
    for (int i = 0; i < 10; ++i)
    {
        const float angle = -kPi * 0.5f + static_cast<float>(i) * (kPi / 5.0f);
        const float r = (i % 2 == 0) ? radius : innerR;
        pts[i] = Vector2f{center.X + std::cos(angle) * r, center.Y + std::sin(angle) * r};
    }

    if (fillCol.a > 0)
    {
        std::vector<Vertex> tris;
        tris.reserve(30);
        for (int i = 0; i < 10; ++i)
        {
            const Vector2f& a = pts[i];
            const Vector2f& b = pts[(i + 1) % 10];
            tris.push_back(Vertex{center.X, center.Y, fillCol, 0.0f, 0.0f});
            tris.push_back(Vertex{a.X, a.Y, fillCol, 0.0f, 0.0f});
            tris.push_back(Vertex{b.X, b.Y, fillCol, 0.0f, 0.0f});
        }
        context.Render.DrawVertices(tris, PrimitiveType::Triangles);
    }

    if (outlineCol.a > 0)
    {
        for (int i = 0; i < 10; ++i)
        {
            context.Render.DrawLine(pts[i], pts[(i + 1) % 10], outlineCol, 2.2f);
        }
    }
}

void StoryScene::DrawResultsCheckmark(GameContext& context, const Vector2f& center, float scale, const Color& color) const
{
    const Vector2f p1{center.X - 8.5f * scale, center.Y + 0.5f * scale};
    const Vector2f p2{center.X - 2.0f * scale, center.Y + 7.5f * scale};
    const Vector2f p3{center.X + 9.5f * scale, center.Y - 6.5f * scale};
    context.Render.DrawLine(p1, p2, color, 3.2f * scale);
    context.Render.DrawLine(p2, p3, color, 3.2f * scale);
}

void StoryScene::DrawResultsCross(GameContext& context, const Vector2f& center, float scale, const Color& color) const
{
    const float r = 6.5f * scale;
    context.Render.DrawLine(Vector2f{center.X - r, center.Y - r}, Vector2f{center.X + r, center.Y + r}, color, 2.4f * scale);
    context.Render.DrawLine(Vector2f{center.X + r, center.Y - r}, Vector2f{center.X - r, center.Y + r}, color, 2.4f * scale);
}

void StoryScene::RenderResultsScreen(GameContext& context) const
{
    if (!m_resultsState.IsActive())
    {
        return;
    }

    const auto& snap = m_resultsState.GetSnapshot();
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float backdropT = m_resultsState.GetBackdropProgress();
    const float entranceT = m_resultsState.GetCardEntranceProgress();
    const uint8_t cardAlpha = static_cast<uint8_t>(std::clamp(entranceT * 255.0f, 0.0f, 255.0f));

    // 1. Clean darkened backdrop
    context.Render.DrawRectangle(viewSize.X, viewSize.Y,
                                 Transform2D{Vector2f{viewSize.X * 0.5f, viewSize.Y * 0.5f}},
                                 Color{6, 9, 18, static_cast<uint8_t>(backdropT * 224.0f)});

    const ResultsRect cardRect = ComputeResultsCardRect(viewSize, entranceT);
    const ResultsRect contBtn = ComputeResultsContinueButtonRect(cardRect);
    const ResultsRect backBtn = ComputeResultsBackButtonRect(cardRect);

    const float left = cardRect.X - cardRect.W * 0.5f;
    const float right = cardRect.X + cardRect.W * 0.5f;
    const float top = cardRect.Y - cardRect.H * 0.5f;
    const float padX = 68.0f;
    const float contentW = cardRect.W - padX * 2.0f;

    // 2. Main Bespoke Retro Arcade Results Frame (soft drop shadow is integrated into the PNG!)
    if (m_uiRecapFrameTexId != 0)
    {
        const float sx = (cardRect.W + 32.0f) / 920.0f;
        const float sy = (cardRect.H + 32.0f) / 660.0f;
        SpriteComponent frameSp{m_uiRecapFrameTexId, Color{255, 255, 255, cardAlpha}};
        context.Render.DrawSprite(frameSp, Transform2D{Vector2f{cardRect.X, cardRect.Y}, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
    }
    else
    {
        context.Render.DrawRectangle(cardRect.W, cardRect.H,
                                     Transform2D{Vector2f{cardRect.X, cardRect.Y}},
                                     Color{14, 19, 32, static_cast<uint8_t>(entranceT * 252.0f)});
        context.Render.DrawRectangleOutline(cardRect.W, cardRect.H,
                                            Transform2D{Vector2f{cardRect.X, cardRect.Y}},
                                            WithAlpha(snap.PrimaryAccent, static_cast<uint8_t>(entranceT * 210.0f)), 2.5f);
    }

    // 3. Header: Status Banner + Completed Level Name
    const std::string statusTag = snap.IsCampaignFinal
                                      ? "CAMPAIGN COMPLETE"
                                      : (snap.IsBossNode ? "BOSS DEFEATED" : "STAGE COMPLETE");
    const std::string headerSubtitle = snap.SectorName + "   -   " + statusTag;
    context.Render.DrawTextCentered(headerSubtitle, m_bodyFontId, 23.0f,
                                    Transform2D{Vector2f{cardRect.X, top + 48.0f}},
                                    WithAlpha(snap.PrimaryAccent, cardAlpha));

    const std::string levelTitle = snap.NodeCode + "   " + snap.NodeName;
    context.Render.DrawTextCentered(levelTitle, m_fontId, 66.0f,
                                    Transform2D{Vector2f{cardRect.X, top + 108.0f}},
                                    Color{245, 250, 255, cardAlpha});

    context.Render.DrawRectangle(contentW, 2.0f,
                                 Transform2D{Vector2f{cardRect.X, top + 160.0f}},
                                 Color{48, 64, 96, static_cast<uint8_t>(entranceT * 215.0f)});

    // 4. Progressive Star Showcase Band + New Star Record / 100% Perfect badge
    for (int i = 0; i < 3; ++i)
    {
        const Vector2f starPos = ComputeResultsStarCenter(cardRect, i);
        const float fillT = m_resultsState.GetStarFillProgress(i);
        const float popScale = m_resultsState.GetStarPopScale(i);
        const float ringT = m_resultsState.GetStarRingProgress(i);
        const float baseR = (i == 1) ? 54.0f : 46.0f;

        if (m_uiStarEmptyTexId != 0)
        {
            const float sc = (baseR * 2.55f) / 128.0f;
            SpriteComponent emptySp{m_uiStarEmptyTexId, Color{255, 255, 255, static_cast<uint8_t>(entranceT * 255.0f)}};
            context.Render.DrawSprite(emptySp, Transform2D{starPos, 0.0f, Vector2f{sc, sc}}, BlendMode::Alpha);
        }
        else
        {
            DrawResultsStar(context, starPos, baseR,
                            Color{20, 26, 42, static_cast<uint8_t>(entranceT * 230.0f)},
                            Color{86, 100, 130, static_cast<uint8_t>(entranceT * 215.0f)});
        }

        if (ringT > 0.001f)
        {
            const float ringR = baseR * 0.9f + ringT * 66.0f;
            const uint8_t ringA = static_cast<uint8_t>((1.0f - ringT) * 235.0f);
            context.Render.DrawCircleOutline(ringR, Transform2D{starPos}, Color{255, 224, 92, ringA}, 4.0f);
        }

        if (fillT > 0.001f && popScale > 0.01f)
        {
            const float drawR = baseR * popScale;
            const uint8_t fillA = static_cast<uint8_t>(std::clamp(fillT * 255.0f, 0.0f, 255.0f));
            if (m_uiStarFilledTexId != 0)
            {
                const float sc = (drawR * 2.55f) / 128.0f;
                SpriteComponent fillSp{m_uiStarFilledTexId, Color{255, 255, 255, fillA}};
                context.Render.DrawSprite(fillSp, Transform2D{starPos, 0.0f, Vector2f{sc, sc}}, BlendMode::Alpha);
            }
            else
            {
                DrawResultsStar(context, starPos, drawR,
                                Color{255, 214, 58, fillA},
                                Color{255, 248, 190, fillA});
                DrawResultsStar(context, starPos, drawR * 0.48f,
                                Color{255, 248, 200, static_cast<uint8_t>(fillA * 0.7f)},
                                Color{0, 0, 0, 0});
            }
        }
    }

    if (m_resultsState.ShouldShowNewStarRecordBadge())
    {
        const std::string starBadge = (snap.StarEval.EarnedStars >= 3) ? "100% PERFECT" : "NEW STAR RECORD";
        const float badgeX = cardRect.X + 310.0f;
        const float badgeY = top + 236.0f;
        context.Render.DrawRectangle(190.0f, 38.0f, Transform2D{Vector2f{badgeX, badgeY}}, Color{58, 46, 12, 242});
        context.Render.DrawRectangleOutline(190.0f, 38.0f, Transform2D{Vector2f{badgeX, badgeY}}, Color{255, 218, 72, 250}, 2.0f);
        context.Render.DrawTextCentered(starBadge, m_bodyFontId, 18.0f,
                                        Transform2D{Vector2f{badgeX, badgeY - 1.0f}},
                                        Color{255, 236, 125, 255});
    }

    // 5. Progressive Score Counter + NEW BEST (+delta) badge
    const float scoreLabelY = top + 314.0f;
    const float scoreValY = top + 374.0f;
    context.Render.DrawTextCentered("SCORE", m_bodyFontId, 20.0f,
                                    Transform2D{Vector2f{cardRect.X, scoreLabelY}},
                                    Color{174, 194, 226, cardAlpha});

    const std::string scoreStr = StoryResultsState::FormatScore(m_resultsState.GetDisplayedScore());
    const float scoreScale = m_resultsState.GetScorePopScale();
    context.Render.DrawTextCentered(scoreStr, m_fontId, 84.0f,
                                    Transform2D{Vector2f{cardRect.X, scoreValY}, 0.0f, Vector2f{scoreScale, scoreScale}},
                                    Color{255, 255, 255, cardAlpha});

    if (m_resultsState.ShouldShowNewBestBadge())
    {
        const Vector2f scoreSz = context.Render.GetTextSize(scoreStr, m_fontId, 84.0f);
        std::string bestLabel = "NEW BEST";
        if (snap.ScoreImprovement > 0)
        {
            bestLabel += "  +" + StoryResultsState::FormatScore(snap.ScoreImprovement);
        }
        const Vector2f bSz = context.Render.GetTextSize(bestLabel, m_bodyFontId, 19.0f);
        const float pillW = std::max(150.0f, bSz.X + 32.0f);
        const float badgeCX = cardRect.X + scoreSz.X * 0.5f + 26.0f + pillW * 0.5f;
        context.Render.DrawRectangle(pillW, 40.0f, Transform2D{Vector2f{badgeCX, scoreValY - 2.0f}}, Color{58, 46, 12, 245});
        context.Render.DrawRectangleOutline(pillW, 40.0f, Transform2D{Vector2f{badgeCX, scoreValY - 2.0f}}, Color{255, 218, 72, 250}, 2.0f);
        context.Render.DrawTextCentered(bestLabel, m_bodyFontId, 19.0f,
                                        Transform2D{Vector2f{badgeCX, scoreValY - 3.0f}},
                                        Color{255, 232, 115, 255});
    }

    // 6. Staggered Secondary Run Stats Row (4 tiles)
    const float statsTopY = top + 438.0f;
    const float statH = 92.0f;
    const float statGap = 18.0f;
    const float statW = (contentW - statGap * 3.0f) * 0.25f;

    struct StatTileInfo
    {
        std::string Label;
        std::string Value;
        Color       Accent;
    };

    const int hullPct = static_cast<int>(std::round(snap.DurabilityRatio * 100.0f));
    const std::array<StatTileInfo, 4> statTiles = {{
        {"CLEAR TIME", StoryResultsState::FormatDuration(snap.ClearTimeSeconds), snap.PrimaryAccent},
        {"LIVES LEFT", std::to_string(snap.RemainingLives) + " / 3", snap.RemainingLives >= 3 ? Color{72, 230, 152, 255} : Color{255, 210, 82, 255}},
        {"HULL", std::to_string(hullPct) + "%", hullPct >= 70 ? Color{72, 230, 152, 255} : (hullPct >= 35 ? Color{255, 210, 82, 255} : Color{255, 110, 105, 255})},
        {"MAX COMBO", "x" + std::to_string(std::max<uint32_t>(1, snap.MaxCombo)), Color{255, 185, 78, 255}}
    }};

    for (int i = 0; i < 4; ++i)
    {
        const float t = m_resultsState.GetStatRevealProgress(i);
        if (t <= 0.001f) continue;

        const float yShift = (1.0f - t) * 18.0f;
        const uint8_t a = static_cast<uint8_t>(t * 255.0f);
        const float tileCX = left + padX + statW * 0.5f + static_cast<float>(i) * (statW + statGap);
        const float tileCY = statsTopY + statH * 0.5f + yShift;

        context.Render.DrawRectangle(statW, statH, Transform2D{Vector2f{tileCX, tileCY}}, Color{20, 28, 46, static_cast<uint8_t>(t * 244.0f)});
        context.Render.DrawRectangleOutline(statW, statH, Transform2D{Vector2f{tileCX, tileCY}}, Color{58, 76, 112, static_cast<uint8_t>(t * 210.0f)}, 1.8f);
        context.Render.DrawTextCentered(statTiles[static_cast<size_t>(i)].Label, m_bodyFontId, 18.0f,
                                        Transform2D{Vector2f{tileCX, tileCY - 20.0f}},
                                        Color{166, 186, 218, a});
        context.Render.DrawTextCentered(statTiles[static_cast<size_t>(i)].Value, m_fontId, 40.0f,
                                        Transform2D{Vector2f{tileCX, tileCY + 17.0f}},
                                        WithAlpha(statTiles[static_cast<size_t>(i)].Accent, a));
    }

    // 7. Staggered Star Objectives Progress List
    const float objHeaderY = top + 550.0f;
    context.Render.DrawText("OBJECTIVES", m_fontId, 34.0f,
                            Transform2D{Vector2f{left + padX, objHeaderY}},
                            WithAlpha(snap.PrimaryAccent, cardAlpha));

    const float objStartY = top + 596.0f;
    const float objH = 74.0f;
    const float objGap = 12.0f;

    for (int i = 0; i < 3; ++i)
    {
        const float revT = m_resultsState.GetObjectiveRevealProgress(i);
        const float checkT = m_resultsState.GetObjectiveCheckProgress(i);
        const bool validated = m_resultsState.IsObjectiveValidatedVisible(i);
        const auto& cond = snap.StarConditions[static_cast<size_t>(i)];

        const float rowCY = objStartY + static_cast<float>(i) * (objH + objGap) + objH * 0.5f;
        const float xSlide = (1.0f - revT) * 28.0f;
        const uint8_t rowA = static_cast<uint8_t>(std::clamp((0.28f + 0.72f * revT) * entranceT * 255.0f, 0.0f, 255.0f));

        const Color rowBg = validated
                                ? Color{22, 42, 40, static_cast<uint8_t>(rowA * 0.96f)}
                                : Color{18, 24, 40, static_cast<uint8_t>(rowA * 0.92f)};
        const Color rowBorder = validated
                                    ? Color{72, 224, 148, rowA}
                                    : Color{52, 66, 96, static_cast<uint8_t>(rowA * 0.85f)};

        context.Render.DrawRectangle(contentW, objH, Transform2D{Vector2f{cardRect.X + xSlide, rowCY}}, rowBg);
        context.Render.DrawRectangleOutline(contentW, objH, Transform2D{Vector2f{cardRect.X + xSlide, rowCY}}, rowBorder, validated ? 2.2f : 1.6f);

        if (validated && revT < 0.99f)
        {
            const uint8_t flashA = static_cast<uint8_t>((1.0f - revT) * 70.0f);
            context.Render.DrawRectangle(contentW, objH, Transform2D{Vector2f{cardRect.X + xSlide, rowCY}}, Color{100, 255, 175, flashA});
        }

        const float starBadgeCX = left + padX + 54.0f + xSlide;
        const float miniSpacing = 22.0f;
        const float miniStartX = starBadgeCX - static_cast<float>(cond.StarIndex - 1) * (miniSpacing * 0.5f);
        for (int k = 0; k < cond.StarIndex; ++k)
        {
            DrawResultsStar(context, Vector2f{miniStartX + static_cast<float>(k) * miniSpacing, rowCY}, 9.5f,
                            validated ? Color{255, 215, 65, rowA} : Color{115, 128, 156, static_cast<uint8_t>(rowA * 0.75f)},
                            validated ? Color{255, 245, 175, rowA} : Color{155, 168, 198, static_cast<uint8_t>(rowA * 0.85f)});
        }

        const float textX = left + padX + 118.0f + xSlide;
        context.Render.DrawText(cond.Title, m_bodyFontId, 21.0f,
                                Transform2D{Vector2f{textX, rowCY - 25.0f}},
                                validated ? Color{238, 255, 245, rowA} : Color{216, 226, 244, rowA});
        context.Render.DrawText(cond.Description, m_bodyFontId, 18.0f,
                                Transform2D{Vector2f{textX, rowCY + 2.0f}},
                                validated ? Color{170, 232, 198, rowA} : Color{162, 176, 204, rowA});

        const Vector2f iconCenter{right - padX - 40.0f + xSlide, rowCY};
        if (validated)
        {
            const float scale = std::max(0.1f, checkT);
            context.Render.DrawCircle(20.0f * scale, Transform2D{iconCenter}, Color{46, 186, 118, rowA});
            DrawResultsCheckmark(context, iconCenter, scale, Color{255, 255, 255, rowA});
        }
        else if (revT >= 0.85f)
        {
            context.Render.DrawCircle(18.0f, Transform2D{iconCenter}, Color{26, 30, 44, rowA});
            context.Render.DrawCircleOutline(18.0f, Transform2D{iconCenter}, Color{96, 106, 134, rowA}, 1.8f);
            DrawResultsCross(context, iconCenter, 0.9f, Color{138, 148, 176, rowA});
        }
        else
        {
            context.Render.DrawCircleOutline(18.0f, Transform2D{iconCenter}, Color{72, 86, 118, static_cast<uint8_t>(rowA * 0.7f)}, 1.8f);
        }
    }

    // 8. Staggered Per-Reward Cards (each reward pops in with visual & audio feedback!)
    const float rewardsLabelY = top + 868.0f;
    const float rewardsRowY = top + 936.0f;
    if (!snap.Rewards.empty())
    {
        context.Render.DrawText("REWARDS", m_fontId, 30.0f,
                                Transform2D{Vector2f{left + padX, rewardsLabelY}},
                                Color{255, 224, 118, cardAlpha});

        const int count = static_cast<int>(snap.Rewards.size());
        const float rGap = 16.0f;
        const float rW = (contentW - rGap * static_cast<float>(count - 1)) / static_cast<float>(count);
        const float rH = 68.0f;

        for (int i = 0; i < count; ++i)
        {
            const float revT = m_resultsState.GetRewardRevealProgress(i);
            if (revT <= 0.005f) continue;

            const auto& item = snap.Rewards[static_cast<size_t>(i)];
            const float pop = m_resultsState.GetRewardPopScale(i);
            const uint8_t rA = static_cast<uint8_t>(std::clamp(revT * 255.0f, 0.0f, 255.0f));
            const float cx = left + padX + rW * 0.5f + static_cast<float>(i) * (rW + rGap);
            const float drawW = rW * pop;
            const float drawH = rH * pop;

            const Color bg = item.IsSpecialUnlock
                                 ? ScaleColor(item.Accent, 0.20f, static_cast<uint8_t>(revT * 246.0f))
                                 : Color{24, 28, 44, static_cast<uint8_t>(revT * 242.0f)};
            context.Render.DrawRectangle(drawW, drawH, Transform2D{Vector2f{cx, rewardsRowY}}, bg);
            context.Render.DrawRectangleOutline(drawW, drawH, Transform2D{Vector2f{cx, rewardsRowY}},
                                                WithAlpha(item.Accent, rA), item.IsSpecialUnlock ? 2.4f : 1.8f);
            if (revT < 0.95f)
            {
                context.Render.DrawRectangle(drawW, drawH, Transform2D{Vector2f{cx, rewardsRowY}},
                                             WithAlpha(item.Accent, static_cast<uint8_t>((1.0f - revT) * 90.0f)));
            }
            const float fontSize = (count >= 4) ? 16.5f : 19.0f;
            context.Render.DrawTextCentered(item.Label, m_bodyFontId, fontSize,
                                            Transform2D{Vector2f{cx, rewardsRowY - 1.0f}},
                                            WithAlpha(item.IsSpecialUnlock ? Colors::White : item.Accent, rA));
        }
    }

    // Celebratory star & reward sparkles
    for (const auto& sp : m_resultsSparkles)
    {
        const float a = std::clamp(sp.Life / std::max(0.01f, sp.MaxLife), 0.0f, 1.0f);
        context.Render.DrawCircle(sp.Size * (0.4f + 0.6f * a), Transform2D{sp.Pos},
                                  WithAlpha(sp.Tint, static_cast<uint8_t>(a * 245.0f)));
    }

    // 9. Action Buttons: CONTINUE & BACK
    const float btnAlphaF = m_resultsState.GetButtonsAlpha();
    if (btnAlphaF > 0.01f)
    {
        const uint8_t btnA = static_cast<uint8_t>(btnAlphaF * 255.0f);
        const bool contFocused = (m_resultsState.GetFocusedButton() == 0) || m_resultsContinueHovered;
        const bool backFocused = (m_resultsState.GetFocusedButton() == 1) || m_resultsBackHovered;

        context.Render.DrawRectangle(contentW, 2.0f,
                                     Transform2D{Vector2f{cardRect.X, contBtn.Y - contBtn.H * 0.5f - 24.0f}},
                                     Color{48, 64, 96, static_cast<uint8_t>(btnAlphaF * 200.0f)});

        // CONTINUE button (bespoke arcade primary button sprite)
        const float contLift = contFocused ? -3.0f : 0.0f;
        const uint32_t contTex = contFocused ? m_uiBtnPrimaryHoverTexId : m_uiBtnPrimaryTexId;
        if (contTex != 0)
        {
            const float sx = (contBtn.W + 20.0f) / 320.0f;
            const float sy = (contBtn.H + 20.0f) / 84.0f;
            SpriteComponent btnSp{contTex, Color{255, 255, 255, btnA}};
            context.Render.DrawSprite(btnSp, Transform2D{Vector2f{contBtn.X, contBtn.Y + contLift}, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
        }
        else
        {
            context.Render.DrawRectangle(contBtn.W, contBtn.H, Transform2D{Vector2f{contBtn.X, contBtn.Y + contLift}}, WithAlpha(snap.PrimaryAccent, btnA));
        }
        context.Render.DrawTextCentered("CONTINUE", m_fontId, 44.0f,
                                        Transform2D{Vector2f{contBtn.X, contBtn.Y + contLift - 2.0f}},
                                        Color{255, 255, 255, btnA});

        // BACK button (bespoke secondary button sprite)
        const float backLift = backFocused ? -3.0f : 0.0f;
        const uint32_t backTex = backFocused ? m_uiBtnSecondaryHoverTexId : m_uiBtnSecondaryTexId;
        if (backTex != 0)
        {
            const float sx = (backBtn.W + 20.0f) / 320.0f;
            const float sy = (backBtn.H + 20.0f) / 84.0f;
            SpriteComponent btnSp{backTex, Color{255, 255, 255, btnA}};
            context.Render.DrawSprite(btnSp, Transform2D{Vector2f{backBtn.X, backBtn.Y + backLift}, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
        }
        else
        {
            context.Render.DrawRectangle(backBtn.W, backBtn.H, Transform2D{Vector2f{backBtn.X, backBtn.Y + backLift}}, Color{24, 32, 50, btnA});
        }
        context.Render.DrawTextCentered("BACK", m_fontId, 44.0f,
                                        Transform2D{Vector2f{backBtn.X, backBtn.Y + backLift - 2.0f}},
                                        Color{255, 255, 255, btnA});
    }
}

void StoryScene::ResetTurretsAndProjectiles()
{
    m_triangleProjectiles.clear();
    for (Entity b : m_bossBullets)
    {
        if (m_registry.IsAlive(b))
        {
            m_registry.DestroyEntityDeferred(b);
        }
    }
    m_bossBullets.clear();
    m_bossUltimatePlasmaOrbs.clear();
    m_bossPlasmaOverlayTimer = 0.0f;

    if (m_bossEntity != NULL_ENTITY && m_registry.IsAlive(m_bossEntity) &&
        m_registry.HasComponent<BossComponent>(m_bossEntity))
    {
        m_registry.GetComponent<BossComponent>(m_bossEntity).LaserBeams.clear();
    }

    float stagger = 0.0f;
    for (auto& tb : m_turretBricks)
    {
        tb.ShootTimer = std::max(tb.Cooldown, 2.2f) + stagger;
        stagger += 0.45f;
        if (m_registry.IsAlive(tb.EntityId) && m_registry.HasComponent<SpriteComponent>(tb.EntityId))
        {
            m_registry.GetComponent<SpriteComponent>(tb.EntityId).Tint = tb.BaseTint;
        }
    }
}

void StoryScene::UpdateTurretBricks(float dt, GameContext& context)
{
    if (IsCountdownActive() || IsPaddleExploding() || IsBallDying() || IsBallAttached())
    {
        return;
    }
    for (auto it = m_turretBricks.begin(); it != m_turretBricks.end(); )
    {
        if (!m_registry.IsAlive(it->EntityId) || !m_registry.HasComponent<BrickComponent>(it->EntityId) ||
            m_registry.GetComponent<BrickComponent>(it->EntityId).HitPoints == 0)
        {
            it = m_turretBricks.erase(it);
            continue;
        }

        if (m_registry.GetComponent<BrickComponent>(it->EntityId).IsDescending)
        {
            ++it;
            continue;
        }

        it->ShootTimer -= dt;

        if (it->ShootTimer <= 0.45f && m_registry.HasComponent<Transform2D>(it->EntityId))
        {
            const float pulse = 0.5f + 0.5f * std::sin(it->ShootTimer * 30.0f);
            if (m_registry.HasComponent<SpriteComponent>(it->EntityId))
            {
                m_registry.GetComponent<SpriteComponent>(it->EntityId).Tint = Color{
                    255,
                    static_cast<uint8_t>(std::min(255.0f, static_cast<float>(it->BaseTint.g) + 140.0f * pulse)),
                    static_cast<uint8_t>(std::min(255.0f, static_cast<float>(it->BaseTint.b) + 140.0f * pulse)),
                    255
                };
            }
        }

        if (it->ShootTimer <= 0.0f)
        {
            it->ShootTimer = it->Cooldown;

            if (m_registry.HasComponent<Transform2D>(it->EntityId))
            {
                const auto& bTrans = m_registry.GetComponent<Transform2D>(it->EntityId);
                const Vector2f spawnPos{bTrans.Position.X, bTrans.Position.Y + 18.0f};

                TriangleProjectile proj;
                proj.Position = spawnPos;
                proj.Velocity = Vector2f{0.0f, 210.0f + static_cast<float>(m_currentChapterIndex) * 20.0f};
                proj.Size = 16.0f;
                proj.Damage = 32.0f;
                proj.Tint = it->BaseTint;
                m_triangleProjectiles.push_back(proj);

                SpawnExplosionParticles(spawnPos, it->BaseTint, 12);
                if (m_audioEnabled && m_bossLaserSfxId != 0)
                {
                    context.Audio.PlaySfx(m_bossLaserSfxId, 55.0f, 1.45f);
                }
            }

            if (m_registry.HasComponent<SpriteComponent>(it->EntityId))
            {
                m_registry.GetComponent<SpriteComponent>(it->EntityId).Tint = it->BaseTint;
            }
        }

        ++it;
    }
}

void StoryScene::UpdateTriangleProjectiles(float dt, GameContext& context)
{
    if (m_triangleProjectiles.empty()) return;
    if (IsCountdownActive() || IsPaddleExploding() || IsBallDying())
    {
        return;
    }

    const bool hasPaddle = m_registry.IsAlive(m_paddle) && !IsPaddleExploding() &&
                           m_registry.HasComponent<Transform2D>(m_paddle) &&
                           m_registry.HasComponent<BoxCollider>(m_paddle);

    Vector2f paddlePos{0.0f, 350.0f};
    Vector2f halfSize{60.0f, 10.0f};
    if (hasPaddle)
    {
        const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
        const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
        paddlePos = pTrans.Position;
        halfSize = pCol.GetEffectiveSize(pTrans.Scale) * 0.5f;
    }

    for (auto it = m_triangleProjectiles.begin(); it != m_triangleProjectiles.end(); )
    {
        it->Position += it->Velocity * dt;

        if (it->Position.Y > 450.0f)
        {
            it = m_triangleProjectiles.erase(it);
            continue;
        }

        if (hasPaddle && !IsPaddleExploding())
        {
            const float projW = it->Size * 0.75f;
            const float projH = it->Size * 0.85f;

            const bool hitX = (it->Position.X + projW >= paddlePos.X - halfSize.X) &&
                              (it->Position.X - projW <= paddlePos.X + halfSize.X);
            const bool hitY = (it->Position.Y + projH >= paddlePos.Y - halfSize.Y) &&
                              (it->Position.Y - projH <= paddlePos.Y + halfSize.Y + 6.0f);

            if (hitX && hitY)
            {
                const Vector2f impactPos = it->Position;
                const float dmg = it->Damage;
                it = m_triangleProjectiles.erase(it);

                DamagePaddle(dmg, impactPos, context);
                if (IsPaddleExploding())
                {
                    return;
                }
                continue;
            }
        }

        ++it;
    }
}

void StoryScene::OnPaddleShattered(GameContext& /*context*/)
{
    ResetTurretsAndProjectiles();
    if (IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.ResetCombatTransientState();
        // If player loses a life during the 1-HP Final Stand (before floor crash), cleanly replay the Final Stand!
        auto& rt = m_bossFsm.GetRuntime();
        if (m_bossFsm.GetCurrentStateId() == BossBehaviorState::Defeated && !rt.DefeatCinematicComplete && rt.CurrentHealth > 0.0f)
        {
            rt.DefeatTimer = 0.0f;
            rt.SubStage = 0;
            rt.HostileBumpersActive = true;
            rt.IsChargingDive = false;
            rt.ChargeTelegraphActive = false;
            rt.CurrentPosition = rt.BasePosition;
        }
    }
}

void StoryScene::OnLifeLost(GameContext& /*context*/)
{
    ResetTurretsAndProjectiles();
    if (IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.ResetCombatTransientState();
        auto& rt = m_bossFsm.GetRuntime();
        if (m_bossFsm.GetCurrentStateId() == BossBehaviorState::Defeated && !rt.DefeatCinematicComplete && rt.CurrentHealth > 0.0f)
        {
            rt.DefeatTimer = 0.0f;
            rt.SubStage = 0;
            rt.HostileBumpersActive = true;
            rt.IsChargingDive = false;
            rt.ChargeTelegraphActive = false;
            rt.CurrentPosition = rt.BasePosition;
        }
    }
}

void StoryScene::CheckHazardPaddleCollisions(GameContext& context)
{
    if (IsPaddleExploding() || !m_registry.IsAlive(m_paddle)) return;
    if (!m_registry.HasComponent<Transform2D>(m_paddle) || !m_registry.HasComponent<BoxCollider>(m_paddle) ||
        !m_registry.HasComponent<PaddleDurabilityComponent>(m_paddle))
        return;

    const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
    const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);

    m_registry.View<Transform2D, HazardZoneComponent>([&](Entity, const Transform2D& hTrans, HazardZoneComponent& hComp)
    {
        if (!hComp.IsActive || IsPaddleExploding()) return;
        const float dx = std::abs(pTrans.Position.X - hTrans.Position.X);
        const float dy = std::abs(pTrans.Position.Y - hTrans.Position.Y);
        if (dx < (hComp.Size.X * 0.5f + pCol.GetEffectiveSize(pTrans.Scale).X * 0.5f) &&
            dy < (hComp.Size.Y * 0.5f + pCol.GetEffectiveSize(pTrans.Scale).Y * 0.5f))
        {
            DamagePaddle(14.0f, pTrans.Position, context);
        }
    });

    if (IsPaddleExploding()) return;

    if (mp_eventSystem)
    {
        for (Entity proj : mp_eventSystem->GetActiveProjectiles())
        {
            if (IsPaddleExploding()) break;
            if (!m_registry.IsAlive(proj) || !m_registry.HasComponent<Transform2D>(proj) ||
                !m_registry.HasComponent<CircleCollider>(proj) || !m_registry.HasComponent<EnvironmentalProjectileComponent>(proj))
                continue;

            const auto& epc = m_registry.GetComponent<EnvironmentalProjectileComponent>(proj);
            if (epc.IsDeflected) continue;

            const auto& mTrans = m_registry.GetComponent<Transform2D>(proj);
            const auto& mCol = m_registry.GetComponent<CircleCollider>(proj);

            if (Physics::IntersectCircleAABB(mCol, mTrans, pCol, pTrans).IsColliding)
            {
                DamagePaddle(22.0f, mTrans.Position, context);
            }
        }
    }
}

void StoryScene::HandleBrickCollision(Entity entity, Entity ballEntity, bool isLaser, bool isExplosion, int damage)
{
    GameScene::HandleBrickCollision(entity, ballEntity, isLaser, isExplosion, damage);
}

void StoryScene::SpawnPowerUpCapsule(const Vector2f& position, PowerUpType type)
{
    Entity capsule = m_registry.CreateEntity();
    m_registry.AddComponent<Transform2D>(capsule, Transform2D{position, 0.0f, Vector2f{1.0f, 1.0f}});
    m_registry.AddComponent<BoxCollider>(capsule, BoxCollider{Vector2f{36.0f, 36.0f}, Vector2f{0.0f, 0.0f}, false, true});
    m_registry.AddComponent<RigidBody>(capsule, RigidBody{Vector2f{0.0f, 220.0f}, 1.0f, 1.0f, true});
    m_registry.AddComponent<PowerUpComponent>(capsule, PowerUpComponent{type, 220.0f, false});

    uint32_t orbTex = GetPowerUpOrbTexture(type);
    Color color = (orbTex != m_brickTexId) ? Colors::White : GetPowerUpColor(type);
    m_registry.AddComponent<SpriteComponent>(capsule, SpriteComponent{orbTex, color, 3});
}

void StoryScene::OnRender(GameContext& context)
{
    GameScene::OnRender(context);
}

void StoryScene::RenderSceneSpecificHUD(GameContext& context)
{
    const int curState = mp_state_machine
        ? mp_state_machine->GetCurrentState()
        : static_cast<int>(SceneState::Playing);

    // 1. In-world rendering under game world camera
    if (m_registry.IsAlive(m_camera) && m_registry.HasComponent<Camera2D>(m_camera))
    {
        context.Render.SetCamera(m_registry.GetComponent<Camera2D>(m_camera));
    }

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

    // 2. Screen-space UI rendering under default UI camera
    context.Render.ResetCamera();

    if (curState == static_cast<int>(SceneState::LevelTransition))
    {
        RenderResultsScreen(context);
        return;
    }

    if (curState != static_cast<int>(SceneState::Paused) &&
        curState != static_cast<int>(SceneState::GameOver))
    {
        RenderStageHeaderHUD(context);
        if (IsBossEncounter())
        {
            RenderBossHUD(context);
        }
    }

    if (m_isDialogueActive)
    {
        RenderDialogueModal(context);
    }
}

void StoryScene::RenderStageHeaderHUD(GameContext& /*context*/)
{
    // Pure-visual gameplay HUD: no intrusive stage title text banners over the playfield
}

void StoryScene::UpdateZone1Mechanics(float dt, GameContext& context)
{
    if (IsBossEncounter()) return;

    if (m_waveTransitionTimer > 0.0f)
    {
        m_waveTransitionTimer = std::max(0.0f, m_waveTransitionTimer - dt);
    }

    // 1. Animate & patrol Zone 1 Drone Mob-Bricks
    const size_t droneFrame = static_cast<size_t>(m_storyAnimTime * 8.0f) % m_z1DroneFrames.size();
    const uint32_t activeDroneTex = m_z1DroneFrames[droneFrame];
    for (auto& d : m_patrolDrones)
    {
        if (!m_registry.IsAlive(d.EntityId) || m_registry.IsPendingDestroy(d.EntityId)) continue;
        if (m_registry.HasComponent<BrickComponent>(d.EntityId) && m_registry.GetComponent<BrickComponent>(d.EntityId).IsDescending)
            continue;

        if (m_registry.HasComponent<Transform2D>(d.EntityId))
        {
            auto& trans = m_registry.GetComponent<Transform2D>(d.EntityId);
            const float targetX = std::clamp(d.BaseX + std::sin(m_storyAnimTime * d.Speed + d.Phase) * d.Amplitude, -590.0f, 590.0f);
            trans.Position.X = targetX;
        }
        if (activeDroneTex != 0 && m_registry.HasComponent<SpriteComponent>(d.EntityId))
        {
            m_registry.GetComponent<SpriteComponent>(d.EntityId).TextureId = activeDroneTex;
        }
    }
    std::erase_if(m_patrolDrones, [&](const PatrolDroneBrick& d) {
        return !m_registry.IsAlive(d.EntityId) || m_registry.IsPendingDestroy(d.EntityId);
    });

    // 2. Animate unstable Plasma Cell Bricks (4-frame pulsing core)
    const size_t cellFrame = static_cast<size_t>(m_storyAnimTime * 7.0f) % m_z1PlasmaCellFrames.size();
    const uint32_t activeCellTex = m_z1PlasmaCellFrames[cellFrame];
    if (activeCellTex != 0)
    {
        for (Entity e : m_plasmaCellBricks)
        {
            if (m_registry.IsAlive(e) && !m_registry.IsPendingDestroy(e) && m_registry.HasComponent<SpriteComponent>(e))
            {
                m_registry.GetComponent<SpriteComponent>(e).TextureId = activeCellTex;
            }
        }
    }
    std::erase_if(m_plasmaCellBricks, [&](Entity e) {
        return !m_registry.IsAlive(e) || m_registry.IsPendingDestroy(e);
    });

    // 3. Stage Orbital Bumpers: patrol smoothly + bounce active balls with neon flash, speed boost & SFX!
    for (auto& b : m_stageBumpers)
    {
        if (b.FlashTimer > 0.0f) b.FlashTimer = std::max(0.0f, b.FlashTimer - dt);
        if (b.HitCooldown > 0.0f) b.HitCooldown = std::max(0.0f, b.HitCooldown - dt);
        if (b.MoveAmpX > 0.5f && b.MoveSpeed > 0.01f)
        {
            b.Position.X = b.BasePosition.X + std::sin(m_storyAnimTime * b.MoveSpeed + b.MovePhase) * b.MoveAmpX;
        }
    }

    if (!m_stageBumpers.empty() && mp_ballSystem)
    {
        for (Entity ballEnt : mp_ballSystem->GetBalls())
        {
            if (!m_registry.IsAlive(ballEnt) || m_registry.IsPendingDestroy(ballEnt)) continue;
            if (!m_registry.HasComponent<Transform2D>(ballEnt) || !m_registry.HasComponent<RigidBody>(ballEnt)) continue;
            auto& trans = m_registry.GetComponent<Transform2D>(ballEnt);
            auto& rb = m_registry.GetComponent<RigidBody>(ballEnt);
            const float ballR = 14.0f;

            for (auto& b : m_stageBumpers)
            {
                if (b.HitCooldown > 0.0f) continue;
                const Vector2f diff = trans.Position - b.Position;
                const float distSq = diff.X * diff.X + diff.Y * diff.Y;
                const float hitR = b.Radius + ballR;
                if (distSq <= hitR * hitR)
                {
                    const float dist = std::max(std::sqrt(distSq), 0.001f);
                    const Vector2f n = diff / dist;
                    const float speed = std::clamp(rb.Velocity.Length() * 1.08f, 520.0f, 860.0f);
                    trans.Position = b.Position + n * (hitR + 2.0f);
                    rb.Velocity = n * speed;
                    if (std::abs(rb.Velocity.Y) < 160.0f)
                    {
                        rb.Velocity.Y = (rb.Velocity.Y >= 0.0f) ? 180.0f : -180.0f;
                        rb.Velocity = rb.Velocity.Normalized() * speed;
                    }
                    b.FlashTimer = 0.25f;
                    b.HitCooldown = 0.08f;
                    m_scoreManager.AddScore(40);
                    SpawnExplosionParticles(b.Position + n * b.Radius, b.Accent, 10);
                    if (m_audioEnabled && m_z1BumperSfxId != 0)
                    {
                        context.Audio.PlaySfx(m_z1BumperSfxId, 72.0f, 1.0f);
                    }
                    break;
                }
            }
        }
    }

    // 4. Authoritative live-brick sync: guarantees waves & stages NEVER get stuck when all visible bricks are cleared!
    {
        int liveBricks = 0;
        m_registry.View<BrickComponent>([&](Entity e, BrickComponent& bc) {
            if (m_registry.IsAlive(e) && !m_registry.IsPendingDestroy(e) && bc.HitPoints > 0)
            {
                liveBricks++;
            }
        });
        m_brickCount = liveBricks;
    }

    // 4b. Per-stage playlist jukebox progression (short tracks < 20s loop twice, then crossfade to next track!)
    if (m_musicEnabled && m_stagePlaylist.size() > 1)
    {
        m_stageTrackElapsed += dt;
        if (m_stageTrackElapsed >= m_stageTrackDuration)
        {
            m_stageTrackElapsed = 0.0f;
            m_stagePlaylistIndex = (m_stagePlaylistIndex + 1) % m_stagePlaylist.size();
            m_activeMusicPath = m_stagePlaylist[m_stagePlaylistIndex];
            m_stageTrackDuration = GetStageTrackPlayDuration(m_activeMusicPath);
            context.Audio.FadeToMusic(m_activeMusicPath, 1.0f, AudioMixer::kNominalMusicLevel, true);
        }
    }

    // 5. Multi-Phase Stage Wave Advancement (spawns bricks + NEW non-brick entities: bumpers, hazards, power-ups & projectiles!)
    if (!IsCountdownActive() && m_brickCount <= 0 && m_stageCurrentWave < m_stageTotalWaves)
    {
        if (m_currentNodeIndex >= 0 && m_currentNodeIndex < static_cast<int>(m_nodes.size()))
        {
            m_stageCurrentWave++;
            m_waveTransitionTimer = 1.6f;
            const auto& node = m_nodes[static_cast<size_t>(m_currentNodeIndex)];
            const auto& theme = StoryData::GetThemeForChapter(node.ChapterIndex);

            BuildStageWave(node, theme, m_stageCurrentWave);

            // Spawn NEW non-brick entities on wave advance (dynamic moving bumper + hazard zone + bonus power-ups!)
            const float bumperY = (m_stageCurrentWave == 2) ? 105.0f : 65.0f;
            const Color bumperCol = (m_stageCurrentWave == 2) ? Color{225, 95, 255, 255} : Color{85, 240, 255, 255};
            m_stageBumpers.push_back(StageOrbitalBumper{
                Vector2f{0.0f, bumperY}, Vector2f{0.0f, bumperY}, 30.0f, 0.25f, 0.0f,
                210.0f, 1.9f, static_cast<float>(m_stageCurrentWave) * 1.5f, bumperCol
            });
            SpawnHazardZone(Vector2f{(m_stageCurrentWave % 2 == 0) ? -220.0f : 220.0f, 175.0f},
                            Vector2f{170.0f, 48.0f}, HazardEffectType::ScreenGlitch, 1.15f);
            SpawnPowerUpCapsule(Vector2f{-140.0f, -260.0f}, PowerUpType::MultiBall);
            SpawnPowerUpCapsule(Vector2f{ 140.0f, -290.0f}, (m_stageCurrentWave % 2 == 0) ? PowerUpType::FireBall : PowerUpType::ExpandPaddle);

            // Celebratory wave transition feedback
            TweenEffects::Shake(m_registry, m_camera, 0.22f, 8.0f);
            TriggerPostProcessFlash(0.020f, 0.35f, Color{95, 235, 255, 255}, 0.14f, Color{215, 95, 255, 255});
            if (m_audioEnabled && m_z1WaveAdvanceSfxId != 0)
            {
                context.Audio.PlaySfx(m_z1WaveAdvanceSfxId, 80.0f, 1.0f + 0.08f * static_cast<float>(m_stageCurrentWave - 2));
            }
        }
    }
}

void StoryScene::RenderZone1Obstacles(GameContext& context) const
{
    if (IsBossEncounter()) return;
    for (const auto& b : m_stageBumpers)
    {
        const float flash = std::clamp(b.FlashTimer / 0.25f, 0.0f, 1.0f);
        const float scale = (b.Radius * 2.25f * (1.0f + 0.18f * flash)) / 96.0f;
        if (m_z1BumperTexId != 0)
        {
            SpriteComponent sp{m_z1BumperTexId, (flash > 0.15f) ? Colors::White : Color{235, 245, 255, 255}};
            context.Render.DrawSprite(sp, Transform2D{b.Position, m_storyAnimTime * 28.0f, Vector2f{scale, scale}}, BlendMode::Alpha);
        }
        else
        {
            context.Render.DrawCircle(b.Radius, Transform2D{b.Position}, Color{24, 28, 54, 245});
            context.Render.DrawCircleOutline(b.Radius, Transform2D{b.Position}, b.Accent, 3.0f);
        }
        context.Render.DrawPointLight(b.Position, 95.0f + flash * 85.0f, b.Accent, 0.8f + flash * 1.2f, BlendMode::Add);
    }
}

void StoryScene::RenderTurretBricks(GameContext& context)
{
    for (const auto& tb : m_turretBricks)
    {
        if (!m_registry.IsAlive(tb.EntityId) || !m_registry.HasComponent<Transform2D>(tb.EntityId))
            continue;
        if (m_registry.HasComponent<BrickComponent>(tb.EntityId) && m_registry.GetComponent<BrickComponent>(tb.EntityId).IsDescending)
            continue;

        const auto& bTrans = m_registry.GetComponent<Transform2D>(tb.EntityId);
        const Vector2f pos = bTrans.Position;

        const float triW = 14.0f;
        const float triH = 12.0f;
        std::vector<Vertex> iconVerts = {
            Vertex{pos.X - triW * 0.5f, pos.Y - triH * 0.4f, Color{255, 230, 230, 240}, 0.0f, 0.0f},
            Vertex{pos.X + triW * 0.5f, pos.Y - triH * 0.4f, Color{255, 230, 230, 240}, 0.0f, 0.0f},
            Vertex{pos.X, pos.Y + triH * 0.7f, Color{255, 255, 255, 255}, 0.0f, 0.0f}
        };
        context.Render.DrawVertices(iconVerts, PrimitiveType::Triangles);

        if (tb.ShootTimer <= 0.45f)
        {
            const float chargeRatio = 1.0f - (tb.ShootTimer / 0.45f);
            const float muzzleRadius = 8.0f + 6.0f * chargeRatio;
            context.Render.DrawCircle(muzzleRadius, Transform2D{Vector2f{pos.X, pos.Y + 14.0f}},
                                      Color{255, 95, 45, static_cast<uint8_t>(200 * chargeRatio)});
        }
    }
}

void StoryScene::RenderTriangleProjectiles(GameContext& context)
{
    for (const auto& proj : m_triangleProjectiles)
    {
        const Vector2f pos = proj.Position;
        const float w = proj.Size * 0.75f;
        const float h = proj.Size * 0.85f;

        std::vector<Vertex> verts = {
            Vertex{pos.X - w, pos.Y - h * 0.6f, proj.Tint, 0.0f, 0.0f},
            Vertex{pos.X + w, pos.Y - h * 0.6f, proj.Tint, 0.0f, 0.0f},
            Vertex{pos.X, pos.Y + h * 0.8f, Color{255, 230, 110, 255}, 0.0f, 0.0f}
        };
        context.Render.DrawVertices(verts, PrimitiveType::Triangles);

        const Color outlineCol{255, 245, 185, 255};
        context.Render.DrawLine(Vector2f{pos.X - w, pos.Y - h * 0.6f}, Vector2f{pos.X + w, pos.Y - h * 0.6f}, outlineCol, 2.0f);
        context.Render.DrawLine(Vector2f{pos.X + w, pos.Y - h * 0.6f}, Vector2f{pos.X, pos.Y + h * 0.8f}, outlineCol, 2.0f);
        context.Render.DrawLine(Vector2f{pos.X, pos.Y + h * 0.8f}, Vector2f{pos.X - w, pos.Y - h * 0.6f}, outlineCol, 2.0f);

        context.Render.DrawPointLight(pos, 45.0f, proj.Tint, 0.85f, BlendMode::Add);
    }
}

void StoryScene::RenderPlasmaAttackEffects(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (rt.DefeatCinematicComplete) return;

    const Vector2f shipPos = rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset};

    // 1. Attack 3 (Paddle Charge) — Clear telegraphed danger lane & downward directional chevrons!
    if (rt.ChargeTelegraphActive)
    {
        const float blink = 0.55f + 0.45f * std::sin(m_storyAnimTime * 22.0f);
        const float laneTop = shipPos.Y + 40.0f;
        const float laneBot = 365.0f;
        const float laneH = std::max(40.0f, laneBot - laneTop);
        const float laneCY = (laneTop + laneBot) * 0.5f;
        const uint8_t fillA = static_cast<uint8_t>((rt.IsChargingDive ? 58.0f : 34.0f) * blink);
        const uint8_t edgeA = static_cast<uint8_t>((rt.IsChargingDive ? 235.0f : 185.0f) * blink);

        context.Render.DrawRectangle(rt.ChargeLaneWidth, laneH,
                                     Transform2D{Vector2f{rt.ChargeLaneX, laneCY}},
                                     Color{255, 55, 165, fillA}, BlendMode::Add);
        const float halfW = rt.ChargeLaneWidth * 0.5f;
        context.Render.DrawLine(Vector2f{rt.ChargeLaneX - halfW, laneTop}, Vector2f{rt.ChargeLaneX - halfW, laneBot},
                                Color{255, 85, 185, edgeA}, 3.0f);
        context.Render.DrawLine(Vector2f{rt.ChargeLaneX + halfW, laneTop}, Vector2f{rt.ChargeLaneX + halfW, laneBot},
                                Color{255, 85, 185, edgeA}, 3.0f);

        // Scrolling warning chevrons sweeping down the attack corridor
        for (int i = 0; i < 4; ++i)
        {
            const float scroll = std::fmod(m_storyAnimTime * 290.0f + static_cast<float>(i) * 125.0f, laneH);
            const float cy = laneTop + scroll;
            const Color chevCol{255, 185, 235, static_cast<uint8_t>(160.0f * blink)};
            context.Render.DrawLine(Vector2f{rt.ChargeLaneX - 42.0f, cy - 16.0f}, Vector2f{rt.ChargeLaneX, cy + 12.0f}, chevCol, 3.0f);
            context.Render.DrawLine(Vector2f{rt.ChargeLaneX + 42.0f, cy - 16.0f}, Vector2f{rt.ChargeLaneX, cy + 12.0f}, chevCol, 3.0f);
        }
    }

    // 2. Attack 2 (Gravitational Field) — Swirling spatial distortion rings & energy pull arcs!
    if (rt.GravityFieldActive || rt.GravityFieldCharge > 0.05f)
    {
        const float charge = std::clamp(rt.GravityFieldCharge, 0.0f, 1.0f);
        const float maxR = rt.GravityFieldRadius * (0.45f + 0.55f * charge);

        // Translucent deep violet gravitational distortion field
        context.Render.DrawCircle(maxR, Transform2D{shipPos},
                                  Color{145, 55, 245, static_cast<uint8_t>(26.0f + charge * 42.0f)}, BlendMode::Add);
        context.Render.DrawCircleOutline(maxR, Transform2D{shipPos},
                                         Color{215, 105, 255, static_cast<uint8_t>(95.0f + charge * 135.0f)}, 3.0f);

        // Contracting suction rings visibly pulling inward toward the dreadnought!
        for (int ring = 0; ring < 3; ++ring)
        {
            const float phase = std::fmod(m_storyAnimTime * 1.45f + static_cast<float>(ring) * 0.333f, 1.0f);
            const float invPhase = 1.0f - phase; // Moves inward!
            const float r = 46.0f + invPhase * (maxR - 46.0f);
            const uint8_t a = static_cast<uint8_t>(std::sin(phase * kPi) * (150.0f + charge * 90.0f));
            const Color rCol = (ring % 2 == 0) ? Color{95, 232, 255, a} : Color{230, 95, 255, a};
            context.Render.DrawCircleOutline(r, Transform2D{shipPos}, rCol, 2.4f + charge * 1.6f);
        }

        // Swirling gravitational vortex filaments
        for (int arm = 0; arm < 6; ++arm)
        {
            const float baseAng = m_storyAnimTime * 2.8f + static_cast<float>(arm) * (kPi / 3.0f);
            const Vector2f pOuter = shipPos + Vector2f{std::cos(baseAng) * (maxR * 0.92f), std::sin(baseAng) * (maxR * 0.92f)};
            const Vector2f pMid = shipPos + Vector2f{std::cos(baseAng + 0.35f) * (maxR * 0.52f), std::sin(baseAng + 0.35f) * (maxR * 0.52f)};
            const Vector2f pInner = shipPos + Vector2f{std::cos(baseAng + 0.72f) * 58.0f, std::sin(baseAng + 0.72f) * 58.0f};
            const Color arcCol{175, 130, 255, static_cast<uint8_t>(75.0f + charge * 115.0f)};
            context.Render.DrawLine(pOuter, pMid, arcCol, 2.2f);
            context.Render.DrawLine(pMid, pInner, Color{110, 240, 255, static_cast<uint8_t>(110.0f + charge * 110.0f)}, 2.0f);
        }

        context.Render.DrawPointLight(shipPos, maxR * 1.25f, Color{190, 75, 255, 255}, 1.2f + charge * 0.9f, BlendMode::Add);

        // Visible crackling gravitational tether beams linking the boss directly to EVERY captured ball!
        if (rt.GravityFieldActive && !rt.GravityFieldExpelling && mp_ballSystem)
        {
            for (Entity b : mp_ballSystem->GetBalls())
            {
                if (!m_registry.IsAlive(b) || !m_registry.HasComponent<Transform2D>(b)) continue;
                const Vector2f bPos = m_registry.GetComponent<Transform2D>(b).Position;
                const Vector2f mid = (shipPos + bPos) * 0.5f +
                                     Vector2f{std::sin(m_storyAnimTime * 28.0f + bPos.Y * 0.05f) * 14.0f,
                                              std::cos(m_storyAnimTime * 24.0f + bPos.X * 0.05f) * 14.0f};
                const Color beamOuter{225, 85, 255, static_cast<uint8_t>(145 + charge * 100)};
                const Color beamCore{110, 242, 255, static_cast<uint8_t>(185 + charge * 65)};
                context.Render.DrawLine(shipPos, mid, beamOuter, 5.0f);
                context.Render.DrawLine(mid, bPos, beamOuter, 5.0f);
                context.Render.DrawLine(shipPos, mid, beamCore, 2.2f);
                context.Render.DrawLine(mid, bPos, beamCore, 2.2f);
                // Pulsing gravity-lock capture ring around each pulled ball
                context.Render.DrawCircleOutline(24.0f + std::sin(m_storyAnimTime * 18.0f) * 4.0f,
                                                 Transform2D{bPos}, beamCore, 2.6f);
            }
        }
    }

    // 3. Expanding Gravitational Expulsion Wave Ring
    if (rt.GravityExpelWaveTimer > 0.01f)
    {
        const float progress = 1.0f - std::clamp(rt.GravityExpelWaveTimer / 0.65f, 0.0f, 1.0f);
        const float r = 45.0f + progress * 540.0f;
        const uint8_t a = static_cast<uint8_t>((1.0f - progress) * 245.0f);
        context.Render.DrawCircleOutline(r, Transform2D{shipPos}, Color{240, 125, 255, a}, 7.0f * (1.0f - progress * 0.5f));
        context.Render.DrawCircleOutline(r * 0.82f, Transform2D{shipPos}, Color{110, 242, 255, a}, 4.0f);
    }
}

void StoryScene::RenderPlasmaSpaceship(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (!rt.MainBodyVisible || rt.DefeatCinematicComplete) return;

    const float hpRatio = rt.GetHealthRatio();
    const bool critDamage = (hpRatio < 0.25f);
    const bool heavyDamage = (hpRatio < 0.50f);
    const bool lightDamage = (hpRatio < 0.75f);

    // Critical hull instability micro-shudder below 25% HP
    Vector2f critJitter{0.0f, 0.0f};
    if (critDamage && !rt.IsDefeated())
    {
        critJitter.X = std::sin(m_storyAnimTime * 67.0f) * 3.2f;
        critJitter.Y = std::cos(m_storyAnimTime * 53.0f) * 2.4f;
    }

    const Vector2f pos = rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset} + critJitter;
    const bool hitFlash = rt.DamageFlashTimer > 0.0f;
    const bool coreFlash = rt.CoreHitFlashTimer > 0.0f;
    const bool invFlash = rt.InvincibleFlashTimer > 0.0f;
    const bool isInvincible = m_bossFsm.IsInvincible();
    const bool isVulnerable = m_bossFsm.IsVulnerableWindow();

    // 1. Speed Afterimages during Attack 3 (Paddle Charge) high-velocity dive!
    if (rt.IsChargingDive && m_plasmaShipHullTexId != 0)
    {
        for (int g = 1; g <= 3; ++g)
        {
            const Vector2f ghostPos = pos - Vector2f{0.0f, static_cast<float>(g) * 34.0f};
            const uint8_t ghostA = static_cast<uint8_t>(115 - g * 30);
            SpriteComponent ghostSp{m_plasmaShipHullTexId, Color{230, 85, 255, ghostA}};
            context.Render.DrawSprite(ghostSp, Transform2D{ghostPos, rt.ShipTiltDeg, Vector2f{0.62f, 0.62f}}, BlendMode::Add);
        }
    }

    // 2. Dynamic ambient ship halo light
    const Color haloCol = isVulnerable ? Color{255, 224, 78, 255}
                          : (isInvincible ? Color{115, 228, 255, 255}
                             : (rt.IsChargingDive ? Color{255, 75, 185, 255} : rt.AccentColor));
    context.Render.DrawPointLight(pos, isVulnerable ? 360.0f : 290.0f, haloCol, isVulnerable ? 1.35f : 1.05f, BlendMode::Add);

    // 3. Twin Animated Rear Reactor Thruster Plumes (left thruster sputters under heavy damage < 50% HP!)
    const float flameFlicker = 0.82f + 0.18f * std::sin(m_storyAnimTime * 38.0f);
    const float basePlumeLen = (40.0f + 36.0f * rt.ThrusterFlare) * flameFlicker;
    for (int sign : {-1, 1})
    {
        float thrusterHealth = 1.0f;
        if (heavyDamage && sign < 0)
        {
            const float sputter = std::sin(m_storyAnimTime * 29.0f) * std::cos(m_storyAnimTime * 13.0f);
            thrusterHealth = (sputter > 0.15f) ? 0.30f : 0.85f;
        }
        const float plumeLen = basePlumeLen * thrusterHealth;
        const Vector2f nozzle = pos + Vector2f{static_cast<float>(sign) * 52.0f, -54.0f};
        const Vector2f tip = nozzle + Vector2f{static_cast<float>(sign) * 4.0f, -plumeLen};
        context.Render.DrawLine(nozzle, tip, Color{155, 75, 255, static_cast<uint8_t>(175 * thrusterHealth)}, 18.0f * (0.7f + 0.3f * rt.ThrusterFlare));
        context.Render.DrawLine(nozzle, nozzle + Vector2f{0.0f, -plumeLen * 0.78f}, Color{85, 235, 255, static_cast<uint8_t>(225 * thrusterHealth)}, 10.0f);
        context.Render.DrawLine(nozzle, nozzle + Vector2f{0.0f, -plumeLen * 0.45f}, Color{240, 252, 255, static_cast<uint8_t>(245 * thrusterHealth)}, 5.0f);
        context.Render.DrawPointLight(nozzle + Vector2f{0.0f, -14.0f}, 95.0f * rt.ThrusterFlare * thrusterHealth, Color{85, 225, 255, 255}, 0.9f * thrusterHealth, BlendMode::Add);
    }

    const Color shipTint = hitFlash ? Color{255, 220, 225, 255}
                           : (invFlash ? Color{175, 238, 255, 255} : Colors::White);

    // 4. Articulated Mechanical Scythe Wings (animated spread/tuck + Phase 3 Arm-Deploy Swipe + Defeated detach!)
    const float armDeploy = rt.ArmSwipeDeploy;
    const float wingAngleDeg = rt.WingSpread * 24.0f + armDeploy * 28.0f;
    const float wingXOffset = 148.0f + rt.WingSpread * 18.0f + armDeploy * 74.0f;
    const float wingYOffset = 8.0f - rt.WingSpread * 10.0f + armDeploy * 48.0f;

    if (m_plasmaShipWingLeftTexId != 0)
    {
        const Vector2f leftPos = pos + Vector2f{-wingXOffset - rt.LeftWingDetachOffset, wingYOffset + rt.LeftWingDetachOffset * 0.25f};
        SpriteComponent wingL{m_plasmaShipWingLeftTexId, shipTint};
        context.Render.DrawSprite(wingL, Transform2D{leftPos, rt.ShipTiltDeg + wingAngleDeg - rt.LeftWingDetachOffset * 0.35f, Vector2f{0.58f + armDeploy * 0.14f, 0.58f + armDeploy * 0.14f}}, BlendMode::Alpha);
    }
    if (m_plasmaShipWingRightTexId != 0)
    {
        const Vector2f rightPos = pos + Vector2f{wingXOffset + rt.RightWingDetachOffset, wingYOffset + rt.RightWingDetachOffset * 0.25f};
        SpriteComponent wingR{m_plasmaShipWingRightTexId, shipTint};
        context.Render.DrawSprite(wingR, Transform2D{rightPos, rt.ShipTiltDeg - wingAngleDeg + rt.RightWingDetachOffset * 0.35f, Vector2f{0.58f + armDeploy * 0.14f, 0.58f + armDeploy * 0.14f}}, BlendMode::Alpha);
    }

    // Phase 3 Deployed Mechanical Arm Plasma Scythe Blades!
    if (armDeploy > 0.08f)
    {
        for (int sign : {-1, 1})
        {
            const Vector2f armBase = pos + Vector2f{static_cast<float>(sign) * (wingXOffset - 22.0f), wingYOffset + 12.0f};
            const Vector2f bladeTip = pos + Vector2f{static_cast<float>(sign) * (wingXOffset + 96.0f * armDeploy), wingYOffset + 74.0f * armDeploy};
            context.Render.DrawLine(armBase, bladeTip, Color{255, 65, 195, static_cast<uint8_t>(215 * armDeploy)}, 16.0f * armDeploy);
            context.Render.DrawLine(armBase, bladeTip, Color{110, 242, 255, static_cast<uint8_t>(240 * armDeploy)}, 7.0f * armDeploy);
            context.Render.DrawLine(armBase, bladeTip, Color{255, 255, 255, static_cast<uint8_t>(245 * armDeploy)}, 3.0f * armDeploy);
            context.Render.DrawPointLight(bladeTip, 130.0f * armDeploy, Color{255, 75, 200, 255}, 1.35f * armDeploy, BlendMode::Add);
        }
    }

    // 5. Underslung Articulated Main Plasma Cannon (recoils on shot & glows brightly during charge!)
    const Vector2f cannonPos = pos + Vector2f{0.0f, 52.0f - rt.CannonRecoil * 14.0f};
    if (m_plasmaShipCannonTexId != 0)
    {
        const Color cannonTint = (rt.CannonCharge > 0.1f) ? Color{220, 245, 255, 255} : shipTint;
        SpriteComponent cannonSp{m_plasmaShipCannonTexId, cannonTint};
        context.Render.DrawSprite(cannonSp, Transform2D{cannonPos, rt.ShipTiltDeg, Vector2f{0.52f, 0.52f}}, BlendMode::Alpha);
    }

    // 6. Main Hostile Dreadnought Armored Chassis
    if (m_plasmaShipHullTexId != 0)
    {
        SpriteComponent hullSp{m_plasmaShipHullTexId, shipTint};
        context.Render.DrawSprite(hullSp, Transform2D{pos, rt.ShipTiltDeg, Vector2f{0.64f, 0.64f}}, BlendMode::Alpha);
    }
    else
    {
        RenderBossHull(context);
    }

    // 6b. Progressive Visual Hull Deterioration (cracks, electrical short-circuits & critical reactor meltdown!)
    if (lightDamage)
    {
        const float arcBlink = std::sin(m_storyAnimTime * 27.0f) * std::cos(m_storyAnimTime * 11.0f);
        if (arcBlink > 0.25f)
        {
            // Crackling electrical short-circuit arcs on damaged armor plates (< 75% HP)
            const Vector2f a0 = pos + Vector2f{-68.0f, -18.0f};
            const Vector2f a1 = pos + Vector2f{-44.0f, -6.0f + std::sin(m_storyAnimTime * 45.0f) * 8.0f};
            const Vector2f a2 = pos + Vector2f{-24.0f, -22.0f};
            context.Render.DrawLine(a0, a1, Color{105, 240, 255, 235}, 2.4f);
            context.Render.DrawLine(a1, a2, Color{235, 165, 255, 235}, 2.0f);
        }
    }
    if (heavyDamage)
    {
        // Glowing jagged hull fracture cracks across armor & right wing (< 50% HP)
        const float crackGlow = 0.65f + 0.35f * std::sin(m_storyAnimTime * 12.0f);
        const Color crackOuter{255, 95, 65, static_cast<uint8_t>(185 * crackGlow)};
        const Color crackInner{255, 230, 145, static_cast<uint8_t>(225 * crackGlow)};
        const Vector2f c1 = pos + Vector2f{-78.0f, -10.0f};
        const Vector2f c2 = pos + Vector2f{-46.0f,  14.0f};
        const Vector2f c3 = pos + Vector2f{-18.0f,   4.0f};
        const Vector2f c4 = pos + Vector2f{ 32.0f, -24.0f};
        const Vector2f c5 = pos + Vector2f{ 64.0f,  -4.0f};
        const Vector2f c6 = pos + Vector2f{ 88.0f,  18.0f};
        context.Render.DrawLine(c1, c2, crackOuter, 5.0f);
        context.Render.DrawLine(c2, c3, crackOuter, 4.5f);
        context.Render.DrawLine(c1, c2, crackInner, 2.0f);
        context.Render.DrawLine(c2, c3, crackInner, 1.8f);
        context.Render.DrawLine(c4, c5, crackOuter, 5.0f);
        context.Render.DrawLine(c5, c6, crackOuter, 4.5f);
        context.Render.DrawLine(c4, c5, crackInner, 2.0f);
        context.Render.DrawLine(c5, c6, crackInner, 1.8f);
    }
    if (critDamage)
    {
        // Critical core instability fissures + red-white overheat pulse (< 25% HP)
        const float critPulse = 0.5f + 0.5f * std::sin(m_storyAnimTime * 22.0f);
        const Color critCol{255, 55, 95, static_cast<uint8_t>(145 + 100 * critPulse)};
        context.Render.DrawLine(pos + Vector2f{0.0f, -44.0f}, pos + Vector2f{-14.0f, -12.0f}, critCol, 4.2f);
        context.Render.DrawLine(pos + Vector2f{-14.0f, -12.0f}, pos + Vector2f{16.0f, 22.0f}, critCol, 3.8f);
        context.Render.DrawLine(pos + Vector2f{16.0f, 22.0f}, pos + Vector2f{-10.0f, 42.0f}, Color{255, 240, 210, static_cast<uint8_t>(200 * critPulse)}, 2.2f);
        context.Render.DrawPointLight(pos, 180.0f + 50.0f * critPulse, Color{255, 65, 85, 255}, 0.85f * critPulse, BlendMode::Add);
    }

    // 7. Visible Central Energy Core (the iconic state & vulnerability indicator!)
    const Vector2f corePos = pos + rt.WeakPointOffset;
    const float corePulse = 1.0f + (isVulnerable ? 0.20f : 0.08f) * std::sin(m_storyAnimTime * (isVulnerable ? 10.0f : 4.8f));
    const float coreScale = (0.44f + 0.16f * rt.CoreExposure) * corePulse;

    Color coreTint = isInvincible ? Color{135, 225, 255, 200}
                     : (isVulnerable ? Color{255, 224, 92, 255}
                        : (coreFlash ? Colors::White : Color{235, 130, 255, 255}));

    if (m_plasmaShipCoreTexId != 0)
    {
        SpriteComponent coreSp{m_plasmaShipCoreTexId, coreTint};
        context.Render.DrawSprite(coreSp, Transform2D{corePos, m_storyAnimTime * (isVulnerable ? 85.0f : 32.0f), Vector2f{coreScale, coreScale}}, BlendMode::Add);
    }
    else
    {
        context.Render.DrawCircle(rt.WeakPointRadius * corePulse, Transform2D{corePos}, coreTint);
    }
    context.Render.DrawPointLight(corePos, isVulnerable ? 210.0f : 135.0f, coreTint, isVulnerable ? 1.65f : 1.15f, BlendMode::Add);

    if (rt.RegenFlashTimer > 0.01f)
    {
        // Emerald-green Boss Regeneration VFX ring & aura!
        const float rT = std::clamp(rt.RegenFlashTimer / 1.2f, 0.0f, 1.0f);
        const float rRad = 88.0f + (1.0f - rT) * 75.0f;
        const Color regenCol{72, 255, 165, static_cast<uint8_t>(235 * rT)};
        context.Render.DrawCircleOutline(rRad, Transform2D{pos}, regenCol, 5.0f);
        context.Render.DrawPointLight(pos, 260.0f, Color{72, 255, 165, 255}, 1.35f * rT, BlendMode::Add);
    }

    // Clear target reticle around the energy core during Vulnerable windows!
    if (isVulnerable)
    {
        const float retR = rt.WeakPointRadius + 16.0f + std::sin(m_storyAnimTime * 11.0f) * 4.5f;
        const Color retCol{255, 236, 115, 240};
        context.Render.DrawCircleOutline(retR, Transform2D{corePos}, retCol, 2.8f);
        context.Render.DrawLine(corePos + Vector2f{-retR - 12.0f, 0.0f}, corePos + Vector2f{-retR + 6.0f, 0.0f}, retCol, 2.6f);
        context.Render.DrawLine(corePos + Vector2f{ retR - 6.0f, 0.0f}, corePos + Vector2f{ retR + 12.0f, 0.0f}, retCol, 2.6f);
        context.Render.DrawLine(corePos + Vector2f{0.0f, -retR - 12.0f}, corePos + Vector2f{0.0f, -retR + 6.0f}, retCol, 2.6f);
        context.Render.DrawLine(corePos + Vector2f{0.0f,  retR - 6.0f}, corePos + Vector2f{0.0f,  retR + 12.0f}, retCol, 2.6f);
    }

    // 8. Plasma Cannon ULTIMATE Muzzle Overcharge, Wingtip Lightning Arcs & Discharge Blast!
    if (rt.CannonCharge > 0.04f || rt.PlasmaUltimateBeamTimer > 0.01f)
    {
        const Vector2f muzzle = cannonPos + Vector2f{0.0f, 46.0f};
        const float ch = std::clamp(rt.CannonCharge, 0.0f, 1.0f);

        // Converging jagged plasma lightning arcs channeling from BOTH wing emitters into the cannon barrel!
        if (ch > 0.08f)
        {
            for (int sign : {-1, 1})
            {
                const Vector2f wingTip = pos + Vector2f{static_cast<float>(sign) * (wingXOffset + 42.0f), wingYOffset + 42.0f};
                const Vector2f mid1 = Vector2f{
                    wingTip.X * 0.65f + muzzle.X * 0.35f + std::sin(m_storyAnimTime * 42.0f + static_cast<float>(sign)) * 16.0f,
                    wingTip.Y * 0.65f + muzzle.Y * 0.35f + std::cos(m_storyAnimTime * 37.0f) * 14.0f
                };
                const Vector2f mid2 = Vector2f{
                    wingTip.X * 0.30f + muzzle.X * 0.70f + std::cos(m_storyAnimTime * 48.0f - static_cast<float>(sign)) * 12.0f,
                    wingTip.Y * 0.30f + muzzle.Y * 0.70f + std::sin(m_storyAnimTime * 44.0f) * 12.0f
                };
                const Color outerArc{235, 85, 255, static_cast<uint8_t>(110 + ch * 140)};
                const Color innerArc{135, 245, 255, static_cast<uint8_t>(145 + ch * 110)};
                context.Render.DrawLine(wingTip, mid1, outerArc, 5.5f * ch);
                context.Render.DrawLine(mid1, mid2, outerArc, 5.5f * ch);
                context.Render.DrawLine(mid2, muzzle, outerArc, 5.5f * ch);
                context.Render.DrawLine(wingTip, mid1, innerArc, 2.2f);
                context.Render.DrawLine(mid1, mid2, innerArc, 2.2f);
                context.Render.DrawLine(mid2, muzzle, innerArc, 2.2f);
            }

            // Pulsing Ultimate Plasma sightline & dual counter-rotating charge rings
            const float sightAlpha = static_cast<uint8_t>(40 + ch * 120);
            context.Render.DrawLine(muzzle, Vector2f{muzzle.X, 340.0f}, Color{195, 95, 255, static_cast<uint8_t>(sightAlpha)}, 2.5f + ch * 3.5f);
            context.Render.DrawLine(muzzle, Vector2f{muzzle.X, 340.0f}, Color{165, 248, 255, static_cast<uint8_t>(sightAlpha * 0.85f)}, 1.4f);

            const float chargeR = 14.0f + 34.0f * ch;
            if (m_plasmaBossOrbTexId != 0)
            {
                const float s = (chargeR * 3.1f) / 160.0f;
                SpriteComponent orbSp{m_plasmaBossOrbTexId, Color{255, 255, 255, static_cast<uint8_t>(195 + ch * 60)}};
                context.Render.DrawSprite(orbSp, Transform2D{muzzle, -m_storyAnimTime * 240.0f, Vector2f{s, s}}, BlendMode::Add);
            }
            else
            {
                context.Render.DrawCircle(chargeR, Transform2D{muzzle}, Color{95, 238, 255, 240}, BlendMode::Add);
            }

            const float outerRingR = 96.0f * (1.0f - ch * 0.58f);
            const float innerRingR = 54.0f + 16.0f * std::sin(m_storyAnimTime * 18.0f);
            context.Render.DrawCircleOutline(outerRingR, Transform2D{muzzle}, Color{235, 95, 255, static_cast<uint8_t>(120 + ch * 130)}, 3.4f);
            context.Render.DrawCircleOutline(innerRingR, Transform2D{muzzle}, Color{110, 242, 255, static_cast<uint8_t>(130 + ch * 120)}, 2.4f);
            context.Render.DrawPointLight(muzzle, 210.0f + ch * 165.0f, Color{165, 115, 255, 255}, 1.85f + ch * 0.8f, BlendMode::Add);
        }

        // Blinding Ultimate Cannon Muzzle Discharge Blast Cone on firing!
        if (rt.PlasmaUltimateBeamTimer > 0.01f)
        {
            const float blastT = std::clamp(rt.PlasmaUltimateBeamTimer / 0.30f, 0.0f, 1.0f);
            const float blastLen = 195.0f * blastT;
            const Vector2f blastEnd = muzzle + Vector2f{0.0f, blastLen};
            context.Render.DrawLine(muzzle, blastEnd, Color{230, 80, 255, static_cast<uint8_t>(185 * blastT)}, 44.0f * blastT);
            context.Render.DrawLine(muzzle, blastEnd, Color{95, 240, 255, static_cast<uint8_t>(225 * blastT)}, 22.0f * blastT);
            context.Render.DrawLine(muzzle, blastEnd, Color{255, 255, 255, static_cast<uint8_t>(250 * blastT)}, 9.0f * blastT);
            // Cross star flare at muzzle
            const float flareR = 72.0f * blastT;
            context.Render.DrawLine(muzzle - Vector2f{flareR, 0.0f}, muzzle + Vector2f{flareR, 0.0f}, Color{240, 250, 255, static_cast<uint8_t>(240 * blastT)}, 4.5f * blastT);
            context.Render.DrawLine(muzzle - Vector2f{0.0f, flareR}, muzzle + Vector2f{0.0f, flareR}, Color{240, 250, 255, static_cast<uint8_t>(240 * blastT)}, 4.5f * blastT);
            context.Render.DrawPointLight(muzzle, 340.0f * blastT, Color{180, 235, 255, 255}, 2.4f * blastT, BlendMode::Add);
        }
    }

    // 9. Invincibility Hexagonal Energy Barrier Dome (true mechanical immunity indicator!)
    if (isInvincible)
    {
        const float shieldPulse = 0.6f + 0.4f * std::sin(m_storyAnimTime * 9.0f);
        const float domeR = 178.0f + (invFlash ? 8.0f : 0.0f);
        const Color domeCol = invFlash
                                  ? Color{235, 250, 255, 245}
                                  : Color{110, 232, 255, static_cast<uint8_t>(140 + shieldPulse * 95)};
        context.Render.DrawCircle(domeR, Transform2D{pos}, Color{95, 205, 255, static_cast<uint8_t>(24 + (invFlash ? 40 : 14))}, BlendMode::Add);
        context.Render.DrawCircleOutline(domeR, Transform2D{pos}, domeCol, invFlash ? 4.8f : 3.4f);

        // Rotating hexagonal containment segments around shield rim
        for (int k = 0; k < 6; ++k)
        {
            const float a1 = m_storyAnimTime * 1.1f + static_cast<float>(k) * (kPi / 3.0f);
            const float a2 = a1 + (kPi / 3.0f);
            const Vector2f p1 = pos + Vector2f{std::cos(a1) * (domeR - 10.0f), std::sin(a1) * (domeR - 10.0f)};
            const Vector2f p2 = pos + Vector2f{std::cos(a2) * (domeR - 10.0f), std::sin(a2) * (domeR - 10.0f)};
            context.Render.DrawLine(p1, p2, WithAlpha(rt.AccentColor, static_cast<uint8_t>(115 + shieldPulse * 95)), 2.2f);
        }
    }
}

void StoryScene::RenderBossHull(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (!rt.MainBodyVisible || rt.DefeatCinematicComplete) return;

    const float hpRatio = rt.GetHealthRatio();
    const bool critDamage = (hpRatio < 0.25f);
    const bool heavyDamage = (hpRatio < 0.50f);
    const bool lightDamage = (hpRatio < 0.75f);

    // Critical hull instability micro-shudder below 25% HP
    Vector2f critJitter{0.0f, 0.0f};
    if (critDamage && !rt.IsDefeated())
    {
        critJitter.X = std::sin(m_storyAnimTime * 67.0f) * 3.2f;
        critJitter.Y = std::cos(m_storyAnimTime * 53.0f) * 2.4f;
    }

    const Vector2f pos = rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset} + critJitter;
    const bool hitFlash = rt.DamageFlashTimer > 0.0f;
    const bool invFlash = rt.InvincibleFlashTimer > 0.0f;
    const bool isInvincible = m_bossFsm.IsInvincible();
    const bool isVulnerable = m_bossFsm.IsVulnerableWindow();

    const Color hullFill = hitFlash ? Color{255, 232, 232, 248}
                           : (invFlash ? Color{170, 225, 255, 245} : Color{22, 26, 42, 246});
    const Color plateFill = hitFlash ? Color{255, 212, 212, 250} : Color{36, 44, 66, 246};
    const Color primary = hitFlash ? Colors::White : rt.PrimaryColor;
    const Color accent = isVulnerable ? Color{255, 224, 72, 255} : rt.AccentColor;

    context.Render.DrawPointLight(pos, isVulnerable ? 310.0f : 250.0f, isVulnerable ? accent : primary, 0.95f, BlendMode::Add);

    if (rt.Archetype == BossArchetype::PlasmaCore)
    {
        // Articulated Plasma Core Vessel with crackling plasma wings & emitter rings
        const float wingPulse = std::sin(m_storyAnimTime * 5.0f) * 5.0f;
        context.Render.DrawRectangle(254.0f, 56.0f, Transform2D{pos + Vector2f{0.0f, -8.0f}}, hullFill);
        context.Render.DrawRectangleOutline(254.0f, 56.0f, Transform2D{pos + Vector2f{0.0f, -8.0f}}, primary, 2.8f);

        // Twin Plasma Conduit Pods
        context.Render.DrawRectangle(58.0f, 82.0f, Transform2D{pos + Vector2f{-112.0f, 2.0f + wingPulse}}, plateFill);
        context.Render.DrawRectangleOutline(58.0f, 82.0f, Transform2D{pos + Vector2f{-112.0f, 2.0f + wingPulse}}, accent, 2.4f);
        context.Render.DrawRectangle(58.0f, 82.0f, Transform2D{pos + Vector2f{112.0f, 2.0f - wingPulse}}, plateFill);
        context.Render.DrawRectangleOutline(58.0f, 82.0f, Transform2D{pos + Vector2f{112.0f, 2.0f - wingPulse}}, accent, 2.4f);

        // Energy arcs linking pods to central core
        context.Render.DrawLine(pos + Vector2f{-82.0f, -8.0f}, pos + Vector2f{82.0f, -8.0f},
                                WithAlpha(accent, 195), 3.0f);
    }
    else if (rt.Archetype == BossArchetype::PyroCore)
    {
        context.Render.DrawRectangle(270.0f, 76.0f, Transform2D{pos + Vector2f{0.0f, -4.0f}}, hullFill);
        context.Render.DrawRectangleOutline(270.0f, 76.0f, Transform2D{pos + Vector2f{0.0f, -4.0f}}, primary, 3.0f);

        context.Render.DrawRectangle(54.0f, 94.0f, Transform2D{pos + Vector2f{-132.0f, 10.0f}}, plateFill);
        context.Render.DrawRectangleOutline(54.0f, 94.0f, Transform2D{pos + Vector2f{-132.0f, 10.0f}}, primary, 2.4f);
        context.Render.DrawRectangle(54.0f, 94.0f, Transform2D{pos + Vector2f{132.0f, 10.0f}}, plateFill);
        context.Render.DrawRectangleOutline(54.0f, 94.0f, Transform2D{pos + Vector2f{132.0f, 10.0f}}, primary, 2.4f);

        for (int i = -1; i <= 1; ++i)
        {
            context.Render.DrawRectangle(52.0f, 10.0f, Transform2D{pos + Vector2f{static_cast<float>(i) * 68.0f, -24.0f}}, accent);
        }
    }
    else
    {
        const float wingFloat = std::sin(m_storyAnimTime * 3.2f) * 6.0f;
        context.Render.DrawRectangle(210.0f, 84.0f, Transform2D{pos + Vector2f{0.0f, -4.0f}}, hullFill);
        context.Render.DrawRectangleOutline(210.0f, 84.0f, Transform2D{pos + Vector2f{0.0f, -4.0f}}, primary, 2.8f);

        std::vector<Vertex> leftWing = {
            Vertex{pos.X - 115.0f, pos.Y - 40.0f + wingFloat, plateFill, 0.0f, 0.0f},
            Vertex{pos.X - 178.0f, pos.Y + 4.0f + wingFloat, primary, 0.0f, 0.0f},
            Vertex{pos.X - 115.0f, pos.Y + 42.0f + wingFloat, plateFill, 0.0f, 0.0f}
        };
        std::vector<Vertex> rightWing = {
            Vertex{pos.X + 115.0f, pos.Y - 40.0f + wingFloat, plateFill, 0.0f, 0.0f},
            Vertex{pos.X + 178.0f, pos.Y + 4.0f + wingFloat, primary, 0.0f, 0.0f},
            Vertex{pos.X + 115.0f, pos.Y + 42.0f + wingFloat, plateFill, 0.0f, 0.0f}
        };
        context.Render.DrawVertices(leftWing, PrimitiveType::Triangles);
        context.Render.DrawVertices(rightWing, PrimitiveType::Triangles);
        context.Render.DrawCircleOutline(46.0f, Transform2D{pos + Vector2f{0.0f, -6.0f}}, WithAlpha(accent, 195), 2.2f);
    }

    // Invincibility Shield Dome (real visual cue for immune states!)
    if (isInvincible || rt.ShieldBarrierActive)
    {
        const float shieldPulse = 0.55f + 0.45f * std::sin(m_storyAnimTime * 8.0f);
        const Color domeCol = isInvincible
                                  ? Color{170, 232, 255, static_cast<uint8_t>(145 + shieldPulse * 95)}
                                  : Color{primary.r, primary.g, primary.b, static_cast<uint8_t>(110 + shieldPulse * 85)};
        context.Render.DrawCircleOutline(isInvincible ? 156.0f : (rt.WeakPointRadius + 16.0f),
                                         Transform2D{isInvincible ? pos : (pos + rt.WeakPointOffset)},
                                         domeCol, isInvincible ? 3.5f : 2.8f);
    }

    // Telegraph Converging Charge Ring
    if (rt.TelegraphRatio > 0.01f)
    {
        const Vector2f corePos = pos + rt.WeakPointOffset;
        const float ringR = 72.0f * (1.0f - rt.TelegraphRatio * 0.65f);
        const uint8_t ringA = static_cast<uint8_t>(95.0f + rt.TelegraphRatio * 155.0f);
        context.Render.DrawCircleOutline(ringR, Transform2D{corePos}, Color{255, 255, 255, ringA}, 3.0f);
        context.Render.DrawPointLight(corePos, 150.0f + rt.TelegraphRatio * 90.0f, accent, 1.45f, BlendMode::Add);
    }
}

void StoryScene::RenderBossWeakPoint(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (!rt.MainBodyVisible || rt.DefeatCinematicComplete) return;

    const Vector2f corePos = rt.CurrentPosition + Vector2f{0.0f, rt.FlinchOffset} + rt.WeakPointOffset;
    const bool isVuln = m_bossFsm.IsVulnerableWindow();
    const bool isInv = m_bossFsm.IsInvincible();

    const float pulse = 1.0f + (isVuln ? 0.18f : 0.10f) * std::sin(rt.AnimTime * (isVuln ? 9.0f : 4.5f));
    const float coreRadius = rt.WeakPointRadius * pulse;

    const Color coreCol = isInv ? Color{140, 195, 230, 190}
                          : (isVuln ? Color{255, 224, 68, 245} : rt.AccentColor);
    context.Render.DrawCircle(coreRadius, Transform2D{corePos}, coreCol);
    context.Render.DrawCircle(coreRadius * 0.52f, Transform2D{corePos}, Color{255, 255, 255, 250});

    // Clear pulsing target reticle during Vulnerable Windows!
    if (isVuln)
    {
        const float retR = coreRadius + 14.0f + std::sin(rt.AnimTime * 10.0f) * 4.0f;
        context.Render.DrawCircleOutline(retR, Transform2D{corePos}, Color{255, 235, 110, 235}, 2.6f);
        context.Render.DrawLine(corePos + Vector2f{-retR - 10.0f, 0.0f}, corePos + Vector2f{-retR + 6.0f, 0.0f}, Color{255, 235, 110, 240}, 2.4f);
        context.Render.DrawLine(corePos + Vector2f{retR - 6.0f, 0.0f}, corePos + Vector2f{retR + 10.0f, 0.0f}, Color{255, 235, 110, 240}, 2.4f);
        context.Render.DrawLine(corePos + Vector2f{0.0f, -retR - 10.0f}, corePos + Vector2f{0.0f, -retR + 6.0f}, Color{255, 235, 110, 240}, 2.4f);
        context.Render.DrawLine(corePos + Vector2f{0.0f, retR - 6.0f}, corePos + Vector2f{0.0f, retR + 10.0f}, Color{255, 235, 110, 240}, 2.4f);
    }

    context.Render.DrawPointLight(corePos, isVuln ? 175.0f : 125.0f, coreCol, isVuln ? 1.45f : 1.1f, BlendMode::Add);
}

void StoryScene::RenderBossSubEntities(GameContext& context)
{
    const auto& rt = m_bossFsm.GetRuntime();
    if (rt.SubEntities.empty()) return;

    const bool isVuln = m_bossFsm.IsVulnerableWindow();
    const bool isInv = m_bossFsm.IsInvincible();
    const bool hitFlash = rt.DamageFlashTimer > 0.0f;

    // Phase 2 Split Clones: draw crackling plasma energy tether linking the 3 clones
    if (rt.SubEntities.size() == 3 && !rt.SubEntities[0].IsSurvivalFragment)
    {
        const Color arcCol = isVuln ? Color{255, 224, 90, 150} : Color{80, 225, 255, 130};
        context.Render.DrawLine(rt.SubEntities[0].Position, rt.SubEntities[1].Position, arcCol, 3.0f);
        context.Render.DrawLine(rt.SubEntities[1].Position, rt.SubEntities[2].Position, arcCol, 3.0f);
    }

    for (const auto& sub : rt.SubEntities)
    {
        const float pulse = 1.0f + 0.12f * std::sin(sub.PulseTimer);
        const float r = sub.Radius * pulse;

        const Color outerCol = hitFlash ? Colors::White
                               : (sub.IsSurvivalFragment
                                      ? ((rt.SurvivalTimer < 4.0f && std::sin(rt.AnimTime * 24.0f) > 0.0f) ? Colors::White : sub.PrimaryColor)
                                      : (isVuln ? Color{255, 220, 72, 245} : sub.PrimaryColor));

        // Outer plasma halo
        context.Render.DrawCircle(r + 8.0f, Transform2D{sub.Position}, WithAlpha(outerCol, 72));
        // Main energy shell
        context.Render.DrawCircle(r, Transform2D{sub.Position}, Color{18, 24, 42, 242});
        context.Render.DrawCircleOutline(r, Transform2D{sub.Position}, outerCol, 3.2f);
        // Inner hot plasma nucleus
        context.Render.DrawCircle(r * 0.56f, Transform2D{sub.Position}, outerCol);
        context.Render.DrawCircle(r * 0.28f, Transform2D{sub.Position}, Colors::White);

        // Orbiting energy node pips
        for (int k = 0; k < 2; ++k)
        {
            const float a = sub.Rotation + static_cast<float>(k) * kPi;
            const Vector2f orbPos = sub.Position + Vector2f{std::cos(a) * (r + 9.0f), std::sin(a) * (r + 9.0f)};
            context.Render.DrawCircle(4.5f, Transform2D{orbPos}, sub.AccentColor);
        }

        // Exposed vulnerable reticle on Phase 2 split cores
        if (isVuln && sub.IsTargetable)
        {
            context.Render.DrawCircleOutline(r + 14.0f, Transform2D{sub.Position}, Color{255, 234, 105, 235}, 2.4f);
        }
        // Immune barrier rim on Phase 3 survival fragments
        else if (isInv && sub.IsSurvivalFragment)
        {
            context.Render.DrawCircleOutline(r + 6.0f, Transform2D{sub.Position}, Color{185, 238, 255, 165}, 2.0f);
        }

        context.Render.DrawPointLight(sub.Position, sub.IsSurvivalFragment ? 105.0f : 145.0f, outerCol, 1.15f, BlendMode::Add);
    }
}

void StoryScene::RenderBossUltimatePlasmaOrbs(GameContext& context)
{
    // 1. Fullscreen High-Voltage Plasma Storm Shader Overlay (exact Workshop Plasma Ultimate shader!)
    if (m_bossPlasmaOverlayTimer > 0.0f && m_plasmaShaderId != 0 && context.Rules.GetRule(Rule::Graphics::EnableShader))
    {
        const Vector2f viewSize = context.Render.GetLogicalViewSize();
        const uint8_t shaderAlpha = static_cast<uint8_t>(std::clamp(m_bossPlasmaOverlayTimer * 65.0f, 0.0f, 165.0f));
        Color plasmaColor{190, 90, 255, shaderAlpha};
        context.Render.DrawScannerEffect(viewSize.X, viewSize.Y, Transform2D{Vector2f{0.0f, 0.0f}},
                                         plasmaColor, m_bossPlasmaAnimTime, m_plasmaShaderId);
    }

    // 2. Exact Workshop Plasma Ball Visuals (glowing ribbon trail, violet aura, electric blue ring, white-cyan core)
    for (const auto& orb : m_bossUltimatePlasmaOrbs)
    {
        for (size_t ti = 0; ti < orb.Trail.size(); ++ti)
        {
            const auto& pt = orb.Trail[ti];
            const float ratio = std::clamp(pt.Lifetime / pt.MaxLifetime, 0.0f, 1.0f);
            const float trailR = (orb.Radius * 0.65f) * ratio;
            const uint8_t trailAlpha = static_cast<uint8_t>(ratio * 165.0f);

            Transform2D tt{pt.Position};
            if (ti % 2 == 0)
            {
                context.Render.DrawCircle(trailR, tt, Color{40, 180, 255, trailAlpha});
                context.Render.DrawCircle(trailR * 0.4f, tt, Color{220, 245, 255, trailAlpha});
            }
            if (ti + 1 < orb.Trail.size())
            {
                context.Render.DrawLine(pt.Position, orb.Trail[ti + 1].Position,
                                        Color{110, 140, 255, trailAlpha}, 3.2f * ratio);
            }
        }

        const Transform2D ot{orb.Position};
        const float wPulse = std::sin(orb.AnimTime * 14.0f) * 3.0f;

        // Outer Violet / Indigo Plasma Aura
        context.Render.DrawCircleOutline(orb.Radius + 6.0f + wPulse, ot, Color{130, 40, 255, 185}, -4.0f);
        // Electric Blue Swirling Ring
        context.Render.DrawCircleOutline(orb.Radius + wPulse * 0.5f, ot, Color{0, 220, 255, 235}, -3.0f);
        // Core White-Cyan Energy Sphere
        context.Render.DrawCircle(std::max(4.0f, orb.Radius * 0.55f), ot, Color{225, 245, 255, 255});
        // Dynamic point light glow
        context.Render.DrawPointLight(orb.Position, 165.0f * orb.Scale, Color{140, 90, 255, 255}, 1.55f, BlendMode::Add);
    }
}

void StoryScene::RenderBossBullets(GameContext& context)
{
    const bool usePlasmaOrbSprite = IsPlasmaDreadnoughtEncounter() && (m_plasmaBossOrbTexId != 0);
    for (Entity b : m_bossBullets)
    {
        if (!m_registry.IsAlive(b) || !m_registry.HasComponent<Transform2D>(b) ||
            !m_registry.HasComponent<BossProjectileComponent>(b))
        {
            continue;
        }

        const auto& bTrans = m_registry.GetComponent<Transform2D>(b);
        const auto& bpc = m_registry.GetComponent<BossProjectileComponent>(b);

        if (usePlasmaOrbSprite)
        {
            // Spectacular Ultimate Plasma Orb: multi-layer ribbon trail, orbiting energy sparks & crackling corona!
            const Vector2f dir = bpc.Velocity.Normalized();
            context.Render.DrawLine(bTrans.Position - dir * (bpc.Radius * 3.4f), bTrans.Position,
                                    WithAlpha(bpc.ColorTint, 120), bpc.Radius * 1.15f);
            context.Render.DrawLine(bTrans.Position - dir * (bpc.Radius * 2.0f), bTrans.Position,
                                    Color{215, 248, 255, 210}, bpc.Radius * 0.45f);

            const float pulse = 1.0f + 0.14f * std::sin(m_storyAnimTime * 20.0f + bTrans.Position.X * 0.05f);
            const float scale = (bpc.Radius * 3.35f * pulse) / 160.0f;
            SpriteComponent orbSp{m_plasmaBossOrbTexId, Colors::White};
            context.Render.DrawSprite(orbSp, Transform2D{bTrans.Position, m_storyAnimTime * 210.0f, Vector2f{scale, scale}}, BlendMode::Add);

            // Crackling pulsing outer plasma ring + twin orbiting energy motes
            context.Render.DrawCircleOutline(bpc.Radius * (1.18f + 0.12f * std::sin(m_storyAnimTime * 16.0f)),
                                             Transform2D{bTrans.Position}, WithAlpha(bpc.ColorTint, 185), 2.2f);
            for (int k = 0; k < 2; ++k)
            {
                const float a = m_storyAnimTime * 9.5f + static_cast<float>(k) * kPi + bTrans.Position.Y * 0.03f;
                const Vector2f mote = bTrans.Position + Vector2f{std::cos(a) * (bpc.Radius * 1.35f), std::sin(a) * (bpc.Radius * 1.35f)};
                context.Render.DrawCircle(3.8f, Transform2D{mote}, (k == 0) ? Colors::White : bpc.ColorTint, BlendMode::Add);
            }

            context.Render.DrawPointLight(bTrans.Position, bpc.Radius * 6.0f, bpc.ColorTint, 1.45f, BlendMode::Add);
        }
        else
        {
            context.Render.DrawCircle(bpc.Radius + 4.0f, Transform2D{bTrans.Position},
                                      Color{bpc.ColorTint.r, bpc.ColorTint.g, bpc.ColorTint.b, 95});
            context.Render.DrawCircle(bpc.Radius, Transform2D{bTrans.Position}, bpc.ColorTint);
            context.Render.DrawCircle(bpc.Radius * 0.45f, Transform2D{bTrans.Position}, Colors::White);
            context.Render.DrawPointLight(bTrans.Position, 62.0f, bpc.ColorTint, 0.95f, BlendMode::Add);
        }
    }
}

void StoryScene::RenderBossHUD(GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;

    const auto& rt = m_bossFsm.GetRuntime();
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const bool isVuln = m_bossFsm.IsVulnerableWindow();
    const bool isInv = m_bossFsm.IsInvincible();
    const float pulse = 0.5f + 0.5f * std::sin(m_storyAnimTime * 9.0f);

    // Sleek, icon-driven Boss Health Bar aligned on Y = 130.0f with Score & Hearts!
    const float barW = std::min(720.0f, viewSize.X - 1120.0f);
    const float barH = 18.0f;
    const Vector2f barPos{viewSize.X * 0.5f, 130.0f};
    const float plateW = barW + 24.0f;
    const float plateH = barH + 16.0f;

    const Color borderCol = isVuln ? Color{255, 224, 72, static_cast<uint8_t>(200 + 55 * pulse)}
                            : (isInv ? Color{140, 220, 255, 235} : WithAlpha(rt.PrimaryColor, 215));

    // Translucent dark frame + glowing highlight when Vulnerable or taking damage
    if (isVuln)
    {
        context.Render.DrawRectangle(plateW + 14.0f, plateH + 10.0f, Transform2D{barPos},
                                     Color{255, 215, 65, static_cast<uint8_t>(24 + 28 * pulse)}, BlendMode::Add);
    }
    context.Render.DrawRectangle(plateW, plateH, Transform2D{barPos}, Color{9, 13, 24, 228});
    context.Render.DrawRectangleOutline(plateW, plateH, Transform2D{barPos}, borderCol, isVuln ? 2.6f : 1.8f);

    // Inner track
    context.Render.DrawRectangle(barW, barH, Transform2D{barPos}, Color{18, 22, 38, 242});

    // Health fill with crisp top specular sheen
    const float hpRatio = rt.GetHealthRatio();
    const Color fillCol = (rt.DamageFlashTimer > 0.0f)
                              ? Color{255, 245, 245, 255}
                              : (isInv ? Color{115, 185, 235, 240}
                                 : (isVuln ? Color{255, 215, 65, 255}
                                    : (rt.Phase == BossPhase::Phase3 ? Color{255, 55, 115, 255}
                                       : (rt.Phase == BossPhase::Phase2 ? rt.AccentColor : rt.PrimaryColor))));
    if (hpRatio > 0.001f)
    {
        const float fillW = barW * hpRatio;
        const Vector2f fillPos{barPos.X - barW * 0.5f + fillW * 0.5f, barPos.Y};
        context.Render.DrawRectangle(fillW, barH, Transform2D{fillPos}, fillCol);
        context.Render.DrawRectangle(fillW, 3.5f, Transform2D{Vector2f{fillPos.X, fillPos.Y - barH * 0.28f}},
                                     Color{255, 255, 255, 115});
    }

    // Phase threshold dividers (33% & 66%)
    const float left = barPos.X - barW * 0.5f;
    const float top = barPos.Y - barH * 0.5f;
    const float bottom = barPos.Y + barH * 0.5f;
    context.Render.DrawLine(Vector2f{left + barW * 0.33f, top}, Vector2f{left + barW * 0.33f, bottom}, Color{255, 255, 255, 200}, 2.0f);
    context.Render.DrawLine(Vector2f{left + barW * 0.66f, top}, Vector2f{left + barW * 0.66f, bottom}, Color{255, 255, 255, 200}, 2.0f);

    // 3 Visual Phase Diamonds (left of bar: lit = remaining phases, dim = broken phases)
    const int remainingPhases = (rt.Phase == BossPhase::Phase1) ? 3 : ((rt.Phase == BossPhase::Phase2) ? 2 : ((rt.Phase == BossPhase::Phase3) ? 1 : 0));
    for (int p = 0; p < 3; ++p)
    {
        const Vector2f pipPos{barPos.X - plateW * 0.5f - 24.0f - static_cast<float>(p) * 20.0f, barPos.Y};
        const bool lit = (p < remainingPhases);
        const Color pipCol = lit ? (isVuln ? Color{255, 224, 72, 255} : rt.AccentColor) : Color{52, 62, 88, 170};
        context.Render.DrawRectangle(9.0f, 9.0f, Transform2D{pipPos, 45.0f}, lit ? pipCol : Color{16, 20, 34, 210});
        context.Render.DrawRectangleOutline(9.0f, 9.0f, Transform2D{pipPos, 45.0f}, pipCol, 1.6f);
    }

    // Pure-visual Gravity Shift Directional Arrow Icon (when active)
    if (IsPlasmaDreadnoughtEncounter() && rt.IsGravityShiftActive())
    {
        const Vector2f iconPos{barPos.X + plateW * 0.5f + 30.0f, barPos.Y};
        const Vector2f gDir = rt.ActiveGravityForce.Normalized();
        const Vector2f perp{-gDir.Y, gDir.X};
        context.Render.DrawCircle(15.0f, Transform2D{iconPos}, Color{24, 14, 44, 225});
        context.Render.DrawCircleOutline(15.0f, Transform2D{iconPos}, Color{220, 105, 255, 245}, 2.2f);
        const Vector2f tail = iconPos - gDir * 7.0f;
        const Vector2f tip = iconPos + gDir * 8.0f;
        context.Render.DrawLine(tail, tip, Color{245, 225, 255, 255}, 2.8f);
        context.Render.DrawLine(tip - gDir * 5.0f + perp * 5.5f, tip, Color{245, 225, 255, 255}, 2.4f);
        context.Render.DrawLine(tip - gDir * 5.0f - perp * 5.5f, tip, Color{245, 225, 255, 255}, 2.4f);
    }
}

void StoryScene::RenderBossLasers(GameContext& context)
{
    if (m_bossEntity == NULL_ENTITY || !m_registry.IsAlive(m_bossEntity)) return;
    if (!m_registry.HasComponent<BossComponent>(m_bossEntity)) return;

    const auto& boss = m_registry.GetComponent<BossComponent>(m_bossEntity);

    for (const auto& beam : boss.LaserBeams)
    {
        if (beam.IsCharging)
        {
            const float progress = 1.0f - std::clamp(beam.ChargeTimer / std::max(0.01f, beam.ChargeDuration), 0.0f, 1.0f);
            const float blink = 0.55f + 0.45f * std::sin(progress * 28.0f);
            const uint8_t alpha = static_cast<uint8_t>((70.0f + progress * 175.0f) * blink);
            const Color warnCol{beam.BeamColor.r, beam.BeamColor.g, beam.BeamColor.b, alpha};

            const float spread = (1.0f - progress) * 26.0f;
            context.Render.DrawLine(Vector2f{beam.StartX - spread, -220.0f}, Vector2f{beam.StartX - spread, 450.0f}, warnCol, 1.8f);
            context.Render.DrawLine(Vector2f{beam.StartX + spread, -220.0f}, Vector2f{beam.StartX + spread, 450.0f}, warnCol, 1.8f);
            context.Render.DrawLine(Vector2f{beam.StartX, -220.0f}, Vector2f{beam.StartX, 450.0f}, Color{255, 255, 255, static_cast<uint8_t>(alpha * 0.7f)}, 1.2f);
            context.Render.DrawCircleOutline(18.0f + (1.0f - progress) * 20.0f, Transform2D{Vector2f{beam.StartX, 345.0f}}, warnCol, 2.2f);
        }
        else if (beam.IsFiring)
        {
            const Vector2f beamCenter{beam.StartX, 125.0f};
            context.Render.DrawRectangle(beam.Width * 1.45f, 650.0f, Transform2D{beamCenter},
                                         Color{beam.BeamColor.r, beam.BeamColor.g, beam.BeamColor.b, 95});
            context.Render.DrawRectangle(beam.Width, 650.0f, Transform2D{beamCenter}, beam.BeamColor);
            context.Render.DrawRectangle(beam.Width * 0.4f, 650.0f, Transform2D{beamCenter}, Color{255, 255, 255, 250});
            context.Render.DrawPointLight(Vector2f{beam.StartX, 340.0f}, 110.0f, beam.BeamColor, 1.25f, BlendMode::Add);
        }
    }
}

void StoryScene::RenderDialogueModal(GameContext& context)
{
    const auto& chapter = m_chapters[static_cast<size_t>(m_currentChapterIndex)];
    const auto& cards = m_isIntroDialogue ? chapter.IntroDialogue : chapter.OutroDialogue;
    if (m_dialogueCardIndex >= cards.size()) return;

    const auto& card = cards[m_dialogueCardIndex];

    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float modalWidth = std::min(1440.0f, viewSize.X - 200.0f);
    const float modalHeight = 230.0f;
    const float modalCenterX = viewSize.X * 0.5f;
    const float modalCenterY = viewSize.Y - 160.0f;
    const Vector2f modalPos{modalCenterX, modalCenterY};

    context.Render.DrawRectangle(modalWidth, modalHeight, Transform2D{modalPos}, Color{12, 16, 28, 248});

    const float left = modalCenterX - modalWidth * 0.5f;
    const float right = modalCenterX + modalWidth * 0.5f;
    const float top = modalCenterY - modalHeight * 0.5f;
    const float bottom = modalCenterY + modalHeight * 0.5f;

    context.Render.DrawLine(Vector2f{left, top}, Vector2f{right, top}, card.SpeakerColor, 4.0f);
    context.Render.DrawLine(Vector2f{left, bottom}, Vector2f{right, bottom}, Color{54, 68, 96, 220}, 2.0f);
    context.Render.DrawLine(Vector2f{left, top}, Vector2f{left, bottom}, Color{54, 68, 96, 220}, 2.0f);
    context.Render.DrawLine(Vector2f{right, top}, Vector2f{right, bottom}, Color{54, 68, 96, 220}, 2.0f);

    const std::string speakerHeader = card.SpeakerName + "   -   " + card.SpeakerRole;
    context.Render.DrawText(speakerHeader,
                            m_fontId, 34.0f,
                            Transform2D{Vector2f{left + 40.0f, top + 22.0f}},
                            card.SpeakerColor);

    const std::string visibleText = card.Text.substr(0, static_cast<size_t>(std::max(0, m_dialogueVisibleChars)));
    const std::string wrappedText = context.Render.WrapText(visibleText, modalWidth - 80.0f, m_bodyFontId, 26.0f);
    context.Render.DrawText(wrappedText,
                            m_bodyFontId, 26.0f,
                            Transform2D{Vector2f{left + 40.0f, top + 76.0f}},
                            Color{236, 244, 255, 255});
}
