#include "Scenes/CrashBallScene.h"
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
constexpr float kMinBallSpeed = 590.0f;
constexpr float kMaxBallSpeed = 1120.0f;
constexpr float kStunDuration = 3.0f;

using UIHelpers::WithAlpha;

float RandRange(std::mt19937& rng, float minV, float maxV)
{
    std::uniform_real_distribution<float> dist(minV, maxV);
    return dist(rng);
}

std::string FormatMatchTime(float seconds)
{
    return UIHelpers::FormatTimeMMSS(seconds);
}
} // namespace

void CrashBallScene::OnInit(GameContext& context)
{
    DefaultScene::OnInit(context);
    mp_context = &context;
    m_bgColor = Color{6, 8, 18, 255};

    // Shaders: pixel_noise.frag ONLY for the 10s fake-bug intro, then normal game fx.frag!
    m_pixelNoiseShaderId = context.Resources.LoadResource("Resources/shaders/pixel_noise.frag");
    m_crtShaderId = context.Resources.LoadResource("Resources/shaders/fx.frag");

    // Fonts & existing game sprites
    m_fontId = context.Resources.LoadResource("Resources/font/vt323.ttf");
    m_bodyFontId = context.Resources.LoadResource("Resources/font/arial.ttf");
    if (m_bodyFontId == 0) m_bodyFontId = m_fontId;

    m_paddleTexId = context.Resources.LoadResource("Resources/sprite/paddle.png");
    m_brickTexId = context.Resources.LoadResource("Resources/sprite/brick.png");
    m_orbitalBrickTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_orbital_brick.png");
    m_plasmaCellTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_plasma_cell_f0.png");
    m_centerBumperTexId = context.Resources.LoadResource("Resources/sprite/boss/space_bumper_hex.png");
    m_mobileBumperTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_bumper_node.png");
    m_droneFrames[0] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f0.png");
    m_droneFrames[1] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f1.png");
    m_droneFrames[2] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f2.png");
    m_droneFrames[3] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f3.png");

    // Verified SFX
    m_sfxStatic = context.Resources.LoadResource("Resources/audio/sfx/tv_static.wav");
    m_sfxSwitch = context.Resources.LoadResource("Resources/audio/sfx/tv_switch.wav");
    m_sfxKlaxon = context.Resources.LoadResource("Resources/audio/sfx/alarm_klaxon.wav");
    m_sfxBrickHit = context.Resources.LoadResource("Resources/audio/sfx/ball_hit.wav");
    m_sfxBrickBreak = context.Resources.LoadResource("Resources/audio/sfx/brick_destroy.wav");
    m_sfxBumperHit = context.Resources.LoadResource("Resources/audio/sfx/boss/space_bumper_hit.wav");
    m_sfxFireExplode = context.Resources.LoadResource("Resources/audio/sfx/fireball_explode.wav");
    m_sfxPlasmaExplode = context.Resources.LoadResource("Resources/audio/sfx/plasma_explode.wav");
    m_sfxPaddleHit = context.Resources.LoadResource("Resources/audio/sfx/paddle_hit.wav");
    m_sfxPowerUp = context.Resources.LoadResource("Resources/audio/sfx/powerup.wav");
    m_sfxLifeUp = context.Resources.LoadResource("Resources/audio/sfx/powerup_life.wav");
    m_sfxLightning = context.Resources.LoadResource("Resources/audio/sfx/lightning.wav");
    m_sfxClick = context.Resources.LoadResource("Resources/audio/sfx/ui_click.wav");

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

    ResetMatch(context.Render.GetLogicalViewSize());
}

void CrashBallScene::OnDestroy(GameContext& context)
{
    m_playlist.Clear();
    context.Audio.StopSfx();
    DefaultScene::OnDestroy(context);
}

void CrashBallScene::InitPlaylist(GameContext& context)
{
    m_playlist.Clear();
    std::vector<std::string> tracks = {
        "Resources/audio/music/z1_neon_streets.wav",
        "Resources/audio/music/z1_ascent_orbital.wav",
        "Resources/audio/music/z1_deep_space_approach.wav",
        "Resources/audio/music/Game-1.ogg",
        "Resources/audio/music/Game-2.ogg",
        "Resources/audio/music/Game-3.ogg",
        "Resources/audio/music/Game-4.ogg"
    };
    std::shuffle(tracks.begin(), tracks.end(), m_rng);
    for (const auto& t : tracks) m_playlist.AddTrack(context, t);
    m_playlist.PlayNext(context, 0.9f);
    m_playlistStarted = true;
}

uint32_t CrashBallScene::GetPostProcessShader() const
{
    if (m_phase == Phase::GlitchNoise && m_pixelNoiseShaderId != 0)
    {
        return m_pixelNoiseShaderId;
    }
    return m_crtShaderId; // Exact same CRT shader as a normal game!
}

PostProcessParams CrashBallScene::GetPostProcessParams() const
{
    return m_postParams;
}

void CrashBallScene::StartIntroWallGrid(const Vector2f& viewSize)
{
    m_introBricks.clear();
    constexpr int kCols = 18;
    constexpr int kRows = 22;
    const float cellW = viewSize.X / static_cast<float>(kCols);
    const float cellH = viewSize.Y / static_cast<float>(kRows);

    const Color palette[5] = {
        Color{85, 225, 255, 255},
        Color{255, 85, 215, 255},
        Color{255, 210, 70, 255},
        Color{80, 240, 165, 255},
        Color{165, 115, 255, 255}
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
            const Vector2f target{(static_cast<float>(c) + 0.5f) * cellW, (static_cast<float>(r) + 0.5f) * cellH};
            const bool fromLeft = (c < kCols / 2);
            const Vector2f startPos{fromLeft ? (-cellW * 1.5f) : (viewSize.X + cellW * 1.5f), target.Y};
            const Vector2f outDir = target - viewSize * 0.5f;
            const float len = std::max(1.0f, outDir.Length());
            const float expSpd = RandRange(m_rng, 680.0f, 1480.0f);

            IntroBrick ib{};
            ib.TargetPos = target;
            ib.CurrentPos = startPos;
            ib.ExplodeVel = (outDir / len) * expSpd + Vector2f{RandRange(m_rng, -240.0f, 240.0f), RandRange(m_rng, -240.0f, 240.0f)};
            ib.Spin = RandRange(m_rng, -420.0f, 420.0f);
            ib.Tint = palette[(r + c) % 5];
            ib.TexId = ((r + c) % 6 == 0 && m_plasmaCellTexId != 0)
                ? m_plasmaCellTexId
                : ((m_orbitalBrickTexId != 0 && (r % 2 == 0)) ? m_orbitalBrickTexId : m_brickTexId);
            ib.WaveCol = waveCol;
            m_introBricks.push_back(ib);
        }
    }
}

void CrashBallScene::ResetMatch(const Vector2f& viewSize)
{
    m_arenaCenter = viewSize * 0.5f;
    m_arenaHalf = std::min(viewSize.X * 0.28f, viewSize.Y * 0.42f);
    m_centerBumperRadius = m_arenaHalf * 0.165f;
    m_centerBumperFlash = 0.0f;

    // Clean standard game CRT shader parameters (zero residual glitch/flicker!)
    m_postParams.GlitchIntensity = 0.0f;
    m_postParams.ScanlineFlicker = 0.0f;
    m_postParams.ChromaticAberration = 0.004f;
    m_postParams.VignetteIntensity = 0.18f;
    m_postParams.VignetteColor = Color{0, 0, 0, 255};
    m_postParams.AlarmIntensity = 0.0f;

    const std::string profileName = ProfileManager::Get().GetUsername();
    const std::string p1Label = (profileName.empty() || profileName == "PLAYER")
        ? "P1 YOU"
        : ("P1 " + profileName);

    m_players[0] = ArenaPlayer{Side::Bottom, p1Label,       true,  true, false, 0.0f, 5, 5, 0.0f, 74.0f, 18.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, Color{80, 235, 255, 255}};
    m_players[1] = ArenaPlayer{Side::Top,    "P2 BOT NOVA", false, true, false, 0.0f, 5, 5, 0.0f, 72.0f, 18.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, Color{255, 85, 215, 255}};
    m_players[2] = ArenaPlayer{Side::Left,   "P3 BOT VOLT", false, true, false, 0.0f, 5, 5, 0.0f, 72.0f, 18.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, Color{255, 210, 70, 255}};
    m_players[3] = ArenaPlayer{Side::Right,  "P4 BOT REX",  false, true, false, 0.0f, 5, 5, 0.0f, 72.0f, 18.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, Color{85, 245, 160, 255}};

    // 4 fast orbiting Mobile Bumpers
    m_mobileBumpers.clear();
    const Color bCols[4] = {
        Color{85, 235, 255, 255},
        Color{235, 95, 255, 255},
        Color{255, 210, 75, 255},
        Color{95, 245, 175, 255}
    };
    for (int i = 0; i < 4; ++i)
    {
        const float a = static_cast<float>(i) * (kPi * 0.5f) + 0.4f;
        const float orbitR = m_arenaHalf * 0.45f;
        m_mobileBumpers.push_back(MobileBumper{
            m_arenaCenter + Vector2f{std::cos(a) * orbitR, std::sin(a) * orbitR},
            orbitR, a, (i % 2 == 0) ? 1.25f : -1.25f, 26.0f, 0.0f, bCols[i]
        });
    }

    // Roaming Chaos Disrupter Drone
    m_disrupter = DisrupterEntity{m_arenaCenter + Vector2f{140.0f, -140.0f}, 0.0f, 26.0f, 0.0f, 0.0f, 5.0f};

    PopulateArenaBricks();

    m_balls.clear();
    m_stunPowerUps.clear();
    m_popups.clear();
    m_lightningVfx.clear();
    m_sparks.clear();
    m_shockwaves.clear();
    m_matchTime = 0.0f;
    m_extraBallTimer = 8.0f;
    m_healBallTimer = 14.0f;
    m_stunSpawnTimer = 10.0f;
    m_brickRespawnTimer = 0.0f;
    m_bannerTimer = 2.0f;
    m_bannerText = "LAST PADDLE STANDING!";
    m_bannerColor = Color{95, 238, 255, 255};
    m_humanWon = false;
    m_matchScore = 0;
    m_aiEliminatedCount = 0;
    m_lastSubmittedRank = -1;
    m_isNewBest = false;
    m_uiChoice = 0;

    SpawnBallFromCenter(630.0f, false);
}

