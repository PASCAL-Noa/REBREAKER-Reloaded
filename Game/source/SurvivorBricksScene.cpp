#include "Scenes/SurvivorBricksScene.h"
#include "UI/UIHelpers.h"
#include "Scenes/MenuScene.h"
#include "Scenes/MiniGamesScene.h"
#include "Core/GameContext.h"
#include "Core/ProfileManager.h"
#include "Core/SceneManager.h"
#include "Core/InputManager.h"
#include "Graphics/Renderer.h"
#include "Resources/ResourceManager.h"
#include "AudioMixer.h"
#include "ECS/Components/Camera2D.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
constexpr float kPi = 3.14159265359f;
constexpr float kGlitchDuration = 10.0f;
constexpr float kWallExplodeDuration = 1.25f;
constexpr float kTitleRevealDuration = 2.60f;
constexpr float kInvincibilityDuration = 3.0f;

using UIHelpers::WithAlpha;

float RandRange(std::mt19937& rng, float minV, float maxV)
{
    std::uniform_real_distribution<float> dist(minV, maxV);
    return dist(rng);
}

std::string FormatSurvivalTime(float seconds)
{
    return UIHelpers::FormatTimeMMSS(seconds);
}
} // namespace

void SurvivorBricksScene::OnInit(GameContext& context)
{
    DefaultScene::OnInit(context);
    mp_context = &context;
    m_bgColor = Color{6, 8, 18, 255};

    // Load shaders
    m_pixelNoiseShaderId = context.Resources.LoadResource("Resources/shaders/pixel_noise.frag");
    m_crtShaderId = context.Resources.LoadResource("Resources/shaders/fx.frag");

    // Load fonts & sprites (reusing existing project assets)
    m_fontId = context.Resources.LoadResource("Resources/font/vt323.ttf");
    m_bodyFontId = context.Resources.LoadResource("Resources/font/arial.ttf");
    if (m_bodyFontId == 0) m_bodyFontId = m_fontId;

    m_paddleTexId = context.Resources.LoadResource("Resources/sprite/paddle.png");
    m_ballTexId = context.Resources.LoadResource("Resources/sprite/ball.png");
    m_brickTexId = context.Resources.LoadResource("Resources/sprite/brick.png");
    m_orbitalBrickTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_orbital_brick.png");
    m_plasmaCellTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_plasma_cell_f0.png");
    m_skirmisherTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_mob_skirmisher.png");
    m_dasherTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_mob_dasher.png");
    m_deflectorTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_mob_deflector.png");
    m_bossHullTexId = context.Resources.LoadResource("Resources/sprite/boss/plasma_ship_hull.png");
    m_bossCoreTexId = context.Resources.LoadResource("Resources/sprite/boss/plasma_ship_core.png");
    m_plasmaOrbTexId = context.Resources.LoadResource("Resources/sprite/boss/plasma_boss_orb.png");
    m_droneFrames[0] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f0.png");
    m_droneFrames[1] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f1.png");
    m_droneFrames[2] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f2.png");
    m_droneFrames[3] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f3.png");

    // Load verified SFX
    m_sfxStatic = context.Resources.LoadResource("Resources/audio/sfx/tv_static.wav");
    m_sfxSwitch = context.Resources.LoadResource("Resources/audio/sfx/tv_switch.wav");
    m_sfxKlaxon = context.Resources.LoadResource("Resources/audio/sfx/alarm_klaxon.wav");
    m_sfxBrickHit = context.Resources.LoadResource("Resources/audio/sfx/ball_hit.wav");
    m_sfxBrickBreak = context.Resources.LoadResource("Resources/audio/sfx/brick_destroy.wav");
    m_sfxFireExplode = context.Resources.LoadResource("Resources/audio/sfx/fireball_explode.wav");
    m_sfxPlasmaExplode = context.Resources.LoadResource("Resources/audio/sfx/plasma_explode.wav");
    m_sfxPlasmaLaunch = context.Resources.LoadResource("Resources/audio/sfx/plasma_launch.wav");
    m_sfxPaddleHit = context.Resources.LoadResource("Resources/audio/sfx/paddle_hit.wav");
    m_sfxPowerUp = context.Resources.LoadResource("Resources/audio/sfx/powerup.wav");
    m_sfxShoot = context.Resources.LoadResource("Resources/audio/sfx/powerup_laser.wav");
    m_sfxStorm = context.Resources.LoadResource("Resources/audio/sfx/lightning.wav");
    m_sfxDashLaunch = context.Resources.LoadResource("Resources/audio/sfx/z1_dasher_launch.wav");
    m_sfxClick = context.Resources.LoadResource("Resources/audio/sfx/ui_click.wav");

    // Start in Phase 1 (10s glitch intro) on secret code, or jump straight to TitleReveal when launched from Mini-Games
    m_phase = m_skipGlitchIntro ? Phase::TitleReveal : Phase::GlitchNoise;
    m_phaseTimer = 0.0f;
    m_totalTime = 0.0f;
    m_glitchSfxCooldown = 0.05f;
    m_playlistStarted = false;
    m_playlist.Clear();
    context.Audio.StopMusic();
    context.Audio.ResetMusicPitch();

    if (!m_skipGlitchIntro)
    {
        if (m_sfxStatic != 0) context.Audio.PlaySfx(m_sfxStatic, 85.0f, 0.90f);
        if (m_sfxSwitch != 0) context.Audio.PlaySfx(m_sfxSwitch, 80.0f, 0.55f);
    }
    else
    {
        InitPlaylist(context);
    }

    ResetRunState();
}

void SurvivorBricksScene::OnDestroy(GameContext& context)
{
    m_playlist.Clear();
    context.Audio.StopSfx();
    DefaultScene::OnDestroy(context);
}

void SurvivorBricksScene::InitPlaylist(GameContext& context)
{
    m_playlist.Clear();
    std::vector<std::string> tracks = {
        "Resources/audio/music/z1_deep_space_approach.wav",
        "Resources/audio/music/z1_ascent_orbital.wav",
        "Resources/audio/music/z1_neon_streets.wav",
        "Resources/audio/music/Game-1.ogg",
        "Resources/audio/music/Game-2.ogg",
        "Resources/audio/music/Game-3.ogg",
        "Resources/audio/music/Game-4.ogg"
    };
    std::shuffle(tracks.begin(), tracks.end(), m_rng);
    for (const auto& t : tracks)
    {
        m_playlist.AddTrack(context, t);
    }
    m_playlist.PlayNext(context, 0.9f);
    m_playlistStarted = true;
}

uint32_t SurvivorBricksScene::GetPostProcessShader() const
{
    if (m_phase == Phase::GlitchNoise && m_pixelNoiseShaderId != 0)
    {
        return m_pixelNoiseShaderId;
    }
    return m_crtShaderId;
}

PostProcessParams SurvivorBricksScene::GetPostProcessParams() const
{
    return m_postParams;
}

void SurvivorBricksScene::StartIntroWallGrid(const Vector2f& viewSize)
{
    m_introBricks.clear();
    constexpr int kCols = 18;
    constexpr int kRows = 22;
    const float cellW = viewSize.X / static_cast<float>(kCols);
    const float cellH = viewSize.Y / static_cast<float>(kRows);

    const Color palette[5] = {
        Color{85, 225, 255, 255},
        Color{165, 115, 255, 255},
        Color{235, 85, 220, 255},
        Color{80, 235, 165, 255},
        Color{255, 165, 65, 255}
    };

    m_wallMaxWaveCol = (kCols + 1) / 2;
    m_wallFilledCols = 0;
    m_wallFillColTimer = 0.0f;

    m_introBricks.reserve(static_cast<size_t>(kCols * kRows));
    for (int r = 0; r < kRows; ++r)
    {
        for (int c = 0; c < kCols; ++c)
        {
            const int waveCol = std::min(c, (kCols - 1) - c);
            const Vector2f target{
                (static_cast<float>(c) + 0.5f) * cellW,
                (static_cast<float>(r) + 0.5f) * cellH
            };
            const bool fromLeft = (c < kCols / 2);
            const Vector2f startPos{
                fromLeft ? (-cellW * 1.5f) : (viewSize.X + cellW * 1.5f),
                target.Y
            };
            const Vector2f outDir = (target - Vector2f{viewSize.X * 0.5f, viewSize.Y * 0.5f});
            const float len = std::max(1.0f, outDir.Length());
            const Vector2f norm = outDir / len;
            const float expSpd = RandRange(m_rng, 680.0f, 1480.0f);

            IntroBrick ib{};
            ib.TargetPos = target;
            ib.CurrentPos = startPos;
            ib.ExplodeVel = norm * expSpd + Vector2f{RandRange(m_rng, -240.0f, 240.0f), RandRange(m_rng, -240.0f, 240.0f)};
            ib.Spin = RandRange(m_rng, -420.0f, 420.0f);
            ib.Tint = palette[(r + c) % 5];
            ib.TexId = ((r + c) % 6 == 0 && m_plasmaCellTexId != 0)
                ? m_plasmaCellTexId
                : ((m_orbitalBrickTexId != 0 && (r % 2 == 0)) ? m_orbitalBrickTexId : m_brickTexId);
            ib.WaveCol = waveCol;
            ib.Spawned = false;
            ib.Exploded = false;
            m_introBricks.push_back(ib);
        }
    }
}

void SurvivorBricksScene::ResetRunState()
{
    m_playerPos = Vector2f{0.0f, 0.0f};
    m_playerAimDir = Vector2f{0.0f, -1.0f};
    m_cameraPos = Vector2f{0.0f, 0.0f};
    m_screenShakeTimer = 0.0f;
    m_screenShakeMag = 0.0f;

    m_hp = 5;
    m_maxHp = 5;
    m_invincibleTimer = 0.0f;
    m_fireCooldown = 0.0f;
    m_survivalTime = 0.0f;
    m_kills = 0;
    m_score = 0;

    m_playerLevel = 1;
    m_xp = 0;
    m_xpToNext = 8;
    m_upgradeLevels.fill(0);
    m_ballSpeed = 820.0f;
    m_multiBallCount = 1;
    m_fireInterval = 0.30f;
    m_ballSizeMult = 1.0f;
    m_ballPierce = 0;
    m_ballBonusDamage = 0;
    m_fireBallLevel = 0;
    m_orbitalCount = 0;
    m_orbitalAngle = 0.0f;
    m_stormLevel = 0;
    m_stormTimer = 2.5f;
    m_plasmaNovaLevel = 0;
    m_plasmaNovaTimer = 4.0f;
    m_autoLaserLevel = 0;
    m_autoLaserTimer = 1.2f;
    m_homingOrbLevel = 0;
    m_homingOrbTimer = 3.0f;
    m_xpMultiplier = 1.0f;
    m_moveSpeed = 370.0f;
    m_pickupRadius = 150.0f;

    m_spawnTimer = 0.35f;
    m_miniBossTimer = 32.0f;
    m_miniBossCycle = 0;
    m_bossAlertTimer = 0.0f;
    m_bossAlertName.clear();
    m_balls.clear();
    m_enemyProjectiles.clear();
    m_enemies.clear();
    m_gems.clear();
    m_sparks.clear();
    m_shockwaves.clear();
    m_lightningVfx.clear();
    m_uiChoice = 0;
    m_lastSubmittedRank = -1;
    m_isNewBest = false;
}

void SurvivorBricksScene::OnUpdate(float dt, GameContext& context)
{
    DefaultScene::OnUpdate(dt, context);
    const float clampedDt = std::min(dt, 0.05f);
    m_totalTime += clampedDt;

    if (m_playlistStarted && (m_phase == Phase::TitleReveal || m_phase == Phase::Playing || m_phase == Phase::LevelUp || m_phase == Phase::Paused))
    {
        m_playlist.Update(context);
    }

    m_postParams.Time = m_totalTime;
    m_postParams.VignetteIntensity = 0.24f;
    m_postParams.VignetteColor = Color{4, 6, 14, 255};
    m_postParams.FlashIntensity = std::max(0.0f, m_postParams.FlashIntensity - clampedDt * 2.8f);
    m_postParams.AlarmIntensity = std::max(0.0f, m_postParams.AlarmIntensity - clampedDt * 2.2f);
    if (m_screenShakeTimer > 0.0f) m_screenShakeTimer = std::max(0.0f, m_screenShakeTimer - clampedDt);
    if (m_bossAlertTimer > 0.0f) m_bossAlertTimer = std::max(0.0f, m_bossAlertTimer - clampedDt);

    switch (m_phase)
    {
    case Phase::GlitchNoise: UpdateGlitchPhase(clampedDt, context); break;
    case Phase::WallFill:    UpdateWallFillPhase(clampedDt, context); break;
    case Phase::WallExplode: UpdateWallExplodePhase(clampedDt, context); break;
    case Phase::TitleReveal: UpdateTitleRevealPhase(clampedDt, context); break;
    case Phase::Playing:     UpdateGameplay(clampedDt, context); break;
    case Phase::LevelUp:     UpdateLevelUpInput(context); break;
    case Phase::Paused:      UpdatePauseInput(context); break;
    case Phase::GameOver:    UpdateGameOverInput(context); break;
    }
}

