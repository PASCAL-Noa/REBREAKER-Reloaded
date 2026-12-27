#include "Scenes/CustomLevelPlayScene.h"
#include "Scenes/RobostockScene.h"
#include "Factories/BrickFactory.h"
#include "Resources/ResourceManager.h"
#include "Core/GameContext.h"
#include "Core/GameRules.h"
#include "Core/ProfileManager.h"
#include "Core/SceneManager.h"
#include "ECS/Systems/DynamicEventSystem.h"
#include "ECS/Systems/PaddleSystem.h"
#include "ECS/Systems/BallSystem.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/BoxCollider.h"
#include "ECS/Components/RigidBody.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/LightSourceComponent.h"
#include "TweenEffects/TweenEffects.h"
#include "AudioMixer.h"
#include <algorithm>
#include <cmath>

CustomLevelPlayScene::CustomLevelPlayScene(std::string singleLevelId)
    : m_isPlaylist(false)
{
    if (!singleLevelId.empty())
    {
        m_levelIds.push_back(std::move(singleLevelId));
    }
}

CustomLevelPlayScene::CustomLevelPlayScene(std::vector<std::string> playlistLevelIds, std::string playlistName)
    : m_levelIds(std::move(playlistLevelIds))
    , m_playlistName(std::move(playlistName))
    , m_isPlaylist(true)
{
    if (m_levelIds.size() > CustomPlaylist::MAX_SLOTS)
    {
        m_levelIds.resize(CustomPlaylist::MAX_SLOTS);
    }
}

void CustomLevelPlayScene::OnInit(GameContext& context)
{
    GameScene::OnInit(context);
    m_playlist.Clear();

    m_bossLaserSfxId = context.Resources.LoadResource("Resources/audio/sfx/powerup_laser.wav");
    m_zone1Env.LoadAssets(context.Resources);
    m_zone1Env.Reset();
    m_act3Encounter.LoadAssets(context.Resources);
    m_droneFrames[0] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f0.png");
    m_droneFrames[1] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f1.png");
    m_droneFrames[2] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f2.png");
    m_droneFrames[3] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f3.png");
    m_droneTexId = m_droneFrames[0];
    m_plasmaCellTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_plasma_cell_f0.png");
    m_bumperTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_bumper_node.png");
    m_bumperHexTexId = context.Resources.LoadResource("Resources/sprite/boss/space_bumper_hex.png");
    m_bumperSfxId = context.Resources.LoadResource("Resources/audio/sfx/story/z1_bumper_bounce.wav");

    if (m_uiController)
    {
        m_uiController->SetOnQuitOverride([this]()
        {
            if (mp_context)
            {
                ReturnToRobostock(*mp_context);
            }
        });
    }

    if (m_levelIds.empty())
    {
        ReturnToRobostock(context);
        return;
    }

    m_currentSlot = 0;
    LoadSlotLevel(0, context, false);
    StartCountdown();
    if (m_uiController)
    {
        m_uiController->ShowState(GameUIState::Countdown);
    }
}

bool CustomLevelPlayScene::IsGameOver() const
{
    return GameScene::IsGameOver();
}

bool CustomLevelPlayScene::IsLevelCleared() const
{
    if (IsCountdownActive() || IsPaddleExploding())
    {
        return false;
    }
    if (m_brickCount > 0)
    {
        return false;
    }
    // Only cleared when no playable page remains on the current level
    return !FindNextPlayablePage(m_activePageIndex + 1).has_value();
}

bool CustomLevelPlayScene::HasNextLevel() const
{
    // Single levels NEVER chain; only Special Playlists chain their slots
    return m_isPlaylist && (m_currentSlot + 1 < m_levelIds.size());
}

void CustomLevelPlayScene::LoadLevel(int levelIndex, bool preserveStats)
{
    if (!mp_context || m_levelIds.empty())
    {
        return;
    }
    const size_t clamped = static_cast<size_t>(std::clamp(levelIndex, 0, static_cast<int>(m_levelIds.size()) - 1));
    m_currentSlot = clamped;
    LoadSlotLevel(clamped, *mp_context, preserveStats);
}

void CustomLevelPlayScene::AdvanceToNextLevel()
{
    if (!mp_context || !HasNextLevel())
    {
        return;
    }
    ++m_currentSlot;
    LoadSlotLevel(m_currentSlot, *mp_context, true);
}

void CustomLevelPlayScene::OnVictoryEnter()
{
    GameScene::OnVictoryEnter();
    m_victoryReturnActive = true;
    m_victoryReturnTimer = 1.65f;
}

void CustomLevelPlayScene::FullReset()
{
    if (!mp_context || m_levelIds.empty())
    {
        return;
    }

    m_victoryReturnActive = false;
    m_victoryReturnTimer = 0.0f;
    m_currentSlot = 0;
    m_scoreManager.Reset();
    SetUltimateCharge(0.0f);
    m_lives = 3;
    mp_context->Events.Publish(LivesChangedEvent(m_lives));

    LoadSlotLevel(0, *mp_context, false);
    StartCountdown();
    if (mp_state_machine)
    {
        mp_state_machine->SetState(static_cast<int>(SceneState::Countdown));
    }
    if (m_uiController)
    {
        m_uiController->ShowState(GameUIState::Countdown);
    }
}

void CustomLevelPlayScene::OnReplayRequested()
{
    FullReset();
}

void CustomLevelPlayScene::RestorePostUltimateMusic()
{
    if (!mp_context || !m_musicEnabled)
    {
        return;
    }
    const auto& thm = m_levelData.GetTheme();
    size_t expandedCount = 0;
    for (const auto& item : thm.MusicQueue) expandedCount += static_cast<size_t>(std::clamp(item.LoopCount, 1, 5));
    const bool singleLoop = (expandedCount <= 1 && thm.MusicPlaylist.size() <= 1);
    mp_context->Audio.SetMusicEditMode(false, 0.1f);
    mp_context->Audio.PlayMusic(thm.MusicTrack, AudioMixer::kNominalMusicLevel, singleLoop);
}