void CrashBallScene::PopulateArenaBricks()
{
    m_bricks.clear();

    auto addBrick = [&](const Vector2f& pos, BrickKind kind) {
        ArenaBrick br{};
        br.Kind = kind;
        br.Position = pos;
        br.HalfW = 24.0f;
        br.HalfH = 11.0f;
        switch (kind)
        {
        case BrickKind::Light:   br.MaxHP = 1; br.Tint = Color{75, 215, 255, 255}; break;
        case BrickKind::Medium:  br.MaxHP = 2; br.Tint = Color{70, 235, 130, 255}; break;
        case BrickKind::Hard:    br.MaxHP = 3; br.Tint = Color{255, 135, 50, 255}; break;
        case BrickKind::Special: br.MaxHP = 1; br.Tint = Color{255, 70, 225, 255}; break;
        case BrickKind::Bomb:    br.MaxHP = 1; br.Tint = Colors::White; break;
        case BrickKind::Metal:   br.MaxHP = 4; br.Tint = Color{185, 200, 220, 255}; break;
        }
        br.HP = br.MaxHP;
        m_bricks.push_back(br);
    };

    // 1. Dense 4-quadrant brick fortresses using real game brick types!
    const Vector2f signs[4] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}};
    const float qBase = m_arenaHalf * 0.56f;
    for (int q = 0; q < 4; ++q)
    {
        for (int r = 0; r < 4; ++r)
        {
            for (int c = 0; c < 3; ++c)
            {
                if (r == 3 && c == 2) continue;
                const float lx = qBase + (static_cast<float>(c) - 1.0f) * 56.0f;
                const float ly = qBase + (static_cast<float>(r) - 1.5f) * 28.0f;
                const Vector2f pos = m_arenaCenter + Vector2f{signs[q].X * lx, signs[q].Y * ly};

                BrickKind k = BrickKind::Light;
                if (r == 1 && c == 1)      k = BrickKind::Bomb;
                else if (r == 2 && c == 0) k = BrickKind::Special;
                else if (r == 0 && c == 1) k = BrickKind::Metal;
                else if (r == 0)           k = BrickKind::Hard;
                else if ((r + c) % 2 == 0) k = BrickKind::Medium;
                addBrick(pos, k);
            }
        }
    }

    // 2. Inner protective ring of 8 bricks around the giant center bumper!
    for (int i = 0; i < 8; ++i)
    {
        const float a = static_cast<float>(i) * (kPi * 0.25f) + 0.39f;
        const float r = m_centerBumperRadius + 54.0f;
        const Vector2f pos = m_arenaCenter + Vector2f{std::cos(a) * r, std::sin(a) * r};
        addBrick(pos, (i % 2 == 0) ? BrickKind::Special : BrickKind::Medium);
    }
}

void CrashBallScene::SpawnBallFromCenter(float speed, bool isHealBall)
{
    std::vector<float> candidateAngles;
    if (m_players[0].Alive) candidateAngles.push_back(kPi * 0.5f + RandRange(m_rng, -0.5f, 0.5f));
    if (m_players[1].Alive) candidateAngles.push_back(-kPi * 0.5f + RandRange(m_rng, -0.5f, 0.5f));
    if (m_players[2].Alive) candidateAngles.push_back(kPi + RandRange(m_rng, -0.5f, 0.5f));
    if (m_players[3].Alive) candidateAngles.push_back(RandRange(m_rng, -0.5f, 0.5f));
    const float a = candidateAngles.empty()
        ? RandRange(m_rng, 0.0f, 2.0f * kPi)
        : candidateAngles[m_rng() % candidateAngles.size()];

    const Vector2f dir{std::cos(a), std::sin(a)};
    ArenaBall ball{};
    ball.Position = m_arenaCenter + dir * (m_centerBumperRadius + 24.0f);
    ball.Velocity = dir * speed;
    ball.Radius = isHealBall ? 14.0f : 12.0f;
    ball.IsHealBall = isHealBall;
    ball.Tint = isHealBall ? Color{75, 255, 145, 255} : Color{255, 240, 120, 255};
    m_balls.push_back(ball);
    SpawnShockwave(m_arenaCenter, m_centerBumperRadius, m_centerBumperRadius + 72.0f, 0.28f,
                   isHealBall ? Color{75, 255, 145, 245} : Color{255, 225, 110, 240}, 4.5f);
}

void CrashBallScene::TriggerPlayerBoostKick(int playerIndex, GameContext& context)
{
    auto& p = m_players[static_cast<size_t>(playerIndex)];
    if (!p.Alive || p.StunTimer > 0.0f || p.KickCooldown > 0.0f) return;

    p.KickCooldown = 0.42f;
    p.KickFlash = 0.22f;
    const Vector2f pCenter = GetPaddleCenter(p);
    SpawnShockwave(pCenter, 18.0f, 128.0f, 0.24f, p.Accent, 4.0f);
    if (m_sfxPaddleHit != 0) context.Audio.PlaySfx(m_sfxPaddleHit, 68.0f, 1.42f);

    bool boostedAny = false;
    for (auto& b : m_balls)
    {
        if (!b.Alive) continue;
        const Vector2f diff = b.Position - pCenter;
        if (diff.Length() <= 145.0f)
        {
            Vector2f inward{0.0f, -1.0f};
            if (p.PlayerSide == Side::Top) inward = Vector2f{0.0f, 1.0f};
            else if (p.PlayerSide == Side::Left) inward = Vector2f{1.0f, 0.0f};
            else if (p.PlayerSide == Side::Right) inward = Vector2f{-1.0f, 0.0f};

            Vector2f dir = (diff.Length() > 1.0f) ? (diff.Normalized() * 0.65f + inward * 0.85f).Normalized() : inward;
            const float newSpd = std::clamp(b.Velocity.Length() * 1.28f + 160.0f, kMinBallSpeed + 160.0f, kMaxBallSpeed);
            b.Velocity = dir * newSpd;
            b.LastTouchPlayer = playerIndex;
            if (!b.IsHealBall) b.Tint = p.Accent;
            SpawnSparks(b.Position, p.Accent, 10, 120.0f, 340.0f);
            boostedAny = true;
        }
    }
    if (boostedAny)
    {
        SpawnPopup(pCenter, "BOOST!", p.Accent);
        m_screenShakeTimer = 0.12f;
        m_screenShakeMag = 5.5f;
    }
}

void CrashBallScene::TriggerStunOnOpponent(int casterIndex, const Vector2f& origin, GameContext& context)
{
    std::vector<int> targets;
    for (int i = 0; i < 4; ++i)
    {
        if (i != casterIndex && m_players[static_cast<size_t>(i)].Alive)
        {
            targets.push_back(i);
        }
    }
    if (targets.empty()) return;

    const int victimIdx = targets[m_rng() % targets.size()];
    auto& victim = m_players[static_cast<size_t>(victimIdx)];
    victim.StunTimer = kStunDuration; // 3.0 seconds stun!
    victim.HitFlash = 0.45f;

    const Vector2f vPos = GetPaddleCenter(victim);
    m_lightningVfx.push_back(LightningVfx{origin, vPos, 0.0f, 0.42f});
    SpawnShockwave(vPos, 18.0f, 145.0f, 0.36f, Color{255, 240, 95, 255}, 5.0f);
    SpawnSparks(vPos, Color{255, 240, 95, 255}, 24, 120.0f, 380.0f);
    SpawnPopup(vPos, "STUNNED 3s!", Color{255, 240, 95, 255});
    m_bannerText = victim.Name + " STUNNED!";
    m_bannerColor = Color{255, 240, 95, 255};
    m_bannerTimer = 2.0f;
    m_screenShakeTimer = 0.22f;
    m_screenShakeMag = 9.0f;
    if (m_sfxLightning != 0) context.Audio.PlaySfx(m_sfxLightning, 82.0f, 1.08f);
}

void CrashBallScene::OnUpdate(float dt, GameContext& context)
{
    DefaultScene::OnUpdate(dt, context);
    const float clampedDt = std::min(dt, 0.05f);
    m_totalTime += clampedDt;

    if (m_playlistStarted && (m_phase == Phase::TitleReveal || m_phase == Phase::Playing || m_phase == Phase::Paused))
    {
        m_playlist.Update(context);
    }

    m_postParams.Time = m_totalTime;
    m_postParams.FlashIntensity = std::max(0.0f, m_postParams.FlashIntensity - clampedDt * 3.0f);
    m_postParams.AlarmIntensity = std::max(0.0f, m_postParams.AlarmIntensity - clampedDt * 2.5f);
    if (m_screenShakeTimer > 0.0f) m_screenShakeTimer = std::max(0.0f, m_screenShakeTimer - clampedDt);
    if (m_bannerTimer > 0.0f) m_bannerTimer = std::max(0.0f, m_bannerTimer - clampedDt);

    switch (m_phase)
    {
    case Phase::GlitchNoise: UpdateGlitchPhase(clampedDt, context); break;
    case Phase::WallFill:    UpdateWallFillPhase(clampedDt, context); break;
    case Phase::WallExplode: UpdateWallExplodePhase(clampedDt, context); break;
    case Phase::TitleReveal: UpdateTitleRevealPhase(clampedDt, context); break;
    case Phase::Playing:     UpdateMatch(clampedDt, context); break;
    case Phase::Paused:      UpdatePauseInput(context); break;
    case Phase::MatchOver:   UpdateMatchOverInput(context); break;
    }
}

void CrashBallScene::UpdateGlitchPhase(float dt, GameContext& context)
{
    m_phaseTimer += dt;
    const float p = std::clamp(m_phaseTimer / kGlitchDuration, 0.0f, 1.0f);

    m_postParams.GlitchIntensity = 0.45f + 0.95f * p;
    m_postParams.ChromaticAberration = 0.015f + 0.035f * p;
    m_postParams.ScanlineFlicker = 0.85f;
    m_postParams.VignetteIntensity = 0.22f;
    if (p > 0.72f)
    {
        m_postParams.AlarmIntensity = 0.35f + 0.45f * (0.5f + 0.5f * std::sin(m_totalTime * 22.0f));
        m_postParams.AlarmColor = Color{255, 195, 55, 255};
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
        // Restore clean normal-game CRT shader params immediately!
        m_postParams.GlitchIntensity = 0.0f;
        m_postParams.ChromaticAberration = 0.004f;
        m_postParams.ScanlineFlicker = 0.0f;
        m_postParams.VignetteIntensity = 0.18f;
        m_postParams.AlarmIntensity = 0.0f;
        StartIntroWallGrid(context.Render.GetLogicalViewSize());
    }
}

