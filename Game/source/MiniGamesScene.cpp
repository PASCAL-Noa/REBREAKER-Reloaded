#include "Scenes/MiniGamesScene.h"
#include "Scenes/MenuScene.h"
#include "Scenes/SurvivorBricksScene.h"
#include "Scenes/CrashBallScene.h"
#include "Core/GameContext.h"
#include "Core/GameRules.h"
#include "Core/SceneManager.h"
#include "Core/InputManager.h"
#include "Core/SceneTransition.h"
#include "Graphics/Renderer.h"
#include "AudioMixer.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include <algorithm>
#include <cmath>

namespace
{
bool PointInBox(const Vector2f& pt, const Vector2f& center, const Vector2f& size) noexcept
{
    return std::abs(pt.X - center.X) <= size.X * 0.5f &&
           std::abs(pt.Y - center.Y) <= size.Y * 0.5f;
}
} // namespace

void MiniGamesScene::OnInit(GameContext& context)
{
    DefaultScene::OnInit(context);
    m_bgColor = Color{8, 12, 24, 255};

    m_crtShaderId = context.Resources.LoadResource("Resources/shaders/fx.frag");
    m_fontId = context.Resources.LoadResource("Resources/font/vt323.ttf");
    m_bodyFontId = context.Resources.LoadResource("Resources/font/arial.ttf");
    if (m_bodyFontId == 0) m_bodyFontId = m_fontId;

    m_btnTexId = context.Resources.LoadResource("Resources/sprite/ui/workshop_upgrade_btn.png");
    m_paddleTexId = context.Resources.LoadResource("Resources/sprite/paddle.png");
    m_ballTexId = context.Resources.LoadResource("Resources/sprite/ball.png");
    m_brickTexId = context.Resources.LoadResource("Resources/sprite/brick.png");
    m_orbitalBrickTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_orbital_brick.png");
    m_plasmaCellTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_plasma_cell_f0.png");
    m_centerBumperTexId = context.Resources.LoadResource("Resources/sprite/boss/space_bumper_hex.png");
    m_mobileBumperTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_bumper_node.png");
    m_skirmisherTexId = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_mob_skirmisher.png");
    m_droneFrames[0] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f0.png");
    m_droneFrames[1] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f1.png");
    m_droneFrames[2] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f2.png");
    m_droneFrames[3] = context.Resources.LoadResource("Resources/sprite/story/zone1/z1_drone_f3.png");

    m_sfxClick = context.Resources.LoadResource("Resources/audio/sfx/ui_click.wav");
    m_sfxSwitch = context.Resources.LoadResource("Resources/audio/sfx/tv_switch.wav");
    m_sfxError = context.Resources.LoadResource("Resources/audio/sfx/alarm_klaxon.wav");

    m_entries[0] = MiniGameEntry{
        .Id = MiniGameId::SurvivorBricks,
        .UnlockedTitle = "SURVIVOR BRICKS.io",
        .UnlockedSubtitle = "OPEN-WORLD HORDE ARENA",
        .UnlockedDescription = "Outmaneuver relentless swarms of chasing bricks, stack roguelike weapons, and crush mini-bosses.",
        .ControlsHint = "ZQSD / STICK: MOVE   |   SPACE / [A] / [RT]: FIRE",
        .LockedSlotLabel = "ENCRYPTED CARTRIDGE #01",
        .CrypticHint = "HINT: \"Winter '26 broadcast... a lone survivor's name unlocks the swarm.\"",
        .AccentColor = Color{80, 235, 255, 255}
    };

    m_entries[1] = MiniGameEntry{
        .Id = MiniGameId::CrashBall,
        .UnlockedTitle = "MULTI PLAYER ?",
        .UnlockedSubtitle = "4-WAY CRASH BASH ARENA",
        .UnlockedDescription = "Defend your goal against 3 ruthless AIs in a 4-sided bumper arena with boost kicks, heals, and stuns.",
        .ControlsHint = "A/D / STICK: MOVE   |   SPACE / [A] / [RT]: BOOST KICK",
        .LockedSlotLabel = "ENCRYPTED CARTRIDGE #02",
        .CrypticHint = "HINT: \"Winter '26 broadcast... a rival's name opens the 4-way arena.\"",
        .AccentColor = Color{255, 190, 65, 255}
    };

    m_selectedIndex = 0;
    m_hoveredIndex = -1;
    m_backHovered = false;
    m_leaderboardBtnHovered = false;
    m_showLeaderboardModal = false;
    m_leaderboardTabIndex = 0;
    m_modalHoveredTab = -1;
    m_modalCloseHovered = false;
    m_animTime = 0.0f;
    m_lockedShakeTimers.fill(0.0f);
    m_cardScales.fill(1.0f);
    m_leaderboard.Load();

    // Ensure menu music continues smoothly
    context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 0.6f, AudioMixer::kNominalMusicLevel, true);
}

void MiniGamesScene::OnDestroy(GameContext& context)
{
    DefaultScene::OnDestroy(context);
}

uint32_t MiniGamesScene::GetPostProcessShader() const
{
    return m_crtShaderId;
}

PostProcessParams MiniGamesScene::GetPostProcessParams() const
{
    PostProcessParams p{};
    p.Time = m_animTime;
    p.ScanlineFlicker = 0.05f;
    p.ChromaticAberration = 0.0022f;
    p.VignetteIntensity = 0.25f;
    return p;
}

void MiniGamesScene::ReturnToMenu(GameContext& context)
{
    if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 60.0f);
    context.Scenes.LoadSceneWithTransition<MenuScene>(SceneTransitionType::StaticSnow, 0.55f);
}

void MiniGamesScene::OpenLeaderboardModal(int initialTabIndex, GameContext& context)
{
    m_leaderboard.Load();
    m_leaderboardTabIndex = std::clamp(initialTabIndex, 0, kMiniGameCount - 1);
    m_showLeaderboardModal = true;
    m_modalHoveredTab = -1;
    m_modalCloseHovered = false;
    if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 60.0f, 1.08f);
}