std::optional<size_t> CustomLevelPlayScene::FindNextPlayablePage(size_t startIndex) const
{
    for (size_t i = startIndex; i < m_levelData.GetPageCount(); ++i)
    {
        if (m_levelData.GetBreakableBrickCount(i) > 0)
        {
            return i;
        }
    }
    return std::nullopt;
}

void CustomLevelPlayScene::LoadSlotLevel(size_t slotIndex, GameContext& context, bool preserveStats)
{
    if (slotIndex >= m_levelIds.size())
    {
        return;
    }

    m_levelElapsed = 0.0f;
    m_nextQueuedEventIdx = 0;
    m_initialEventTriggered = false;

    ClearActiveUltimates();
    ClearVisualMalus();
    RestoreTemporalAudio(0.05f);
    ResetPaddleDurability(0.0f);
    m_eventRipples.clear();
    m_eventToastTimer = 0.0f;

    if (!m_library.LoadLevelData(m_levelIds[slotIndex], m_levelData))
    {
        m_levelData.ClearGrid();
        m_levelData.ProceduralGenerate(24, 1, true, static_cast<unsigned int>(slotIndex + 1));
    }

    const bool manualOverride = context.Rules.GetRule(Rule::Gameplay::ManualOverride);
    const auto& rules = m_levelData.GetGamerules();
    if (!manualOverride)
    {
        context.Rules.SetRule(Rule::Gameplay::HazardZonesEnabled, rules.HazardZones);
        context.Rules.SetRule(Rule::Gameplay::ArenaEventsEnabled, rules.ArenaEvents);
        context.Rules.SetRule(Rule::Gameplay::InfiniteLives, rules.InfiniteLives);
    }

    ApplyCustomTheme(context);

    if (mp_eventSystem)
    {
        const bool eventsOn = manualOverride
            ? context.Rules.GetRule(Rule::Gameplay::ArenaEventsEnabled)
            : rules.ArenaEvents;
        mp_eventSystem->SetEnabled(eventsOn);
        mp_eventSystem->SetIntervalRange(18.0f, 30.0f);
        mp_eventSystem->ResetLifecycle();
    }

    m_activePageIndex = FindNextPlayablePage(0).value_or(0);
    RebuildPlayfieldFromPage(m_activePageIndex, context, true);
    m_pageBannerTimer = (m_levelData.GetPageCount() > 1 || m_isPlaylist) ? 2.0f : 0.0f;

    if (!preserveStats)
    {
        SetUltimateCharge(0.0f);
        m_lives = 3;
        context.Events.Publish(LivesChangedEvent(m_lives));
    }

    if (mp_paddleSystem)
    {
        mp_paddleSystem->SetInputEnabled(true);
    }

    ResetBallAndPaddle();

    m_playlist.Clear();
    const auto& thm = m_levelData.GetTheme();
    size_t expandedCount = 0;
    if (!thm.MusicQueue.empty())
    {
        for (const auto& item : thm.MusicQueue)
        {
            if (item.TrackPath.empty()) continue;
            const int loops = std::clamp(item.LoopCount, 1, 5);
            for (int r = 0; r < loops; ++r)
            {
                m_playlist.AddTrack(context, item.TrackPath);
                ++expandedCount;
            }
        }
    }
    else
    {
        for (const auto& trk : thm.MusicPlaylist)
        {
            if (!trk.empty())
            {
                m_playlist.AddTrack(context, trk);
                ++expandedCount;
            }
        }
    }

    if (m_musicEnabled)
    {
        context.Audio.SetMusicEditMode(false, 0.1f);
        const bool singleLoop = (expandedCount <= 1);
        context.Audio.PlayMusic(thm.MusicTrack, AudioMixer::kNominalMusicLevel, singleLoop);
    }
}

void CustomLevelPlayScene::ApplyCustomTheme(GameContext& context)
{
    (void)context;
    const auto& thm = m_levelData.GetTheme();
    const LevelTheme built = LevelData::BuildLevelTheme(thm);
    ApplyCustomLighting(built, thm.PaddleConeColor, thm.PaddleConeAngle, thm.PaddleLightRange, thm.PaddleLightIntensity);
}