void SurvivorBricksScene::UpdateGlitchPhase(float dt, GameContext& context)
{
    m_phaseTimer += dt;
    const float p = std::clamp(m_phaseTimer / kGlitchDuration, 0.0f, 1.0f);

    m_postParams.GlitchIntensity = 0.45f + 0.95f * p;
    m_postParams.ChromaticAberration = 0.015f + 0.035f * p;
    m_postParams.ScanlineFlicker = 0.85f;
    if (p > 0.72f)
    {
        m_postParams.AlarmIntensity = 0.35f + 0.45f * (0.5f + 0.5f * std::sin(m_totalTime * 22.0f));
        m_postParams.AlarmColor = Color{255, 45, 75, 255};
    }

    m_glitchSfxCooldown -= dt;
    if (m_glitchSfxCooldown <= 0.0f)
    {
        m_glitchSfxCooldown = RandRange(m_rng, 0.28f, 0.78f) * (1.15f - 0.55f * p);
        const int roll = static_cast<int>(m_rng() % 4);
        if (roll == 0 && m_sfxStatic != 0)
            context.Audio.PlaySfx(m_sfxStatic, 58.0f + 22.0f * p, RandRange(m_rng, 0.55f, 1.45f));
        else if (roll == 1 && m_sfxSwitch != 0)
            context.Audio.PlaySfx(m_sfxSwitch, 65.0f, RandRange(m_rng, 0.40f, 1.65f));
        else if (roll == 2 && m_sfxBrickHit != 0)
            context.Audio.PlaySfx(m_sfxBrickHit, 55.0f, RandRange(m_rng, 0.30f, 2.10f));
        else if (m_sfxKlaxon != 0 && p > 0.45f)
            context.Audio.PlaySfx(m_sfxKlaxon, 36.0f, RandRange(m_rng, 0.65f, 1.35f));
    }

    if (m_phaseTimer >= kGlitchDuration)
    {
        m_phase = Phase::WallFill;
        m_phaseTimer = 0.0f;
        m_postParams.GlitchIntensity = 0.12f;
        m_postParams.ChromaticAberration = 0.008f;
        m_postParams.ScanlineFlicker = 0.15f;
        m_postParams.AlarmIntensity = 0.0f;
        StartIntroWallGrid(context.Render.GetLogicalViewSize());
    }
}

void SurvivorBricksScene::UpdateWallFillPhase(float dt, GameContext& context)
{
    m_phaseTimer += dt;
    m_wallFillColTimer -= dt;

    if (m_wallFilledCols < m_wallMaxWaveCol && m_wallFillColTimer <= 0.0f)
    {
        m_wallFillColTimer = 0.24f;
        for (auto& b : m_introBricks)
        {
            if (b.WaveCol == m_wallFilledCols) b.Spawned = true;
        }
        ++m_wallFilledCols;
        if (m_sfxBrickHit != 0)
        {
            context.Audio.PlaySfx(m_sfxBrickHit, 68.0f, 0.72f + static_cast<float>(m_wallFilledCols) * 0.085f);
        }
        m_screenShakeTimer = 0.10f;
        m_screenShakeMag = 4.5f;
    }

    bool allSettled = (m_wallFilledCols >= m_wallMaxWaveCol);
    for (auto& b : m_introBricks)
    {
        if (!b.Spawned) { allSettled = false; continue; }
        const Vector2f diff = b.TargetPos - b.CurrentPos;
        if (diff.Length() > 4.0f)
        {
            b.CurrentPos += diff * std::min(1.0f, dt * 16.0f);
            allSettled = false;
        }
        else
        {
            b.CurrentPos = b.TargetPos;
        }
    }

    if (allSettled && m_phaseTimer >= 2.35f)
    {
        m_phase = Phase::WallExplode;
        m_phaseTimer = 0.0f;
        for (auto& b : m_introBricks) b.Exploded = true;
        m_postParams.FlashIntensity = 0.95f;
        m_postParams.FlashColor = Color{255, 225, 180, 255};
        m_screenShakeTimer = 0.65f;
        m_screenShakeMag = 18.0f;

        if (m_sfxFireExplode != 0) context.Audio.PlaySfx(m_sfxFireExplode, 95.0f, 0.85f);
        if (m_sfxPlasmaExplode != 0) context.Audio.PlaySfx(m_sfxPlasmaExplode, 90.0f, 1.0f);

        const Vector2f center = context.Render.GetLogicalViewSize() * 0.5f;
        SpawnShockwave(center, 24.0f, 920.0f, 0.75f, Color{95, 235, 255, 255}, 9.0f);
        SpawnShockwave(center, 16.0f, 760.0f, 0.62f, Color{255, 95, 225, 255}, 7.0f);
        SpawnSparks(center, Color{255, 215, 95, 255}, 75, 240.0f, 920.0f);
        SpawnSparks(center, Color{95, 235, 255, 255}, 60, 220.0f, 860.0f);
    }
}

void SurvivorBricksScene::UpdateWallExplodePhase(float dt, GameContext& context)
{
    m_phaseTimer += dt;
    for (auto& b : m_introBricks)
    {
        b.CurrentPos += b.ExplodeVel * dt;
        b.ExplodeVel.Y += 680.0f * dt;
        b.Rotation += b.Spin * dt;
    }
    for (auto& s : m_sparks) { s.Position += s.Velocity * dt; s.Life -= dt; }
    std::erase_if(m_sparks, [](const SparkParticle& s) { return s.Life <= 0.0f; });
    for (auto& sw : m_shockwaves) sw.Timer += dt;
    std::erase_if(m_shockwaves, [](const ShockwaveRing& sw) { return sw.Timer >= sw.Duration; });

    if (m_phaseTimer >= kWallExplodeDuration)
    {
        m_introBricks.clear();
        m_phase = Phase::TitleReveal;
        m_phaseTimer = 0.0f;
        m_postParams.FlashIntensity = 0.45f;
        m_postParams.FlashColor = Color{110, 235, 255, 255};
        if (m_sfxPowerUp != 0) context.Audio.PlaySfx(m_sfxPowerUp, 85.0f, 0.95f);
        InitPlaylist(context);
    }
}

void SurvivorBricksScene::UpdateTitleRevealPhase(float dt, GameContext& context)
{
    m_phaseTimer += dt;
    for (auto& s : m_sparks) { s.Position += s.Velocity * dt; s.Life -= dt; }
    std::erase_if(m_sparks, [](const SparkParticle& s) { return s.Life <= 0.0f; });
    for (auto& sw : m_shockwaves) sw.Timer += dt;
    std::erase_if(m_shockwaves, [](const ShockwaveRing& sw) { return sw.Timer >= sw.Duration; });

    const bool skip = (m_phaseTimer >= 1.0f) &&
                      (context.Input.IsKeyPress(KeyCode::Space) || context.Input.IsKeyPress(KeyCode::Enter));
    if (m_phaseTimer >= kTitleRevealDuration || skip)
    {
        m_phase = Phase::Playing;
        m_phaseTimer = 0.0f;
        ResetRunState();
        SpawnEnemyWave(context);
    }
}

void SurvivorBricksScene::DamagePlayer(GameContext& context)
{
    if (m_invincibleTimer > 0.0f) return;
    m_hp = std::max(0, m_hp - 1);
    m_invincibleTimer = kInvincibilityDuration; // 3.0s invincibility + blink!
    m_screenShakeTimer = 0.35f;
    m_screenShakeMag = 14.0f;
    m_postParams.FlashIntensity = 0.55f;
    m_postParams.FlashColor = Color{255, 55, 70, 255};
    SpawnShockwave(m_playerPos, 24.0f, 220.0f, 0.38f, Color{255, 80, 95, 255}, 5.0f);
    SpawnSparks(m_playerPos, Color{255, 95, 110, 255}, 24, 140.0f, 420.0f);
    if (m_sfxPaddleHit != 0) context.Audio.PlaySfx(m_sfxPaddleHit, 90.0f, 0.72f);

    for (auto& nearby : m_enemies)
    {
        if (!nearby.Alive) continue;
        const Vector2f away = nearby.Position - m_playerPos;
        const float nd = away.Length();
        if (nd > 1.0f && nd < 270.0f)
        {
            nearby.KnockbackVel += (away / nd) * (nearby.IsMiniBoss ? 240.0f : 520.0f);
        }
    }

    if (m_hp <= 0)
    {
        m_phase = Phase::GameOver;
        m_uiChoice = 0;
        SubmitRunToLeaderboard();
        if (m_sfxFireExplode != 0) context.Audio.PlaySfx(m_sfxFireExplode, 95.0f, 0.75f);
    }
}

void SurvivorBricksScene::SubmitRunToLeaderboard()
{
    m_leaderboard.Load();
    const std::string playerName = ProfileManager::Get().GetUsername();
    uint32_t prevBest = 0;
    const int prevIdx = m_leaderboard.FindPlayerRankIndex(playerName, LeaderboardCategory::SurvivorBricks);
    if (prevIdx >= 0)
    {
        const auto& entries = m_leaderboard.GetSurvivorEntries();
        if (static_cast<size_t>(prevIdx) < entries.size())
        {
            prevBest = entries[static_cast<size_t>(prevIdx)].Score;
        }
    }

    m_lastSubmittedRank = m_leaderboard.AddSurvivorEntry(playerName, m_score, m_playerLevel, m_kills, m_survivalTime);
    m_isNewBest = (m_score > 0u) && (prevIdx < 0 || m_score > prevBest);
}