void MiniGamesScene::LaunchSelected(GameContext& context)
{
    if (m_selectedIndex < 0 || m_selectedIndex >= kMiniGameCount) return;

    const auto& entry = m_entries[static_cast<size_t>(m_selectedIndex)];
    if (!ProfileManager::Get().IsMiniGameUnlocked(entry.Id))
    {
        m_lockedShakeTimers[static_cast<size_t>(m_selectedIndex)] = 0.42f;
        if (m_sfxError != 0) context.Audio.PlaySfx(m_sfxError, 42.0f, 1.35f);
        return;
    }

    if (m_sfxSwitch != 0) context.Audio.PlaySfx(m_sfxSwitch, 75.0f, 1.05f);
    context.Audio.StopMusic();

    if (entry.Id == MiniGameId::SurvivorBricks)
    {
        context.Scenes.LoadSceneWithTransition<SurvivorBricksScene>(
            SceneTransitionConfig{.Type = SceneTransitionType::StaticSnow, .Duration = 0.45f}, true);
    }
    else if (entry.Id == MiniGameId::CrashBall)
    {
        context.Scenes.LoadSceneWithTransition<CrashBallScene>(
            SceneTransitionConfig{.Type = SceneTransitionType::StaticSnow, .Duration = 0.45f}, true);
    }
}

void MiniGamesScene::OnUpdate(float dt, GameContext& context)
{
    DefaultScene::OnUpdate(dt, context);
    m_animTime += dt;

    for (int i = 0; i < kMiniGameCount; ++i)
    {
        if (m_lockedShakeTimers[static_cast<size_t>(i)] > 0.0f)
        {
            m_lockedShakeTimers[static_cast<size_t>(i)] = std::max(0.0f, m_lockedShakeTimers[static_cast<size_t>(i)] - dt);
        }
        const float targetScale = (i == m_selectedIndex) ? 1.035f : 0.985f;
        m_cardScales[static_cast<size_t>(i)] += (targetScale - m_cardScales[static_cast<size_t>(i)]) * std::min(1.0f, dt * 12.0f);
    }

    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float cx = viewSize.X * 0.5f;
    const float cy = viewSize.Y * 0.5f;
    const float scaleX = viewSize.X / 2560.0f;
    const float scaleY = viewSize.Y / 1440.0f;
    auto [mx, my] = context.Input.GetMousePosition();
    const Vector2f mouse{mx, my};

    // Exclusive Mini-Games Leaderboard Modal interaction
    if (m_showLeaderboardModal)
    {
        if (context.Input.IsMenuCancelTriggered() || context.Input.IsKeyPress(KeyCode::L) ||
            context.Input.IsJoystickButtonPress(0, 3))
        {
            m_showLeaderboardModal = false;
            if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f, 0.92f);
            return;
        }

        if (context.Input.IsMenuLeftTriggered() || context.Input.IsGamepadLeftBumperTriggered() ||
            context.Input.IsKeyPress(KeyCode::Q) || context.Input.IsKeyPress(KeyCode::A))
        {
            m_leaderboardTabIndex = (m_leaderboardTabIndex + kMiniGameCount - 1) % kMiniGameCount;
            if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f, 1.05f);
        }
        else if (context.Input.IsMenuRightTriggered() || context.Input.IsGamepadRightBumperTriggered() ||
                 context.Input.IsKeyPress(KeyCode::D) || context.Input.IsKeyPress(KeyCode::Tab))
        {
            m_leaderboardTabIndex = (m_leaderboardTabIndex + 1) % kMiniGameCount;
            if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f, 1.05f);
        }

        const Vector2f panelSize{1340.0f * scaleX, 760.0f * scaleY};
        const Vector2f tabSize{440.0f * scaleX, 58.0f * scaleY};
        const float tabY = cy - 225.0f * scaleY;
        m_modalHoveredTab = -1;
        for (int i = 0; i < kMiniGameCount; ++i)
        {
            const Vector2f tabPos{cx + (i == 0 ? -245.0f : 245.0f) * scaleX, tabY};
            if (PointInBox(mouse, tabPos, tabSize))
            {
                m_modalHoveredTab = i;
                break;
            }
        }

        const Vector2f closePos{cx, cy + 310.0f * scaleY};
        const Vector2f closeSize{280.0f * scaleX, 58.0f * scaleY};
        m_modalCloseHovered = PointInBox(mouse, closePos, closeSize);

        if (context.Input.IsMouseButtonPress(MouseButton::Left))
        {
            if (m_modalHoveredTab >= 0)
            {
                m_leaderboardTabIndex = m_modalHoveredTab;
                if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f, 1.05f);
                return;
            }
            if (m_modalCloseHovered || !PointInBox(mouse, Vector2f{cx, cy}, panelSize))
            {
                m_showLeaderboardModal = false;
                if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f, 0.92f);
                return;
            }
        }
        return;
    }

    // Back / Cancel (Escape or Gamepad B)
    if (context.Input.IsMenuCancelTriggered())
    {
        ReturnToMenu(context);
        return;
    }

    // Open Mini-Games Leaderboard overlay via [L] or Gamepad [Y]
    if (context.Input.IsKeyPress(KeyCode::L) || context.Input.IsJoystickButtonPress(0, 3))
    {
        OpenLeaderboardModal(m_selectedIndex, context);
        return;
    }

    // Keyboard & Gamepad Horizontal Card Navigation
    if (context.Input.IsMenuLeftTriggered() || context.Input.IsGamepadLeftBumperTriggered() ||
        context.Input.IsKeyPress(KeyCode::Q) || context.Input.IsKeyPress(KeyCode::A))
    {
        m_selectedIndex = (m_selectedIndex + kMiniGameCount - 1) % kMiniGameCount;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f, 1.05f);
    }
    else if (context.Input.IsMenuRightTriggered() || context.Input.IsGamepadRightBumperTriggered() ||
             context.Input.IsKeyPress(KeyCode::D))
    {
        m_selectedIndex = (m_selectedIndex + 1) % kMiniGameCount;
        if (m_sfxClick != 0) context.Audio.PlaySfx(m_sfxClick, 55.0f, 1.05f);
    }

    // Confirm / Launch (Enter / Space / Gamepad A)
    if (context.Input.IsMenuSelectTriggered())
    {
        LaunchSelected(context);
        return;
    }

    // Mouse hover & click hit-testing in logical view space
    const Vector2f backCenter{cx - 990.0f * scaleX, cy - 615.0f * scaleY};
    const Vector2f backSize{190.0f * scaleX, 52.0f * scaleY};
    m_backHovered = PointInBox(mouse, backCenter, backSize);

    const Vector2f lbBtnCenter{cx + 595.0f * scaleX, cy - 615.0f * scaleY};
    const Vector2f lbBtnSize{265.0f * scaleX, 50.0f * scaleY};
    m_leaderboardBtnHovered = PointInBox(mouse, lbBtnCenter, lbBtnSize);

    const Vector2f cardSize{860.0f * scaleX, 820.0f * scaleY};
    const float cardSpacing = 960.0f * scaleX;
    const float firstX = cx - static_cast<float>(kMiniGameCount - 1) * (cardSpacing * 0.5f);
    const float cardY = cy + 25.0f * scaleY;

    m_hoveredIndex = -1;
    for (int i = 0; i < kMiniGameCount; ++i)
    {
        const Vector2f cardCenter{firstX + static_cast<float>(i) * cardSpacing, cardY};
        if (PointInBox(mouse, cardCenter, cardSize))
        {
            m_hoveredIndex = i;
            if (m_selectedIndex != i && context.Input.IsMouseButtonPress(MouseButton::Left))
            {
                m_selectedIndex = i;
            }
            break;
        }
    }

    if (context.Input.IsMouseButtonPress(MouseButton::Left))
    {
        if (m_backHovered)
        {
            ReturnToMenu(context);
            return;
        }
        if (m_leaderboardBtnHovered)
        {
            OpenLeaderboardModal(m_selectedIndex, context);
            return;
        }
        if (m_hoveredIndex >= 0 && m_hoveredIndex < kMiniGameCount)
        {
            m_selectedIndex = m_hoveredIndex;
            LaunchSelected(context);
            return;
        }
    }
}