void CustomLevelPlayScene::RebuildPlayfieldFromPage(size_t pageIdx, GameContext& context, bool withDescent)
{
    (void)context;
    m_registry.View<BrickComponent>([this](const Entity e, BrickComponent&)
    {
        m_registry.DestroyEntityDeferred(e);
    });
    m_registry.ProcessDeferredCommands();

    m_turretBricks.clear();
    m_turretBullets.clear();
    m_patrolDrones.clear();
    m_orbitalBumpers.clear();
    m_brickCount = 0;

    const auto& gr = m_levelData.GetGamerules();
    const auto& thm = m_levelData.GetTheme();
    m_act3Encounter.Reset(std::clamp(thm.BackgroundStageVariant, 7, 9), false);
    m_act3Encounter.ConfigureOrbitalWaves(gr.OrbitalBrickWaves, gr.OrbitalBrickInterval, gr.OrbitalBrickWaveCount);

    for (int r = 0; r < LevelData::GRID_ROWS; ++r)
    {
        for (int c = 0; c < LevelData::GRID_COLS; ++c)
        {
            const EditorCellData cell = m_levelData.GetCell(c, r, pageIdx);
            if (cell.Type == EditorTileType::Empty)
            {
                continue;
            }

            const Vector2f pos = m_levelData.GetCellCenter(c, r);

            if (cell.Type == EditorTileType::OrbitalBumper)
            {
                m_orbitalBumpers.push_back(OrbitalBumper{
                    .Position = pos, .BasePosition = pos, .Radius = cell.EntityRadius,
                    .BounceBoost = cell.EntityBounceBoost, .FlashTimer = 0.0f, .HitCooldown = 0.0f,
                    .MoveAmpX = cell.MoveAmplitudeX, .MoveSpeed = cell.MoveSpeed, .MovePhase = cell.MovePhase,
                    .VisualSkin = cell.VisualSkin,
                    .Accent = cell.UseCustomColor ? cell.CustomColor : Color{85, 236, 255, 255}
                });
                continue;
            }
            if (cell.Type == EditorTileType::PlasmaSkirmisher ||
                cell.Type == EditorTileType::PlasmaDasher ||
                cell.Type == EditorTileType::TopWeakDeflector)
            {
                Act3MobKind kind = Act3MobKind::PlasmaSkirmisher;
                if (cell.Type == EditorTileType::PlasmaDasher) kind = Act3MobKind::PlasmaDasher;
                else if (cell.Type == EditorTileType::TopWeakDeflector) kind = Act3MobKind::TopWeakDeflector;
                m_act3Encounter.SpawnCustomMob(kind, pos, cell.MoveAmplitudeX, cell.MoveSpeed, cell.MovePhase,
                                               cell.HitPoints, cell.EntityAttackCooldown, cell.EntityAttackSpeed,
                                               cell.EntityDamage, cell.EntityBounceBoost);
                continue;
            }
            if (cell.Type == EditorTileType::HazardZone)
            {
                if (gr.HazardZones)
                {
                    const HazardEffectType eff = (cell.HazardEffect == 1) ? HazardEffectType::CameraTilt : HazardEffectType::ScreenGlitch;
                    SpawnHazardZone(pos, Vector2f{cell.EntityRadius * 3.8f, cell.EntityRadius * 1.1f}, eff, 1.25f);
                }
                continue;
            }

            BrickType bType = BrickType::Light;
            bool isSpecial = false;
            uint32_t texId = m_brickTexId;

            switch (cell.Type)
            {
            case EditorTileType::Light:       bType = BrickType::Light; break;
            case EditorTileType::Medium:      bType = BrickType::Medium; break;
            case EditorTileType::Hard:        bType = BrickType::Hard; break;
            case EditorTileType::Special:     bType = BrickType::Special; isSpecial = true; break;
            case EditorTileType::Metal:       bType = BrickType::Metal; break;
            case EditorTileType::Bomb:        bType = BrickType::Bomb; if (cell.VisualSkin == 1 && m_plasmaCellTexId != 0) texId = m_plasmaCellTexId; break;
            case EditorTileType::Turret:      bType = BrickType::Hard; break;
            case EditorTileType::Lantern:     bType = BrickType::Lantern; break;
            case EditorTileType::Event:       bType = BrickType::Event; break;
            case EditorTileType::PatrolDrone: bType = BrickType::Hard; if (m_droneTexId != 0) texId = m_droneTexId; break;
            case EditorTileType::PlasmaCell:  bType = BrickType::Bomb; if (m_plasmaCellTexId != 0) texId = m_plasmaCellTexId; break;
            default: break;
            }

            Entity bEntity = BrickFactory::Create(m_registry, pos.X, pos.Y, bType, isSpecial, texId, 0, cell.HitPoints);

            if (cell.Type == EditorTileType::PatrolDrone)
            {
                if (m_registry.HasComponent<SpriteComponent>(bEntity))
                    m_registry.GetComponent<SpriteComponent>(bEntity).Tint = Colors::White;
                m_patrolDrones.push_back(PatrolDrone{
                    bEntity, pos, pos.X, cell.MoveAmplitudeX, cell.MoveSpeed, cell.MovePhase,
                    cell.DroneSpawnMode, cell.DroneSpawnZone, cell.DroneSpecificMob
                });
            }
            else if ((cell.Type == EditorTileType::PlasmaCell || (cell.Type == EditorTileType::Bomb && cell.VisualSkin == 1)) &&
                     m_registry.HasComponent<SpriteComponent>(bEntity))
            {
                m_registry.GetComponent<SpriteComponent>(bEntity).Tint = Colors::White;
            }

            if (m_registry.HasComponent<BrickComponent>(bEntity))
            {
                auto& bComp = m_registry.GetComponent<BrickComponent>(bEntity);
                if (cell.Type == EditorTileType::Special)
                {
                    if (!cell.RandomPowerUp)
                    {
                        bComp.HasForcedPowerUp = true;
                        bComp.ForcedPowerUp = cell.SpecificPowerUp;
                    }
                    bComp.RegenEnabled = cell.PowerUpRegenEnabled;
                    bComp.RegenCooldown = cell.PowerUpRegenCooldown;
                }
                else if (cell.Type == EditorTileType::Event)
                {
                    bComp.IsEventBrick = true;
                    bComp.RandomEvent = cell.RandomEvent;
                    bComp.TriggeredEvent = cell.SpecificEvent;
                    bComp.EventTriggerOnHit = cell.EventTriggerOnHit;
                    if (m_registry.HasComponent<SpriteComponent>(bEntity))
                    {
                        m_registry.GetComponent<SpriteComponent>(bEntity).Tint = LevelData::GetDisplayColorForCell(cell);
                    }
                }
                else if (cell.Type == EditorTileType::Bomb)
                {
                    bComp.BombBlastTier = std::clamp(cell.BombBlastTier, 0, 2);
                }
                else if (cell.Type == EditorTileType::Metal)
                {
                    bComp.MetalBounceBoost = std::clamp(cell.MetalBounceBoost, 1.0f, 1.45f);
                }
            }

            if (cell.UseCustomColor && m_registry.HasComponent<SpriteComponent>(bEntity) &&
                (cell.Type == EditorTileType::Light || cell.Type == EditorTileType::Medium || cell.Type == EditorTileType::Hard))
            {
                m_registry.GetComponent<SpriteComponent>(bEntity).Tint = cell.CustomColor;
            }

            if (cell.Type == EditorTileType::Lantern)
            {
                if (m_registry.HasComponent<LightSourceComponent>(bEntity))
                {
                    auto& light = m_registry.GetComponent<LightSourceComponent>(bEntity);
                    light.LightColor = cell.LanternLightColor;
                    light.Radius = std::clamp(cell.LanternLightRadius, 80.0f, 520.0f);
                    light.Intensity = std::clamp(cell.LanternLightIntensity, 0.2f, 2.5f);
                }
                if (m_registry.HasComponent<SpriteComponent>(bEntity))
                {
                    m_registry.GetComponent<SpriteComponent>(bEntity).Tint = cell.LanternLightColor;
                }
            }

            if (bType != BrickType::Metal && bType != BrickType::Special)
            {
                ++m_brickCount;
            }

            if (cell.Type == EditorTileType::Turret)
            {
                if (m_registry.HasComponent<SpriteComponent>(bEntity))
                {
                    m_registry.GetComponent<SpriteComponent>(bEntity).Tint =
                        (cell.HitPoints > 3) ? BrickFactory::GetColorForHitPoints(cell.HitPoints) : Color{255, 45, 55, 255};
                }
                m_turretBricks.push_back(TurretBrick{
                    .EntityId = bEntity,
                    .ShootTimer = cell.TurretInitialDelay + static_cast<float>(m_turretBricks.size()) * 0.35f,
                    .Cooldown = cell.TurretCooldown,
                    .ProjectileSpeed = cell.TurretProjectileSpeed,
                    .Damage = cell.TurretDamage,
                    .Aimed = cell.TurretAimed,
                    .BaseHP = cell.HitPoints
                });
            }

            if (withDescent)
            {
                BeginBrickDescent(bEntity, pos.Y, 340.0f, 360.0f);
            }
        }
    }

    m_initialBrickCount = std::max(1, m_brickCount);
}