void SurvivorBricksScene::UpdateGameplay(float dt, GameContext& context)
{
    if (context.Input.IsKeyPress(KeyCode::Escape) || context.Input.IsKeyPress(KeyCode::P) ||
        context.Input.IsJoystickButtonPress(0, 7))
    {
        m_phase = Phase::Paused;
        m_uiChoice = 0;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 65.0f, 0.9f);
        return;
    }

    m_survivalTime += dt;
    if (m_invincibleTimer > 0.0f) m_invincibleTimer = std::max(0.0f, m_invincibleTimer - dt);
    if (m_fireCooldown > 0.0f) m_fireCooldown = std::max(0.0f, m_fireCooldown - dt);

    // 1. Open-World 360-degree Paddle Movement (ZQSD / Arrow keys / Gamepad Left Stick & D-Pad)
    Vector2f moveDir{0.0f, 0.0f};
    if (context.Input.IsKeyDown(KeyCode::Q) || context.Input.IsKeyDown(KeyCode::Left))  moveDir.X -= 1.0f;
    if (context.Input.IsKeyDown(KeyCode::D) || context.Input.IsKeyDown(KeyCode::Right)) moveDir.X += 1.0f;
    if (context.Input.IsKeyDown(KeyCode::Z) || context.Input.IsKeyDown(KeyCode::Up))    moveDir.Y -= 1.0f;
    if (context.Input.IsKeyDown(KeyCode::S) || context.Input.IsKeyDown(KeyCode::Down))  moveDir.Y += 1.0f;

    const float gpX = context.Input.GetGamepadMoveX();
    const float gpY = context.Input.GetGamepadMoveY();
    const bool usingGamepadMove = (std::abs(gpX) > 0.05f || std::abs(gpY) > 0.05f);
    if (usingGamepadMove)
    {
        moveDir = Vector2f{gpX, gpY};
    }

    const float moveLen = moveDir.Length();
    if (moveLen > 0.01f)
    {
        const Vector2f normMove = moveDir / moveLen;
        const float mag = std::min(1.0f, moveLen);
        m_playerPos += normMove * (m_moveSpeed * mag * dt);
        m_playerPos.X = std::clamp(m_playerPos.X, -kWorldHalfSize + 60.0f, kWorldHalfSize - 60.0f);
        m_playerPos.Y = std::clamp(m_playerPos.Y, -kWorldHalfSize + 60.0f, kWorldHalfSize - 60.0f);
        moveDir = normMove;
    }

    m_cameraPos += (m_playerPos - m_cameraPos) * std::min(1.0f, dt * 8.5f);

    // Twin-stick aiming with Right Stick, fallback to movement direction on gamepad or mouse cursor
    const float rsX = context.Input.GetGamepadRightStickX();
    const float rsY = context.Input.GetGamepadRightStickY();
    const Vector2f rsVec{rsX, rsY};
    if (rsVec.Length() > 0.2f)
    {
        m_playerAimDir = rsVec.Normalized();
    }
    else if (usingGamepadMove && moveLen > 0.01f)
    {
        m_playerAimDir = moveDir;
    }
    else if (!context.Input.IsJoystickConnected(0))
    {
        const Vector2f viewSize = context.Render.GetLogicalViewSize();
        auto [mx, my] = context.Input.GetMousePosition();
        const Vector2f mouseWorld = m_cameraPos + (Vector2f{mx, my} - viewSize * 0.5f);
        const Vector2f toMouse = mouseWorld - m_playerPos;
        if (toMouse.Length() > 14.0f)
        {
            m_playerAimDir = toMouse.Normalized();
        }
        else if (moveLen > 0.01f)
        {
            m_playerAimDir = moveDir;
        }
    }
    else if (moveLen > 0.01f)
    {
        m_playerAimDir = moveDir;
    }

    // 2. Fire Energy Balls with SPACE, Left Mouse Button, Gamepad A, RB or RT
    if ((context.Input.IsKeyDown(KeyCode::Space) || context.Input.IsMouseButtonDown(MouseButton::Left) ||
         context.Input.IsJoystickButtonDown(0, 0) || context.Input.IsJoystickButtonDown(0, 5) ||
         context.Input.IsGamepadRightTriggerActive()) && m_fireCooldown <= 0.0f)
    {
        FirePlayerBalls(context);
    }

    // 3. Automatic Roguelike Weapons & Ultimates
    if (m_orbitalCount > 0)
    {
        const float rotSpd = 2.9f + static_cast<float>(m_orbitalCount) * 0.25f;
        m_orbitalAngle += dt * rotSpd;
        const float orbitR = 114.0f;
        for (int i = 0; i < m_orbitalCount; ++i)
        {
            const float a = m_orbitalAngle + (static_cast<float>(i) / static_cast<float>(m_orbitalCount)) * (2.0f * kPi);
            const Vector2f orbPos = m_playerPos + Vector2f{std::cos(a) * orbitR, std::sin(a) * orbitR};
            for (auto& e : m_enemies)
            {
                if (!e.Alive || e.HitFlash > 0.08f) continue;
                if (std::abs(orbPos.X - e.Position.X) <= (e.HalfW + 17.0f) &&
                    std::abs(orbPos.Y - e.Position.Y) <= (e.HalfH + 17.0f))
                {
                    const Vector2f push = (e.Position - m_playerPos).Length() > 1.0f
                        ? (e.Position - m_playerPos).Normalized() : Vector2f{1.0f, 0.0f};
                    DamageEnemy(e, 1 + (m_orbitalCount >= 4 ? 1 : 0), push, false, context);
                }
            }
        }
    }

    if (m_stormLevel > 0)
    {
        m_stormTimer -= dt;
        if (m_stormTimer <= 0.0f)
        {
            m_stormTimer = std::max(1.15f, 3.4f - static_cast<float>(m_stormLevel - 1) * 0.48f);
            TriggerStormLightning(context);
        }
    }

    if (m_plasmaNovaLevel > 0)
    {
        m_plasmaNovaTimer -= dt;
        if (m_plasmaNovaTimer <= 0.0f)
        {
            m_plasmaNovaTimer = std::max(1.9f, 5.0f - static_cast<float>(m_plasmaNovaLevel - 1) * 0.60f);
            TriggerPlasmaNova(context);
        }
    }

    if (m_autoLaserLevel > 0)
    {
        m_autoLaserTimer -= dt;
        if (m_autoLaserTimer <= 0.0f)
        {
            m_autoLaserTimer = std::max(0.24f, 0.95f - static_cast<float>(m_autoLaserLevel - 1) * 0.16f);
            FireAutoLaser(context);
        }
    }

    if (m_homingOrbLevel > 0)
    {
        m_homingOrbTimer -= dt;
        if (m_homingOrbTimer <= 0.0f)
        {
            m_homingOrbTimer = std::max(1.8f, 4.4f - static_cast<float>(m_homingOrbLevel - 1) * 0.55f);
            FireHomingPlasmaOrb(context);
        }
    }

    // 4. Update Player Projectiles (Balls, Auto-Lasers, Homing Plasma Orbs)
    for (auto& b : m_balls)
    {
        if (b.IsPlasmaOrb && !m_enemies.empty())
        {
            // Gently curve toward nearest alive enemy
            float bestD = 900.0f;
            Vector2f bestPos = b.Position + b.Velocity;
            for (const auto& e : m_enemies)
            {
                if (!e.Alive) continue;
                const float d = (e.Position - b.Position).Length();
                if (d < bestD) { bestD = d; bestPos = e.Position; }
            }
            const Vector2f desired = (bestPos - b.Position);
            if (desired.Length() > 4.0f)
            {
                const float spd = b.Velocity.Length();
                b.Velocity = (b.Velocity.Normalized() + desired.Normalized() * (dt * 3.8f)).Normalized() * spd;
            }
        }

        b.Position += b.Velocity * dt;
        b.Lifetime -= dt;
        b.TrailAccum += dt;
        if (b.TrailAccum >= 0.024f)
        {
            b.TrailAccum = 0.0f;
            for (size_t i = b.Trail.size() - 1; i > 0; --i) b.Trail[i] = b.Trail[i - 1];
            b.Trail[0] = b.Position;
            if (b.TrailCount < b.Trail.size()) ++b.TrailCount;
        }

        if (b.Lifetime <= 0.0f || std::abs(b.Position.X) > kWorldHalfSize || std::abs(b.Position.Y) > kWorldHalfSize)
        {
            b.Lifetime = 0.0f;
            continue;
        }

        for (auto& e : m_enemies)
        {
            if (!e.Alive) continue;
            if (b.IsPlasmaOrb && e.HitFlash > 0.07f) continue;
            const float closestX = std::clamp(b.Position.X, e.Position.X - e.HalfW, e.Position.X + e.HalfW);
            const float closestY = std::clamp(b.Position.Y, e.Position.Y - e.HalfH, e.Position.Y + e.HalfH);
            const float dx = b.Position.X - closestX;
            const float dy = b.Position.Y - closestY;
            if (dx * dx + dy * dy <= b.Radius * b.Radius)
            {
                const Vector2f dir = (b.Velocity.Length() > 1.0f) ? b.Velocity.Normalized() : Vector2f{0.0f, -1.0f};
                DamageEnemy(e, b.Damage, dir, b.IsFireBall, context);
                if (b.PierceLeft > 0)
                {
                    --b.PierceLeft;
                }
                else
                {
                    b.Lifetime = 0.0f;
                    break;
                }
            }
        }
    }
    std::erase_if(m_balls, [](const PlayerBall& b) { return b.Lifetime <= 0.0f; });

    // 5. Update Mini-Boss Projectiles
    for (auto& ep : m_enemyProjectiles)
    {
        if (!ep.Alive) continue;
        ep.Position += ep.Velocity * dt;
        ep.Lifetime -= dt;
        if (ep.Lifetime <= 0.0f || std::abs(ep.Position.X) > kWorldHalfSize || std::abs(ep.Position.Y) > kWorldHalfSize)
        {
            ep.Alive = false;
            continue;
        }
        const Vector2f d = ep.Position - m_playerPos;
        if (d.X * d.X + d.Y * d.Y <= (ep.Radius + 24.0f) * (ep.Radius + 24.0f))
        {
            ep.Alive = false;
            DamagePlayer(context);
            if (m_phase == Phase::GameOver) return;
        }
    }
    std::erase_if(m_enemyProjectiles, [](const EnemyProjectile& ep) { return !ep.Alive; });

    // 6. Spawn Regular Waves & Periodic Mini-Bosses
    m_spawnTimer -= dt;
    if (m_spawnTimer <= 0.0f && m_enemies.size() < 115)
    {
        m_spawnTimer = std::max(0.45f, 1.50f - m_survivalTime * 0.008f);
        SpawnEnemyWave(context);
    }

    m_miniBossTimer -= dt;
    if (m_miniBossTimer <= 0.0f)
    {
        m_miniBossTimer = 35.0f;
        SpawnNextMiniBoss(context);
    }

    // 7. Update Pursuing Bricks & Mini-Boss AI
    for (size_t i = 0; i < m_enemies.size(); ++i)
    {
        auto& e = m_enemies[i];
        if (!e.Alive) continue;
        if (e.HitFlash > 0.0f) e.HitFlash = std::max(0.0f, e.HitFlash - dt);

        Vector2f toPlayer = m_playerPos - e.Position;
        const float dist = toPlayer.Length();
        const Vector2f chaseDir = (dist > 1.0f) ? (toPlayer / dist) : Vector2f{0.0f, 1.0f};

        // Mini-Boss Special Attacks!
        if (e.Kind == EnemyKind::MiniBossSkirmisher || e.Kind == EnemyKind::MiniBossFrigate)
        {
            e.AttackTimer -= dt;
            if (e.AttackTimer <= 0.0f && dist < 820.0f)
            {
                const bool isFrigate = (e.Kind == EnemyKind::MiniBossFrigate);
                e.AttackTimer = isFrigate ? 2.6f : 3.1f;
                const float baseA = std::atan2(chaseDir.Y, chaseDir.X);
                const int shots = isFrigate ? 6 : 3;
                const float spread = isFrigate ? (2.0f * kPi / 6.0f) : 0.24f;
                const float startA = isFrigate ? baseA : (baseA - spread);
                for (int s = 0; s < shots; ++s)
                {
                    const float a = startA + static_cast<float>(s) * spread;
                    m_enemyProjectiles.push_back(EnemyProjectile{
                        e.Position, Vector2f{std::cos(a) * 330.0f, std::sin(a) * 330.0f},
                        isFrigate ? 14.0f : 10.0f, 4.0f,
                        isFrigate ? Color{215, 85, 255, 255} : Color{255, 75, 195, 255}, true
                    });
                }
                if (m_sfxPlasmaLaunch != 0) context.Audio.PlaySfx(m_sfxPlasmaLaunch, 58.0f, 1.15f);
            }
            e.Position += (chaseDir * e.Speed + e.KnockbackVel) * dt;
            e.RotationDeg = std::atan2(chaseDir.Y, chaseDir.X) * (180.0f / kPi) + 90.0f;
        }
        else if (e.Kind == EnemyKind::MiniBossDasher)
        {
            if (e.ActionState == 0)
            {
                e.Position += (chaseDir * e.Speed + e.KnockbackVel) * dt;
                e.RotationDeg = std::atan2(chaseDir.Y, chaseDir.X) * (180.0f / kPi) + 90.0f;
                e.AttackTimer -= dt;
                if (e.AttackTimer <= 0.0f && dist < 560.0f)
                {
                    e.ActionState = 1;
                    e.ActionTimer = 0.65f;
                    e.DashDir = chaseDir;
                    SpawnShockwave(e.Position, 16.0f, 95.0f, 0.35f, Color{255, 75, 130, 255}, 3.5f);
                }
            }
            else if (e.ActionState == 1)
            {
                e.ActionTimer -= dt;
                e.RotationDeg = std::atan2(e.DashDir.Y, e.DashDir.X) * (180.0f / kPi) + 90.0f;
                if (e.ActionTimer <= 0.0f)
                {
                    e.ActionState = 2;
                    e.ActionTimer = 0.58f;
                    if (m_sfxDashLaunch != 0) context.Audio.PlaySfx(m_sfxDashLaunch, 74.0f, 1.0f);
                }
            }
            else
            {
                e.Position += e.DashDir * (640.0f * dt);
                e.ActionTimer -= dt;
                if (e.ActionTimer <= 0.0f)
                {
                    e.ActionState = 0;
                    e.AttackTimer = 3.2f;
                }
            }
        }
        else
        {
            e.Position += (chaseDir * e.Speed + e.KnockbackVel) * dt;
            e.RotationDeg = std::atan2(chaseDir.Y, chaseDir.X) * (180.0f / kPi) + 90.0f;
        }

        e.KnockbackVel *= std::max(0.0f, 1.0f - dt * 7.5f);

        // Light separation against neighbors
        for (size_t j = i + 1; j < std::min(m_enemies.size(), i + 10); ++j)
        {
            auto& other = m_enemies[j];
            if (!other.Alive) continue;
            const Vector2f sep = e.Position - other.Position;
            const float dSq = sep.X * sep.X + sep.Y * sep.Y;
            if (dSq > 0.01f && dSq < 2600.0f)
            {
                const float d = std::sqrt(dSq);
                const Vector2f push = (sep / d) * ((52.0f - d) * 0.35f);
                e.Position += push * dt * 5.0f;
                other.Position -= push * dt * 5.0f;
            }
        }

        // Check Enemy touching Player Paddle!
        const float hitR = 30.0f;
        const float closestX = std::clamp(m_playerPos.X, e.Position.X - e.HalfW, e.Position.X + e.HalfW);
        const float closestY = std::clamp(m_playerPos.Y, e.Position.Y - e.HalfH, e.Position.Y + e.HalfH);
        const float pdx = m_playerPos.X - closestX;
        const float pdy = m_playerPos.Y - closestY;
        if (pdx * pdx + pdy * pdy <= hitR * hitR)
        {
            DamagePlayer(context);
            if (m_phase == Phase::GameOver) return;
        }
    }
    std::erase_if(m_enemies, [](const PursuingEnemy& e) { return !e.Alive; });

    // 8. XP Gems & Heart Pickups
    for (auto& g : m_gems)
    {
        if (!g.Alive) continue;
        g.BobPhase += dt * 4.5f;
        g.Lifetime -= dt;
        if (g.Lifetime <= 0.0f) { g.Alive = false; continue; }

        const Vector2f toP = m_playerPos - g.Position;
        const float dist = toP.Length();
        if (dist < m_pickupRadius && dist > 1.0f)
        {
            g.Velocity = (toP / dist) * (460.0f + (m_pickupRadius - dist) * 2.2f);
            g.Position += g.Velocity * dt;
        }
        if (dist <= 40.0f)
        {
            g.Alive = false;
            if (g.IsHeart)
            {
                m_hp = std::min(m_maxHp, m_hp + 1);
                SpawnShockwave(m_playerPos, 16.0f, 95.0f, 0.28f, Color{95, 255, 160, 255}, 3.5f);
                if (m_sfxPowerUp != 0) context.Audio.PlaySfx(m_sfxPowerUp, 78.0f, 1.15f);
            }
            else
            {
                const int gained = std::max(1, static_cast<int>(std::round(static_cast<float>(g.XpValue) * m_xpMultiplier)));
                m_xp += gained;
                m_score += static_cast<uint32_t>(gained * 25);
                if (m_sfxBrickHit != 0) context.Audio.PlaySfx(m_sfxBrickHit, 32.0f, 1.45f);
                if (m_xp >= m_xpToNext)
                {
                    m_xp -= m_xpToNext;
                    ++m_playerLevel;
                    m_xpToNext = static_cast<int>(std::round(static_cast<float>(m_xpToNext) * 1.36f + 4.0f));
                    RollUpgradeDraft();
                    m_phase = Phase::LevelUp;
                    m_uiChoice = 0;
                    if (m_sfxPowerUp != 0) context.Audio.PlaySfx(m_sfxPowerUp, 88.0f, 1.0f);
                    return;
                }
            }
        }
    }
    std::erase_if(m_gems, [](const PickupGem& g) { return !g.Alive; });

    // 9. Update VFX
    for (auto& s : m_sparks) { s.Position += s.Velocity * dt; s.Life -= dt; }
    std::erase_if(m_sparks, [](const SparkParticle& s) { return s.Life <= 0.0f; });
    for (auto& sw : m_shockwaves) sw.Timer += dt;
    std::erase_if(m_shockwaves, [](const ShockwaveRing& sw) { return sw.Timer >= sw.Duration; });
    for (auto& lb : m_lightningVfx) lb.Timer += dt;
    std::erase_if(m_lightningVfx, [](const LightningBoltVfx& lb) { return lb.Timer >= lb.Duration; });
}