void CrashBallScene::UpdateWallFillPhase(float dt, GameContext& context)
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
        m_postParams.FlashIntensity = 0.95f;
        m_postParams.FlashColor = Color{255, 225, 180, 255};
        m_screenShakeTimer = 0.65f;
        m_screenShakeMag = 18.0f;

        if (m_sfxFireExplode != 0) context.Audio.PlaySfx(m_sfxFireExplode, 95.0f, 0.85f);
        if (m_sfxPlasmaExplode != 0) context.Audio.PlaySfx(m_sfxPlasmaExplode, 90.0f, 1.0f);

        const Vector2f center = context.Render.GetLogicalViewSize() * 0.5f;
        SpawnShockwave(center, 24.0f, 920.0f, 0.75f, Color{255, 210, 75, 255}, 9.0f);
        SpawnShockwave(center, 16.0f, 760.0f, 0.62f, Color{95, 235, 255, 255}, 7.0f);
        SpawnSparks(center, Color{255, 215, 95, 255}, 75, 240.0f, 920.0f);
        SpawnSparks(center, Color{255, 95, 215, 255}, 60, 220.0f, 860.0f);
    }
}

void CrashBallScene::UpdateWallExplodePhase(float dt, GameContext& context)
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
        m_postParams.FlashColor = Color{255, 225, 110, 255};
        if (m_sfxPowerUp != 0) context.Audio.PlaySfx(m_sfxPowerUp, 85.0f, 0.95f);
        InitPlaylist(context);
    }
}

void CrashBallScene::UpdateTitleRevealPhase(float dt, GameContext& context)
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
        ResetMatch(context.Render.GetLogicalViewSize());
    }
}

Vector2f CrashBallScene::GetPaddleCenter(const ArenaPlayer& p) const noexcept
{
    const float inset = m_arenaHalf - 24.0f;
    switch (p.PlayerSide)
    {
    case Side::Bottom: return m_arenaCenter + Vector2f{p.Offset,  inset};
    case Side::Top:    return m_arenaCenter + Vector2f{p.Offset, -inset};
    case Side::Left:   return m_arenaCenter + Vector2f{-inset, p.Offset};
    case Side::Right:  return m_arenaCenter + Vector2f{ inset, p.Offset};
    }
    return m_arenaCenter;
}

Vector2f CrashBallScene::GetPaddleHalfSize(const ArenaPlayer& p) const noexcept
{
    if (p.PlayerSide == Side::Bottom || p.PlayerSide == Side::Top)
    {
        return Vector2f{p.HalfLength, p.Thickness * 0.5f};
    }
    return Vector2f{p.Thickness * 0.5f, p.HalfLength};
}

void CrashBallScene::UpdatePlayerControl(float dt, GameContext& context)
{
    auto& p1 = m_players[0];
    if (!p1.Alive || p1.StunTimer > 0.0f) return;

    const float limit = m_arenaHalf - p1.HalfLength - 22.0f;
    float moveDir = 0.0f;
    if (context.Input.IsKeyDown(KeyCode::Q) || context.Input.IsKeyDown(KeyCode::A) || context.Input.IsKeyDown(KeyCode::Left))  moveDir -= 1.0f;
    if (context.Input.IsKeyDown(KeyCode::D) || context.Input.IsKeyDown(KeyCode::Right)) moveDir += 1.0f;

    const float gpX = context.Input.GetGamepadMoveX();
    if (std::abs(gpX) > 0.05f)
    {
        moveDir = gpX;
    }

    if (std::abs(moveDir) > 0.01f)
    {
        p1.Offset = std::clamp(p1.Offset + moveDir * 760.0f * dt, -limit, limit);
    }
    else if (!context.Input.IsJoystickConnected(0))
    {
        auto [mx, my] = context.Input.GetMousePosition();
        if (mx > m_arenaCenter.X - m_arenaHalf - 160.0f && mx < m_arenaCenter.X + m_arenaHalf + 160.0f)
        {
            const float desired = std::clamp(mx - m_arenaCenter.X, -limit, limit);
            p1.Offset += (desired - p1.Offset) * std::min(1.0f, dt * 26.0f);
        }
    }

    if (context.Input.IsKeyPress(KeyCode::Space) || context.Input.IsMouseButtonPress(MouseButton::Left) ||
        context.Input.IsJoystickButtonPress(0, 0) || context.Input.IsJoystickButtonPress(0, 5) ||
        context.Input.IsGamepadRightTriggerTriggered())
    {
        TriggerPlayerBoostKick(0, context);
    }
}

void CrashBallScene::UpdateAiPlayer(int aiIndex, float dt, GameContext& context)
{
    auto& ai = m_players[static_cast<size_t>(aiIndex)];
    if (!ai.Alive || ai.StunTimer > 0.0f) return;

    const float limit = m_arenaHalf - ai.HalfLength - 22.0f;
    ai.AiReactionTimer -= dt;
    if (ai.AiReactionTimer <= 0.0f)
    {
        ai.AiReactionTimer = RandRange(m_rng, 0.35f, 0.85f);
        ai.AiErrorOffset = RandRange(m_rng, -42.0f, 42.0f);
    }

    float bestScore = -1e9f;
    float targetCoord = 0.0f;
    const Vector2f aiCenter = GetPaddleCenter(ai);
    bool ballCloseForBoost = false;

    for (const auto& b : m_balls)
    {
        const Vector2f rel = b.Position - m_arenaCenter;
        float threat = 0.0f;
        float coord = 0.0f;
        const float healBonus = (b.IsHealBall && ai.HP < ai.MaxHP) ? 280.0f : 0.0f;
        if (ai.PlayerSide == Side::Top)
        {
            coord = rel.X;
            threat = (b.Velocity.Y < 0.0f ? 680.0f : 0.0f) - rel.Y + healBonus;
        }
        else if (ai.PlayerSide == Side::Left)
        {
            coord = rel.Y;
            threat = (b.Velocity.X < 0.0f ? 680.0f : 0.0f) - rel.X + healBonus;
        }
        else if (ai.PlayerSide == Side::Right)
        {
            coord = rel.Y;
            threat = (b.Velocity.X > 0.0f ? 680.0f : 0.0f) + rel.X + healBonus;
        }
        if (threat > bestScore)
        {
            bestScore = threat;
            targetCoord = coord;
        }
        if (!b.IsHealBall && (b.Position - aiCenter).Length() <= 105.0f)
        {
            ballCloseForBoost = true;
        }
    }

    const float desired = std::clamp(targetCoord + ai.AiErrorOffset, -limit, limit);
    const float aiSpeed = 540.0f;
    const float delta = desired - ai.Offset;
    if (std::abs(delta) > 4.0f)
    {
        const float step = std::min(std::abs(delta), aiSpeed * dt);
        ai.Offset += (delta > 0.0f ? step : -step);
    }
    ai.Offset = std::clamp(ai.Offset, -limit, limit);

    // AIs can also Boost Kick nearby balls!
    if (ballCloseForBoost && ai.KickCooldown <= 0.0f && RandRange(m_rng, 0.0f, 1.0f) < 0.35f)
    {
        TriggerPlayerBoostKick(aiIndex, context);
    }
}

void CrashBallScene::HandleGoalConceded(int playerIndex, GameContext& context)
{
    auto& p = m_players[static_cast<size_t>(playerIndex)];
    if (!p.Alive) return;

    p.HP = std::max(0, p.HP - 1);
    p.HitFlash = 0.45f;
    m_screenShakeTimer = 0.30f;
    m_screenShakeMag = 13.0f;
    m_postParams.FlashIntensity = 0.42f;
    m_postParams.FlashColor = p.Accent;

    const Vector2f pCenter = GetPaddleCenter(p);
    SpawnShockwave(pCenter, 22.0f, 195.0f, 0.40f, p.Accent, 5.5f);
    SpawnSparks(pCenter, p.Accent, 28, 130.0f, 460.0f);
    SpawnPopup(pCenter, "-1 HP", Color{255, 75, 95, 255});
    if (m_sfxFireExplode != 0) context.Audio.PlaySfx(m_sfxFireExplode, 78.0f, 0.92f);

    if (p.HP <= 0)
    {
        p.Alive = false;
        p.WallClosed = true;
        p.WallCloseAnim = 0.0f;
        SpawnShockwave(pCenter, 30.0f, 300.0f, 0.55f, Color{255, 85, 105, 255}, 7.0f);
        if (m_sfxPlasmaExplode != 0) context.Audio.PlaySfx(m_sfxPlasmaExplode, 90.0f, 0.85f);

        if (p.IsHuman)
        {
            FinishMatch(false, context);
            return;
        }
        else
        {
            m_bannerText = p.Name + " ELIMINATED! WALL SEALED!";
            m_bannerColor = p.Accent;
            m_bannerTimer = 2.6f;

            int aliveCount = 0;
            for (const auto& pl : m_players) if (pl.Alive) ++aliveCount;
            if (aliveCount <= 1 && m_players[0].Alive)
            {
                FinishMatch(true, context);
                return;
            }
        }
    }
}

void CrashBallScene::FinishMatch(bool humanWon, GameContext& context)
{
    m_humanWon = humanWon;
    m_phase = Phase::MatchOver;
    m_uiChoice = 0;

    int eliminatedAis = 0;
    for (int i = 1; i < 4; ++i)
    {
        if (!m_players[static_cast<size_t>(i)].Alive) ++eliminatedAis;
    }
    m_aiEliminatedCount = eliminatedAis;
    const int remHp = m_players[0].Alive ? std::max(0, m_players[0].HP) : 0;
    m_matchScore = LeaderboardManager::CalculateCrashBallScore(humanWon, m_aiEliminatedCount, m_matchTime, remHp);

    m_leaderboard.Load();
    const std::string playerName = ProfileManager::Get().GetUsername();
    uint32_t prevBest = 0;
    const int prevIdx = m_leaderboard.FindPlayerRankIndex(playerName, LeaderboardCategory::CrashBall);
    if (prevIdx >= 0)
    {
        const auto& entries = m_leaderboard.GetCrashBallEntries();
        if (static_cast<size_t>(prevIdx) < entries.size())
        {
            prevBest = entries[static_cast<size_t>(prevIdx)].Score;
        }
    }

    m_lastSubmittedRank = m_leaderboard.AddCrashBallEntry(playerName, m_matchScore, humanWon, m_aiEliminatedCount, m_matchTime, remHp);
    m_isNewBest = (m_matchScore > 0u) && (prevIdx < 0 || m_matchScore > prevBest);

    if (humanWon && m_sfxPowerUp != 0)
    {
        context.Audio.PlaySfx(m_sfxPowerUp, 95.0f, 1.0f);
    }
}