void MiniGamesScene::RenderBackground(const GameContext& context, const Vector2f& viewSize) const
{
    const float cx = viewSize.X * 0.5f;
    const float cy = viewSize.Y * 0.5f;
    const float sx = viewSize.X / 2560.0f;
    const float sy = viewSize.Y / 1440.0f;

    // Deep midnight synthwave backdrop
    context.Render.DrawRectangle(viewSize.X, viewSize.Y, Transform2D{Vector2f{cx, cy}}, Color{8, 12, 24, 255});

    // Subtle ambient glows behind the 2 cartridges
    context.Render.DrawCircle(420.0f * sx, Transform2D{Vector2f{cx - 480.0f * sx, cy}}, Color{0, 180, 255, 22});
    context.Render.DrawCircle(420.0f * sx, Transform2D{Vector2f{cx + 480.0f * sx, cy}}, Color{255, 165, 45, 20});

    // Blueprint cyber grid
    const float step = 96.0f * sx;
    for (float gx = std::fmod(m_animTime * 16.0f * sx, step); gx < viewSize.X; gx += step)
    {
        context.Render.DrawLine(Vector2f{gx, 0.0f}, Vector2f{gx, viewSize.Y}, Color{22, 36, 62, 55}, 1.0f);
    }
    for (float gy = 0.0f; gy < viewSize.Y; gy += 96.0f * sy)
    {
        context.Render.DrawLine(Vector2f{0.0f, gy}, Vector2f{viewSize.X, gy}, Color{22, 36, 62, 55}, 1.0f);
    }

    // Outer cyber frame
    const float fw = viewSize.X - 80.0f * sx;
    const float fh = viewSize.Y - 70.0f * sy;
    context.Render.DrawRectangleOutline(fw, fh, Transform2D{Vector2f{cx, cy}}, Color{45, 95, 175, 215}, 2.5f);

    // Top Header Band
    context.Render.DrawRectangle(fw - 8.0f, 96.0f * sy, Transform2D{Vector2f{cx, cy - 615.0f * sy}}, Color{16, 22, 40, 245});
    context.Render.DrawLine(Vector2f{cx - fw * 0.5f + 6.0f, cy - 567.0f * sy},
                            Vector2f{cx + fw * 0.5f - 6.0f, cy - 567.0f * sy}, Color{255, 185, 65, 210}, 2.0f);

    // Top-Left < BACK button
    const Vector2f backPos{cx - 990.0f * sx, cy - 615.0f * sy};
    const Vector2f backSz{190.0f * sx, 52.0f * sy};
    const Color backCol = m_backHovered ? Color{170, 50, 65, 255} : Color{125, 35, 45, 255};
    context.Render.DrawRectangle(backSz.X, backSz.Y, Transform2D{backPos}, backCol);
    context.Render.DrawRectangleOutline(backSz.X, backSz.Y, Transform2D{backPos}, Color{255, 140, 150, 210}, 1.5f);
    context.Render.DrawText("< BACK", m_fontId, 24.0f * sy, Transform2D{backPos + Vector2f{-44.0f * sx, -15.0f * sy}}, Colors::White);

    // Header Title + Discovery Counter
    context.Render.DrawText("CH 02  //  MINI-GAMES VAULT", m_fontId, 40.0f * sy,
                            Transform2D{Vector2f{cx - 250.0f * sx, cy - 640.0f * sy}}, Color{255, 200, 75, 255});

    // Top-Right [ LEADERBOARD ] Button
    const Vector2f lbPos{cx + 595.0f * sx, cy - 615.0f * sy};
    const Vector2f lbSz{265.0f * sx, 50.0f * sy};
    const Color lbBg = m_leaderboardBtnHovered ? Color{155, 115, 28, 255} : Color{32, 42, 68, 245};
    const Color lbBorder = m_leaderboardBtnHovered ? Colors::Gold : Color{255, 195, 75, 215};
    context.Render.DrawRectangle(lbSz.X, lbSz.Y, Transform2D{lbPos}, lbBg);
    context.Render.DrawRectangleOutline(lbSz.X, lbSz.Y, Transform2D{lbPos}, lbBorder, m_leaderboardBtnHovered ? 2.4f : 1.6f);
    context.Render.DrawTextCentered("LEADERBOARD [L]", m_fontId, 23.0f * sy, Transform2D{lbPos}, Colors::Gold);

    const int unlockedCount = ProfileManager::Get().GetUnlockedMiniGameCount();
    const std::string badge = "DISCOVERED: " + std::to_string(unlockedCount) + " / " + std::to_string(kMiniGameCount);
    const Vector2f badgePos{cx + 910.0f * sx, cy - 615.0f * sy};
    context.Render.DrawRectangle(290.0f * sx, 46.0f * sy, Transform2D{badgePos}, Color{12, 18, 34, 240});
    context.Render.DrawRectangleOutline(290.0f * sx, 46.0f * sy, Transform2D{badgePos},
        (unlockedCount >= kMiniGameCount) ? Colors::Gold : Color{0, 220, 255, 180}, 1.6f);
    context.Render.DrawTextCentered(badge, m_fontId, 22.0f * sy, Transform2D{badgePos},
                                    (unlockedCount >= kMiniGameCount) ? Colors::Gold : Color{165, 230, 255, 255});

    // Bottom Navigation & Secret Code Footer
    context.Render.DrawTextCentered("ARROWS / STICK: SELECT   |   ENTER / [A]: PLAY   |   L / [Y]: LEADERBOARD   |   ESC / [B]: BACK",
                                    m_fontId, 22.0f * sy,
                                    Transform2D{Vector2f{cx, cy + 610.0f * sy}}, Color{155, 185, 225, 210});
}