void CustomLevelPlayScene::OnUpdate(float dt, GameContext& context)
{
    GameScene::OnUpdate(dt, context);

    // Auto-return to Robostock once single level or Special Playlist completes
    if (m_victoryReturnActive)
    {
        m_victoryReturnTimer -= dt;
        const bool skipNow = context.Input.IsKeyPress(KeyCode::Space) ||
                             context.Input.IsKeyPress(KeyCode::Enter) ||
                             context.Input.IsKeyPress(KeyCode::Escape);
        if (m_victoryReturnTimer <= 0.0f || skipNow)
        {
            m_victoryReturnActive = false;
            ReturnToRobostock(context);
            return;
        }
    }

    if (m_pageBannerTimer > 0.0f)
    {
        m_pageBannerTimer = std::max(0.0f, m_pageBannerTimer - dt);
    }

    const int curState = mp_state_machine ? mp_state_machine->GetCurrentState() : -1;
    if (curState != static_cast<int>(SceneState::Playing))
    {
        // Strictly freeze turrets, projectiles, scheduled events, and timers while paused / in transition
        return;
    }

    // Multi-page progression within the current custom level
    if (!IsCountdownActive() && !IsPaddleExploding() && m_brickCount <= 0)
    {
        if (auto nextPage = FindNextPlayablePage(m_activePageIndex + 1); nextPage.has_value())
        {
            m_activePageIndex = *nextPage;
            RebuildPlayfieldFromPage(m_activePageIndex, context, true);
            m_pageBannerTimer = 2.0f;
            if (m_audioEnabled && m_levelClearSfxId != 0)
            {
                context.Audio.PlaySfx(m_levelClearSfxId, 65.0f, 1.1f);
            }
        }
    }

    // Initial Event triggered once right when gameplay starts after countdown
    if (!m_initialEventTriggered && !IsCountdownActive() && !IsPaddleExploding())
    {
        m_initialEventTriggered = true;
        const ArenaEventType initEv = m_levelData.GetInitialEvent();
        if (initEv != ArenaEventType::None && mp_eventSystem)
        {
            mp_eventSystem->TriggerEvent(initEv, /*skipWarning=*/true, /*subtleNotification=*/false);
        }
    }

    // Scheduled EventQueue execution (with alarm!)
    const auto& queue = m_levelData.GetEventQueue();
    if (mp_eventSystem && m_nextQueuedEventIdx < queue.size() && !IsCountdownActive() && !IsPaddleExploding())
    {
        m_levelElapsed += dt;
        const auto& nextEv = queue[m_nextQueuedEventIdx];
        if (m_levelElapsed >= nextEv.TriggerDelay)
        {
            if (nextEv.Type == EditorEventType::OrbitalBrickWave)
            {
                m_act3Encounter.ConfigureOrbitalWaves(m_levelData.GetGamerules().OrbitalBrickWaves,
                                                      m_levelData.GetGamerules().OrbitalBrickInterval,
                                                      m_levelData.GetGamerules().OrbitalBrickWaveCount);
                m_act3Encounter.TriggerOrbitalBrickWave(m_levelData.GetGamerules().OrbitalBrickWaveCount);
                m_levelElapsed = 0.0f;
                ++m_nextQueuedEventIdx;
            }
            else if (!mp_eventSystem->IsEventActive())
            {
                mp_eventSystem->TriggerEvent(LevelData::MapEditorEventToArenaEvent(nextEv.Type), false);
                m_levelElapsed = 0.0f;
                ++m_nextQueuedEventIdx;
            }
        }
    }

    m_animTime += dt;
    {
        const auto& thm = m_levelData.GetTheme();
        if (thm.BackgroundStyle == EditorBackgroundStyle::Zone1NeonCity ||
            thm.BackgroundStyle == EditorBackgroundStyle::Zone1OrbitalAscent ||
            thm.BackgroundStyle == EditorBackgroundStyle::Zone1DeepSpace)
        {
            m_zone1Env.Update(dt, static_cast<int>(thm.BackgroundStyle) - 1, thm.BackgroundStageVariant);
        }
    }

    if (IsPaddleExploding() || IsBallDying())
    {
        return;
    }

    UpdateTurrets(dt, context);
    UpdateCampaignEntities(dt, context);
}