void SurvivorBricksScene::FirePlayerBalls(GameContext& context)
{
    m_fireCooldown = m_fireInterval;
    const float baseAngle = std::atan2(m_playerAimDir.Y, m_playerAimDir.X);
    const float spreadStep = 0.13f;
    const int count = std::clamp(m_multiBallCount, 1, 7);
    const float startAngle = baseAngle - spreadStep * static_cast<float>(count - 1) * 0.5f;

    for (int i = 0; i < count; ++i)
    {
        const float a = startAngle + static_cast<float>(i) * spreadStep;
        const Vector2f dir{std::cos(a), std::sin(a)};
        PlayerBall ball{};
        ball.Position = m_playerPos + dir * 28.0f;
        ball.Velocity = dir * m_ballSpeed;
        ball.Radius = 11.0f * m_ballSizeMult;
        ball.Damage = 1 + m_ballBonusDamage + (m_fireBallLevel > 0 ? 1 : 0);
        ball.PierceLeft = m_ballPierce;
        ball.IsFireBall = (m_fireBallLevel > 0);
        ball.Tint = ball.IsFireBall ? Color{255, 135, 55, 255} : Color{95, 235, 255, 255};
        m_balls.push_back(ball);
    }

    SpawnSparks(m_playerPos + m_playerAimDir * 28.0f, Color{120, 235, 255, 255}, 4, 60.0f, 160.0f);
    if (m_sfxShoot != 0) context.Audio.PlaySfx(m_sfxShoot, 34.0f, RandRange(m_rng, 1.05f, 1.25f));
}

void SurvivorBricksScene::FireAutoLaser(GameContext& context)
{
    if (m_enemies.empty()) return;
    float bestD = 720.0f;
    Vector2f targetPos = m_playerPos + m_playerAimDir * 200.0f;
    bool found = false;
    for (const auto& e : m_enemies)
    {
        if (!e.Alive) continue;
        const float d = (e.Position - m_playerPos).Length();
        if (d < bestD) { bestD = d; targetPos = e.Position; found = true; }
    }
    if (!found) return;

    const Vector2f dir = (targetPos - m_playerPos).Normalized();
    const int bolts = (m_autoLaserLevel >= 4) ? 2 : 1;
    for (int i = 0; i < bolts; ++i)
    {
        const float off = (bolts == 2) ? ((i == 0 ? -0.07f : 0.07f)) : 0.0f;
        const float a = std::atan2(dir.Y, dir.X) + off;
        PlayerBall laser{};
        laser.Position = m_playerPos + Vector2f{std::cos(a), std::sin(a)} * 26.0f;
        laser.Velocity = Vector2f{std::cos(a), std::sin(a)} * 1240.0f;
        laser.Radius = 8.0f;
        laser.Lifetime = 1.1f;
        laser.Damage = 1 + (m_autoLaserLevel / 2);
        laser.PierceLeft = (m_autoLaserLevel >= 3) ? 1 : 0;
        laser.IsLaser = true;
        laser.Tint = Color{255, 75, 120, 255};
        m_balls.push_back(laser);
    }
    if (m_sfxShoot != 0) context.Audio.PlaySfx(m_sfxShoot, 28.0f, 1.55f);
}

void SurvivorBricksScene::FireHomingPlasmaOrb(GameContext& context)
{
    const int count = 1 + (m_homingOrbLevel >= 4 ? 1 : 0);
    for (int i = 0; i < count; ++i)
    {
        const float a = std::atan2(m_playerAimDir.Y, m_playerAimDir.X) + (count == 2 ? (i == 0 ? -0.35f : 0.35f) : 0.0f);
        PlayerBall orb{};
        orb.Position = m_playerPos + Vector2f{std::cos(a), std::sin(a)} * 32.0f;
        orb.Velocity = Vector2f{std::cos(a), std::sin(a)} * 440.0f;
        orb.Radius = 24.0f + static_cast<float>(m_homingOrbLevel) * 3.0f;
        orb.Lifetime = 3.4f;
        orb.Damage = 2 + m_homingOrbLevel;
        orb.PierceLeft = 6 + m_homingOrbLevel * 2;
        orb.IsPlasmaOrb = true;
        orb.Tint = Color{215, 95, 255, 255};
        m_balls.push_back(orb);
    }
    if (m_sfxPlasmaLaunch != 0) context.Audio.PlaySfx(m_sfxPlasmaLaunch, 58.0f, 1.05f);
}

void SurvivorBricksScene::SpawnEnemyWave(GameContext& context)
{
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float spawnR = std::max(viewSize.X, viewSize.Y) * 0.56f + 85.0f;
    const int batch = std::clamp(2 + static_cast<int>(m_survivalTime / 14.0f), 2, 7);

    for (int i = 0; i < batch; ++i)
    {
        const float angle = RandRange(m_rng, 0.0f, 2.0f * kPi);
        const Vector2f pos{
            std::clamp(m_playerPos.X + std::cos(angle) * spawnR, -kWorldHalfSize + 70.0f, kWorldHalfSize - 70.0f),
            std::clamp(m_playerPos.Y + std::sin(angle) * (spawnR * 0.68f), -kWorldHalfSize + 70.0f, kWorldHalfSize - 70.0f)
        };

        const float roll = RandRange(m_rng, 0.0f, 1.0f);
        PursuingEnemy e{};
        e.Position = pos;
        const float speedBonus = std::min(115.0f, m_survivalTime * 0.62f);

        if (m_survivalTime > 25.0f && roll < 0.14f)
        {
            e.Kind = EnemyKind::BombBrick;
            e.HalfW = 44.0f; e.HalfH = 16.0f;
            e.Speed = 128.0f + speedBonus;
            e.MaxHP = 2; e.HP = 2; e.XpValue = 2; e.ScoreValue = 120; e.Tint = Colors::White;
        }
        else if (m_survivalTime > 15.0f && roll < 0.30f)
        {
            e.Kind = EnemyKind::PatrolDrone;
            e.HalfW = 44.0f; e.HalfH = 16.0f;
            e.Speed = 182.0f + speedBonus * 1.12f;
            e.MaxHP = 2; e.HP = 2; e.XpValue = 2; e.ScoreValue = 110; e.Tint = Colors::White;
        }
        else if (m_survivalTime > 20.0f && roll < 0.48f)
        {
            e.Kind = EnemyKind::HardBrick;
            e.HalfW = 50.0f; e.HalfH = 20.0f;
            e.Speed = 95.0f + speedBonus * 0.7f;
            e.MaxHP = 4 + static_cast<int>(m_survivalTime / 35.0f); e.HP = e.MaxHP;
            e.XpValue = 3; e.ScoreValue = 160; e.Tint = Color{255, 110, 65, 255};
        }
        else if (roll < 0.72f)
        {
            e.Kind = EnemyKind::MediumBrick;
            e.HalfW = 44.0f; e.HalfH = 17.0f;
            e.Speed = 122.0f + speedBonus * 0.85f;
            e.MaxHP = 2 + static_cast<int>(m_survivalTime / 45.0f); e.HP = e.MaxHP;
            e.XpValue = 2; e.ScoreValue = 80; e.Tint = Color{80, 235, 155, 255};
        }
        else
        {
            e.Kind = EnemyKind::LightBrick;
            e.HalfW = 40.0f; e.HalfH = 15.0f;
            e.Speed = 148.0f + speedBonus;
            e.MaxHP = 1; e.HP = 1; e.XpValue = 1; e.ScoreValue = 50; e.Tint = Color{85, 225, 255, 255};
        }
        m_enemies.push_back(e);
    }
}

void SurvivorBricksScene::SpawnNextMiniBoss(GameContext& context)
{
    const float angle = RandRange(m_rng, 0.0f, 2.0f * kPi);
    const Vector2f spawnPos{
        std::clamp(m_playerPos.X + std::cos(angle) * 860.0f, -kWorldHalfSize + 120.0f, kWorldHalfSize - 120.0f),
        std::clamp(m_playerPos.Y + std::sin(angle) * 640.0f, -kWorldHalfSize + 120.0f, kWorldHalfSize - 120.0f)
    };

    const int scaleBonus = m_miniBossCycle * 8;
    const int archetype = m_miniBossCycle % 4;
    ++m_miniBossCycle;

    PursuingEnemy boss{};
    boss.IsMiniBoss = true;
    boss.Position = spawnPos;
    boss.Tint = Colors::White;

    if (archetype == 0)
    {
        boss.Kind = EnemyKind::MiniBossSkirmisher;
        boss.BossName = "PLASMA SKIRMISHER ALPHA";
        boss.HalfW = 72.0f; boss.HalfH = 54.0f;
        boss.Speed = 122.0f;
        boss.MaxHP = 24 + scaleBonus;
        boss.XpValue = 10; boss.ScoreValue = 900;
    }
    else if (archetype == 1)
    {
        boss.Kind = EnemyKind::MiniBossDasher;
        boss.BossName = "INTERCEPTOR DASHER";
        boss.HalfW = 66.0f; boss.HalfH = 66.0f;
        boss.Speed = 152.0f;
        boss.MaxHP = 28 + scaleBonus;
        boss.AttackTimer = 2.0f;
        boss.XpValue = 12; boss.ScoreValue = 1100;
    }
    else if (archetype == 2)
    {
        boss.Kind = EnemyKind::MiniBossDeflector;
        boss.BossName = "ARMORED DEFLECTOR";
        boss.HalfW = 84.0f; boss.HalfH = 52.0f;
        boss.Speed = 96.0f;
        boss.MaxHP = 42 + scaleBonus * 2;
        boss.XpValue = 14; boss.ScoreValue = 1300;
    }
    else
    {
        boss.Kind = EnemyKind::MiniBossFrigate;
        boss.BossName = "DREADNOUGHT FRIGATE";
        boss.HalfW = 108.0f; boss.HalfH = 66.0f;
        boss.Speed = 88.0f;
        boss.MaxHP = 56 + scaleBonus * 2;
        boss.AttackTimer = 2.2f;
        boss.XpValue = 18; boss.ScoreValue = 1800;
    }
    boss.HP = boss.MaxHP;
    m_bossAlertName = boss.BossName;
    m_bossAlertTimer = 3.2f;
    m_enemies.push_back(std::move(boss));

    SpawnShockwave(spawnPos, 24.0f, 220.0f, 0.50f, Color{255, 85, 195, 255}, 5.5f);
    if (m_sfxKlaxon != 0) context.Audio.PlaySfx(m_sfxKlaxon, 45.0f, 1.15f);
}

void SurvivorBricksScene::DamageEnemy(PursuingEnemy& e, int dmg, const Vector2f& hitDir, bool fromFireBall, GameContext& context)
{
    if (!e.Alive) return;
    e.HP -= dmg;
    e.HitFlash = 0.14f;
    e.KnockbackVel += hitDir * (e.IsMiniBoss ? 85.0f : 240.0f);

    if (fromFireBall)
    {
        const float fireR = 115.0f + static_cast<float>(m_fireBallLevel) * 28.0f;
        TriggerBombBlast(e.Position, fireR, 1 + m_fireBallLevel / 2, Color{255, 145, 55, 255}, context);
    }

    if (e.HP <= 0)
    {
        e.Alive = false;
        ++m_kills;
        m_score += static_cast<uint32_t>(e.ScoreValue);
        SpawnSparks(e.Position, (e.Tint == Colors::White) ? Color{225, 110, 255, 255} : e.Tint,
                    e.IsMiniBoss ? 36 : 12, 90.0f, e.IsMiniBoss ? 460.0f : 300.0f);
        if (m_sfxBrickBreak != 0) context.Audio.PlaySfx(m_sfxBrickBreak, e.IsMiniBoss ? 80.0f : 42.0f, RandRange(m_rng, 0.85f, 1.25f));

        if (e.Kind == EnemyKind::BombBrick)
        {
            TriggerBombBlast(e.Position, 185.0f, 3, Color{245, 95, 255, 255}, context);
        }

        if (e.IsMiniBoss)
        {
            SpawnShockwave(e.Position, 20.0f, 260.0f, 0.45f, Color{255, 215, 75, 255}, 6.0f);
            if (m_sfxPlasmaExplode != 0) context.Audio.PlaySfx(m_sfxPlasmaExplode, 85.0f, 0.95f);
            m_screenShakeTimer = 0.30f;
            m_screenShakeMag = 12.0f;

            // Mini-boss drops a shower of golden XP gems + guaranteed Heart!
            for (int k = 0; k < 5; ++k)
            {
                const float a = static_cast<float>(k) * (2.0f * kPi / 5.0f);
                m_gems.push_back(PickupGem{
                    e.Position + Vector2f{std::cos(a) * 34.0f, std::sin(a) * 34.0f},
                    Vector2f{0.0f, 0.0f}, std::max(3, e.XpValue / 4), false, RandRange(m_rng, 0.0f, 6.28f), 32.0f, true
                });
            }
            m_gems.push_back(PickupGem{e.Position, Vector2f{0.0f, 0.0f}, 0, true, 0.0f, 32.0f, true});
        }
        else
        {
            const bool dropHeart = (m_hp < m_maxHp) && (RandRange(m_rng, 0.0f, 1.0f) < 0.045f);
            m_gems.push_back(PickupGem{e.Position, Vector2f{0.0f, 0.0f}, e.XpValue, dropHeart, RandRange(m_rng, 0.0f, 6.28f), 28.0f, true});
        }
    }
    else
    {
        SpawnSparks(e.Position, Colors::White, 4, 60.0f, 180.0f);
        if (m_sfxBrickHit != 0) context.Audio.PlaySfx(m_sfxBrickHit, 32.0f, 1.15f);
    }
}