void MiniGamesScene::RenderMiniPreview(const GameContext& context, MiniGameId id, const Vector2f& center, const Vector2f& size, bool unlocked) const
{
    const float halfW = size.X * 0.5f;
    const float halfH = size.Y * 0.5f;

    // Monitor dark backdrop
    context.Render.DrawRectangle(size.X, size.Y, Transform2D{center}, Color{6, 10, 20, 255});

    if (!unlocked)
    {
        // Encrypted static scanlines + glowing padlock emblem
        for (int i = 0; i < 16; ++i)
        {
            const float yOff = -halfH + (static_cast<float>(i) + 0.5f) * (size.Y / 16.0f);
            const float flicker = 0.5f + 0.5f * std::sin(m_animTime * (7.0f + static_cast<float>(i % 5)) + static_cast<float>(i) * 1.9f);
            context.Render.DrawRectangle(size.X - 12.0f, 4.0f, Transform2D{center + Vector2f{0.0f, yOff}},
                Color{95, 125, 165, static_cast<uint8_t>(18 + 38 * flicker)});
        }

        // Padlock body & shackle
        const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 3.5f);
        const Color lockCol{255, 175, 70, static_cast<uint8_t>(180 + 75 * pulse)};
        context.Render.DrawCircleOutline(34.0f, Transform2D{center + Vector2f{0.0f, -24.0f}}, lockCol, 6.0f);
        context.Render.DrawRectangle(92.0f, 72.0f, Transform2D{center + Vector2f{0.0f, 18.0f}}, Color{22, 30, 48, 255});
        context.Render.DrawRectangleOutline(92.0f, 72.0f, Transform2D{center + Vector2f{0.0f, 18.0f}}, lockCol, 4.0f);
        context.Render.DrawCircle(10.0f, Transform2D{center + Vector2f{0.0f, 12.0f}}, lockCol);
        context.Render.DrawRectangle(6.0f, 18.0f, Transform2D{center + Vector2f{0.0f, 26.0f}}, lockCol);

        context.Render.DrawText("SIGNAL ENCRYPTED", m_fontId, 24.0f,
                                Transform2D{center + Vector2f{-92.0f, halfH - 42.0f}}, Color{255, 165, 85, 220});
        return;
    }

    auto drawSpriteFit = [&](uint32_t texId, const Vector2f& p, float drawW, float drawH, float rotDeg, const Color& tint) {
        if (texId != 0)
        {
            const Vector2f sz = context.Render.GetTextureSize(texId);
            if (sz.X > 0.0f && sz.Y > 0.0f)
            {
                context.Render.DrawSprite(
                    SpriteComponent{texId, tint},
                    Transform2D{p, rotDeg, Vector2f{drawW / sz.X, drawH / sz.Y}},
                    BlendMode::Alpha);
                return;
            }
        }
        context.Render.DrawRectangle(drawW, drawH, Transform2D{p, rotDeg}, tint);
    };

    if (id == MiniGameId::SurvivorBricks)
    {
        // Authentic Survivor Bricks.io open-world arena preview with real sprites
        const float gridStep = 44.0f;
        const float scrollX = std::fmod(m_animTime * 22.0f, gridStep);
        const float scrollY = std::fmod(m_animTime * 16.0f, gridStep);
        for (float gx = -halfW + scrollX; gx < halfW; gx += gridStep)
        {
            context.Render.DrawLine(center + Vector2f{gx, -halfH}, center + Vector2f{gx, halfH}, Color{24, 48, 84, 52}, 1.0f);
        }
        for (float gy = -halfH + scrollY; gy < halfH; gy += gridStep)
        {
            context.Render.DrawLine(center + Vector2f{-halfW, gy}, center + Vector2f{halfW, gy}, Color{24, 48, 84, 52}, 1.0f);
        }

        // Player paddle maneuvering in open-world center with glowing aura
        const Vector2f pPos = center + Vector2f{std::sin(m_animTime * 1.4f) * (halfW * 0.16f), std::cos(m_animTime * 1.9f) * (halfH * 0.14f)};
        context.Render.DrawPointLight(pPos, 95.0f, Color{80, 235, 255, 165}, 0.65f, BlendMode::Add);
        drawSpriteFit(m_paddleTexId, pPos, 74.0f, 18.0f, 0.0f, Color{95, 240, 255, 255});

        // Scattered XP diamond gems on the arena floor
        for (int g = 0; g < 6; ++g)
        {
            const float gx = std::sin(static_cast<float>(g) * 2.1f + 0.5f) * (halfW * 0.68f);
            const float gy = std::cos(static_cast<float>(g) * 1.7f + 0.8f) * (halfH * 0.68f);
            const float gp = 0.75f + 0.25f * std::sin(m_animTime * 5.0f + static_cast<float>(g));
            context.Render.DrawRectangle(8.0f * gp, 8.0f * gp, Transform2D{center + Vector2f{gx, gy}, 45.0f}, Color{95, 255, 180, 230});
        }

        // Orbiting defensive balls around player paddle
        for (int o = 0; o < 2; ++o)
        {
            const float oa = m_animTime * 3.4f + static_cast<float>(o) * 3.14159265f;
            const Vector2f op = pPos + Vector2f{std::cos(oa) * 56.0f, std::sin(oa) * 56.0f};
            drawSpriteFit(m_ballTexId, op, 14.0f, 14.0f, 0.0f, Color{140, 248, 255, 255});
        }

        // Fired energy balls streaming outward from paddle
        for (int b = 0; b < 3; ++b)
        {
            const float bt = std::fmod(m_animTime * 1.7f + static_cast<float>(b) * 0.33f, 1.0f);
            const float ba = -1.1f + static_cast<float>(b) * 1.15f + std::sin(m_animTime * 0.9f) * 0.35f;
            const Vector2f shotPos = pPos + Vector2f{std::cos(ba) * bt * (halfW * 0.72f), std::sin(ba) * bt * (halfH * 0.72f)};
            if (std::abs(shotPos.X - center.X) < halfW - 10.0f && std::abs(shotPos.Y - center.Y) < halfH - 10.0f)
            {
                drawSpriteFit(m_ballTexId, shotPos, 15.0f, 15.0f, 0.0f, Colors::White);
            }
        }

        // Pursuing brick horde using authentic brick / orbital / plasma sprites
        const Color hordeCols[4] = {
            Color{255, 75, 105, 255},
            Color{255, 190, 55, 255},
            Color{185, 95, 255, 255},
            Color{85, 230, 255, 255}
        };
        for (int i = 0; i < 8; ++i)
        {
            const float ang = static_cast<float>(i) * 0.7854f + m_animTime * 0.35f;
            const float progress = std::fmod(m_animTime * 0.38f + static_cast<float>(i) * 0.19f, 1.0f);
            const float distFrac = 0.84f - progress * 0.44f;
            const Vector2f ePos{
                std::clamp(pPos.X + std::cos(ang) * (halfW * distFrac), center.X - halfW + 28.0f, center.X + halfW - 28.0f),
                std::clamp(pPos.Y + std::sin(ang) * (halfH * distFrac), center.Y - halfH + 18.0f, center.Y + halfH - 18.0f)
            };
            const uint32_t tex = (i % 4 == 0 && m_plasmaCellTexId != 0)
                ? m_plasmaCellTexId
                : ((i % 2 == 0 && m_orbitalBrickTexId != 0) ? m_orbitalBrickTexId : m_brickTexId);
            const Color tint = (tex == m_brickTexId) ? hordeCols[i % 4] : Colors::White;
            drawSpriteFit(tex, ePos, 42.0f, 20.0f, 0.0f, tint);
        }

        // Approaching Skirmisher mini-boss in upper-right quadrant
        const Vector2f bossPos = center + Vector2f{halfW * 0.56f, -halfH * 0.42f + std::sin(m_animTime * 2.4f) * 14.0f};
        context.Render.DrawPointLight(bossPos, 68.0f, Color{255, 65, 155, 190}, 0.75f, BlendMode::Add);
        drawSpriteFit(m_skirmisherTexId, bossPos, 54.0f, 54.0f, std::sin(m_animTime * 3.0f) * 8.0f, Colors::White);
    }
    else
    {
        // Authentic 4-way Crash Ball arena preview with real sprites & arena landmarks
        const float box = std::min(size.X * 0.56f, size.Y * 0.86f);
        const float hBox = box * 0.5f;
        const float pillar = box * 0.085f;

        context.Render.DrawRectangle(box, box, Transform2D{center}, Color{10, 14, 28, 255});
        context.Render.DrawCircleOutline(hBox * 0.45f, Transform2D{center}, Color{85, 165, 255, 42}, 1.5f);
        context.Render.DrawCircleOutline(hBox * 0.80f, Transform2D{center}, Color{215, 95, 255, 30}, 1.2f);

        // 4 corner pillars & colored goal boundaries
        const Vector2f corners[4] = {
            center + Vector2f{-hBox + pillar * 0.5f, -hBox + pillar * 0.5f},
            center + Vector2f{ hBox - pillar * 0.5f, -hBox + pillar * 0.5f},
            center + Vector2f{-hBox + pillar * 0.5f,  hBox - pillar * 0.5f},
            center + Vector2f{ hBox - pillar * 0.5f,  hBox - pillar * 0.5f}
        };
        for (const auto& cp : corners)
        {
            context.Render.DrawRectangle(pillar, pillar, Transform2D{cp}, Color{26, 34, 58, 255});
            context.Render.DrawRectangleOutline(pillar, pillar, Transform2D{cp}, Color{135, 175, 235, 210}, 1.4f);
        }
        const float gSpan = hBox - pillar;
        context.Render.DrawLine(center + Vector2f{-gSpan,  hBox}, center + Vector2f{gSpan,  hBox}, Color{0, 235, 255, 180}, 3.0f);
        context.Render.DrawLine(center + Vector2f{-gSpan, -hBox}, center + Vector2f{gSpan, -hBox}, Color{255, 75, 105, 180}, 3.0f);
        context.Render.DrawLine(center + Vector2f{-hBox, -gSpan}, center + Vector2f{-hBox, gSpan}, Color{75, 245, 145, 180}, 3.0f);
        context.Render.DrawLine(center + Vector2f{ hBox, -gSpan}, center + Vector2f{ hBox, gSpan}, Color{230, 85, 255, 180}, 3.0f);

        // Inner arena brick clusters using real brick & plasma cell sprites
        const Vector2f brickOffsets[4] = {
            Vector2f{-hBox * 0.42f, -hBox * 0.42f},
            Vector2f{ hBox * 0.42f, -hBox * 0.42f},
            Vector2f{-hBox * 0.42f,  hBox * 0.42f},
            Vector2f{ hBox * 0.42f,  hBox * 0.42f}
        };
        const Color brTints[4] = {
            Color{85, 225, 255, 255},
            Color{255, 175, 65, 255},
            Color{95, 245, 155, 255},
            Color{225, 95, 255, 255}
        };
        for (int b = 0; b < 4; ++b)
        {
            const uint32_t tex = (b % 2 == 0) ? m_brickTexId : m_plasmaCellTexId;
            drawSpriteFit(tex, center + brickOffsets[b], 30.0f, 15.0f, 0.0f, (tex == m_brickTexId) ? brTints[b] : Colors::White);
        }

        // Rotating giant central hex bumper (space_bumper_hex.png)
        const float bp = 1.0f + 0.06f * std::sin(m_animTime * 6.0f);
        context.Render.DrawPointLight(center, 66.0f, Color{225, 90, 255, 210}, 0.75f, BlendMode::Add);
        drawSpriteFit(m_centerBumperTexId, center, 56.0f * bp, 56.0f * bp, m_animTime * 28.0f, Color{235, 215, 255, 255});

        // 4 Orbiting mobile bumper nodes
        for (int m = 0; m < 4; ++m)
        {
            const float ma = m_animTime * 1.15f + static_cast<float>(m) * 1.5707963f;
            const Vector2f mp = center + Vector2f{std::cos(ma) * (hBox * 0.54f), std::sin(ma) * (hBox * 0.54f)};
            drawSpriteFit(m_mobileBumperTexId, mp, 20.0f, 20.0f, -m_animTime * 48.0f, brTints[m]);
        }

        // Roaming chaos disrupter drone
        const uint32_t dTex = m_droneFrames[static_cast<size_t>(static_cast<int>(m_animTime * 9.0f) % 4)];
        const Vector2f dp = center + Vector2f{std::cos(m_animTime * 1.8f) * (hBox * 0.34f), std::sin(m_animTime * 2.5f) * (hBox * 0.34f)};
        drawSpriteFit(dTex, dp, 24.0f, 24.0f, std::sin(m_animTime * 4.0f) * 10.0f, Colors::White);

        // 4 real paddle sprites sliding on all 4 sides
        const float slide = std::sin(m_animTime * 2.6f) * (hBox * 0.45f);
        drawSpriteFit(m_paddleTexId, center + Vector2f{slide, hBox - 13.0f}, 60.0f, 13.0f, 0.0f, Color{0, 235, 255, 255});
        drawSpriteFit(m_paddleTexId, center + Vector2f{-slide * 0.8f, -hBox + 13.0f}, 60.0f, 13.0f, 0.0f, Color{255, 75, 105, 255});
        drawSpriteFit(m_paddleTexId, center + Vector2f{-hBox + 13.0f, slide * 0.7f}, 60.0f, 13.0f, 90.0f, Color{75, 245, 145, 255});
        drawSpriteFit(m_paddleTexId, center + Vector2f{hBox - 13.0f, -slide * 0.6f}, 60.0f, 13.0f, 90.0f, Color{230, 85, 255, 255});

        // 2 bouncing arena balls (standard + emerald life ball)
        const Vector2f b1 = center + Vector2f{std::cos(m_animTime * 3.1f) * (hBox * 0.64f), std::sin(m_animTime * 4.3f) * (hBox * 0.64f)};
        const Vector2f b2 = center + Vector2f{std::sin(m_animTime * 3.7f) * (hBox * 0.56f), std::cos(m_animTime * 2.9f) * (hBox * 0.56f)};
        drawSpriteFit(m_ballTexId, b1, 14.0f, 14.0f, 0.0f, Colors::White);
        drawSpriteFit(m_ballTexId, b2, 14.0f, 14.0f, 0.0f, Color{95, 255, 165, 255});
    }

    context.Render.DrawRectangleOutline(size.X, size.Y, Transform2D{center}, Color{55, 95, 165, 220}, 2.0f);
}