bool CustomLevelPlayScene::RenderCustomArenaBackground(GameContext& context, const Color& /*bgColor*/, const Vector2f& camPos, const Vector2f& paddlePos)
{
    const auto& thm = m_levelData.GetTheme();
    if (thm.BackgroundStyle == EditorBackgroundStyle::Zone1NeonCity ||
        thm.BackgroundStyle == EditorBackgroundStyle::Zone1OrbitalAscent ||
        thm.BackgroundStyle == EditorBackgroundStyle::Zone1DeepSpace)
    {
        m_zone1Env.Render(context.Render, static_cast<int>(thm.BackgroundStyle) - 1, thm.BackgroundStageVariant, camPos, paddlePos);
        return true;
    }
    return false;
}

void CustomLevelPlayScene::RenderCustomLights(GameContext& context, const Vector2f& camPos, const Vector2f& paddlePos) const
{
    const auto& thm = m_levelData.GetTheme();
    if (thm.BackgroundStyle == EditorBackgroundStyle::Zone1NeonCity ||
        thm.BackgroundStyle == EditorBackgroundStyle::Zone1OrbitalAscent ||
        thm.BackgroundStyle == EditorBackgroundStyle::Zone1DeepSpace)
    {
        m_zone1Env.RenderLights(context.Render, static_cast<int>(thm.BackgroundStyle) - 1, thm.BackgroundStageVariant, camPos, paddlePos);
    }
    for (const auto& b : m_orbitalBumpers)
    {
        const float flash = std::clamp(b.FlashTimer / 0.25f, 0.0f, 1.0f);
        context.Render.DrawPointLight(b.Position, 115.0f + flash * 90.0f, b.Accent, 0.65f + flash * 0.9f, BlendMode::Add);
    }
    if (m_act3Encounter.IsActive())
    {
        m_act3Encounter.RenderLights(context.Render);
    }
}

void CustomLevelPlayScene::OnRender(GameContext& context)
{
    GameScene::OnRender(context);
}

void CustomLevelPlayScene::RenderSceneWorldOverlay(GameContext& context)
{
    RenderTurrets(context);
    RenderCampaignEntities(context);
}