void SurvivorBricksScene::TriggerBombBlast(const Vector2f& center, float radius, int damage, const Color& tint, GameContext& context)
{
    SpawnShockwave(center, 16.0f, radius, 0.30f, tint, 4.2f);
    SpawnSparks(center, tint, 18, 120.0f, 360.0f);
    if (m_sfxFireExplode != 0) context.Audio.PlaySfx(m_sfxFireExplode, 48.0f, 1.15f);

    const float rSq = radius * radius;
    for (auto& other : m_enemies)
    {
        if (!other.Alive) continue;
        const Vector2f d = other.Position - center;
        if (d.X * d.X + d.Y * d.Y <= rSq)
        {
            other.HP -= damage;
            other.HitFlash = 0.16f;
            if (other.HP <= 0)
            {
                other.Alive = false;
                ++m_kills;
                m_score += static_cast<uint32_t>(other.ScoreValue);
                m_gems.push_back(PickupGem{other.Position, Vector2f{0.0f, 0.0f}, other.XpValue, false, 0.0f, 28.0f, true});
            }
        }
    }
}

void SurvivorBricksScene::TriggerStormLightning(GameContext& context)
{
    const int targets = std::min(2 + m_stormLevel, 8);
    std::vector<size_t> indices;
    for (size_t i = 0; i < m_enemies.size(); ++i)
    {
        if (!m_enemies[i].Alive) continue;
        if ((m_enemies[i].Position - m_playerPos).Length() <= 620.0f) indices.push_back(i);
    }
    if (indices.empty()) return;

    std::sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
        return (m_enemies[a].Position - m_playerPos).Length() < (m_enemies[b].Position - m_playerPos).Length();
    });

    LightningBoltVfx bolt{};
    bolt.Nodes.push_back(m_playerPos);
    const int count = std::min<int>(targets, static_cast<int>(indices.size()));
    for (int i = 0; i < count; ++i)
    {
        auto& e = m_enemies[indices[static_cast<size_t>(i)]];
        bolt.Nodes.push_back(e.Position);
        DamageEnemy(e, 2 + m_stormLevel, Vector2f{0.0f, -1.0f}, false, context);
    }
    m_lightningVfx.push_back(std::move(bolt));
    if (m_sfxStorm != 0) context.Audio.PlaySfx(m_sfxStorm, 58.0f, 1.1f);
}

void SurvivorBricksScene::TriggerPlasmaNova(GameContext& context)
{
    const float radius = 215.0f + static_cast<float>(m_plasmaNovaLevel) * 48.0f;
    SpawnShockwave(m_playerPos, 24.0f, radius, 0.42f, Color{215, 95, 255, 255}, 6.0f);
    SpawnShockwave(m_playerPos, 18.0f, radius * 0.78f, 0.34f, Color{95, 235, 255, 255}, 4.0f);
    if (m_sfxPlasmaExplode != 0) context.Audio.PlaySfx(m_sfxPlasmaExplode, 62.0f, 1.08f);

    const float rSq = radius * radius;
    for (auto& e : m_enemies)
    {
        if (!e.Alive) continue;
        const Vector2f diff = e.Position - m_playerPos;
        if (diff.X * diff.X + diff.Y * diff.Y <= rSq)
        {
            const Vector2f dir = (diff.Length() > 1.0f) ? diff.Normalized() : Vector2f{1.0f, 0.0f};
            e.KnockbackVel += dir * (e.IsMiniBoss ? 180.0f : 440.0f);
            DamageEnemy(e, 2 + m_plasmaNovaLevel, dir, false, context);
        }
    }
}

int SurvivorBricksScene::GetUpgradeMaxLevel(UpgradeId id) const noexcept
{
    switch (id)
    {
    case UpgradeId::MultiBallSpread: return 6;
    case UpgradeId::OrbitalShield:   return 6;
    case UpgradeId::HullRepair:      return 99;
    default:                         return 5;
    }
}

SurvivorBricksScene::UpgradeOption SurvivorBricksScene::BuildUpgradeOption(UpgradeId id) const
{
    const int cur = m_upgradeLevels[static_cast<size_t>(id)];
    const int maxL = GetUpgradeMaxLevel(id);
    switch (id)
    {
    case UpgradeId::MultiBallSpread:
        return {id, cur, maxL, "MULTI-BALL SPREAD", "+1 ball per shot (" + std::to_string(m_multiBallCount + 1) + " balls)", Color{85, 230, 255, 255}};
    case UpgradeId::RapidFire:
        return {id, cur, maxL, "RAPID FIRE", "-16% fire cooldown & +10% ball speed", Color{255, 215, 75, 255}};
    case UpgradeId::FireBallBlast:
        return {id, cur, maxL, "FIREBALL BLAST", "Explosive fire AoE on impact (+radius & dmg)", Color{255, 130, 55, 255}};
    case UpgradeId::BigBallPierce:
        return {id, cur, maxL, "BIG BALL PIERCE", "+20% size, +1 pierce & +1 ball damage", Color{140, 245, 165, 255}};
    case UpgradeId::OrbitalShield:
        return {id, cur, maxL, "ORBITAL SHIELD", "+1 orbiting ball (" + std::to_string(m_orbitalCount + 1) + " total)", Color{110, 195, 255, 255}};
    case UpgradeId::StormLightning:
        return {id, cur, maxL, "STORM LIGHTNING", "Faster chain-lightning hitting +1 target", Color{255, 240, 110, 255}};
    case UpgradeId::PlasmaNova:
        return {id, cur, maxL, "PLASMA NOVA", "Wider, faster shockwave around paddle", Color{225, 95, 255, 255}};
    case UpgradeId::AutoLaserTurret:
        return {id, cur, maxL, "AUTO LASER TURRET", "Auto-fires rapid lasers at nearest brick", Color{255, 85, 125, 255}};
    case UpgradeId::HomingPlasmaOrbs:
        return {id, cur, maxL, "HOMING PLASMA ORB", "Launches piercing homing plasma orbs", Color{195, 95, 255, 255}};
    case UpgradeId::GravityMagnet:
        return {id, cur, maxL, "GRAVITY MAGNET", "+45% XP magnet range & +20% XP gained", Color{85, 255, 200, 255}};
    case UpgradeId::TurboThrusters:
        return {id, cur, maxL, "TURBO THRUSTERS", "+14% paddle movement speed", Color{95, 255, 215, 255}};
    case UpgradeId::HullRepair:
    default:
        return {UpgradeId::HullRepair, cur, maxL, "HULL REINFORCE", "+1 Max HP (up to 10) & heal +2 Hearts", Color{255, 85, 115, 255}};
    }
}

void SurvivorBricksScene::RollUpgradeDraft()
{
    std::vector<UpgradeId> candidates;
    constexpr size_t kCount = static_cast<size_t>(UpgradeId::Count);
    for (size_t i = 0; i < kCount; ++i)
    {
        const auto id = static_cast<UpgradeId>(i);
        if (m_upgradeLevels[i] < GetUpgradeMaxLevel(id))
        {
            candidates.push_back(id);
        }
    }
    std::shuffle(candidates.begin(), candidates.end(), m_rng);
    for (size_t i = 0; i < 3; ++i)
    {
        const UpgradeId pick = (i < candidates.size()) ? candidates[i] : UpgradeId::HullRepair;
        m_draftOptions[i] = BuildUpgradeOption(pick);
    }
}

void SurvivorBricksScene::ApplyUpgrade(UpgradeId id, GameContext& context)
{
    auto& lvl = m_upgradeLevels[static_cast<size_t>(id)];
    ++lvl;

    switch (id)
    {
    case UpgradeId::MultiBallSpread:  m_multiBallCount = std::min(7, m_multiBallCount + 1); break;
    case UpgradeId::RapidFire:        m_fireInterval = std::max(0.085f, m_fireInterval * 0.84f); m_ballSpeed = std::min(1350.0f, m_ballSpeed * 1.10f); break;
    case UpgradeId::FireBallBlast:    ++m_fireBallLevel; break;
    case UpgradeId::BigBallPierce:    m_ballSizeMult = std::min(2.2f, m_ballSizeMult + 0.20f); ++m_ballPierce; ++m_ballBonusDamage; break;
    case UpgradeId::OrbitalShield:    m_orbitalCount = std::min(6, m_orbitalCount + 1); break;
    case UpgradeId::StormLightning:   ++m_stormLevel; m_stormTimer = 0.4f; break;
    case UpgradeId::PlasmaNova:       ++m_plasmaNovaLevel; m_plasmaNovaTimer = 0.4f; break;
    case UpgradeId::AutoLaserTurret:  ++m_autoLaserLevel; m_autoLaserTimer = 0.2f; break;
    case UpgradeId::HomingPlasmaOrbs: ++m_homingOrbLevel; m_homingOrbTimer = 0.4f; break;
    case UpgradeId::GravityMagnet:    m_pickupRadius = std::min(680.0f, m_pickupRadius * 1.45f); m_xpMultiplier += 0.20f; break;
    case UpgradeId::TurboThrusters:   m_moveSpeed = std::min(720.0f, m_moveSpeed * 1.14f); break;
    case UpgradeId::HullRepair:       m_maxHp = std::min(10, m_maxHp + 1); m_hp = std::min(m_maxHp, m_hp + 2); break;
    default: break;
    }
    SpawnShockwave(m_playerPos, 20.0f, 180.0f, 0.35f, Color{255, 230, 95, 255}, 5.0f);
    if (m_sfxPowerUp != 0) context.Audio.PlaySfx(m_sfxPowerUp, 85.0f, 1.18f);
    m_phase = Phase::Playing;
}

void SurvivorBricksScene::UpdateLevelUpInput(GameContext& context)
{
    if (context.Input.IsMenuLeftTriggered() || context.Input.IsKeyPress(KeyCode::Q) || context.Input.IsGamepadLeftBumperTriggered())
    {
        m_uiChoice = (m_uiChoice + 2) % 3;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f);
    }
    else if (context.Input.IsMenuRightTriggered() || context.Input.IsKeyPress(KeyCode::D) || context.Input.IsGamepadRightBumperTriggered())
    {
        m_uiChoice = (m_uiChoice + 1) % 3;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f);
    }
    if (context.Input.IsKeyPress(KeyCode::Num1)) { ApplyUpgrade(m_draftOptions[0].Id, context); return; }
    if (context.Input.IsKeyPress(KeyCode::Num2)) { ApplyUpgrade(m_draftOptions[1].Id, context); return; }
    if (context.Input.IsKeyPress(KeyCode::Num3)) { ApplyUpgrade(m_draftOptions[2].Id, context); return; }
    if (context.Input.IsMenuSelectTriggered())
    {
        ApplyUpgrade(m_draftOptions[static_cast<size_t>(m_uiChoice)].Id, context);
        return;
    }

    const Vector2f view = context.Render.GetLogicalViewSize();
    auto [mx, my] = context.Input.GetMousePosition();
    const float cardW = 390.0f;
    const float cardH = 280.0f;
    const float gap = 34.0f;
    for (int i = 0; i < 3; ++i)
    {
        const float cx = view.X * 0.5f + static_cast<float>(i - 1) * (cardW + gap);
        const float cy = view.Y * 0.55f;
        if (std::abs(mx - cx) <= cardW * 0.5f && std::abs(my - cy) <= cardH * 0.5f)
        {
            m_uiChoice = i;
            if (context.Input.IsMouseButtonPress(MouseButton::Left))
            {
                ApplyUpgrade(m_draftOptions[static_cast<size_t>(i)].Id, context);
                return;
            }
        }
    }
}