void MiniGamesScene::RenderCard(const GameContext& context, int index, const Vector2f& center, const Vector2f& size, bool isSelected, bool isHovered) const
{
    const auto& entry = m_entries[static_cast<size_t>(index)];
    const bool unlocked = ProfileManager::Get().IsMiniGameUnlocked(entry.Id);
    const float shakeT = m_lockedShakeTimers[static_cast<size_t>(index)];
    const float shakeX = (shakeT > 0.0f) ? std::sin(shakeT * 55.0f) * 14.0f * (shakeT / 0.42f) : 0.0f;

    const float sc = m_cardScales[static_cast<size_t>(index)];
    const Vector2f drawCenter{center.X + shakeX, center.Y};
    const float w = size.X * sc;
    const float h = size.Y * sc;
    const float sx = size.X / 860.0f;
    const float sy = size.Y / 820.0f;

    const Color accent = unlocked ? entry.AccentColor : Color{165, 115, 75, 255};
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 5.0f);

    // Card drop shadow & main chassis
    context.Render.DrawRectangle(w + 10.0f, h + 10.0f, Transform2D{drawCenter + Vector2f{0.0f, 8.0f}}, Color{0, 0, 0, 175});
    context.Render.DrawRectangle(w, h, Transform2D{drawCenter}, isSelected ? Color{20, 30, 52, 248} : Color{14, 20, 36, 238});
    context.Render.DrawRectangle(w - 6.0f, 8.0f * sy, Transform2D{drawCenter + Vector2f{0.0f, -h * 0.5f + 5.0f * sy}}, accent);

    // Outer highlight border
    const Color borderCol = isSelected
        ? Color{255, 215, 70, static_cast<uint8_t>(205 + 50 * pulse)}
        : (isHovered ? Color{140, 210, 255, 220} : Color{45, 72, 118, 200});
    context.Render.DrawRectangleOutline(w, h, Transform2D{drawCenter}, borderCol, isSelected ? 3.5f : 1.8f);

    // Header Title + Subtitle + Top #1 Record Pill (when unlocked)
    const std::string title = unlocked ? entry.UnlockedTitle : "???";
    const std::string subtitle = unlocked ? entry.UnlockedSubtitle : entry.LockedSlotLabel;
    context.Render.DrawText(title, m_fontId, 42.0f * sy,
                            Transform2D{drawCenter + Vector2f{-w * 0.43f, -h * 0.44f}}, unlocked ? Colors::White : Color{255, 195, 115, 255});
    context.Render.DrawText(subtitle, m_fontId, 20.0f * sy,
                            Transform2D{drawCenter + Vector2f{-w * 0.43f, -h * 0.36f}}, accent);

    if (unlocked)
    {
        const LeaderboardCategory cat = (entry.Id == MiniGameId::SurvivorBricks)
            ? LeaderboardCategory::SurvivorBricks
            : LeaderboardCategory::CrashBall;
        const auto& board = m_leaderboard.GetEntries(cat);
        const bool hasTop = (!board.empty() && board[0].Name != "---");
        const std::string recLabel = hasTop
            ? ("TOP #1: " + board[0].Name + " - " + std::to_string(board[0].Score))
            : "TOP #1: NO RECORD";
        const Vector2f pillPos{drawCenter.X + w * 0.25f, drawCenter.Y - h * 0.385f};
        const Vector2f pillSz{w * 0.35f, 40.0f * sy};
        context.Render.DrawRectangle(pillSz.X, pillSz.Y, Transform2D{pillPos}, Color{12, 18, 34, 235});
        context.Render.DrawRectangleOutline(pillSz.X, pillSz.Y, Transform2D{pillPos},
                                            hasTop ? Color{255, 205, 65, 210} : Color{80, 110, 155, 160}, 1.5f);
        context.Render.DrawTextCentered(recLabel, m_fontId, 18.0f * sy, Transform2D{pillPos},
                                        hasTop ? Colors::Gold : Color{145, 170, 205, 210});
    }

    // Animated Live Mini-Preview Monitor
    const Vector2f prevCenter{drawCenter.X, drawCenter.Y - h * 0.08f};
    const Vector2f prevSize{w * 0.86f, h * 0.44f};
    RenderMiniPreview(context, entry.Id, prevCenter, prevSize, unlocked);

    // Description / Cryptic Hint Telemetry Box
    const Vector2f infoCenter{drawCenter.X, drawCenter.Y + h * 0.24f};
    const Vector2f infoSize{w * 0.86f, h * 0.14f};
    context.Render.DrawRectangle(infoSize.X, infoSize.Y, Transform2D{infoCenter}, Color{10, 16, 30, 238});
    context.Render.DrawRectangle(5.0f, infoSize.Y - 8.0f, Transform2D{infoCenter + Vector2f{-infoSize.X * 0.5f + 3.5f, 0.0f}}, accent);
    context.Render.DrawRectangleOutline(infoSize.X, infoSize.Y, Transform2D{infoCenter}, Color{accent.r, accent.g, accent.b, 130}, 1.3f);

    const std::string mainCopy = unlocked ? entry.UnlockedDescription : entry.CrypticHint;
    context.Render.DrawText(mainCopy, m_bodyFontId, 17.0f * sy,
                            Transform2D{infoCenter + Vector2f{-infoSize.X * 0.46f, -34.0f * sy}},
                            unlocked ? Color{215, 232, 255, 255} : Color{255, 210, 145, 240});
    if (unlocked)
    {
        context.Render.DrawText(entry.ControlsHint, m_fontId, 19.0f * sy,
                                Transform2D{infoCenter + Vector2f{-infoSize.X * 0.46f, 12.0f * sy}}, Color{125, 235, 255, 235});
    }
    else
    {
        context.Render.DrawText("UNLOCK VIA OPTIONS -> CHEATS", m_fontId, 19.0f * sy,
                                Transform2D{infoCenter + Vector2f{-infoSize.X * 0.46f, 12.0f * sy}}, Color{175, 195, 225, 200});
    }

    // Bottom Chamfered CTA Button (PLAY / LOCKED)
    const Vector2f ctaPos{drawCenter.X, drawCenter.Y + h * 0.40f};
    const float ctaW = 360.0f * sx;
    const float ctaH = 74.0f * sy;
    const Color ctaTint = unlocked
        ? Color{65, 235, 130, static_cast<uint8_t>(215 + 40 * pulse)}
        : Color{150, 95, 85, 200};
    if (m_btnTexId != 0)
    {
        SpriteComponent btnSpr{m_btnTexId, ctaTint};
        context.Render.DrawSprite(btnSpr, Transform2D{ctaPos, 0.0f, Vector2f{ctaW / 512.0f, ctaH / 168.0f}});
    }
    else
    {
        context.Render.DrawRectangle(ctaW, ctaH, Transform2D{ctaPos}, ctaTint);
    }

    const std::string ctaLabel = unlocked ? "PLAY MINI-GAME" : "LOCKED";
    const float textOffsetX = unlocked ? -88.0f * sx : -38.0f * sx;
    context.Render.DrawText(ctaLabel, m_fontId, 28.0f * sy,
                            Transform2D{ctaPos + Vector2f{textOffsetX, -17.0f * sy}},
                            unlocked ? Colors::White : Color{255, 190, 145, 240});
}