void CustomLevelPlayScene::UpdateCampaignEntities(float dt, GameContext& context)
{
    const int droneFrameIdx = static_cast<int>(m_animTime * 8.0f) % 4;
    for (auto it = m_patrolDrones.begin(); it != m_patrolDrones.end(); )
    {
        if (!m_registry.IsAlive(it->EntityId) || m_registry.IsPendingDestroy(it->EntityId) ||
            !m_registry.HasComponent<Transform2D>(it->EntityId))
        {
            if (it->SpawnMode > 0)
            {
                const uint32_t sfx = m_act3Encounter.TriggerDroneReinforcement(
                    it->LastPosition, it->SpawnMode, it->SpawnZone, it->SpecificMob);
                SpawnExplosionParticles(it->LastPosition, Color{255, 70, 90, 255}, 18);
                if (m_audioEnabled && sfx != 0)
                {
                    context.Audio.PlaySfx(sfx, 78.0f, 1.0f);
                }
            }
            it = m_patrolDrones.erase(it);
            continue;
        }
        auto& tr = m_registry.GetComponent<Transform2D>(it->EntityId);
        if (!m_registry.HasComponent<BrickComponent>(it->EntityId) || !m_registry.GetComponent<BrickComponent>(it->EntityId).IsDescending)
        {
            tr.Position.X = std::clamp(it->BaseX + std::sin(m_animTime * it->Speed + it->Phase) * it->Amplitude, -715.0f, 715.0f);
        }
        it->LastPosition = tr.Position;
        if (m_droneFrames[droneFrameIdx] != 0 && m_registry.HasComponent<SpriteComponent>(it->EntityId))
        {
            m_registry.GetComponent<SpriteComponent>(it->EntityId).TextureId = m_droneFrames[droneFrameIdx];
        }
        ++it;
    }

    for (auto& b : m_orbitalBumpers)
    {
        if (b.FlashTimer > 0.0f) b.FlashTimer = std::max(0.0f, b.FlashTimer - dt);
        if (b.HitCooldown > 0.0f) b.HitCooldown = std::max(0.0f, b.HitCooldown - dt);
        if (b.MoveAmpX > 0.5f && b.MoveSpeed > 0.01f)
            b.Position.X = std::clamp(b.BasePosition.X + std::sin(m_animTime * b.MoveSpeed + b.MovePhase) * b.MoveAmpX, -730.0f, 730.0f);
    }

    if (!m_orbitalBumpers.empty() && mp_ballSystem)
    {
        for (Entity ballEnt : mp_ballSystem->GetBalls())
        {
            if (!m_registry.IsAlive(ballEnt) || m_registry.IsPendingDestroy(ballEnt)) continue;
            if (!m_registry.HasComponent<Transform2D>(ballEnt) || !m_registry.HasComponent<RigidBody>(ballEnt)) continue;
            auto& trans = m_registry.GetComponent<Transform2D>(ballEnt);
            auto& rb = m_registry.GetComponent<RigidBody>(ballEnt);
            for (auto& b : m_orbitalBumpers)
            {
                if (b.HitCooldown > 0.0f) continue;
                const Vector2f diff = trans.Position - b.Position;
                const float hitR = b.Radius + 14.0f;
                if (diff.X * diff.X + diff.Y * diff.Y <= hitR * hitR)
                {
                    const float dist = std::max(diff.Length(), 0.001f);
                    const Vector2f n = diff / dist;
                    const float speed = std::clamp(rb.Velocity.Length() * b.BounceBoost, 520.0f, 920.0f);
                    trans.Position = b.Position + n * (hitR + 2.0f);
                    rb.Velocity = n * speed;
                    b.FlashTimer = 0.25f;
                    b.HitCooldown = 0.08f;
                    m_scoreManager.AddScore(40);
                    SpawnExplosionParticles(b.Position + n * b.Radius, b.Accent, 10);
                    if (m_audioEnabled && m_bumperSfxId != 0) context.Audio.PlaySfx(m_bumperSfxId, 72.0f, 1.0f);
                    break;
                }
            }
        }
    }

    if (m_act3Encounter.IsActive())
    {
        Vector2f paddlePos{0.0f, 350.0f};
        Vector2f paddleHalfSize{62.0f, 12.0f};
        const bool hasPaddle = m_registry.IsAlive(m_paddle) && !IsPaddleExploding() &&
                               m_registry.HasComponent<Transform2D>(m_paddle) && m_registry.HasComponent<BoxCollider>(m_paddle);
        if (hasPaddle)
        {
            const auto& pTr = m_registry.GetComponent<Transform2D>(m_paddle);
            const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
            paddlePos = pTr.Position;
            paddleHalfSize = pCol.GetEffectiveSize(pTr.Scale) * 0.5f;
        }
        std::vector<BallPhysicsProxy> proxies;
        std::vector<Entity> ents;
        if (mp_ballSystem)
        {
            for (Entity ballEnt : mp_ballSystem->GetBalls())
            {
                if (!m_registry.IsAlive(ballEnt) || m_registry.IsPendingDestroy(ballEnt)) continue;
                if (!m_registry.HasComponent<Transform2D>(ballEnt) || !m_registry.HasComponent<RigidBody>(ballEnt)) continue;
                proxies.push_back(BallPhysicsProxy{
                    static_cast<uint32_t>(ballEnt),
                    m_registry.GetComponent<Transform2D>(ballEnt).Position,
                    m_registry.GetComponent<RigidBody>(ballEnt).Velocity,
                    14.0f, false
                });
                ents.push_back(ballEnt);
            }
        }
        const bool allowCombat = !IsCountdownActive() && !IsPaddleExploding() && !IsBallDying() && !IsBallAttached();
        const Act3StepResult res = m_act3Encounter.Step(dt, allowCombat, paddlePos, paddleHalfSize, proxies);
        for (size_t i = 0; i < proxies.size(); ++i)
        {
            if (!proxies[i].Modified || !m_registry.IsAlive(ents[i])) continue;
            m_registry.GetComponent<Transform2D>(ents[i]).Position = proxies[i].Position;
            m_registry.GetComponent<RigidBody>(ents[i]).Velocity = proxies[i].Velocity;
        }
        if (res.BonusScore > 0) m_scoreManager.AddScore(res.BonusScore);
        for (const auto& p : res.Particles) SpawnExplosionParticles(p.Position, p.Tint, p.Count);
        if (m_audioEnabled)
        {
            for (const auto& sfx : res.SfxTriggers)
                if (sfx.SfxId != 0) context.Audio.PlaySfx(sfx.SfxId, sfx.Volume, sfx.Pitch);
        }
        if (res.ScreenShakeIntensity > 0.1f) TweenEffects::Shake(m_registry, m_camera, 0.20f, res.ScreenShakeIntensity);
        if (res.PaddleDamage > 0.0f && hasPaddle && !IsPaddleExploding()) DamagePaddle(res.PaddleDamage, res.PaddleHitPos, context);

        // Laser Power-Up hits against Act III mobs & orbital bricks
        if (allowCombat && mp_ballSystem)
        {
            auto& lasers = mp_ballSystem->GetLasers();
            if (!lasers.empty())
            {
                std::vector<std::pair<uint32_t, Vector2f>> laserPositions;
                laserPositions.reserve(lasers.size());
                for (Entity lEnt : lasers)
                {
                    if (m_registry.IsAlive(lEnt) && !m_registry.IsPendingDestroy(lEnt) && m_registry.HasComponent<Transform2D>(lEnt))
                    {
                        laserPositions.emplace_back(static_cast<uint32_t>(lEnt), m_registry.GetComponent<Transform2D>(lEnt).Position);
                    }
                }
                std::vector<uint32_t> consumed;
                const Act3StepResult lRes = m_act3Encounter.CheckLaserHits(laserPositions, consumed);
                for (uint32_t id : consumed)
                {
                    Entity lEnt = static_cast<Entity>(id);
                    if (m_registry.IsAlive(lEnt)) m_registry.DestroyEntityDeferred(lEnt);
                    std::erase(lasers, lEnt);
                }
                if (lRes.BonusScore > 0) m_scoreManager.AddScore(lRes.BonusScore);
                for (const auto& p : lRes.Particles) SpawnExplosionParticles(p.Position, p.Tint, p.Count);
                for (const auto& drop : lRes.PowerUpDrops) SpawnPowerUp(drop.Position);
                if (m_audioEnabled)
                {
                    for (const auto& sfx : lRes.SfxTriggers)
                        if (sfx.SfxId != 0) context.Audio.PlaySfx(sfx.SfxId, sfx.Volume, sfx.Pitch);
                }
                if (lRes.ScreenShakeIntensity > 0.1f) TweenEffects::Shake(m_registry, m_camera, 0.20f, lRes.ScreenShakeIntensity);
            }
        }
    }
}