void SurvivorBricksScene::UpdatePauseInput(GameContext& context)
{
    if (context.Input.IsMenuCancelTriggered() || context.Input.IsKeyPress(KeyCode::P) || context.Input.IsJoystickButtonPress(0, 7))
    {
        m_phase = Phase::Playing;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 60.0f, 1.05f);
        return;
    }
    if (context.Input.IsMenuUpTriggered() || context.Input.IsKeyPress(KeyCode::Z) ||
        context.Input.IsMenuDownTriggered() || context.Input.IsKeyPress(KeyCode::S))
    {
        m_uiChoice = (m_uiChoice == 0) ? 1 : 0;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f);
    }
    if (context.Input.IsMenuSelectTriggered())
    {
        if (m_uiChoice == 0) m_phase = Phase::Playing;
        else ExitToMenu(context);
        return;
    }

    const Vector2f view = context.Render.GetLogicalViewSize();
    auto [mx, my] = context.Input.GetMousePosition();
    for (int i = 0; i < 2; ++i)
    {
        const float cx = view.X * 0.5f;
        const float cy = view.Y * 0.48f + static_cast<float>(i) * 92.0f;
        if (std::abs(mx - cx) <= 170.0f && std::abs(my - cy) <= 34.0f)
        {
            m_uiChoice = i;
            if (context.Input.IsMouseButtonPress(MouseButton::Left))
            {
                if (i == 0) m_phase = Phase::Playing;
                else ExitToMenu(context);
                return;
            }
        }
    }
}

void SurvivorBricksScene::UpdateGameOverInput(GameContext& context)
{
    if (context.Input.IsMenuUpTriggered() || context.Input.IsKeyPress(KeyCode::Z) ||
        context.Input.IsMenuDownTriggered() || context.Input.IsKeyPress(KeyCode::S) ||
        context.Input.IsMenuLeftTriggered() || context.Input.IsKeyPress(KeyCode::Q) ||
        context.Input.IsMenuRightTriggered() || context.Input.IsKeyPress(KeyCode::D))
    {
        m_uiChoice = (m_uiChoice == 0) ? 1 : 0;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f);
    }
    if (context.Input.IsMenuSelectTriggered())
    {
        if (m_uiChoice == 0)
        {
            ResetRunState();
            m_phase = Phase::Playing;
            SpawnEnemyWave(context);
        }
        else
        {
            ExitToMenu(context);
        }
        return;
    }
    if (context.Input.IsMenuCancelTriggered())
    {
        ExitToMenu(context);
        return;
    }

    const Vector2f view = context.Render.GetLogicalViewSize();
    auto [mx, my] = context.Input.GetMousePosition();
    for (int i = 0; i < 2; ++i)
    {
        const float cx = view.X * 0.5f + (i == 0 ? -190.0f : 190.0f);
        const float cy = view.Y * 0.81f;
        if (std::abs(mx - cx) <= 155.0f && std::abs(my - cy) <= 34.0f)
        {
            m_uiChoice = i;
            if (context.Input.IsMouseButtonPress(MouseButton::Left))
            {
                if (i == 0)
                {
                    ResetRunState();
                    m_phase = Phase::Playing;
                    SpawnEnemyWave(context);
                }
                else
                {
                    ExitToMenu(context);
                }
                return;
            }
        }
    }
}

void SurvivorBricksScene::SpawnSparks(const Vector2f& pos, const Color& tint, int count, float minSpd, float maxSpd)
{
    for (int i = 0; i < count; ++i)
    {
        const float a = RandRange(m_rng, 0.0f, 2.0f * kPi);
        const float spd = RandRange(m_rng, minSpd, maxSpd);
        const float lf = RandRange(m_rng, 0.22f, 0.52f);
        m_sparks.push_back(SparkParticle{
            pos, Vector2f{std::cos(a) * spd, std::sin(a) * spd}, lf, lf, RandRange(m_rng, 3.5f, 7.5f), tint
        });
    }
}

void SurvivorBricksScene::SpawnShockwave(const Vector2f& pos, float startR, float endR, float dur, const Color& tint, float thick)
{
    m_shockwaves.push_back(ShockwaveRing{pos, startR, endR, 0.0f, dur, tint, thick});
}

void SurvivorBricksScene::ExitToMenu(GameContext& context)
{
    m_playlist.Clear();
    if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 70.0f);
    context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 0.7f, AudioMixer::kNominalMusicLevel, true);
    if (m_skipGlitchIntro)
    {
        context.Scenes.LoadSceneWithTransition<MiniGamesScene>(SceneTransitionType::StaticSnow, 0.55f);
    }
    else
    {
        context.Scenes.LoadSceneWithTransition<MenuScene>(SceneTransitionType::StaticSnow, 0.6f);
    }
}

void SurvivorBricksScene::OnRender(GameContext& context)
{
    if (m_phase == Phase::GlitchNoise)
    {
        context.Render.ResetCamera();
        RenderIntroGlitch(context);
    }
    else if (m_phase == Phase::WallFill || m_phase == Phase::WallExplode)
    {
        context.Render.ResetCamera();
        RenderIntroWall(context);
    }
    else if (m_phase == Phase::TitleReveal)
    {
        context.Render.ResetCamera();
        RenderTitleReveal(context);
    }
    else
    {
        RenderOpenWorld(context);
        context.Render.ResetCamera();
        RenderHUD(context);
        if (m_phase == Phase::LevelUp)       RenderLevelUpOverlay(context);
        else if (m_phase == Phase::Paused)   RenderPauseOverlay(context);
        else if (m_phase == Phase::GameOver) RenderGameOverOverlay(context);
    }

    DefaultScene::OnRender(context);
}

void SurvivorBricksScene::RenderIntroGlitch(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    context.Render.DrawRectangle(view.X, view.Y, Transform2D{view * 0.5f}, Color{10, 12, 22, 255});

    const int tick = static_cast<int>(m_totalTime * 22.0f);
    for (int i = 0; i < 16; ++i)
    {
        const float y = std::fmod(static_cast<float>((i * 173 + tick * 61) % 1000) * 0.001f, 1.0f) * view.Y;
        const float h = 10.0f + static_cast<float>((i * 37 + tick) % 46);
        const Color c = (i % 3 == 0) ? Color{255, 40, 85, 160}
                      : ((i % 3 == 1) ? Color{60, 235, 255, 150} : Color{210, 75, 255, 145});
        context.Render.DrawRectangle(view.X, h, Transform2D{Vector2f{view.X * 0.5f, y}}, c);
    }

    const float jx = std::sin(m_totalTime * 67.0f) * 14.0f;
    const float jy = std::cos(m_totalTime * 53.0f) * 9.0f;
    const char* errLines[4] = {
        "FATAL SIGNAL CORRUPTION",
        "MEMORY OVERFLOW 0xNOEL26",
        "OVERRIDING GAMEPLAY KERNEL",
        "BRICK CONTAINMENT BREACH"
    };
    const int idx = (static_cast<int>(m_phaseTimer * 1.4f)) % 4;
    context.Render.DrawTextCentered(errLines[idx], m_fontId, 58.0f,
                                    Transform2D{view * 0.5f + Vector2f{jx, jy - 30.0f}},
                                    Color{255, 70, 95, 245});
    context.Render.DrawTextCentered("SIGNAL NOISE: " + std::to_string(static_cast<int>(std::clamp(m_phaseTimer / kGlitchDuration, 0.0f, 1.0f) * 100.0f)) + "%",
                                    m_fontId, 40.0f, Transform2D{view * 0.5f + Vector2f{-jx * 0.5f, 44.0f}},
                                    Color{110, 245, 255, 230});
}

void SurvivorBricksScene::RenderIntroWall(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    context.Render.DrawRectangle(view.X, view.Y, Transform2D{view * 0.5f}, Color{6, 8, 18, 255});

    const float cellW = view.X / 18.0f;
    const float cellH = view.Y / 22.0f;
    Vector2f shake{0.0f, 0.0f};
    if (m_screenShakeTimer > 0.0f)
    {
        shake = Vector2f{std::sin(m_totalTime * 95.0f) * m_screenShakeMag, std::cos(m_totalTime * 83.0f) * m_screenShakeMag};
    }

    for (const auto& b : m_introBricks)
    {
        if (!b.Spawned) continue;
        const Vector2f p = b.CurrentPos + shake;
        if (b.TexId != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(b.TexId);
            if (sz.X > 0.0f && sz.Y > 0.0f)
            {
                context.Render.DrawSprite(
                    SpriteComponent{b.TexId, (b.TexId == m_brickTexId) ? b.Tint : Colors::White},
                    Transform2D{p, b.Rotation, Vector2f{(cellW * 0.96f) / sz.X, (cellH * 0.92f) / sz.Y}},
                    BlendMode::Alpha);
                continue;
            }
        }
        context.Render.DrawRectangle(cellW * 0.94f, cellH * 0.90f, Transform2D{p, b.Rotation}, b.Tint);
    }

    for (const auto& sw : m_shockwaves)
    {
        const float t = std::clamp(sw.Timer / sw.Duration, 0.0f, 1.0f);
        const float r = sw.StartR + (sw.EndR - sw.StartR) * (1.0f - (1.0f - t) * (1.0f - t));
        context.Render.DrawCircleOutline(r, Transform2D{sw.Position}, WithAlpha(sw.Tint, static_cast<uint8_t>((1.0f - t) * 245.0f)), sw.Thickness);
    }
    for (const auto& s : m_sparks)
    {
        const float r = std::clamp(s.Life / std::max(0.01f, s.MaxLife), 0.0f, 1.0f);
        context.Render.DrawCircle(s.Size * r, Transform2D{s.Position}, WithAlpha(s.Tint, static_cast<uint8_t>(255.0f * r)), BlendMode::Add);
    }
}

void SurvivorBricksScene::RenderTitleReveal(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    const Vector2f c = view * 0.5f;
    context.Render.DrawRectangle(view.X, view.Y, Transform2D{c}, Color{6, 8, 20, 255});

    for (const auto& s : m_sparks)
    {
        const float r = std::clamp(s.Life / std::max(0.01f, s.MaxLife), 0.0f, 1.0f);
        context.Render.DrawCircle(s.Size * r, Transform2D{s.Position}, WithAlpha(s.Tint, static_cast<uint8_t>(255.0f * r)), BlendMode::Add);
    }

    const float rev = std::clamp(m_phaseTimer / 0.48f, 0.0f, 1.0f);
    const float inv = 1.0f - rev;
    const float eased = 1.0f - inv * inv * inv;
    const float titleScale = 1.55f - 0.55f * eased;
    const uint8_t alpha = static_cast<uint8_t>(255.0f * eased);

    context.Render.DrawPointLight(c, 540.0f, Color{95, 225, 255, alpha}, 0.85f, BlendMode::Add);
    context.Render.DrawLine(c + Vector2f{-460.0f * eased, -84.0f}, c + Vector2f{460.0f * eased, -84.0f}, Color{225, 95, 255, alpha}, 4.5f);
    context.Render.DrawLine(c + Vector2f{-460.0f * eased,  76.0f}, c + Vector2f{460.0f * eased,  76.0f}, Color{225, 95, 255, alpha}, 4.5f);

    context.Render.DrawTextCentered("SURVIVOR BRICKS.io", m_fontId, 118.0f * titleScale,
                                    Transform2D{c + Vector2f{5.0f, 6.0f}}, Color{12, 8, 28, alpha});
    context.Render.DrawTextCentered("SURVIVOR BRICKS.io", m_fontId, 118.0f * titleScale,
                                    Transform2D{c}, Color{95, 238, 255, alpha});

    context.Render.DrawTextCentered("ZQSD / ARROWS: MOVE   |   MOUSE: AIM   |   SPACE: FIRE BALLS   |   ESC: PAUSE",
                                    m_bodyFontId, 24.0f, Transform2D{c + Vector2f{0.0f, 138.0f}},
                                    Color{220, 232, 250, static_cast<uint8_t>(220.0f * eased)});
}