void CrashBallScene::UpdateMatch(float dt, GameContext& context)
{
    if (context.Input.IsKeyPress(KeyCode::Escape) || context.Input.IsKeyPress(KeyCode::P) ||
        context.Input.IsJoystickButtonPress(0, 7))
    {
        m_phase = Phase::Paused;
        m_uiChoice = 0;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 65.0f, 0.9f);
        return;
    }

    m_matchTime += dt;
    if (m_centerBumperFlash > 0.0f) m_centerBumperFlash = std::max(0.0f, m_centerBumperFlash - dt);

    // 1. Update Players, Stun Timers, Kick Cooldowns & Sealed Walls
    for (auto& p : m_players)
    {
        if (p.HitFlash > 0.0f) p.HitFlash = std::max(0.0f, p.HitFlash - dt);
        if (p.KickCooldown > 0.0f) p.KickCooldown = std::max(0.0f, p.KickCooldown - dt);
        if (p.KickFlash > 0.0f) p.KickFlash = std::max(0.0f, p.KickFlash - dt);
        if (p.StunTimer > 0.0f) p.StunTimer = std::max(0.0f, p.StunTimer - dt);
        if (p.WallClosed && p.WallCloseAnim < 1.0f) p.WallCloseAnim = std::min(1.0f, p.WallCloseAnim + dt * 4.2f);
    }
    UpdatePlayerControl(dt, context);
    for (int i = 1; i < 4; ++i) UpdateAiPlayer(i, dt, context);

    // 2. Update Orbiting Mobile Bumpers
    for (auto& mb : m_mobileBumpers)
    {
        if (mb.FlashTimer > 0.0f) mb.FlashTimer = std::max(0.0f, mb.FlashTimer - dt);
        mb.OrbitAngle += mb.OrbitSpeed * dt;
        mb.Position = m_arenaCenter + Vector2f{std::cos(mb.OrbitAngle) * mb.OrbitRadius, std::sin(mb.OrbitAngle) * mb.OrbitRadius};
    }

    // 3. Update Roaming Chaos Disrupter Drone (figure-8 patrol + interference pulse!)
    {
        m_disrupter.Phase += dt * 1.15f;
        if (m_disrupter.HitCooldown > 0.0f) m_disrupter.HitCooldown = std::max(0.0f, m_disrupter.HitCooldown - dt);
        if (m_disrupter.FlashTimer > 0.0f) m_disrupter.FlashTimer = std::max(0.0f, m_disrupter.FlashTimer - dt);
        const float rx = m_arenaHalf * 0.56f;
        const float ry = m_arenaHalf * 0.34f;
        m_disrupter.Position = m_arenaCenter + Vector2f{std::sin(m_disrupter.Phase) * rx, std::sin(m_disrupter.Phase * 2.0f) * ry};

        m_disrupter.PulseTimer -= dt;
        if (m_disrupter.PulseTimer <= 0.0f)
        {
            m_disrupter.PulseTimer = 5.5f;
            m_disrupter.FlashTimer = 0.35f;
            SpawnShockwave(m_disrupter.Position, 16.0f, 165.0f, 0.38f, Color{255, 65, 110, 230}, 4.0f);
            for (auto& b : m_balls)
            {
                if (!b.Alive) continue;
                const Vector2f d = b.Position - m_disrupter.Position;
                if (d.Length() <= 185.0f)
                {
                    const float randA = std::atan2(b.Velocity.Y, b.Velocity.X) + RandRange(m_rng, -1.1f, 1.1f);
                    const float spd = std::clamp(b.Velocity.Length() * 1.12f, kMinBallSpeed + 80.0f, kMaxBallSpeed);
                    b.Velocity = Vector2f{std::cos(randA) * spd, std::sin(randA) * spd};
                    SpawnSparks(b.Position, Color{255, 65, 110, 255}, 8, 90.0f, 260.0f);
                }
            }
        }
    }

    // 4. Periodic Multi-Balls, Heal Balls (+1 Life!), and Stun Power-Ups!
    m_extraBallTimer -= dt;
    if (m_extraBallTimer <= 0.0f)
    {
        m_extraBallTimer = 11.0f;
        if (m_balls.size() < 4)
        {
            SpawnBallFromCenter(660.0f, false);
            m_bannerText = "MULTI-BALL!";
            m_bannerColor = Color{255, 225, 85, 255};
            m_bannerTimer = 1.6f;
            if (m_sfxPowerUp != 0) context.Audio.PlaySfx(m_sfxPowerUp, 78.0f, 1.15f);
        }
    }

    m_healBallTimer -= dt;
    if (m_healBallTimer <= 0.0f)
    {
        m_healBallTimer = 17.0f;
        bool hasHeal = false;
        for (const auto& b : m_balls) if (b.IsHealBall) hasHeal = true;
        if (!hasHeal)
        {
            SpawnBallFromCenter(560.0f, true);
            m_bannerText = "HEAL BALL IN PLAY!";
            m_bannerColor = Color{75, 255, 145, 255};
            m_bannerTimer = 1.8f;
            if (m_sfxLifeUp != 0) context.Audio.PlaySfx(m_sfxLifeUp, 72.0f, 1.1f);
        }
    }

    m_stunSpawnTimer -= dt;
    if (m_stunSpawnTimer <= 0.0f && m_stunPowerUps.size() < 2)
    {
        m_stunSpawnTimer = 12.0f;
        const float a = RandRange(m_rng, 0.0f, 2.0f * kPi);
        const float r = RandRange(m_rng, m_centerBumperRadius + 65.0f, m_arenaHalf * 0.72f);
        m_stunPowerUps.push_back(StunPowerUp{
            m_arenaCenter + Vector2f{std::cos(a) * r, std::sin(a) * r},
            Vector2f{RandRange(m_rng, -45.0f, 45.0f), RandRange(m_rng, -45.0f, 45.0f)},
            19.0f, 13.0f, 0.0f, true
        });
    }

    // Update Stun Power-Ups (collectible by any ball's last toucher OR by paddle!)
    for (auto& sp : m_stunPowerUps)
    {
        if (!sp.Alive) continue;
        sp.BobPhase += dt * 5.0f;
        sp.Lifetime -= dt;
        sp.Position += sp.Velocity * dt;
        if (sp.Lifetime <= 0.0f) { sp.Alive = false; continue; }

        // Keep drifting inside arena
        if (std::abs(sp.Position.X - m_arenaCenter.X) > m_arenaHalf - 50.0f) sp.Velocity.X = -sp.Velocity.X;
        if (std::abs(sp.Position.Y - m_arenaCenter.Y) > m_arenaHalf - 50.0f) sp.Velocity.Y = -sp.Velocity.Y;

        for (const auto& b : m_balls)
        {
            if (!b.Alive) continue;
            if ((b.Position - sp.Position).Length() <= (sp.Radius + b.Radius + 6.0f))
            {
                sp.Alive = false;
                const int caster = (b.LastTouchPlayer >= 0) ? b.LastTouchPlayer : 0;
                TriggerStunOnOpponent(caster, sp.Position, context);
                break;
            }
        }
    }
    std::erase_if(m_stunPowerUps, [](const StunPowerUp& s) { return !s.Alive; });

    // Respawn bricks when arena gets sparse
    int aliveBricks = 0;
    for (auto& br : m_bricks)
    {
        if (br.HitFlash > 0.0f) br.HitFlash = std::max(0.0f, br.HitFlash - dt);
        if (br.Alive) ++aliveBricks;
    }
    if (aliveBricks <= 8)
    {
        m_brickRespawnTimer += dt;
        if (m_brickRespawnTimer >= 3.5f)
        {
            m_brickRespawnTimer = 0.0f;
            PopulateArenaBricks();
            SpawnShockwave(m_arenaCenter, 40.0f, m_arenaHalf * 0.85f, 0.45f, Color{95, 235, 255, 210}, 4.5f);
        }
    }

    // 5. Update Balls & High-Energy Collisions
    const float minX = m_arenaCenter.X - m_arenaHalf;
    const float maxX = m_arenaCenter.X + m_arenaHalf;
    const float minY = m_arenaCenter.Y - m_arenaHalf;
    const float maxY = m_arenaCenter.Y + m_arenaHalf;
    const float cornerPillar = 42.0f;

    for (auto& ball : m_balls)
    {
        if (!ball.Alive) continue;
        ball.Position += ball.Velocity * dt;

        ball.TrailAccum += dt;
        if (ball.TrailAccum >= 0.015f)
        {
            ball.TrailAccum = 0.0f;
            for (size_t i = ball.Trail.size() - 1; i > 0; --i) ball.Trail[i] = ball.Trail[i - 1];
            ball.Trail[0] = ball.Position;
            if (ball.TrailCount < ball.Trail.size()) ++ball.TrailCount;
        }

        // 5a. Giant Central Bumper
        {
            const Vector2f diff = ball.Position - m_arenaCenter;
            const float minDist = m_centerBumperRadius + ball.Radius;
            if (diff.X * diff.X + diff.Y * diff.Y <= minDist * minDist)
            {
                const float dist = std::max(0.001f, diff.Length());
                const Vector2f n = diff / dist;
                const float spd = std::clamp(ball.Velocity.Length() * 1.20f, kMinBallSpeed + 90.0f, kMaxBallSpeed);
                ball.Position = m_arenaCenter + n * (minDist + 2.0f);
                ball.Velocity = n * spd;
                m_centerBumperFlash = 0.28f;
                m_screenShakeTimer = 0.09f;
                m_screenShakeMag = 4.5f;
                SpawnShockwave(m_arenaCenter, m_centerBumperRadius, m_centerBumperRadius + 72.0f, 0.26f, Color{235, 95, 255, 240}, 4.5f);
                SpawnSparks(m_arenaCenter + n * m_centerBumperRadius, Color{235, 115, 255, 255}, 12, 120.0f, 340.0f);
                if (m_sfxBumperHit != 0) context.Audio.PlaySfx(m_sfxBumperHit, 74.0f, 0.92f);
            }
        }

        // 5b. Orbiting Mobile Bumpers
        for (auto& mb : m_mobileBumpers)
        {
            const Vector2f diff = ball.Position - mb.Position;
            const float minDist = mb.Radius + ball.Radius;
            if (diff.X * diff.X + diff.Y * diff.Y <= minDist * minDist)
            {
                const float dist = std::max(0.001f, diff.Length());
                const Vector2f n = diff / dist;
                const float spd = std::clamp(ball.Velocity.Length() * 1.15f, kMinBallSpeed + 60.0f, kMaxBallSpeed);
                ball.Position = mb.Position + n * (minDist + 2.0f);
                ball.Velocity = n * spd;
                mb.FlashTimer = 0.25f;
                SpawnSparks(mb.Position + n * mb.Radius, mb.Accent, 9, 100.0f, 290.0f);
                if (m_sfxBumperHit != 0) context.Audio.PlaySfx(m_sfxBumperHit, 62.0f, 1.28f);
            }
        }

        // 5c. Chaos Disrupter Drone collision (wild chaotic deflection!)
        if (m_disrupter.HitCooldown <= 0.0f)
        {
            const Vector2f diff = ball.Position - m_disrupter.Position;
            const float minDist = m_disrupter.Radius + ball.Radius;
            if (diff.X * diff.X + diff.Y * diff.Y <= minDist * minDist)
            {
                m_disrupter.HitCooldown = 0.14f;
                m_disrupter.FlashTimer = 0.30f;
                const float wildA = RandRange(m_rng, 0.0f, 2.0f * kPi);
                const float spd = std::clamp(ball.Velocity.Length() * 1.18f, kMinBallSpeed + 120.0f, kMaxBallSpeed);
                ball.Position = m_disrupter.Position + Vector2f{std::cos(wildA), std::sin(wildA)} * (minDist + 3.0f);
                ball.Velocity = Vector2f{std::cos(wildA) * spd, std::sin(wildA) * spd};
                SpawnShockwave(m_disrupter.Position, 16.0f, 110.0f, 0.28f, Color{255, 55, 95, 245}, 4.0f);
                SpawnPopup(m_disrupter.Position, "CHAOS!", Color{255, 75, 110, 255});
                if (m_sfxSwitch != 0) context.Audio.PlaySfx(m_sfxSwitch, 75.0f, 1.35f);
            }
        }

        // 5d. Arena Bricks (real game brick types: Light, Medium, Hard, Special, Bomb, Metal)
        for (auto& br : m_bricks)
        {
            if (!br.Alive) continue;
            const float cx = std::clamp(ball.Position.X, br.Position.X - br.HalfW, br.Position.X + br.HalfW);
            const float cy = std::clamp(ball.Position.Y, br.Position.Y - br.HalfH, br.Position.Y + br.HalfH);
            const float dx = ball.Position.X - cx;
            const float dy = ball.Position.Y - cy;
            if (dx * dx + dy * dy <= ball.Radius * ball.Radius)
            {
                const float boost = (br.Kind == BrickKind::Metal) ? 1.16f : 1.02f;
                if (std::abs(dx) > std::abs(dy)) ball.Velocity.X = (dx >= 0.0f ? 1.0f : -1.0f) * std::abs(ball.Velocity.X);
                else ball.Velocity.Y = (dy >= 0.0f ? 1.0f : -1.0f) * std::abs(ball.Velocity.Y);
                ball.Velocity = ball.Velocity.Normalized() * std::clamp(ball.Velocity.Length() * boost, kMinBallSpeed, kMaxBallSpeed);

                br.HP -= 1;
                br.HitFlash = 0.16f;
                if (br.HP <= 0)
                {
                    br.Alive = false;
                    SpawnSparks(br.Position, (br.Kind == BrickKind::Bomb) ? Color{255, 120, 245, 255} : br.Tint, 10, 100.0f, 310.0f);
                    if (m_sfxBrickBreak != 0) context.Audio.PlaySfx(m_sfxBrickBreak, 54.0f, RandRange(m_rng, 0.95f, 1.25f));

                    if (br.Kind == BrickKind::Bomb)
                    {
                        SpawnShockwave(br.Position, 16.0f, 130.0f, 0.32f, Color{255, 110, 235, 240}, 4.8f);
                        if (m_sfxFireExplode != 0) context.Audio.PlaySfx(m_sfxFireExplode, 68.0f, 1.15f);
                        for (auto& other : m_bricks)
                        {
                            if (other.Alive && (other.Position - br.Position).Length() <= 115.0f)
                            {
                                other.Alive = false;
                                SpawnSparks(other.Position, other.Tint, 6, 80.0f, 220.0f);
                            }
                        }
                        if (m_balls.size() < 4) SpawnBallFromCenter(660.0f, false);
                    }
                    else if (br.Kind == BrickKind::Special)
                    {
                        // Drops a Stun Power-Up right where the special brick broke!
                        m_stunPowerUps.push_back(StunPowerUp{
                            br.Position, Vector2f{RandRange(m_rng, -55.0f, 55.0f), RandRange(m_rng, -55.0f, 55.0f)},
                            19.0f, 12.0f, 0.0f, true
                        });
                    }
                }
                else if (m_sfxBrickHit != 0)
                {
                    context.Audio.PlaySfx(m_sfxBrickHit, 48.0f, (br.Kind == BrickKind::Metal) ? 1.45f : 1.1f);
                }
                break;
            }
        }

        // 5e. 4-Player Paddle Collisions (including Heal Ball +1 Life!)
        for (int pi = 0; pi < 4; ++pi)
        {
            auto& p = m_players[static_cast<size_t>(pi)];
            if (!p.Alive) continue;
            const Vector2f pc = GetPaddleCenter(p);
            const Vector2f ph = GetPaddleHalfSize(p);
            const float cx = std::clamp(ball.Position.X, pc.X - ph.X, pc.X + ph.X);
            const float cy = std::clamp(ball.Position.Y, pc.Y - ph.Y, pc.Y + ph.Y);
            const float dx = ball.Position.X - cx;
            const float dy = ball.Position.Y - cy;
            if (dx * dx + dy * dy <= ball.Radius * ball.Radius)
            {
                if (ball.IsHealBall)
                {
                    // Catching the Heal Ball restores +1 HP!
                    ball.Alive = false;
                    if (p.HP < p.MaxHP) ++p.HP;
                    SpawnShockwave(pc, 18.0f, 130.0f, 0.34f, Color{75, 255, 145, 255}, 4.5f);
                    SpawnSparks(pc, Color{75, 255, 145, 255}, 22, 110.0f, 340.0f);
                    SpawnPopup(pc, "+1 LIFE!", Color{75, 255, 145, 255});
                    if (m_sfxLifeUp != 0) context.Audio.PlaySfx(m_sfxLifeUp, 85.0f, 1.05f);
                    break;
                }

                const float spd = std::clamp(ball.Velocity.Length() * 1.07f, kMinBallSpeed, kMaxBallSpeed);
                if (p.PlayerSide == Side::Bottom)
                {
                    const float off = std::clamp((ball.Position.X - pc.X) / p.HalfLength, -0.88f, 0.88f);
                    const float ang = -kPi * 0.5f + off * 1.08f;
                    ball.Velocity = Vector2f{std::cos(ang) * spd, std::sin(ang) * spd};
                    ball.Position.Y = pc.Y - ph.Y - ball.Radius - 1.5f;
                }
                else if (p.PlayerSide == Side::Top)
                {
                    const float off = std::clamp((ball.Position.X - pc.X) / p.HalfLength, -0.88f, 0.88f);
                    const float ang = kPi * 0.5f - off * 1.08f;
                    ball.Velocity = Vector2f{std::cos(ang) * spd, std::sin(ang) * spd};
                    ball.Position.Y = pc.Y + ph.Y + ball.Radius + 1.5f;
                }
                else if (p.PlayerSide == Side::Left)
                {
                    const float off = std::clamp((ball.Position.Y - pc.Y) / p.HalfLength, -0.88f, 0.88f);
                    const float ang = off * 1.08f;
                    ball.Velocity = Vector2f{std::cos(ang) * spd, std::sin(ang) * spd};
                    ball.Position.X = pc.X + ph.X + ball.Radius + 1.5f;
                }
                else
                {
                    const float off = std::clamp((ball.Position.Y - pc.Y) / p.HalfLength, -0.88f, 0.88f);
                    const float ang = kPi - off * 1.08f;
                    ball.Velocity = Vector2f{std::cos(ang) * spd, std::sin(ang) * spd};
                    ball.Position.X = pc.X - ph.X - ball.Radius - 1.5f;
                }
                ball.LastTouchPlayer = pi;
                ball.Tint = p.Accent;
                SpawnSparks(ball.Position, p.Accent, 8, 90.0f, 260.0f);
                if (m_sfxPaddleHit != 0) context.Audio.PlaySfx(m_sfxPaddleHit, 64.0f, 1.0f + static_cast<float>(pi) * 0.08f);
                break;
            }
        }
        if (!ball.Alive) continue;

        // 5f. Arena Borders: Sealed Walls Bounce vs. Open Goal Conceded
        const bool inCornerX = (ball.Position.X < minX + cornerPillar || ball.Position.X > maxX - cornerPillar);
        const bool inCornerY = (ball.Position.Y < minY + cornerPillar || ball.Position.Y > maxY - cornerPillar);

        auto handleGoalEdge = [&](int pi) {
            ball.Alive = false;
            if (!ball.IsHealBall)
            {
                HandleGoalConceded(pi, context);
            }
        };

        if (ball.Position.Y + ball.Radius > maxY)
        {
            if (m_players[0].WallClosed || inCornerX) { ball.Position.Y = maxY - ball.Radius; ball.Velocity.Y = -std::abs(ball.Velocity.Y); }
            else { handleGoalEdge(0); if (m_phase == Phase::MatchOver) return; continue; }
        }
        if (ball.Position.Y - ball.Radius < minY)
        {
            if (m_players[1].WallClosed || inCornerX) { ball.Position.Y = minY + ball.Radius; ball.Velocity.Y = std::abs(ball.Velocity.Y); }
            else { handleGoalEdge(1); if (m_phase == Phase::MatchOver) return; continue; }
        }
        if (ball.Position.X - ball.Radius < minX)
        {
            if (m_players[2].WallClosed || inCornerY) { ball.Position.X = minX + ball.Radius; ball.Velocity.X = std::abs(ball.Velocity.X); }
            else { handleGoalEdge(2); if (m_phase == Phase::MatchOver) return; continue; }
        }
        if (ball.Position.X + ball.Radius > maxX)
        {
            if (m_players[3].WallClosed || inCornerY) { ball.Position.X = maxX - ball.Radius; ball.Velocity.X = -std::abs(ball.Velocity.X); }
            else { handleGoalEdge(3); if (m_phase == Phase::MatchOver) return; continue; }
        }
    }

    std::erase_if(m_balls, [](const ArenaBall& b) { return !b.Alive; });
    bool hasRegularBall = false;
    for (const auto& b : m_balls) if (!b.IsHealBall) hasRegularBall = true;
    if (!hasRegularBall)
    {
        SpawnBallFromCenter(630.0f, false);
    }

    // 6. Update VFX
    for (auto& p : m_popups) { p.Position.Y -= 55.0f * dt; p.Life -= dt; }
    std::erase_if(m_popups, [](const FloatingPopup& p) { return p.Life <= 0.0f; });
    for (auto& lv : m_lightningVfx) lv.Timer += dt;
    std::erase_if(m_lightningVfx, [](const LightningVfx& lv) { return lv.Timer >= lv.Duration; });
    for (auto& s : m_sparks) { s.Position += s.Velocity * dt; s.Life -= dt; }
    std::erase_if(m_sparks, [](const SparkParticle& s) { return s.Life <= 0.0f; });
    for (auto& sw : m_shockwaves) sw.Timer += dt;
    std::erase_if(m_shockwaves, [](const ShockwaveRing& sw) { return sw.Timer >= sw.Duration; });
}