void MiniGamesScene::OnRender(GameContext& context)
{
    context.Render.ResetCamera();
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float cx = viewSize.X * 0.5f;
    const float cy = viewSize.Y * 0.5f;
    const float sx = viewSize.X / 2560.0f;
    const float sy = viewSize.Y / 1440.0f;

    RenderBackground(context, viewSize);

    const Vector2f cardSize{860.0f * sx, 820.0f * sy};
    const float cardSpacing = 960.0f * sx;
    const float firstX = cx - static_cast<float>(kMiniGameCount - 1) * (cardSpacing * 0.5f);
    const float cardY = cy + 25.0f * sy;

    for (int i = 0; i < kMiniGameCount; ++i)
    {
        const Vector2f cardCenter{firstX + static_cast<float>(i) * cardSpacing, cardY};
        RenderCard(context, i, cardCenter, cardSize, i == m_selectedIndex, i == m_hoveredIndex);
    }

    if (m_showLeaderboardModal)
    {
        RenderLeaderboardModal(context, viewSize);
    }
}

void MiniGamesScene::RenderLeaderboardModal(const GameContext& context, const Vector2f& viewSize) const
{
    const float cx = viewSize.X * 0.5f;
    const float cy = viewSize.Y * 0.5f;
    const float sx = viewSize.X / 2560.0f;
    const float sy = viewSize.Y / 1440.0f;

    // Dim full-screen modal backdrop
    context.Render.DrawRectangle(viewSize.X, viewSize.Y, Transform2D{Vector2f{cx, cy}}, Color{4, 6, 16, 215});

    const float pw = 1340.0f * sx;
    const float ph = 760.0f * sy;
    const bool isSurvivor = (m_leaderboardTabIndex == 0);
    const MiniGameId activeId = isSurvivor ? MiniGameId::SurvivorBricks : MiniGameId::CrashBall;
    const bool isUnlocked = ProfileManager::Get().IsMiniGameUnlocked(activeId);
    const Color accent = !isUnlocked
        ? Color{215, 155, 85, 255}
        : (isSurvivor ? Color{85, 245, 200, 255} : Color{255, 195, 65, 255});

    context.Render.DrawRectangle(pw + 12.0f, ph + 12.0f, Transform2D{Vector2f{cx, cy + 6.0f}}, Color{0, 0, 0, 185});
    context.Render.DrawRectangle(pw, ph, Transform2D{Vector2f{cx, cy}}, Color{10, 15, 28, 250});
    context.Render.DrawRectangleOutline(pw, ph, Transform2D{Vector2f{cx, cy}}, accent, 3.0f);

    // Header Title
    context.Render.DrawTextCentered("MINI-GAMES LEADERBOARD", m_fontId, 46.0f * sy,
                                    Transform2D{Vector2f{cx, cy - 315.0f * sy}}, accent);

    // Two Mode Tabs (spoiler-free "???" when locked)
    const Vector2f tabSz{440.0f * sx, 58.0f * sy};
    const float tabY = cy - 225.0f * sy;
    for (int i = 0; i < kMiniGameCount; ++i)
    {
        const MiniGameId mgId = (i == 0) ? MiniGameId::SurvivorBricks : MiniGameId::CrashBall;
        const bool tabUnl = ProfileManager::Get().IsMiniGameUnlocked(mgId);
        const bool active = (i == m_leaderboardTabIndex);
        const bool hovered = (i == m_modalHoveredTab);
        const Vector2f tPos{cx + (i == 0 ? -245.0f : 245.0f) * sx, tabY};

        Color bg = Color{22, 30, 50, 240};
        if (active)
        {
            bg = !tabUnl ? Color{115, 78, 42, 255} : (i == 0 ? Color{22, 130, 115, 255} : Color{175, 100, 25, 255});
        }
        else if (hovered)
        {
            bg = Color{38, 52, 82, 245};
        }
        const Color border = active ? Colors::White : (hovered ? Color{155, 215, 255, 225} : Color{60, 82, 122, 200});
        context.Render.DrawRectangle(tabSz.X, tabSz.Y, Transform2D{tPos}, bg);
        context.Render.DrawRectangleOutline(tabSz.X, tabSz.Y, Transform2D{tPos}, border, active ? 2.8f : 1.6f);

        const std::string label = tabUnl ? m_entries[static_cast<size_t>(i)].UnlockedTitle : "???  (LOCKED)";
        context.Render.DrawTextCentered(label, m_fontId, 26.0f * sy, Transform2D{tPos},
                                        active ? Colors::White : (tabUnl ? Color{185, 210, 238, 225} : Color{220, 175, 120, 210}));
    }

    // Accent Divider
    context.Render.DrawLine(Vector2f{cx - 580.0f * sx, cy - 170.0f * sy},
                            Vector2f{cx + 580.0f * sx, cy - 170.0f * sy}, accent, 2.5f);

    if (!isUnlocked)
    {
        context.Render.DrawTextCentered("ENCRYPTED LEADERBOARD", m_fontId, 42.0f * sy,
                                        Transform2D{Vector2f{cx, cy - 20.0f * sy}}, Color{255, 195, 110, 245});
        context.Render.DrawTextCentered("Discover this secret mini-game via OPTIONS -> CHEATS to unlock its rankings.",
                                        m_bodyFontId, 22.0f * sy,
                                        Transform2D{Vector2f{cx, cy + 45.0f * sy}}, Color{195, 212, 235, 225});
    }
    else
    {
        const LeaderboardCategory cat = isSurvivor ? LeaderboardCategory::SurvivorBricks : LeaderboardCategory::CrashBall;
        const auto& entries = m_leaderboard.GetEntries(cat);
        const int playerBestIdx = m_leaderboard.FindPlayerRankIndex(ProfileManager::Get().GetUsername(), cat);

        const float colX[5] = {
            cx - 520.0f * sx,
            cx - 260.0f * sx,
            cx +  40.0f * sx,
            cx + 250.0f * sx,
            cx + 465.0f * sx
        };
        const char* headers[5] = {
            "RANK",
            "PLAYER",
            isSurvivor ? "LVL" : "RESULT",
            "SCORE",
            isSurvivor ? "TIME / KILLS" : "TIME"
        };
        for (int c = 0; c < 5; ++c)
        {
            context.Render.DrawTextCentered(headers[c], m_fontId, 24.0f * sy,
                                            Transform2D{Vector2f{colX[c], cy - 130.0f * sy}}, accent);
        }

        for (size_t i = 0; i < LeaderboardManager::MAX_ENTRIES; ++i)
        {
            const float ry = cy - 66.0f * sy + static_cast<float>(i) * 68.0f * sy;
            const bool has = (i < entries.size() && entries[i].Name != "---");
            const bool isMe = has && (static_cast<int>(i) == playerBestIdx);

            const Color rowBg = isMe
                ? (isSurvivor ? Color{20, 88, 76, 235} : Color{96, 66, 20, 235})
                : ((i % 2 == 0) ? Color{18, 25, 42, 205} : Color{24, 34, 56, 205});
            context.Render.DrawRectangle(1160.0f * sx, 56.0f * sy, Transform2D{Vector2f{cx, ry}}, rowBg);
            if (isMe)
            {
                context.Render.DrawRectangleOutline(1160.0f * sx, 56.0f * sy, Transform2D{Vector2f{cx, ry}}, Color{105, 255, 205, 225}, 2.0f);
            }

            Color col = (i == 0) ? Colors::Gold
                      : (i == 1 ? Color{225, 232, 248, 255}
                      : (i == 2 ? Color{220, 148, 84, 255} : Color{185, 198, 220, 255}));
            if (!has) col = Color{110, 122, 145, 180};
            else if (isMe) col = Color{105, 255, 205, 255};

            context.Render.DrawTextCentered("#" + std::to_string(i + 1), m_fontId, 28.0f * sy, Transform2D{Vector2f{colX[0], ry}}, col);
            context.Render.DrawTextCentered(has ? entries[i].Name : "---", m_fontId, 27.0f * sy, Transform2D{Vector2f{colX[1], ry}}, col);
            context.Render.DrawTextCentered(has ? std::to_string(entries[i].Score) : "0", m_fontId, 28.0f * sy, Transform2D{Vector2f{colX[3], ry}}, col);

            if (isSurvivor)
            {
                const std::string lvlStr = has ? ("LVL " + std::to_string(std::max(1, entries[i].Level))) : "---";
                const std::string metStr = has
                    ? (LeaderboardManager::FormatSurvivalTime(entries[i].SurvivalTime) + "  " + std::to_string(entries[i].Kills) + " KO")
                    : "--:--  0 KO";
                context.Render.DrawTextCentered(lvlStr, m_fontId, 25.0f * sy, Transform2D{Vector2f{colX[2], ry}}, has ? Color{110, 255, 200, 255} : col);
                context.Render.DrawTextCentered(metStr, m_fontId, 23.0f * sy, Transform2D{Vector2f{colX[4], ry}}, has ? Color{165, 240, 255, 255} : col);
            }
            else
            {
                const std::string resStr = has
                    ? (entries[i].Won
                        ? ("WIN (" + std::to_string(entries[i].Eliminations) + "/3)")
                        : ("KO (" + std::to_string(entries[i].Eliminations) + "/3)"))
                    : "---";
                const Color resCol = !has ? col : (entries[i].Won ? Color{95, 255, 175, 255} : Color{255, 175, 95, 245});
                const std::string timeStr = has ? LeaderboardManager::FormatSurvivalTime(entries[i].SurvivalTime) : "--:--";
                context.Render.DrawTextCentered(resStr, m_fontId, 25.0f * sy, Transform2D{Vector2f{colX[2], ry}}, resCol);
                context.Render.DrawTextCentered(timeStr, m_fontId, 24.0f * sy, Transform2D{Vector2f{colX[4], ry}}, has ? Color{255, 225, 140, 255} : col);
            }
        }
    }

    // Bottom [ CLOSE ] Button
    const Vector2f closePos{cx, cy + 310.0f * sy};
    const Vector2f closeSz{280.0f * sx, 58.0f * sy};
    context.Render.DrawRectangle(closeSz.X, closeSz.Y, Transform2D{closePos},
                                 m_modalCloseHovered ? Color{155, 48, 62, 255} : Color{110, 32, 42, 255});
    context.Render.DrawRectangleOutline(closeSz.X, closeSz.Y, Transform2D{closePos},
                                        m_modalCloseHovered ? Colors::White : Color{255, 130, 145, 215}, 2.0f);
    context.Render.DrawTextCentered("[ CLOSE ]", m_fontId, 28.0f * sy, Transform2D{closePos}, Colors::White);
}