void SurvivorBricksScene::RenderOpenWorld(GameContext& context) const
{
    Vector2f camPos = m_cameraPos;
    if (m_screenShakeTimer > 0.0f)
    {
        camPos.X += std::sin(m_totalTime * 88.0f) * m_screenShakeMag;
        camPos.Y += std::cos(m_totalTime * 79.0f) * m_screenShakeMag;
    }

    Camera2D cam{};
    cam.Position = camPos;
    cam.Zoom = 1.0f;
    cam.Rotation = 0.0f;
    context.Render.SetCamera(cam);

    const Vector2f view = context.Render.GetLogicalViewSize();
    const float minX = camPos.X - view.X * 0.6f;
    const float maxX = camPos.X + view.X * 0.6f;
    const float minY = camPos.Y - view.Y * 0.6f;
    const float maxY = camPos.Y + view.Y * 0.6f;

    context.Render.DrawRectangle(view.X * 1.3f, view.Y * 1.3f, Transform2D{camPos}, Color{7, 10, 22, 255});
    constexpr float kGridStep = 120.0f;
    const float startX = std::floor(minX / kGridStep) * kGridStep;
    const float startY = std::floor(minY / kGridStep) * kGridStep;
    for (float gx = startX; gx <= maxX; gx += kGridStep)
    {
        const bool major = (static_cast<int>(std::round(gx / kGridStep)) % 4 == 0);
        context.Render.DrawLine(Vector2f{gx, minY}, Vector2f{gx, maxY},
                                major ? Color{65, 145, 225, 38} : Color{45, 90, 155, 18}, major ? 1.8f : 1.0f);
    }
    for (float gy = startY; gy <= maxY; gy += kGridStep)
    {
        const bool major = (static_cast<int>(std::round(gy / kGridStep)) % 4 == 0);
        context.Render.DrawLine(Vector2f{minX, gy}, Vector2f{maxX, gy},
                                major ? Color{65, 145, 225, 38} : Color{45, 90, 155, 18}, major ? 1.8f : 1.0f);
    }

    context.Render.DrawRectangleOutline(kWorldHalfSize * 2.0f, kWorldHalfSize * 2.0f,
                                        Transform2D{Vector2f{0.0f, 0.0f}}, Color{255, 65, 95, 220}, 8.0f);

    // XP Gems & Hearts
    for (const auto& g : m_gems)
    {
        if (!g.Alive) continue;
        const float bob = std::sin(g.BobPhase) * 3.5f;
        const Vector2f gp{g.Position.X, g.Position.Y + bob};
        if (g.IsHeart)
        {
            context.Render.DrawCircle(10.0f, Transform2D{gp}, Color{255, 65, 105, 255});
            context.Render.DrawCircleOutline(13.0f, Transform2D{gp}, Color{255, 185, 200, 240}, 2.0f);
            context.Render.DrawPointLight(gp, 58.0f, Color{255, 70, 115, 210}, 0.75f, BlendMode::Add);
        }
        else
        {
            const float r = (g.XpValue >= 3) ? 9.0f : 6.0f;
            const Color col = (g.XpValue >= 3) ? Color{255, 215, 75, 255} : Color{75, 245, 185, 255};
            context.Render.DrawRectangle(r * 1.6f, r * 1.6f, Transform2D{gp, 45.0f}, col);
            context.Render.DrawPointLight(gp, 38.0f, col, 0.55f, BlendMode::Add);
        }
    }

    // Pursuing Enemy Bricks & Mini-Bosses
    const uint32_t droneTex = m_droneFrames[static_cast<int>(m_totalTime * 8.0f) % 4];
    for (const auto& e : m_enemies)
    {
        if (!e.Alive) continue;
        uint32_t texId = m_brickTexId;
        Color tint = (e.HitFlash > 0.01f) ? Colors::White : e.Tint;

        if (e.Kind == EnemyKind::BombBrick && m_plasmaCellTexId != 0) texId = m_plasmaCellTexId;
        else if (e.Kind == EnemyKind::PatrolDrone && droneTex != 0) texId = droneTex;
        else if (e.Kind == EnemyKind::MiniBossSkirmisher && m_skirmisherTexId != 0) texId = m_skirmisherTexId;
        else if (e.Kind == EnemyKind::MiniBossDasher && m_dasherTexId != 0) texId = m_dasherTexId;
        else if (e.Kind == EnemyKind::MiniBossDeflector && m_deflectorTexId != 0) texId = m_deflectorTexId;
        else if (e.Kind == EnemyKind::MiniBossFrigate && m_bossHullTexId != 0) texId = m_bossHullTexId;

        // Dasher telegraph laser line
        if (e.Kind == EnemyKind::MiniBossDasher && e.ActionState == 1)
        {
            context.Render.DrawLine(e.Position, e.Position + e.DashDir * 520.0f, Color{255, 55, 95, 215}, 4.5f);
        }

        if (e.IsMiniBoss)
        {
            context.Render.DrawPointLight(e.Position, e.HalfW * 2.4f, Color{235, 75, 225, 200}, 0.85f, BlendMode::Add);
        }

        if (texId != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(texId);
            if (sz.X > 0.0f && sz.Y > 0.0f)
            {
                context.Render.DrawSprite(
                    SpriteComponent{texId, tint},
                    Transform2D{e.Position, e.RotationDeg, Vector2f{(e.HalfW * 2.0f) / sz.X, (e.HalfH * 2.0f) / sz.Y}},
                    BlendMode::Alpha);
            }
        }
        else
        {
            context.Render.DrawRectangle(e.HalfW * 2.0f, e.HalfH * 2.0f, Transform2D{e.Position, e.RotationDeg}, tint);
        }

        // Frigate glowing core
        if (e.Kind == EnemyKind::MiniBossFrigate && m_bossCoreTexId != 0)
        {
            const Vector2f cSz = context.Render.GetTextureSize(m_bossCoreTexId);
            if (cSz.X > 0.0f)
            {
                const float cs = 52.0f / cSz.X;
                context.Render.DrawSprite(SpriteComponent{m_bossCoreTexId, Color{255, 110, 235, 240}},
                                          Transform2D{e.Position, m_totalTime * 55.0f, Vector2f{cs, cs}}, BlendMode::Add);
            }
        }

        // HP bar
        if (e.MaxHP > 1 && (e.IsMiniBoss || e.HP < e.MaxHP))
        {
            const float bw = e.HalfW * 1.9f;
            const float bh = e.IsMiniBoss ? 8.0f : 5.0f;
            const float ratio = std::clamp(static_cast<float>(e.HP) / static_cast<float>(e.MaxHP), 0.0f, 1.0f);
            const Vector2f bp{e.Position.X, e.Position.Y - e.HalfH - 14.0f};
            context.Render.DrawRectangle(bw, bh, Transform2D{bp}, Color{15, 18, 30, 230});
            context.Render.DrawRectangle(bw * ratio, bh,
                                         Transform2D{Vector2f{bp.X - bw * 0.5f + bw * ratio * 0.5f, bp.Y}},
                                         e.IsMiniBoss ? Color{255, 75, 205, 255} : Color{255, 85, 105, 255});
        }
    }

    // Mini-Boss Projectiles
    for (const auto& ep : m_enemyProjectiles)
    {
        if (!ep.Alive) continue;
        context.Render.DrawCircle(ep.Radius, Transform2D{ep.Position}, ep.Tint);
        context.Render.DrawCircle(ep.Radius * 0.45f, Transform2D{ep.Position}, Colors::White);
        context.Render.DrawPointLight(ep.Position, ep.Radius * 4.0f, ep.Tint, 0.8f, BlendMode::Add);
    }

    // Storm Chain Lightning VFX
    for (const auto& lb : m_lightningVfx)
    {
        const float a = std::clamp(1.0f - lb.Timer / lb.Duration, 0.0f, 1.0f);
        for (size_t i = 0; i + 1 < lb.Nodes.size(); ++i)
        {
            context.Render.DrawLine(lb.Nodes[i], lb.Nodes[i + 1], Color{255, 240, 110, static_cast<uint8_t>(240 * a)}, 6.0f);
            context.Render.DrawLine(lb.Nodes[i], lb.Nodes[i + 1], Color{255, 255, 255, static_cast<uint8_t>(255 * a)}, 2.4f);
        }
    }

    // Player Fired Balls, Auto-Lasers & Homing Plasma Orbs
    for (const auto& b : m_balls)
    {
        for (size_t i = 0; i < b.TrailCount; ++i)
        {
            const float t = 1.0f - static_cast<float>(i) / static_cast<float>(b.Trail.size());
            context.Render.DrawCircle(b.Radius * (0.4f + 0.5f * t), Transform2D{b.Trail[i]},
                                      WithAlpha(b.Tint, static_cast<uint8_t>(125.0f * t * t)), BlendMode::Add);
        }
        if (b.IsPlasmaOrb && m_plasmaOrbTexId != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(m_plasmaOrbTexId);
            if (sz.X > 0.0f)
            {
                const float sc = (b.Radius * 2.3f) / sz.X;
                context.Render.DrawSprite(SpriteComponent{m_plasmaOrbTexId, Colors::White},
                                          Transform2D{b.Position, m_totalTime * 90.0f, Vector2f{sc, sc}}, BlendMode::Add);
            }
        }
        else if (b.IsLaser)
        {
            const Vector2f dir = (b.Velocity.Length() > 1.0f) ? b.Velocity.Normalized() : Vector2f{0.0f, -1.0f};
            context.Render.DrawLine(b.Position - dir * 24.0f, b.Position + dir * 14.0f, b.Tint, 6.0f);
            context.Render.DrawLine(b.Position - dir * 18.0f, b.Position + dir * 10.0f, Colors::White, 2.5f);
        }
        else
        {
            context.Render.DrawCircle(b.Radius, Transform2D{b.Position}, Colors::White);
            context.Render.DrawCircleOutline(b.Radius * 1.28f, Transform2D{b.Position}, b.Tint, 2.2f);
        }
        context.Render.DrawPointLight(b.Position, b.Radius * 4.5f, b.Tint, 0.72f, BlendMode::Add);
    }

    // Orbital Shield Balls
    if (m_orbitalCount > 0)
    {
        const float orbitR = 114.0f;
        context.Render.DrawCircleOutline(orbitR, Transform2D{m_playerPos}, Color{95, 215, 255, 45}, 1.5f);
        for (int i = 0; i < m_orbitalCount; ++i)
        {
            const float a = m_orbitalAngle + (static_cast<float>(i) / static_cast<float>(m_orbitalCount)) * (2.0f * kPi);
            const Vector2f op = m_playerPos + Vector2f{std::cos(a) * orbitR, std::sin(a) * orbitR};
            context.Render.DrawCircle(13.0f, Transform2D{op}, Color{110, 235, 255, 255});
            context.Render.DrawCircle(7.0f, Transform2D{op}, Colors::White);
            context.Render.DrawPointLight(op, 64.0f, Color{90, 225, 255, 220}, 0.8f, BlendMode::Add);
        }
    }

    // Player Paddle (blinks clearly during 3.0s invincibility!)
    const bool blinkVisible = (m_invincibleTimer <= 0.0f) || (static_cast<int>(m_invincibleTimer * 14.0f) % 2 == 0);
    if (blinkVisible)
    {
        const float aimDeg = std::atan2(m_playerAimDir.Y, m_playerAimDir.X) * (180.0f / kPi) + 90.0f;
        const Color padTint = (m_invincibleTimer > 0.0f) ? Color{255, 195, 195, 255} : Color{95, 238, 255, 255};
        const Vector2f tip = m_playerPos + m_playerAimDir * 52.0f;
        context.Render.DrawLine(m_playerPos + m_playerAimDir * 24.0f, tip, WithAlpha(padTint, 175), 2.5f);
        context.Render.DrawCircle(4.5f, Transform2D{tip}, Colors::White);

        if (m_paddleTexId != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(m_paddleTexId);
            if (sz.X > 0.0f && sz.Y > 0.0f)
            {
                context.Render.DrawSprite(SpriteComponent{m_paddleTexId, padTint},
                                          Transform2D{m_playerPos, aimDeg, Vector2f{108.0f / sz.X, 24.0f / sz.Y}},
                                          BlendMode::Alpha);
            }
        }
        else
        {
            context.Render.DrawRectangle(108.0f, 24.0f, Transform2D{m_playerPos, aimDeg}, padTint);
        }
        if (m_invincibleTimer > 0.0f)
        {
            context.Render.DrawCircleOutline(62.0f, Transform2D{m_playerPos}, Color{255, 120, 135, 185}, 2.5f);
        }
        context.Render.DrawPointLight(m_playerPos, 175.0f, padTint, 0.75f, BlendMode::Add);
    }

    // Shockwaves & Sparks
    for (const auto& sw : m_shockwaves)
    {
        const float t = std::clamp(sw.Timer / sw.Duration, 0.0f, 1.0f);
        const float r = sw.StartR + (sw.EndR - sw.StartR) * (1.0f - (1.0f - t) * (1.0f - t));
        context.Render.DrawCircleOutline(r, Transform2D{sw.Position}, WithAlpha(sw.Tint, static_cast<uint8_t>((1.0f - t) * 240.0f)), sw.Thickness);
    }
    for (const auto& s : m_sparks)
    {
        const float r = std::clamp(s.Life / std::max(0.01f, s.MaxLife), 0.0f, 1.0f);
        context.Render.DrawCircle(s.Size * r, Transform2D{s.Position}, WithAlpha(s.Tint, static_cast<uint8_t>(255.0f * r)), BlendMode::Add);
    }
}