void CrashBallScene::UpdatePauseInput(GameContext& context)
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

void CrashBallScene::UpdateMatchOverInput(GameContext& context)
{
    if (context.Input.IsMenuLeftTriggered() || context.Input.IsKeyPress(KeyCode::Q) ||
        context.Input.IsMenuRightTriggered() || context.Input.IsKeyPress(KeyCode::D) ||
        context.Input.IsMenuUpTriggered() || context.Input.IsKeyPress(KeyCode::Z) ||
        context.Input.IsMenuDownTriggered() || context.Input.IsKeyPress(KeyCode::S))
    {
        m_uiChoice = (m_uiChoice == 0) ? 1 : 0;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f);
    }
    if (context.Input.IsMenuSelectTriggered())
    {
        if (m_uiChoice == 0)
        {
            ResetMatch(context.Render.GetLogicalViewSize());
            m_phase = Phase::Playing;
        }
        else ExitToMenu(context);
        return;
    }
    if (context.Input.IsMenuCancelTriggered()) { ExitToMenu(context); return; }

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
                    ResetMatch(context.Render.GetLogicalViewSize());
                    m_phase = Phase::Playing;
                }
                else ExitToMenu(context);
                return;
            }
        }
    }
}

void CrashBallScene::SpawnPopup(const Vector2f& pos, const std::string& text, const Color& tint)
{
    m_popups.push_back(FloatingPopup{pos, text, tint, 0.95f, 0.95f});
}