void CustomLevelPlayScene::RenderCampaignEntities(GameContext& context) const
{
    auto& registry = const_cast<Registry&>(m_registry);
    for (const auto& d : m_patrolDrones)
    {
        if (!registry.IsAlive(d.EntityId) || !registry.HasComponent<Transform2D>(d.EntityId)) continue;
        const Vector2f pos = registry.GetComponent<Transform2D>(d.EntityId).Position;
        const float eyePulse = 0.5f + 0.5f * std::sin(m_animTime * 8.5f + d.Phase);
        context.Render.DrawPointLight(pos, 52.0f, Color{255, 40, 60, 220}, 0.45f + 0.30f * eyePulse, BlendMode::Add);
    }

    for (const auto& b : m_orbitalBumpers)
    {
        const float flash = std::clamp(b.FlashTimer / 0.25f, 0.0f, 1.0f);
        const bool useHex = (b.VisualSkin == 1 && m_bumperHexTexId != 0);
        const uint32_t texId = useHex ? m_bumperHexTexId : m_bumperTexId;
        const float baseTexPx = useHex ? 128.0f : 96.0f;
        const float scale = (b.Radius * 2.25f * (1.0f + 0.18f * flash)) / baseTexPx;
        if (texId != 0)
        {
            context.Render.DrawSprite(SpriteComponent{texId, (flash > 0.15f) ? Colors::White : Color{235, 245, 255, 255}},
                                      Transform2D{b.Position, m_animTime * 28.0f, Vector2f{scale, scale}}, BlendMode::Alpha);
        }
        else
        {
            context.Render.DrawCircle(b.Radius, Transform2D{b.Position}, Color{24, 28, 54, 245});
            context.Render.DrawCircleOutline(b.Radius, Transform2D{b.Position}, b.Accent, 3.0f);
        }
    }
    if (m_act3Encounter.IsActive())
    {
        m_act3Encounter.Render(context.Render);
    }
}

void CustomLevelPlayScene::PopulateHudFrameState(GameplayHudState& out) const
{
    GameScene::PopulateHudFrameState(out);

    out.StageCode = "1-" + std::to_string(m_currentSlot + 1);
    out.CurrentWave = static_cast<int>(m_activePageIndex) + 1;
    out.TotalWaves = std::max(1, static_cast<int>(m_levelData.GetPageCount()));
    if (m_initialBrickCount > 0)
    {
        const float pageCleared = std::clamp(
            static_cast<float>(std::max(0, m_initialBrickCount - m_brickCount)) /
            static_cast<float>(m_initialBrickCount), 0.0f, 1.0f);
        out.LevelProgress = std::clamp(
            (static_cast<float>(out.CurrentWave - 1) + pageCleared) / static_cast<float>(out.TotalWaves),
            0.0f, 1.0f);
    }
}

void CustomLevelPlayScene::RenderSceneSpecificHUD(GameContext& /*context*/)
{
    // Stage code, page progress, score, hearts, ultimate, and Back/Pause buttons live in the CRT HUD frame.
}

void CustomLevelPlayScene::ResetTurretsAndProjectiles()
{
    m_turretBullets.clear();
    m_act3Encounter.ResetTransientOnLifeLost();
    float stagger = 0.0f;
    for (auto& tb : m_turretBricks)
    {
        tb.ShootTimer = std::max(tb.Cooldown, 2.2f) + stagger;
        stagger += 0.40f;
        if (m_registry.IsAlive(tb.EntityId) && m_registry.HasComponent<SpriteComponent>(tb.EntityId))
        {
            const Color baseCol = (tb.BaseHP > 3)
                ? BrickFactory::GetColorForHitPoints(tb.BaseHP)
                : Color{255, 45, 55, 255};
            m_registry.GetComponent<SpriteComponent>(tb.EntityId).Tint = baseCol;
        }
    }
}