void SurvivorBricksScene::RenderHUD(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    const float safeX = 68.0f;
    const float safeTop = 44.0f;

    // Top XP Bar cleanly inset from CRT curve
    const float xpBarW = view.X - safeX * 2.0f;
    const float xpRatio = std::clamp(static_cast<float>(m_xp) / static_cast<float>(std::max(1, m_xpToNext)), 0.0f, 1.0f);
    context.Render.DrawRectangle(xpBarW, 14.0f, Transform2D{Vector2f{view.X * 0.5f, safeTop}}, Color{12, 18, 34, 240});
    context.Render.DrawRectangleOutline(xpBarW, 14.0f, Transform2D{Vector2f{view.X * 0.5f, safeTop}}, Color{75, 195, 225, 180}, 1.5f);
    if (xpRatio > 0.002f)
    {
        const float fw = (xpBarW - 4.0f) * xpRatio;
        context.Render.DrawRectangle(fw, 10.0f, Transform2D{Vector2f{safeX + 2.0f + fw * 0.5f, safeTop}}, Color{85, 245, 195, 255});
    }

    // Top-Left High-Contrast Status Card (HP Hearts + LVL + Active Build Summary)
    const float cardW = std::max(320.0f, 68.0f + static_cast<float>(m_maxHp) * 32.0f);
    const float cardH = 88.0f;
    const Vector2f cardCenter{safeX + cardW * 0.5f, safeTop + 62.0f};
    context.Render.DrawRectangle(cardW, cardH, Transform2D{cardCenter}, Color{10, 15, 28, 232});
    context.Render.DrawRectangleOutline(cardW, cardH, Transform2D{cardCenter}, Color{85, 215, 255, 200}, 2.0f);

    context.Render.DrawText("HP", m_fontId, 32.0f, Transform2D{Vector2f{safeX + 16.0f, safeTop + 26.0f}}, Color{255, 120, 145, 255});
    for (int i = 0; i < m_maxHp; ++i)
    {
        const Vector2f hpPos{safeX + 68.0f + static_cast<float>(i) * 30.0f, safeTop + 44.0f};
        const bool filled = (i < m_hp);
        context.Render.DrawCircle(10.5f, Transform2D{hpPos}, filled ? Color{255, 65, 100, 255} : Color{38, 44, 64, 210});
        context.Render.DrawCircleOutline(11.0f, Transform2D{hpPos}, filled ? Color{255, 215, 225, 245} : Color{90, 105, 138, 190}, 2.0f);
    }

    context.Render.DrawText("LVL " + std::to_string(m_playerLevel) + "   XP " + std::to_string(m_xp) + "/" + std::to_string(m_xpToNext),
                            m_fontId, 28.0f, Transform2D{Vector2f{safeX + 16.0f, safeTop + 64.0f}}, Color{95, 245, 200, 255});

    // Center: Survival Timer pill
    const Vector2f timerPos{view.X * 0.5f, safeTop + 48.0f};
    context.Render.DrawRectangle(190.0f, 56.0f, Transform2D{timerPos}, Color{10, 15, 28, 232});
    context.Render.DrawRectangleOutline(190.0f, 56.0f, Transform2D{timerPos}, Color{225, 110, 255, 195}, 2.0f);
    context.Render.DrawTextCentered(FormatSurvivalTime(m_survivalTime), m_fontId, 46.0f, Transform2D{timerPos}, Colors::White);

    // Top-Right Score & Kills Card
    const float rCardW = 350.0f;
    const Vector2f rCardPos{view.X - safeX - rCardW * 0.5f, safeTop + 48.0f};
    context.Render.DrawRectangle(rCardW, 56.0f, Transform2D{rCardPos}, Color{10, 15, 28, 232});
    context.Render.DrawRectangleOutline(rCardW, 56.0f, Transform2D{rCardPos}, Color{255, 215, 85, 195}, 2.0f);
    context.Render.DrawTextCentered("SCORE " + std::to_string(m_score) + "  |  KILLS " + std::to_string(m_kills),
                                    m_fontId, 30.0f, Transform2D{rCardPos}, Color{255, 232, 130, 255});

    // Active Mini-Boss Warning / Health Bar
    if (m_bossAlertTimer > 0.0f)
    {
        const float pulse = 0.55f + 0.45f * std::sin(m_totalTime * 14.0f);
        context.Render.DrawTextCentered("MINI-BOSS: " + m_bossAlertName, m_fontId, 46.0f,
                                        Transform2D{Vector2f{view.X * 0.5f, safeTop + 114.0f}},
                                        Color{255, 85, 215, static_cast<uint8_t>(180 + 75 * pulse)});
    }
    else
    {
        for (const auto& e : m_enemies)
        {
            if (e.Alive && e.IsMiniBoss)
            {
                const float bw = 460.0f;
                const Vector2f bPos{view.X * 0.5f, safeTop + 108.0f};
                const float ratio = std::clamp(static_cast<float>(e.HP) / static_cast<float>(std::max(1, e.MaxHP)), 0.0f, 1.0f);
                context.Render.DrawTextCentered(e.BossName, m_fontId, 26.0f, Transform2D{bPos + Vector2f{0.0f, -20.0f}}, Color{255, 145, 235, 255});
                context.Render.DrawRectangle(bw, 14.0f, Transform2D{bPos}, Color{16, 12, 28, 235});
                context.Render.DrawRectangle(bw * ratio, 10.0f,
                                             Transform2D{Vector2f{bPos.X - bw * 0.5f + bw * ratio * 0.5f, bPos.Y}},
                                             Color{255, 75, 195, 255});
                context.Render.DrawRectangleOutline(bw, 14.0f, Transform2D{bPos}, Color{255, 135, 225, 225}, 1.8f);
                break;
            }
        }
    }
}

void SurvivorBricksScene::RenderLevelUpOverlay(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    context.Render.DrawRectangle(view.X, view.Y, Transform2D{view * 0.5f}, Color{5, 8, 18, 205});
    context.Render.DrawTextCentered("LEVEL UP!", m_fontId, 82.0f,
                                    Transform2D{Vector2f{view.X * 0.5f, view.Y * 0.21f}}, Color{255, 225, 85, 255});
    context.Render.DrawTextCentered("CHOOSE AN UPGRADE", m_bodyFontId, 24.0f,
                                    Transform2D{Vector2f{view.X * 0.5f, view.Y * 0.29f}}, Color{210, 225, 245, 235});

    const float cardW = 390.0f;
    const float cardH = 280.0f;
    const float gap = 34.0f;
    for (int i = 0; i < 3; ++i)
    {
        const auto& opt = m_draftOptions[static_cast<size_t>(i)];
        const bool sel = (i == m_uiChoice);
        const Vector2f cp{view.X * 0.5f + static_cast<float>(i - 1) * (cardW + gap), view.Y * 0.55f};
        context.Render.DrawRectangle(cardW, cardH, Transform2D{cp}, sel ? Color{26, 36, 62, 252} : Color{16, 22, 38, 244});
        context.Render.DrawRectangleOutline(cardW, cardH, Transform2D{cp}, sel ? Colors::White : opt.Accent, sel ? 3.5f : 2.0f);

        const std::string tierStr = (opt.CurrentLevel == 0)
            ? "NEW"
            : ("LVL " + std::to_string(opt.CurrentLevel) + " -> " + std::to_string(opt.CurrentLevel + 1));
        context.Render.DrawTextCentered("[" + std::to_string(i + 1) + "]  " + tierStr, m_fontId, 32.0f,
                                        Transform2D{cp + Vector2f{0.0f, -92.0f}},
                                        (opt.CurrentLevel == 0) ? Color{95, 255, 185, 255} : Color{255, 225, 95, 255});
        context.Render.DrawTextCentered(opt.Title, m_fontId, 38.0f,
                                        Transform2D{cp + Vector2f{0.0f, -26.0f}}, Colors::White);
        context.Render.DrawTextCentered(opt.Description, m_bodyFontId, 19.0f,
                                        Transform2D{cp + Vector2f{0.0f, 44.0f}}, Color{205, 220, 242, 240});
    }
}

void SurvivorBricksScene::RenderPauseOverlay(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    context.Render.DrawRectangle(view.X, view.Y, Transform2D{view * 0.5f}, Color{5, 8, 18, 200});
    context.Render.DrawTextCentered("PAUSED", m_fontId, 86.0f,
                                    Transform2D{Vector2f{view.X * 0.5f, view.Y * 0.30f}}, Color{95, 235, 255, 255});

    const char* labels[2] = {"RESUME", "QUIT"};
    for (int i = 0; i < 2; ++i)
    {
        const bool sel = (i == m_uiChoice);
        const Vector2f bp{view.X * 0.5f, view.Y * 0.48f + static_cast<float>(i) * 92.0f};
        context.Render.DrawRectangle(340.0f, 68.0f, Transform2D{bp}, sel ? Color{34, 52, 84, 250} : Color{18, 24, 42, 240});
        context.Render.DrawRectangleOutline(340.0f, 68.0f, Transform2D{bp},
                                            sel ? Colors::White : (i == 0 ? Color{85, 230, 255, 220} : Color{255, 85, 105, 220}),
                                            sel ? 3.0f : 2.0f);
        context.Render.DrawTextCentered(labels[i], m_fontId, 42.0f, Transform2D{bp}, Colors::White);
    }
}

void SurvivorBricksScene::RenderGameOverOverlay(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    const float cx = view.X * 0.5f;
    context.Render.DrawRectangle(view.X, view.Y, Transform2D{view * 0.5f}, Color{8, 4, 14, 224});
    context.Render.DrawTextCentered("GAME OVER", m_fontId, 96.0f,
                                    Transform2D{Vector2f{cx, view.Y * 0.15f}}, Color{255, 65, 95, 255});
    context.Render.DrawTextCentered("SURVIVOR BRICKS.io", m_fontId, 38.0f,
                                    Transform2D{Vector2f{cx, view.Y * 0.24f}}, Color{95, 235, 255, 245});

    const std::string stats = "TIME " + FormatSurvivalTime(m_survivalTime) +
                              "   |   LVL " + std::to_string(m_playerLevel) +
                              "   |   KILLS " + std::to_string(m_kills) +
                              "   |   SCORE " + std::to_string(m_score);
    context.Render.DrawTextCentered(stats, m_fontId, 38.0f,
                                    Transform2D{Vector2f{cx, view.Y * 0.33f}}, Color{255, 230, 120, 255});

    // Leaderboard rank & personal best badge
    if (m_lastSubmittedRank > 0)
    {
        const float pulse = 0.5f + 0.5f * std::sin(m_totalTime * 6.0f);
        const std::string badge = m_isNewBest
            ? ("NEW PERSONAL BEST!   RANK #" + std::to_string(m_lastSubmittedRank))
            : ("LEADERBOARD RANK #" + std::to_string(m_lastSubmittedRank) + "  (" + ProfileManager::Get().GetUsername() + ")");
        const Color badgeCol = m_isNewBest
            ? Color{255, 225, 85, static_cast<uint8_t>(210 + 45 * pulse)}
            : Color{110, 245, 210, 240};
        context.Render.DrawTextCentered(badge, m_fontId, 30.0f,
                                        Transform2D{Vector2f{cx, view.Y * 0.41f}}, badgeCol);
    }

    // Compact Top-3 Mini-Leaderboard Panel
    const float boardW = 740.0f;
    const float boardH = 210.0f;
    const Vector2f boardCenter{cx, view.Y * 0.58f};
    context.Render.DrawRectangle(boardW, boardH, Transform2D{boardCenter}, Color{12, 18, 34, 238});
    context.Render.DrawRectangleOutline(boardW, boardH, Transform2D{boardCenter}, Color{85, 225, 255, 200}, 2.0f);
    context.Render.DrawTextCentered("TOP SURVIVORS", m_fontId, 26.0f,
                                    Transform2D{boardCenter + Vector2f{0.0f, -78.0f}}, Color{95, 238, 255, 255});

    const auto& entries = m_leaderboard.GetSurvivorEntries();
    const int playerRankIdx = m_leaderboard.FindPlayerRankIndex(ProfileManager::Get().GetUsername(), LeaderboardCategory::SurvivorBricks);
    for (int i = 0; i < 3 && static_cast<size_t>(i) < entries.size(); ++i)
    {
        const auto& e = entries[static_cast<size_t>(i)];
        const bool has = (e.Name != "---");
        const bool isMe = has && (i == playerRankIdx);
        const float ry = boardCenter.Y - 32.0f + static_cast<float>(i) * 48.0f;
        context.Render.DrawRectangle(boardW - 28.0f, 38.0f, Transform2D{Vector2f{cx, ry}},
                                     isMe ? Color{24, 78, 96, 230} : Color{18, 26, 46, 195});
        const Color col = isMe ? Color{105, 255, 205, 255}
                        : (i == 0 ? Colors::Gold : (i == 1 ? Color{225, 232, 248, 255} : Color{220, 148, 84, 255}));
        context.Render.DrawText("#" + std::to_string(i + 1), m_fontId, 24.0f, Transform2D{Vector2f{cx - 332.0f, ry - 14.0f}}, col);
        context.Render.DrawText(has ? e.Name : "---", m_fontId, 24.0f, Transform2D{Vector2f{cx - 260.0f, ry - 14.0f}}, has ? col : Color{110, 122, 145, 180});
        const std::string detail = has
            ? ("LVL " + std::to_string(std::max(1, e.Level)) + "   " + LeaderboardManager::FormatSurvivalTime(e.SurvivalTime) + "   " + std::to_string(e.Kills) + " KO")
            : "---";
        context.Render.DrawText(detail, m_fontId, 21.0f, Transform2D{Vector2f{cx - 10.0f, ry - 12.0f}}, has ? Color{165, 230, 255, 235} : Color{110, 122, 145, 180});
        context.Render.DrawText(has ? std::to_string(e.Score) : "0", m_fontId, 24.0f, Transform2D{Vector2f{cx + 245.0f, ry - 14.0f}}, has ? col : Color{110, 122, 145, 180});
    }

    const char* labels[2] = {"RETRY", "QUIT"};
    for (int i = 0; i < 2; ++i)
    {
        const bool sel = (i == m_uiChoice);
        const Vector2f bp{cx + (i == 0 ? -190.0f : 190.0f), view.Y * 0.81f};
        context.Render.DrawRectangle(310.0f, 68.0f, Transform2D{bp}, sel ? Color{36, 54, 86, 250} : Color{18, 24, 42, 240});
        context.Render.DrawRectangleOutline(310.0f, 68.0f, Transform2D{bp},
                                            sel ? Colors::White : (i == 0 ? Color{85, 235, 175, 220} : Color{255, 85, 105, 220}),
                                            sel ? 3.0f : 2.0f);
        context.Render.DrawTextCentered(labels[i], m_fontId, 42.0f, Transform2D{bp}, Colors::White);
    }
}