void CrashBallScene::SpawnSparks(const Vector2f& pos, const Color& tint, int count, float minSpd, float maxSpd)
{
    for (int i = 0; i < count; ++i)
    {
        const float a = RandRange(m_rng, 0.0f, 2.0f * kPi);
        const float spd = RandRange(m_rng, minSpd, maxSpd);
        const float lf = RandRange(m_rng, 0.22f, 0.48f);
        m_sparks.push_back(SparkParticle{
            pos, Vector2f{std::cos(a) * spd, std::sin(a) * spd}, lf, lf, RandRange(m_rng, 3.5f, 7.5f), tint
        });
    }
}

void CrashBallScene::SpawnShockwave(const Vector2f& pos, float startR, float endR, float dur, const Color& tint, float thick)
{
    m_shockwaves.push_back(ShockwaveRing{pos, startR, endR, 0.0f, dur, tint, thick});
}

void CrashBallScene::ExitToMenu(GameContext& context)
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

void CrashBallScene::OnRender(GameContext& context)
{
    context.Render.ResetCamera();

    if (m_phase == Phase::GlitchNoise)
    {
        RenderIntroGlitch(context);
    }
    else if (m_phase == Phase::WallFill || m_phase == Phase::WallExplode)
    {
        RenderIntroWall(context);
    }
    else if (m_phase == Phase::TitleReveal)
    {
        RenderTitleReveal(context);
    }
    else
    {
        RenderArena(context);
        RenderSideHUD(context);
        if (m_phase == Phase::Paused)         RenderPauseOverlay(context);
        else if (m_phase == Phase::MatchOver) RenderMatchOverOverlay(context);
    }

    DefaultScene::OnRender(context);
}

void CrashBallScene::RenderIntroGlitch(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    context.Render.DrawRectangle(view.X, view.Y, Transform2D{view * 0.5f}, Color{10, 12, 22, 255});

    const int tick = static_cast<int>(m_totalTime * 22.0f);
    for (int i = 0; i < 16; ++i)
    {
        const float y = std::fmod(static_cast<float>((i * 173 + tick * 61) % 1000) * 0.001f, 1.0f) * view.Y;
        const float h = 10.0f + static_cast<float>((i * 37 + tick) % 46);
        const Color c = (i % 3 == 0) ? Color{255, 200, 65, 160}
                      : ((i % 3 == 1) ? Color{60, 235, 255, 150} : Color{255, 75, 215, 145});
        context.Render.DrawRectangle(view.X, h, Transform2D{Vector2f{view.X * 0.5f, y}}, c);
    }

    const float jx = std::sin(m_totalTime * 67.0f) * 14.0f;
    const float jy = std::cos(m_totalTime * 53.0f) * 9.0f;
    const char* errLines[4] = {
        "SIGNAL DESYNC 0xTRISTAN",
        "4-PORT CONTROLLER DETECTED",
        "LOADING SECRET ARENA",
        "CRASH PROTOCOL INITIALIZED"
    };
    const int idx = (static_cast<int>(m_phaseTimer * 1.4f)) % 4;
    context.Render.DrawTextCentered(errLines[idx], m_fontId, 58.0f,
                                    Transform2D{view * 0.5f + Vector2f{jx, jy - 30.0f}},
                                    Color{255, 210, 75, 245});
    context.Render.DrawTextCentered("SIGNAL NOISE: " + std::to_string(static_cast<int>(std::clamp(m_phaseTimer / kGlitchDuration, 0.0f, 1.0f) * 100.0f)) + "%",
                                    m_fontId, 40.0f, Transform2D{view * 0.5f + Vector2f{-jx * 0.5f, 44.0f}},
                                    Color{110, 245, 255, 230});
}

void CrashBallScene::RenderIntroWall(GameContext& context) const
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

void CrashBallScene::RenderTitleReveal(GameContext& context) const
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

    context.Render.DrawPointLight(c, 560.0f, Color{255, 205, 75, alpha}, 0.85f, BlendMode::Add);
    context.Render.DrawLine(c + Vector2f{-440.0f * eased, -84.0f}, c + Vector2f{440.0f * eased, -84.0f}, Color{85, 230, 255, alpha}, 4.5f);
    context.Render.DrawLine(c + Vector2f{-440.0f * eased,  76.0f}, c + Vector2f{440.0f * eased,  76.0f}, Color{255, 85, 215, alpha}, 4.5f);

    context.Render.DrawTextCentered("MULTI PLAYER ?", m_fontId, 128.0f * titleScale,
                                    Transform2D{c + Vector2f{5.0f, 6.0f}}, Color{12, 8, 28, alpha});
    context.Render.DrawTextCentered("MULTI PLAYER ?", m_fontId, 128.0f * titleScale,
                                    Transform2D{c}, Color{255, 225, 95, alpha});

    context.Render.DrawTextCentered("Q/D OR MOUSE: MOVE   |   SPACE: BOOST KICK   |   ESC: PAUSE",
                                    m_bodyFontId, 24.0f, Transform2D{c + Vector2f{0.0f, 138.0f}},
                                    Color{220, 232, 250, static_cast<uint8_t>(220.0f * eased)});
}