void CustomLevelPlayScene::UpdateTurrets(float dt, GameContext& context)
{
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

    if (!IsBallAttached())
    {
        for (auto it = m_turretBricks.begin(); it != m_turretBricks.end(); )
        {
            if (!m_registry.IsAlive(it->EntityId) || !m_registry.HasComponent<BrickComponent>(it->EntityId) ||
                m_registry.GetComponent<BrickComponent>(it->EntityId).HitPoints == 0)
            {
                it = m_turretBricks.erase(it);
                continue;
            }

            const auto& brick = m_registry.GetComponent<BrickComponent>(it->EntityId);
            if (brick.IsDescending)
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
                        static_cast<uint8_t>(45 + 140 * pulse),
                        static_cast<uint8_t>(55 + 140 * pulse),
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

                    Vector2f vel{0.0f, it->ProjectileSpeed};
                    if (it->Aimed && hasPaddle)
                    {
                        Vector2f dir = paddlePos - spawnPos;
                        dir.Y = std::max(80.0f, dir.Y);
                        const float len = dir.Length();
                        if (len > 0.001f)
                        {
                            vel = (dir / len) * it->ProjectileSpeed;
                        }
                    }

                    TriangleProjectile proj;
                    proj.Position = spawnPos;
                    proj.Velocity = vel;
                    proj.Size = 16.0f;
                    proj.Damage = it->Damage;
                    proj.RotationDeg = 0.0f;
                    m_turretBullets.push_back(proj);

                    SpawnExplosionParticles(spawnPos, Color{255, 80, 40, 255}, 12);
                    if (m_audioEnabled && m_bossLaserSfxId != 0)
                    {
                        context.Audio.PlaySfx(m_bossLaserSfxId, 55.0f, 1.45f);
                    }
                }

                if (m_registry.HasComponent<SpriteComponent>(it->EntityId))
                {
                    const Color baseCol = (it->BaseHP > 3)
                        ? BrickFactory::GetColorForHitPoints(it->BaseHP)
                        : Color{255, 45, 55, 255};
                    m_registry.GetComponent<SpriteComponent>(it->EntityId).Tint = baseCol;
                }
            }
            ++it;
        }
    }

    if (m_turretBullets.empty())
    {
        return;
    }

    for (auto it = m_turretBullets.begin(); it != m_turretBullets.end(); )
    {
        it->Position += it->Velocity * dt;
        const float targetDeg = std::atan2(-it->Velocity.X, std::max(1.0f, it->Velocity.Y)) * 57.2957795f;
        const float tLerp = std::clamp(dt * 12.0f, 0.0f, 1.0f);
        it->RotationDeg += (targetDeg - it->RotationDeg) * tLerp;

        if (it->Position.Y > 450.0f || std::abs(it->Position.X) > 760.0f)
        {
            it = m_turretBullets.erase(it);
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
                it = m_turretBullets.erase(it);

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

void CustomLevelPlayScene::RenderTurrets(GameContext& context) const
{
    auto& registry = const_cast<Registry&>(m_registry);
    for (const auto& tb : m_turretBricks)
    {
        if (!registry.IsAlive(tb.EntityId) || !registry.HasComponent<Transform2D>(tb.EntityId))
        {
            continue;
        }
        if (registry.HasComponent<BrickComponent>(tb.EntityId) && registry.GetComponent<BrickComponent>(tb.EntityId).IsDescending)
        {
            continue;
        }

        const Vector2f pos = registry.GetComponent<Transform2D>(tb.EntityId).Position;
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
            const float chargeRatio = 1.0f - (std::max(0.0f, tb.ShootTimer) / 0.45f);
            const float muzzleRadius = 8.0f + 6.0f * chargeRatio;
            context.Render.DrawCircle(muzzleRadius, Transform2D{Vector2f{pos.X, pos.Y + 14.0f}},
                                      Color{255, 60, 40, static_cast<uint8_t>(200 * chargeRatio)});
        }
    }

    for (const auto& proj : m_turretBullets)
    {
        const Vector2f pos = proj.Position;
        const float w = proj.Size * 0.75f;
        const float h = proj.Size * 0.85f;
        const float rad = proj.RotationDeg * 0.0174532925f;
        const float cs = std::cos(rad);
        const float sn = std::sin(rad);
        auto rotPt = [&](float lx, float ly) -> Vector2f {
            return Vector2f{pos.X + lx * cs - ly * sn, pos.Y + lx * sn + ly * cs};
        };
        const Vector2f p0 = rotPt(-w, -h * 0.6f);
        const Vector2f p1 = rotPt(w, -h * 0.6f);
        const Vector2f p2 = rotPt(0.0f, h * 0.8f);

        std::vector<Vertex> verts = {
            Vertex{p0.X, p0.Y, Color{255, 50, 40, 245}, 0.0f, 0.0f},
            Vertex{p1.X, p1.Y, Color{255, 50, 40, 245}, 0.0f, 0.0f},
            Vertex{p2.X, p2.Y, Color{255, 220, 80, 255}, 0.0f, 0.0f}
        };
        context.Render.DrawVertices(verts, PrimitiveType::Triangles);

        const Color outlineCol{255, 240, 160, 255};
        context.Render.DrawLine(p0, p1, outlineCol, 2.0f);
        context.Render.DrawLine(p1, p2, outlineCol, 2.0f);
        context.Render.DrawLine(p2, p0, outlineCol, 2.0f);
        context.Render.DrawPointLight(pos, 45.0f, Color{255, 60, 40, 200}, 0.8f, BlendMode::Add);
    }
}

void CustomLevelPlayScene::OnPaddleShattered(GameContext& /*context*/)
{
    ResetTurretsAndProjectiles();
}

void CustomLevelPlayScene::OnLifeLost(GameContext& /*context*/)
{
    ResetTurretsAndProjectiles();
}

void CustomLevelPlayScene::OnStormStrikePath(const std::vector<Vector2f>& nodes, float strikeRadius, int damage)
{
    if (!mp_context || !m_act3Encounter.IsActive() || nodes.empty()) return;
    const Act3StepResult res = m_act3Encounter.ApplySegmentDamage(nodes, strikeRadius + 12.0f, std::max(2, damage));
    if (res.BonusScore > 0) m_scoreManager.AddScore(res.BonusScore);
    for (const auto& p : res.Particles) SpawnExplosionParticles(p.Position, p.Tint, p.Count);
    for (const auto& drop : res.PowerUpDrops) SpawnPowerUp(drop.Position);
    if (m_audioEnabled)
    {
        for (const auto& sfx : res.SfxTriggers)
            if (sfx.SfxId != 0) mp_context->Audio.PlaySfx(sfx.SfxId, sfx.Volume, sfx.Pitch);
    }
    if (res.ScreenShakeIntensity > 0.1f) TweenEffects::Shake(m_registry, m_camera, 0.20f, res.ScreenShakeIntensity);
}

void CustomLevelPlayScene::OnAreaDamagePulse(const Vector2f& center, float radius, int damage, bool continuous)
{
    if (!mp_context || !m_act3Encounter.IsActive()) return;
    const Act3StepResult res = m_act3Encounter.ApplyAreaDamage(center, radius, damage, continuous);
    if (res.BonusScore > 0) m_scoreManager.AddScore(res.BonusScore);
    for (const auto& p : res.Particles) SpawnExplosionParticles(p.Position, p.Tint, p.Count);
    for (const auto& drop : res.PowerUpDrops) SpawnPowerUp(drop.Position);
    if (m_audioEnabled)
    {
        for (const auto& sfx : res.SfxTriggers)
            if (sfx.SfxId != 0) mp_context->Audio.PlaySfx(sfx.SfxId, sfx.Volume, sfx.Pitch);
    }
    if (res.ScreenShakeIntensity > 0.1f) TweenEffects::Shake(m_registry, m_camera, 0.20f, res.ScreenShakeIntensity);
}

void CustomLevelPlayScene::ReturnToRobostock(GameContext& context)
{
    const std::string focusId = (!m_levelIds.empty() && m_currentSlot < m_levelIds.size())
        ? m_levelIds[m_currentSlot]
        : std::string{};
    context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 0.9f, AudioMixer::kNominalMusicLevel, true);
    context.Scenes.LoadSceneWithTransition<RobostockScene>(
        SceneTransitionConfig{.Type = SceneTransitionType::StaticSnow, .Duration = 0.55f},
        focusId);
}