void CrashBallScene::RenderArena(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    Vector2f shake{0.0f, 0.0f};
    if (m_screenShakeTimer > 0.0f)
    {
        shake = Vector2f{std::sin(m_totalTime * 90.0f) * m_screenShakeMag, std::cos(m_totalTime * 79.0f) * m_screenShakeMag};
    }

    const Vector2f ac = m_arenaCenter + shake;
    const float ah = m_arenaHalf;
    const float arenaSize = ah * 2.0f;

    context.Render.DrawRectangle(view.X, view.Y, Transform2D{view * 0.5f}, Color{5, 7, 16, 255});
    context.Render.DrawRectangle(arenaSize, arenaSize, Transform2D{ac}, Color{10, 14, 28, 255});

    context.Render.DrawCircleOutline(ah * 0.45f, Transform2D{ac}, Color{85, 165, 255, 34}, 2.0f);
    context.Render.DrawCircleOutline(ah * 0.80f, Transform2D{ac}, Color{215, 95, 255, 24}, 1.5f);
    context.Render.DrawLine(ac + Vector2f{-ah, 0.0f}, ac + Vector2f{ah, 0.0f}, Color{75, 130, 200, 22}, 1.5f);
    context.Render.DrawLine(ac + Vector2f{0.0f, -ah}, ac + Vector2f{0.0f, ah}, Color{75, 130, 200, 22}, 1.5f);

    // 4 Corner Pillars
    const float pillar = 42.0f;
    const Vector2f corners[4] = {
        ac + Vector2f{-ah + pillar * 0.5f, -ah + pillar * 0.5f},
        ac + Vector2f{ ah - pillar * 0.5f, -ah + pillar * 0.5f},
        ac + Vector2f{-ah + pillar * 0.5f,  ah - pillar * 0.5f},
        ac + Vector2f{ ah - pillar * 0.5f,  ah - pillar * 0.5f}
    };
    for (const auto& cp : corners)
    {
        context.Render.DrawRectangle(pillar, pillar, Transform2D{cp}, Color{26, 34, 58, 255});
        context.Render.DrawRectangleOutline(pillar, pillar, Transform2D{cp}, Color{135, 175, 235, 210}, 2.0f);
    }

    // 4 Goal Lines / Sealed Metallic Walls
    for (const auto& p : m_players)
    {
        const float goalSpan = arenaSize - pillar * 2.0f;
        const bool horiz = (p.PlayerSide == Side::Bottom || p.PlayerSide == Side::Top);
        const Vector2f edgePos = (p.PlayerSide == Side::Bottom) ? (ac + Vector2f{0.0f, ah})
                               : (p.PlayerSide == Side::Top)    ? (ac + Vector2f{0.0f, -ah})
                               : (p.PlayerSide == Side::Left)   ? (ac + Vector2f{-ah, 0.0f})
                                                                : (ac + Vector2f{ah, 0.0f});

        if (p.WallClosed)
        {
            const float w = horiz ? (goalSpan * p.WallCloseAnim) : 14.0f;
            const float h = horiz ? 14.0f : (goalSpan * p.WallCloseAnim);
            context.Render.DrawRectangle(w, h, Transform2D{edgePos}, Color{58, 68, 96, 255});
            context.Render.DrawRectangleOutline(w, h, Transform2D{edgePos}, Color{210, 225, 255, 240}, 2.4f);
        }
        else
        {
            const Color gc = (p.HitFlash > 0.02f) ? Colors::White : WithAlpha(p.Accent, 130);
            if (horiz)
                context.Render.DrawLine(edgePos + Vector2f{-goalSpan * 0.5f, 0.0f}, edgePos + Vector2f{goalSpan * 0.5f, 0.0f}, gc, 4.0f);
            else
                context.Render.DrawLine(edgePos + Vector2f{0.0f, -goalSpan * 0.5f}, edgePos + Vector2f{0.0f, goalSpan * 0.5f}, gc, 4.0f);
        }
    }

    // Arena Bricks (using real game brick sprites & visual cues!)
    for (const auto& br : m_bricks)
    {
        if (!br.Alive) continue;
        const Vector2f bp = br.Position + shake;
        const uint32_t tex = (br.Kind == BrickKind::Bomb) ? m_plasmaCellTexId : m_brickTexId;
        const Color tint = (br.HitFlash > 0.01f) ? Colors::White : br.Tint;
        if (tex != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(tex);
            if (sz.X > 0.0f && sz.Y > 0.0f)
            {
                context.Render.DrawSprite(SpriteComponent{tex, tint},
                                          Transform2D{bp, 0.0f, Vector2f{(br.HalfW * 2.0f) / sz.X, (br.HalfH * 2.0f) / sz.Y}},
                                          BlendMode::Alpha);
            }
        }
        else
        {
            context.Render.DrawRectangle(br.HalfW * 2.0f, br.HalfH * 2.0f, Transform2D{bp}, tint);
        }
        if (br.Kind == BrickKind::Special)
        {
            const float p = 0.5f + 0.5f * std::sin(m_totalTime * 7.0f);
            context.Render.DrawRectangleOutline(br.HalfW * 2.0f, br.HalfH * 2.0f, Transform2D{bp},
                                                Color{255, 240, 120, static_cast<uint8_t>(140 + 110 * p)}, 1.8f);
        }
    }

    // Giant Central Bumper
    {
        const float flash = std::clamp(m_centerBumperFlash / 0.28f, 0.0f, 1.0f);
        const float r = m_centerBumperRadius * (1.0f + 0.14f * flash);
        if (m_centerBumperTexId != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(m_centerBumperTexId);
            if (sz.X > 0.0f)
            {
                const float sc = (r * 2.25f) / sz.X;
                context.Render.DrawSprite(SpriteComponent{m_centerBumperTexId, (flash > 0.15f) ? Colors::White : Color{235, 215, 255, 255}},
                                          Transform2D{ac, m_totalTime * 28.0f, Vector2f{sc, sc}}, BlendMode::Alpha);
            }
        }
        context.Render.DrawPointLight(ac, r * 3.0f, Color{225, 90, 255, 220}, 0.85f + flash * 0.7f, BlendMode::Add);
    }

    // 4 Orbiting Mobile Bumpers
    for (const auto& mb : m_mobileBumpers)
    {
        const float flash = std::clamp(mb.FlashTimer / 0.25f, 0.0f, 1.0f);
        const float r = mb.Radius * (1.0f + 0.16f * flash);
        const Vector2f mp = mb.Position + shake;
        if (m_mobileBumperTexId != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(m_mobileBumperTexId);
            if (sz.X > 0.0f)
            {
                const float sc = (r * 2.2f) / sz.X;
                context.Render.DrawSprite(SpriteComponent{m_mobileBumperTexId, (flash > 0.15f) ? Colors::White : mb.Accent},
                                          Transform2D{mp, -m_totalTime * 48.0f, Vector2f{sc, sc}}, BlendMode::Alpha);
            }
        }
        context.Render.DrawPointLight(mp, r * 2.8f, mb.Accent, 0.65f + flash * 0.6f, BlendMode::Add);
    }

    // Roaming Chaos Disrupter Drone
    {
        const uint32_t dTex = m_droneFrames[static_cast<int>(m_totalTime * 9.0f) % 4];
        const Vector2f dp = m_disrupter.Position + shake;
        const float fl = std::clamp(m_disrupter.FlashTimer / 0.30f, 0.0f, 1.0f);
        context.Render.DrawCircleOutline(m_disrupter.Radius + 6.0f + fl * 12.0f, Transform2D{dp},
                                         Color{255, 55, 95, static_cast<uint8_t>(145 + 100 * fl)}, 2.4f);
        if (dTex != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(dTex);
            if (sz.X > 0.0f)
            {
                const float sc = 64.0f / sz.X;
                context.Render.DrawSprite(SpriteComponent{dTex, (fl > 0.2f) ? Color{255, 180, 195, 255} : Colors::White},
                                          Transform2D{dp, std::sin(m_totalTime * 4.0f) * 10.0f, Vector2f{sc, sc}}, BlendMode::Alpha);
            }
        }
        context.Render.DrawPointLight(dp, 95.0f, Color{255, 50, 90, 220}, 0.72f + fl * 0.5f, BlendMode::Add);
    }

    // Collectible EMP Stun Power-Ups
    for (const auto& sp : m_stunPowerUps)
    {
        if (!sp.Alive) continue;
        const Vector2f p = sp.Position + shake + Vector2f{0.0f, std::sin(sp.BobPhase) * 4.0f};
        context.Render.DrawCircle(sp.Radius, Transform2D{p}, Color{38, 34, 14, 240});
        context.Render.DrawCircleOutline(sp.Radius, Transform2D{p}, Color{255, 235, 85, 255}, 3.0f);
        // Crisp lightning bolt icon inside capsule
        context.Render.DrawLine(p + Vector2f{3.0f, -9.0f}, p + Vector2f{-4.0f, 1.0f}, Color{255, 245, 140, 255}, 3.0f);
        context.Render.DrawLine(p + Vector2f{-4.0f, 1.0f}, p + Vector2f{4.0f, 1.0f}, Color{255, 245, 140, 255}, 3.0f);
        context.Render.DrawLine(p + Vector2f{4.0f, 1.0f}, p + Vector2f{-3.0f, 10.0f}, Color{255, 245, 140, 255}, 3.0f);
        context.Render.DrawPointLight(p, 75.0f, Color{255, 235, 85, 225}, 0.85f, BlendMode::Add);
    }

    // Stun Lightning Arcs
    for (const auto& lv : m_lightningVfx)
    {
        const float a = std::clamp(1.0f - lv.Timer / lv.Duration, 0.0f, 1.0f);
        const Vector2f mid = (lv.From + lv.To) * 0.5f + Vector2f{std::sin(m_totalTime * 60.0f) * 28.0f, std::cos(m_totalTime * 55.0f) * 28.0f};
        context.Render.DrawLine(lv.From + shake, mid + shake, Color{255, 240, 95, static_cast<uint8_t>(245 * a)}, 6.0f);
        context.Render.DrawLine(mid + shake, lv.To + shake, Color{255, 240, 95, static_cast<uint8_t>(245 * a)}, 6.0f);
        context.Render.DrawLine(lv.From + shake, mid + shake, Color{255, 255, 255, static_cast<uint8_t>(255 * a)}, 2.5f);
        context.Render.DrawLine(mid + shake, lv.To + shake, Color{255, 255, 255, static_cast<uint8_t>(255 * a)}, 2.5f);
    }

    // 4 Player Paddles (with electric Stun VFX when stunned!)
    for (const auto& p : m_players)
    {
        if (!p.Alive) continue;
        const Vector2f pc = GetPaddleCenter(p) + shake;
        const bool horiz = (p.PlayerSide == Side::Bottom || p.PlayerSide == Side::Top);
        const float rot = horiz ? 0.0f : 90.0f;
        const bool stunned = (p.StunTimer > 0.0f);
        const bool stunBlink = stunned && (static_cast<int>(m_totalTime * 18.0f) % 2 == 0);
        const Color tint = stunBlink ? Color{255, 240, 95, 255}
                         : ((p.KickFlash > 0.01f || p.HitFlash > 0.02f) ? Colors::White : p.Accent);

        if (m_paddleTexId != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(m_paddleTexId);
            if (sz.X > 0.0f && sz.Y > 0.0f)
            {
                context.Render.DrawSprite(SpriteComponent{m_paddleTexId, tint},
                                          Transform2D{pc, rot, Vector2f{(p.HalfLength * 2.0f) / sz.X, p.Thickness / sz.Y}},
                                          BlendMode::Alpha);
            }
        }
        else
        {
            const Vector2f hs = GetPaddleHalfSize(p);
            context.Render.DrawRectangle(hs.X * 2.0f, hs.Y * 2.0f, Transform2D{pc}, tint);
        }

        if (stunned)
        {
            context.Render.DrawCircleOutline(42.0f + std::sin(m_totalTime * 24.0f) * 5.0f, Transform2D{pc}, Color{255, 240, 95, 230}, 3.0f);
            context.Render.DrawTextCentered("STUN", m_fontId, 24.0f, Transform2D{pc + Vector2f{0.0f, -26.0f}}, Color{255, 240, 95, 255});
        }
        context.Render.DrawPointLight(pc, 125.0f, stunned ? Color{255, 235, 85, 225} : p.Accent, 0.70f, BlendMode::Add);
    }

    // Balls + Trails (with distinct green "+" Heal Ball visuals!)
    for (const auto& b : m_balls)
    {
        for (size_t i = 0; i < b.TrailCount; ++i)
        {
            const float t = 1.0f - static_cast<float>(i) / static_cast<float>(b.Trail.size());
            context.Render.DrawCircle(b.Radius * (0.4f + 0.55f * t), Transform2D{b.Trail[i] + shake},
                                      WithAlpha(b.Tint, static_cast<uint8_t>(135.0f * t * t)), BlendMode::Add);
        }
        const Vector2f bp = b.Position + shake;
        if (b.IsHealBall)
        {
            context.Render.DrawCircle(b.Radius, Transform2D{bp}, Color{45, 235, 120, 255});
            context.Render.DrawCircleOutline(b.Radius * 1.35f, Transform2D{bp}, Color{190, 255, 215, 255}, 2.6f);
            context.Render.DrawLine(bp + Vector2f{-6.0f, 0.0f}, bp + Vector2f{6.0f, 0.0f}, Colors::White, 3.0f);
            context.Render.DrawLine(bp + Vector2f{0.0f, -6.0f}, bp + Vector2f{0.0f, 6.0f}, Colors::White, 3.0f);
            context.Render.DrawPointLight(bp, b.Radius * 5.0f, Color{75, 255, 145, 240}, 0.95f, BlendMode::Add);
        }
        else
        {
            context.Render.DrawCircle(b.Radius, Transform2D{bp}, Colors::White);
            context.Render.DrawCircleOutline(b.Radius * 1.3f, Transform2D{bp}, b.Tint, 2.2f);
            context.Render.DrawPointLight(bp, b.Radius * 4.2f, b.Tint, 0.78f, BlendMode::Add);
        }
    }

    // Shockwaves, Sparks & Floating Feedback Popups
    for (const auto& sw : m_shockwaves)
    {
        const float t = std::clamp(sw.Timer / sw.Duration, 0.0f, 1.0f);
        const float r = sw.StartR + (sw.EndR - sw.StartR) * (1.0f - (1.0f - t) * (1.0f - t));
        context.Render.DrawCircleOutline(r, Transform2D{sw.Position + shake}, WithAlpha(sw.Tint, static_cast<uint8_t>((1.0f - t) * 240.0f)), sw.Thickness);
    }
    for (const auto& s : m_sparks)
    {
        const float r = std::clamp(s.Life / std::max(0.01f, s.MaxLife), 0.0f, 1.0f);
        context.Render.DrawCircle(s.Size * r, Transform2D{s.Position + shake}, WithAlpha(s.Tint, static_cast<uint8_t>(255.0f * r)), BlendMode::Add);
    }
    for (const auto& pop : m_popups)
    {
        const float a = std::clamp(pop.Life / std::max(0.01f, pop.MaxLife), 0.0f, 1.0f);
        context.Render.DrawTextCentered(pop.Text, m_fontId, 32.0f, Transform2D{pop.Position + shake},
                                        WithAlpha(pop.Tint, static_cast<uint8_t>(255.0f * a)));
    }

    if (m_bannerTimer > 0.0f && !m_bannerText.empty())
    {
        const float a = std::clamp(m_bannerTimer / 0.4f, 0.0f, 1.0f);
        const Vector2f bp{m_arenaCenter.X, m_arenaCenter.Y - m_arenaHalf - 34.0f};
        context.Render.DrawTextCentered(m_bannerText, m_fontId, 44.0f, Transform2D{bp}, WithAlpha(m_bannerColor, static_cast<uint8_t>(255.0f * a)));
    }
}

void CrashBallScene::RenderSideHUD(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    const float leftCenterX = (m_arenaCenter.X - m_arenaHalf) * 0.5f;
    const float rightCenterX = m_arenaCenter.X + m_arenaHalf + (view.X - (m_arenaCenter.X + m_arenaHalf)) * 0.5f;
    const float cardW = std::min(310.0f, (m_arenaCenter.X - m_arenaHalf) - 72.0f);

    auto drawPlayerCard = [&](const ArenaPlayer& p, float cx, float cy) {
        const bool stunned = p.Alive && p.StunTimer > 0.0f;
        context.Render.DrawRectangle(cardW, 120.0f, Transform2D{Vector2f{cx, cy}},
                                     p.Alive ? Color{12, 17, 32, 236} : Color{18, 12, 18, 210});
        context.Render.DrawRectangleOutline(cardW, 120.0f, Transform2D{Vector2f{cx, cy}},
                                            stunned ? Color{255, 240, 95, 255} : (p.Alive ? p.Accent : Color{110, 65, 75, 160}),
                                            (p.IsHuman || stunned) ? 3.0f : 1.8f);
        context.Render.DrawTextCentered(p.Name, m_fontId, 34.0f, Transform2D{Vector2f{cx, cy - 32.0f}},
                                        p.Alive ? p.Accent : Color{135, 115, 125, 190});
        if (!p.Alive)
        {
            context.Render.DrawTextCentered("ELIMINATED", m_fontId, 32.0f, Transform2D{Vector2f{cx, cy + 16.0f}}, Color{255, 80, 100, 225});
        }
        else if (stunned)
        {
            context.Render.DrawTextCentered("STUNNED!", m_fontId, 34.0f, Transform2D{Vector2f{cx, cy + 16.0f}}, Color{255, 240, 95, 255});
        }
        else
        {
            const float startX = cx - static_cast<float>(p.MaxHP - 1) * 16.0f;
            for (int i = 0; i < p.MaxHP; ++i)
            {
                const Vector2f hpPos{startX + static_cast<float>(i) * 32.0f, cy + 18.0f};
                const bool filled = (i < p.HP);
                context.Render.DrawCircle(10.0f, Transform2D{hpPos}, filled ? p.Accent : Color{36, 42, 62, 200});
                context.Render.DrawCircleOutline(10.5f, Transform2D{hpPos}, filled ? Colors::White : Color{80, 92, 120, 170}, 1.8f);
            }
        }
    };

    context.Render.DrawTextCentered("MULTI PLAYER ?", m_fontId, 42.0f, Transform2D{Vector2f{leftCenterX, 118.0f}}, Color{255, 225, 95, 255});
    context.Render.DrawTextCentered(FormatMatchTime(m_matchTime), m_fontId, 52.0f, Transform2D{Vector2f{leftCenterX, 174.0f}}, Colors::White);
    drawPlayerCard(m_players[0], leftCenterX, 360.0f);
    drawPlayerCard(m_players[2], leftCenterX, 530.0f);

    drawPlayerCard(m_players[1], rightCenterX, 360.0f);
    drawPlayerCard(m_players[3], rightCenterX, 530.0f);
    context.Render.DrawTextCentered("Q/D OR MOUSE: MOVE", m_bodyFontId, 17.0f, Transform2D{Vector2f{rightCenterX, 650.0f}}, Color{180, 200, 228, 215});
    context.Render.DrawTextCentered("SPACE: BOOST KICK", m_bodyFontId, 17.0f, Transform2D{Vector2f{rightCenterX, 676.0f}}, Color{180, 200, 228, 215});
    context.Render.DrawTextCentered("GREEN BALL: +1 LIFE", m_bodyFontId, 17.0f, Transform2D{Vector2f{rightCenterX, 702.0f}}, Color{95, 255, 165, 225});
    context.Render.DrawTextCentered("BOLT ITEM: STUN 3s", m_bodyFontId, 17.0f, Transform2D{Vector2f{rightCenterX, 728.0f}}, Color{255, 240, 105, 225});
}

void CrashBallScene::RenderPauseOverlay(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    context.Render.DrawRectangle(view.X, view.Y, Transform2D{view * 0.5f}, Color{5, 8, 18, 200});
    context.Render.DrawTextCentered("PAUSED", m_fontId, 86.0f,
                                    Transform2D{Vector2f{view.X * 0.5f, view.Y * 0.30f}}, Color{255, 225, 95, 255});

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

void CrashBallScene::RenderMatchOverOverlay(GameContext& context) const
{
    const Vector2f view = context.Render.GetLogicalViewSize();
    const float cx = view.X * 0.5f;
    context.Render.DrawRectangle(view.X, view.Y, Transform2D{view * 0.5f}, Color{8, 4, 14, 224});

    const Color titleCol = m_humanWon ? Color{95, 255, 175, 255} : Color{255, 65, 95, 255};
    context.Render.DrawTextCentered(m_humanWon ? "VICTORY!" : "GAME OVER", m_fontId, 98.0f,
                                    Transform2D{Vector2f{cx, view.Y * 0.15f}}, titleCol);
    context.Render.DrawTextCentered(m_humanWon ? "LAST PADDLE STANDING" : "ELIMINATED FROM THE ARENA", m_fontId, 38.0f,
                                    Transform2D{Vector2f{cx, view.Y * 0.24f}}, Color{255, 225, 110, 245});

    const std::string stats = "TIME " + FormatMatchTime(m_matchTime) +
                              "   |   KO " + std::to_string(m_aiEliminatedCount) + "/3" +
                              "   |   SCORE " + std::to_string(m_matchScore);
    context.Render.DrawTextCentered(stats, m_fontId, 38.0f,
                                    Transform2D{Vector2f{cx, view.Y * 0.33f}}, Colors::White);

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

    // Compact Top-3 Arena Champions Panel
    const float boardW = 740.0f;
    const float boardH = 210.0f;
    const Vector2f boardCenter{cx, view.Y * 0.58f};
    context.Render.DrawRectangle(boardW, boardH, Transform2D{boardCenter}, Color{12, 18, 34, 238});
    context.Render.DrawRectangleOutline(boardW, boardH, Transform2D{boardCenter}, Color{255, 195, 70, 200}, 2.0f);
    context.Render.DrawTextCentered("ARENA CHAMPIONS", m_fontId, 26.0f,
                                    Transform2D{boardCenter + Vector2f{0.0f, -78.0f}}, Color{255, 210, 85, 255});

    const auto& entries = m_leaderboard.GetCrashBallEntries();
    const int playerRankIdx = m_leaderboard.FindPlayerRankIndex(ProfileManager::Get().GetUsername(), LeaderboardCategory::CrashBall);
    for (int i = 0; i < 3 && static_cast<size_t>(i) < entries.size(); ++i)
    {
        const auto& e = entries[static_cast<size_t>(i)];
        const bool has = (e.Name != "---");
        const bool isMe = has && (i == playerRankIdx);
        const float ry = boardCenter.Y - 32.0f + static_cast<float>(i) * 48.0f;
        context.Render.DrawRectangle(boardW - 28.0f, 38.0f, Transform2D{Vector2f{cx, ry}},
                                     isMe ? Color{92, 68, 20, 230} : Color{18, 26, 46, 195});
        const Color col = isMe ? Color{105, 255, 205, 255}
                        : (i == 0 ? Colors::Gold : (i == 1 ? Color{225, 232, 248, 255} : Color{220, 148, 84, 255}));
        context.Render.DrawText("#" + std::to_string(i + 1), m_fontId, 24.0f, Transform2D{Vector2f{cx - 332.0f, ry - 14.0f}}, col);
        context.Render.DrawText(has ? e.Name : "---", m_fontId, 24.0f, Transform2D{Vector2f{cx - 260.0f, ry - 14.0f}}, has ? col : Color{110, 122, 145, 180});
        const std::string resStr = has
            ? ((e.Won ? "WIN (" : "KO (") + std::to_string(e.Eliminations) + "/3)   " + LeaderboardManager::FormatSurvivalTime(e.SurvivalTime))
            : "---";
        context.Render.DrawText(resStr, m_fontId, 21.0f, Transform2D{Vector2f{cx - 10.0f, ry - 12.0f}},
                                has ? (e.Won ? Color{95, 255, 175, 245} : Color{255, 185, 110, 235}) : Color{110, 122, 145, 180});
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
