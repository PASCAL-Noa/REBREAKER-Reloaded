#include "Scenes/StoryMapScene.h"
#include "Scenes/StoryScene.h"
#include "Scenes/MenuScene.h"
#include "Story/StoryData.h"
#include "Story/StoryCampaignManager.h"
#include "Story/StoryResultsState.h"
#include "Core/GameContext.h"
#include "Core/SceneManager.h"
#include "Core/InputManager.h"
#include "Graphics/Renderer.h"
#include "Resources/ResourceManager.h"
#include "AudioMixer.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/SpriteComponent.h"
#include "Data/Vertex.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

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
}

float StoryMapScene::EaseOutCubic(float t) noexcept
{
    const float c = std::clamp(t, 0.0f, 1.0f);
    const float inv = 1.0f - c;
    return 1.0f - inv * inv * inv;
}

void StoryMapScene::OnInit(GameContext& context)
{
    DefaultScene::OnInit(context);
    mp_context = &context;

    m_fontId = context.Resources.LoadResource("Resources/font/vt323.ttf");
    m_bodyFontId = context.Resources.LoadResource("Resources/font/arial.ttf");
    if (m_bodyFontId == 0)
    {
        m_bodyFontId = m_fontId;
    }

    m_clickSfxId = context.Resources.LoadResource("Resources/audio/sfx/ui_click.wav");
    if (m_clickSfxId == 0)
    {
        m_clickSfxId = context.Resources.LoadResource("Resources/audio/sfx/paddle_hit.wav");
    }
    m_confirmSfxId = context.Resources.LoadResource("Resources/audio/sfx/intro_start_confirm.wav");
    if (m_confirmSfxId == 0)
    {
        m_confirmSfxId = m_clickSfxId;
    }
    m_hoverSfxId = context.Resources.LoadResource("Resources/audio/sfx/ui_hover.wav");
    m_lockedSfxId = context.Resources.LoadResource("Resources/audio/sfx/ball_hit.wav");
    m_drawerSfxId = context.Resources.LoadResource("Resources/audio/sfx/countdown_whoosh.wav");

    // Load bespoke Story Mode UI sprites
    m_uiDrawerFrameTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_drawer_frame.png");
    m_uiBtnPrimaryTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_btn_primary.png");
    m_uiBtnPrimaryHoverTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_btn_primary_hover.png");
    m_uiBtnSecondaryTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_btn_secondary.png");
    m_uiBtnSecondaryHoverTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_btn_secondary_hover.png");
    m_uiStarFilledTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_star_filled.png");
    m_uiStarEmptyTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_star_empty.png");
    m_uiNodeLockedTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_node_locked.png");
    m_uiNodeAvailTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_node_available.png");
    m_uiNodeClearedTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_node_cleared.png");
    m_uiNodeBossTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_node_boss.png");
    m_uiBadgePerfectTexId = context.Resources.LoadResource("Resources/sprite/ui/story/story_badge_perfect.png");

    auto& campaign = StoryCampaignManager::Get();
    campaign.LoadFromPrefs();

    const int newlyCleared = campaign.ConsumeRecentlyClearedNode();
    const int newlyUnlocked = campaign.ConsumeRecentlyUnlockedNode();
    m_clearCelebrationNodeIndex = newlyCleared;
    m_clearCelebrationTimer = (newlyCleared >= 0) ? 3.2f : 0.0f;
    m_clearSparklesSpawned = false;
    m_mapSparkles.clear();

    if (newlyUnlocked >= 0)
    {
        m_unlockCelebrationNodeIndex = newlyUnlocked;
        m_unlockCelebrationTimer = 3.8f;
        m_selectedNodeIndex = newlyUnlocked;
        campaign.SetSelectedNodeIndex(newlyUnlocked);
    }
    else if (newlyCleared >= 0)
    {
        m_selectedNodeIndex = newlyCleared;
        campaign.SetSelectedNodeIndex(newlyCleared);
    }
    else
    {
        m_selectedNodeIndex = campaign.GetSelectedNodeIndex();
    }

    const int nodeCount = std::max(1, campaign.GetNodeCount());
    m_selectedNodeIndex = std::clamp(m_selectedNodeIndex, 0, nodeCount - 1);
    m_drawerNodeIndex = m_selectedNodeIndex;
    m_drawerOpen = false;
    m_drawerProgress = 0.0f;
    m_drawerFocusedButton = 0;
    m_drawerSwitchFlash = 0.0f;

    m_hoveredNodeIndex = -1;
    m_headerBackHovered = false;
    m_playHovered = false;
    m_drawerBackHovered = false;
    m_lockedShakeTimer = 0.0f;
    m_animTime = 0.0f;

    context.Audio.ResetMusicPitch();
    context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 0.8f, AudioMixer::kNominalMusicLevel, true);

    InitStarfield(context);
}

void StoryMapScene::OnDestroy(GameContext& context)
{
    DefaultScene::OnDestroy(context);
}

void StoryMapScene::InitStarfield(const GameContext& context)
{
    m_stars.clear();
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    m_stars.reserve(70);
    for (int i = 0; i < 70; ++i)
    {
        StarParticle s;
        s.X = static_cast<float>(std::rand() % std::max(1, static_cast<int>(viewSize.X)));
        s.Y = static_cast<float>(std::rand() % std::max(1, static_cast<int>(viewSize.Y)));
        s.Speed = 8.0f + static_cast<float>(std::rand() % 22);
        s.Size = (i % 5 == 0) ? 3.5f : 2.0f;
        s.Alpha = 45.0f + static_cast<float>(std::rand() % 85);
        s.TwinkleFreq = 1.0f + static_cast<float>(std::rand() % 25) * 0.1f;
        m_stars.push_back(s);
    }
}

void StoryMapScene::UpdateStarfield(float dt, const GameContext& context)
{
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    m_gridOffset = std::fmod(m_gridOffset + dt * 14.0f, 80.0f);

    for (auto& s : m_stars)
    {
        s.X -= s.Speed * dt * 0.4f;
        s.Y += s.Speed * dt * 0.1f;
        if (s.X < -6.0f) s.X = viewSize.X + 6.0f;
        if (s.Y > viewSize.Y + 6.0f) s.Y = -6.0f;
    }
}

StoryMapScene::RectBox StoryMapScene::ComputeHeaderBackButtonRect(const Vector2f& viewSize) const noexcept
{
    const float marginX = std::max(64.0f, viewSize.X * 0.032f);
    const float btnW = 195.0f;
    const float btnH = 68.0f;
    return RectBox{marginX + btnW * 0.5f, 76.0f, btnW, btnH};
}

StoryMapScene::RectBox StoryMapScene::ComputeMapRect(const Vector2f& viewSize) const noexcept
{
    const float marginX = std::max(64.0f, viewSize.X * 0.032f);
    const float topY = 160.0f;
    const float bottomY = viewSize.Y - 64.0f;
    const float w = std::max(640.0f, viewSize.X - marginX * 2.0f);
    const float h = std::max(420.0f, bottomY - topY);
    return RectBox{viewSize.X * 0.5f, topY + h * 0.5f, w, h};
}

StoryMapScene::RectBox StoryMapScene::ComputeDrawerRect(const Vector2f& viewSize, float easedT) const noexcept
{
    const float drawerW = std::clamp(viewSize.X * 0.34f, 680.0f, 920.0f);
    const float marginRight = 40.0f;
    const float marginY = 42.0f;
    const float drawerH = std::max(600.0f, viewSize.Y - marginY * 2.0f);
    const float openCenterX = viewSize.X - marginRight - drawerW * 0.5f;
    const float closedCenterX = viewSize.X + drawerW * 0.5f + 48.0f;
    const float cx = closedCenterX + (openCenterX - closedCenterX) * easedT;
    return RectBox{cx, viewSize.Y * 0.5f, drawerW, drawerH};
}

StoryMapScene::RectBox StoryMapScene::ComputeDrawerPlayButtonRect(const RectBox& drawerRect) const noexcept
{
    const float padX = 48.0f;
    const float btnW = drawerRect.W - padX * 2.0f;
    const float btnH = 88.0f;
    const float bottomY = drawerRect.Y + drawerRect.H * 0.5f;
    return RectBox{drawerRect.X, bottomY - 178.0f, btnW, btnH};
}

StoryMapScene::RectBox StoryMapScene::ComputeDrawerBackButtonRect(const RectBox& drawerRect) const noexcept
{
    const float padX = 48.0f;
    const float btnW = drawerRect.W - padX * 2.0f;
    const float btnH = 74.0f;
    const float bottomY = drawerRect.Y + drawerRect.H * 0.5f;
    return RectBox{drawerRect.X, bottomY - 76.0f, btnW, btnH};
}

Vector2f StoryMapScene::ComputeNodeScreenPos(int nodeIndex, const RectBox& mapRect) const
{
    const auto& nodes = StoryData::GetCampaignNodes();
    if (nodeIndex < 0 || nodeIndex >= static_cast<int>(nodes.size()))
    {
        return Vector2f{mapRect.X, mapRect.Y};
    }

    const Vector2f norm = nodes[static_cast<size_t>(nodeIndex)].MapNormalizedPos;
    const float left = mapRect.X - mapRect.W * 0.5f;
    const float top = mapRect.Y - mapRect.H * 0.5f + 135.0f;
    const float usableH = std::max(280.0f, mapRect.H - 255.0f);

    return Vector2f{
        left + norm.X * mapRect.W,
        top + norm.Y * usableH
    };
}

void StoryMapScene::OpenDrawer(int nodeIndex, GameContext& context)
{
    const auto& nodes = StoryData::GetCampaignNodes();
    if (nodes.empty()) return;

    const int clampedIdx = std::clamp(nodeIndex, 0, static_cast<int>(nodes.size()) - 1);
    const bool wasClosed = !m_drawerOpen;

    m_selectedNodeIndex = clampedIdx;
    m_drawerNodeIndex = clampedIdx;
    m_drawerOpen = true;
    m_drawerFocusedButton = StoryCampaignManager::Get().IsNodeUnlocked(clampedIdx) ? 0 : 1;
    m_drawerSwitchFlash = 1.0f;
    StoryCampaignManager::Get().SetSelectedNodeIndex(clampedIdx);

    if (wasClosed && m_drawerSfxId != 0)
    {
        context.Audio.PlaySfx(m_drawerSfxId, 34.0f, 1.25f);
    }
    if (m_clickSfxId != 0)
    {
        context.Audio.PlaySfx(m_clickSfxId, 60.0f, 1.05f);
    }
}

void StoryMapScene::CloseDrawer(GameContext& context)
{
    if (!m_drawerOpen) return;
    m_drawerOpen = false;
    m_playHovered = false;
    m_drawerBackHovered = false;

    if (m_clickSfxId != 0)
    {
        context.Audio.PlaySfx(m_clickSfxId, 52.0f, 0.9f);
    }
}

void StoryMapScene::DeploySelectedNode(GameContext& context)
{
    auto& campaign = StoryCampaignManager::Get();
    const int targetIndex = m_drawerOpen ? m_drawerNodeIndex : m_selectedNodeIndex;
    if (!campaign.IsNodeUnlocked(targetIndex))
    {
        m_lockedShakeTimer = 0.35f;
        if (m_lockedSfxId != 0)
        {
            context.Audio.PlaySfx(m_lockedSfxId, 60.0f, 0.55f);
        }
        return;
    }

    if (m_confirmSfxId != 0)
    {
        context.Audio.PlaySfx(m_confirmSfxId, 72.0f, 1.02f);
    }

    campaign.SetSelectedNodeIndex(targetIndex);
    StoryScene::SetLaunchNodeIndex(targetIndex);
    context.Scenes.LoadSceneWithTransition<StoryScene>(SceneTransitionType::StaticSnow, 0.6f);
}

void StoryMapScene::ReturnToMenu(GameContext& context)
{
    if (m_clickSfxId != 0)
    {
        context.Audio.PlaySfx(m_clickSfxId, 68.0f);
    }
    context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 0.8f, AudioMixer::kNominalMusicLevel, true);
    MenuScene::SetReturnWithDezoom(true);
    context.Scenes.LoadSceneWithTransition<MenuScene>(SceneTransitionType::StaticSnow, 0.6f);
}

void StoryMapScene::SpawnMapSparkles(const Vector2f& center, const Color& tint, int count)
{
    for (int i = 0; i < count; ++i)
    {
        const float angle = (static_cast<float>(i) / static_cast<float>(std::max(1, count))) * 2.0f * kPi +
                            static_cast<float>(std::rand() % 18) * 0.02f;
        const float speed = 90.0f + static_cast<float>(std::rand() % 140);
        MapSparkle sp{};
        sp.Pos = center;
        sp.Vel = Vector2f{std::cos(angle) * speed, std::sin(angle) * speed};
        sp.MaxLife = 0.65f + static_cast<float>(std::rand() % 35) * 0.01f;
        sp.Life = sp.MaxLife;
        sp.Size = 3.5f + static_cast<float>(std::rand() % 4);
        sp.Tint = (i % 3 == 0) ? Colors::White : tint;
        m_mapSparkles.push_back(sp);
    }
}

void StoryMapScene::OnUpdate(float dt, GameContext& context)
{
    DefaultScene::OnUpdate(dt, context);
    mp_context = &context;
    m_animTime += dt;

    // Spawn celebratory sparkles on just-cleared / newly-unlocked nodes once view is ready
    if (!m_clearSparklesSpawned && (m_clearCelebrationNodeIndex >= 0 || m_unlockCelebrationNodeIndex >= 0))
    {
        m_clearSparklesSpawned = true;
        const RectBox mapRect = ComputeMapRect(context.Render.GetLogicalViewSize());
        if (m_clearCelebrationNodeIndex >= 0)
        {
            SpawnMapSparkles(ComputeNodeScreenPos(m_clearCelebrationNodeIndex, mapRect), Color{72, 235, 160, 255}, 18);
        }
        if (m_unlockCelebrationNodeIndex >= 0)
        {
            SpawnMapSparkles(ComputeNodeScreenPos(m_unlockCelebrationNodeIndex, mapRect), Color{255, 224, 88, 255}, 18);
        }
    }

    for (auto it = m_mapSparkles.begin(); it != m_mapSparkles.end(); )
    {
        it->Pos += it->Vel * dt;
        it->Vel *= std::max(0.0f, 1.0f - dt * 2.4f);
        it->Life -= dt;
        if (it->Life <= 0.0f) it = m_mapSparkles.erase(it);
        else ++it;
    }

    // Smooth drawer slide-in / slide-out
    if (m_drawerOpen)
    {
        m_drawerProgress = std::min(1.0f, m_drawerProgress + dt * 5.2f);
    }
    else
    {
        m_drawerProgress = std::max(0.0f, m_drawerProgress - dt * 6.0f);
    }

    if (m_drawerSwitchFlash > 0.0f)
    {
        m_drawerSwitchFlash = std::max(0.0f, m_drawerSwitchFlash - dt * 4.5f);
    }
    if (m_clearCelebrationTimer > 0.0f)
    {
        m_clearCelebrationTimer = std::max(0.0f, m_clearCelebrationTimer - dt);
        if (m_clearCelebrationTimer <= 0.0f)
        {
            m_clearCelebrationNodeIndex = -1;
        }
    }
    if (m_unlockCelebrationTimer > 0.0f)
    {
        m_unlockCelebrationTimer = std::max(0.0f, m_unlockCelebrationTimer - dt);
        if (m_unlockCelebrationTimer <= 0.0f)
        {
            m_unlockCelebrationNodeIndex = -1;
        }
    }
    if (m_lockedShakeTimer > 0.0f)
    {
        m_lockedShakeTimer = std::max(0.0f, m_lockedShakeTimer - dt);
    }

    UpdateStarfield(dt, context);

    auto& campaign = StoryCampaignManager::Get();
    const auto& nodes = StoryData::GetCampaignNodes();
    const int nodeCount = static_cast<int>(nodes.size());
    if (nodeCount <= 0)
    {
        return;
    }

    // Escape / Gamepad B: close drawer if open, otherwise return to Main Menu
    if (context.Input.IsMenuCancelTriggered() || context.Input.IsJoystickButtonPress(0, 1))
    {
        if (m_drawerOpen)
        {
            CloseDrawer(context);
        }
        else
        {
            ReturnToMenu(context);
        }
        return;
    }

    // Keyboard & Gamepad navigation
    if (m_drawerOpen)
    {
        if (context.Input.IsKeyPress(KeyCode::Up) || context.Input.IsKeyPress(KeyCode::W) ||
            context.Input.IsKeyPress(KeyCode::Down) || context.Input.IsKeyPress(KeyCode::S) ||
            context.Input.IsKeyPress(KeyCode::Tab))
        {
            m_drawerFocusedButton = (m_drawerFocusedButton == 0) ? 1 : 0;
            if (m_hoverSfxId != 0) context.Audio.PlaySfx(m_hoverSfxId, 42.0f, 1.08f);
        }
        else if (context.Input.IsKeyPress(KeyCode::Left) || context.Input.IsKeyPress(KeyCode::A) ||
                 context.Input.IsJoystickButtonPress(0, 4) || context.Input.IsJoystickButtonPress(0, 100))
        {
            if (m_drawerNodeIndex > 0)
            {
                OpenDrawer(m_drawerNodeIndex - 1, context);
            }
        }
        else if (context.Input.IsKeyPress(KeyCode::Right) || context.Input.IsKeyPress(KeyCode::D) ||
                 context.Input.IsJoystickButtonPress(0, 5) || context.Input.IsJoystickButtonPress(0, 101))
        {
            if (m_drawerNodeIndex + 1 < nodeCount)
            {
                OpenDrawer(m_drawerNodeIndex + 1, context);
            }
        }

        if (context.Input.IsKeyPress(KeyCode::Enter) || context.Input.IsKeyPress(KeyCode::Space) ||
            context.Input.IsJoystickButtonPress(0, 0))
        {
            if (m_drawerFocusedButton == 0)
            {
                DeploySelectedNode(context);
            }
            else
            {
                CloseDrawer(context);
            }
            return;
        }
    }
    else
    {
        const int prevSelection = m_selectedNodeIndex;
        if (context.Input.IsKeyPress(KeyCode::Left) || context.Input.IsKeyPress(KeyCode::A) ||
            context.Input.IsJoystickButtonPress(0, 4) || context.Input.IsJoystickButtonPress(0, 100))
        {
            m_selectedNodeIndex = std::max(0, m_selectedNodeIndex - 1);
        }
        else if (context.Input.IsKeyPress(KeyCode::Right) || context.Input.IsKeyPress(KeyCode::D) ||
                 context.Input.IsJoystickButtonPress(0, 5) || context.Input.IsJoystickButtonPress(0, 101))
        {
            m_selectedNodeIndex = std::min(nodeCount - 1, m_selectedNodeIndex + 1);
        }
        else if (context.Input.IsKeyPress(KeyCode::Up) || context.Input.IsKeyPress(KeyCode::W))
        {
            m_selectedNodeIndex = std::max(0, m_selectedNodeIndex - 3);
        }
        else if (context.Input.IsKeyPress(KeyCode::Down) || context.Input.IsKeyPress(KeyCode::S))
        {
            m_selectedNodeIndex = std::min(nodeCount - 1, m_selectedNodeIndex + 3);
        }

        if (m_selectedNodeIndex != prevSelection)
        {
            campaign.SetSelectedNodeIndex(m_selectedNodeIndex);
            if (m_hoverSfxId != 0)
            {
                context.Audio.PlaySfx(m_hoverSfxId, 46.0f, 1.0f + static_cast<float>(m_selectedNodeIndex) * 0.03f);
            }
        }

        if (context.Input.IsKeyPress(KeyCode::Enter) || context.Input.IsKeyPress(KeyCode::Space) ||
            context.Input.IsJoystickButtonPress(0, 0))
        {
            OpenDrawer(m_selectedNodeIndex, context);
            return;
        }
    }

    // Mouse interaction
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float easedT = EaseOutCubic(m_drawerProgress);
    const RectBox mapBackBtn = ComputeHeaderBackButtonRect(viewSize);
    const RectBox mapRect = ComputeMapRect(viewSize);
    const RectBox drawerRect = ComputeDrawerRect(viewSize, easedT);
    const RectBox playBtn = ComputeDrawerPlayButtonRect(drawerRect);
    const RectBox drawerBackBtn = ComputeDrawerBackButtonRect(drawerRect);

    auto [mx, my] = context.Input.GetMousePosition();
    const Vector2f mousePos{mx, my};
    const bool mouseClicked = context.Input.IsMouseButtonPress(MouseButton::Left);
    const bool mouseOverDrawer = m_drawerOpen && drawerRect.Contains(mousePos);

    // Drawer button hover states
    const bool prevPlayHover = m_playHovered;
    const bool prevDrawerBackHover = m_drawerBackHovered;
    m_playHovered = mouseOverDrawer && playBtn.Contains(mousePos);
    m_drawerBackHovered = mouseOverDrawer && drawerBackBtn.Contains(mousePos);

    if (m_playHovered) m_drawerFocusedButton = 0;
    else if (m_drawerBackHovered) m_drawerFocusedButton = 1;

    if (((m_playHovered && !prevPlayHover) || (m_drawerBackHovered && !prevDrawerBackHover)) && m_hoverSfxId != 0)
    {
        context.Audio.PlaySfx(m_hoverSfxId, 42.0f, 1.12f);
    }

    // Top-left BACK button hover (only when cursor isn't over drawer)
    const bool prevHeaderBackHover = m_headerBackHovered;
    m_headerBackHovered = !mouseOverDrawer && mapBackBtn.Contains(mousePos);
    if (m_headerBackHovered && !prevHeaderBackHover && m_hoverSfxId != 0)
    {
        context.Audio.PlaySfx(m_hoverSfxId, 42.0f, 1.05f);
    }

    // Map node hover (blocked only under the drawer panel itself so players can still click other visible nodes!)
    const int prevHover = m_hoveredNodeIndex;
    m_hoveredNodeIndex = -1;
    if (!mouseOverDrawer)
    {
        for (int i = 0; i < nodeCount; ++i)
        {
            const Vector2f pos = ComputeNodeScreenPos(i, mapRect);
            const float hitRadius = nodes[static_cast<size_t>(i)].IsBossNode ? 66.0f : 52.0f;
            const float dx = mousePos.X - pos.X;
            const float dy = mousePos.Y - pos.Y;
            if ((dx * dx + dy * dy) <= (hitRadius * hitRadius))
            {
                m_hoveredNodeIndex = i;
                break;
            }
        }
    }

    if (m_hoveredNodeIndex >= 0 && m_hoveredNodeIndex != prevHover && m_hoverSfxId != 0)
    {
        context.Audio.PlaySfx(m_hoverSfxId, 42.0f, 1.04f);
    }

    // Mouse Clicks
    if (mouseClicked)
    {
        if (mouseOverDrawer)
        {
            if (m_playHovered)
            {
                DeploySelectedNode(context);
                return;
            }
            if (m_drawerBackHovered)
            {
                CloseDrawer(context);
                return;
            }
        }
        else if (m_hoveredNodeIndex >= 0)
        {
            if (m_drawerOpen && m_hoveredNodeIndex == m_drawerNodeIndex &&
                campaign.IsNodeUnlocked(m_hoveredNodeIndex))
            {
                DeploySelectedNode(context);
                return;
            }
            OpenDrawer(m_hoveredNodeIndex, context);
            return;
        }
        else if (m_headerBackHovered)
        {
            if (m_drawerOpen)
            {
                CloseDrawer(context);
            }
            else
            {
                ReturnToMenu(context);
            }
            return;
        }
        else if (m_drawerOpen)
        {
            // Click on backdrop outside drawer closes it smoothly
            CloseDrawer(context);
            return;
        }
    }
}

void StoryMapScene::OnRender(GameContext& context)
{
    context.Render.ResetCamera();

    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float easedT = EaseOutCubic(m_drawerProgress);
    const RectBox mapBackBtn = ComputeHeaderBackButtonRect(viewSize);
    const RectBox mapRect = ComputeMapRect(viewSize);

    RenderBackground(context);
    RenderHeader(context, mapBackBtn);
    RenderWorldRegions(context, mapRect);
    RenderPaths(context, mapRect);
    RenderNodes(context, mapRect);

    if (m_drawerProgress > 0.002f)
    {
        // Soft dim scrim over map to lift contrast of the slide-in detail card
        context.Render.DrawRectangle(viewSize.X, viewSize.Y,
                                     Transform2D{Vector2f{viewSize.X * 0.5f, viewSize.Y * 0.5f}},
                                     Color{5, 8, 16, static_cast<uint8_t>(110.0f * easedT)});

        const RectBox drawerRect = ComputeDrawerRect(viewSize, easedT);
        const RectBox playBtn = ComputeDrawerPlayButtonRect(drawerRect);
        const RectBox drawerBackBtn = ComputeDrawerBackButtonRect(drawerRect);
        RenderDetailDrawer(context, drawerRect, playBtn, drawerBackBtn, easedT);
    }

    DefaultScene::OnRender(context);
}

void StoryMapScene::RenderBackground(const GameContext& context) const
{
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const auto& nodes = StoryData::GetCampaignNodes();
    const int activeIdx = m_drawerOpen ? m_drawerNodeIndex : m_selectedNodeIndex;
    const int selChapter = (activeIdx >= 0 && activeIdx < static_cast<int>(nodes.size()))
                               ? nodes[static_cast<size_t>(activeIdx)].ChapterIndex
                               : 0;
    const auto& theme = StoryData::GetThemeForChapter(selChapter);

    // Clean, high-contrast midnight canvas
    context.Render.DrawRectangle(viewSize.X, viewSize.Y,
                                 Transform2D{Vector2f{viewSize.X * 0.5f, viewSize.Y * 0.5f}},
                                 Color{9, 12, 22, 255});

    // Very subtle grid lines (low opacity so UI stays ultra-clean)
    const Color gridCol = WithAlpha(theme.PrimaryAccent, 12);
    for (float x = m_gridOffset; x < viewSize.X; x += 80.0f)
    {
        context.Render.DrawLine(Vector2f{x, 0.0f}, Vector2f{x, viewSize.Y}, gridCol, 1.0f);
    }
    for (float y = m_gridOffset; y < viewSize.Y; y += 80.0f)
    {
        context.Render.DrawLine(Vector2f{0.0f, y}, Vector2f{viewSize.X, y}, gridCol, 1.0f);
    }

    // Subtle parallax stars
    for (const auto& s : m_stars)
    {
        const float twinkle = 0.55f + 0.45f * std::sin(m_animTime * s.TwinkleFreq + s.X * 0.02f);
        const uint8_t a = static_cast<uint8_t>(std::clamp(s.Alpha * twinkle, 20.0f, 150.0f));
        context.Render.DrawRectangle(s.Size, s.Size, Transform2D{Vector2f{s.X, s.Y}}, Color{205, 224, 248, a});
    }
}

void StoryMapScene::RenderHeader(const GameContext& context, const RectBox& mapBackBtn) const
{
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const auto& nodes = StoryData::GetCampaignNodes();
    const int activeIdx = m_drawerOpen ? m_drawerNodeIndex : m_selectedNodeIndex;
    const int selChapter = (activeIdx >= 0 && activeIdx < static_cast<int>(nodes.size()))
                               ? nodes[static_cast<size_t>(activeIdx)].ChapterIndex
                               : 0;
    const auto& theme = StoryData::GetThemeForChapter(selChapter);
    const auto& campaign = StoryCampaignManager::Get();
    const float marginX = std::max(64.0f, viewSize.X * 0.032f);

    // Top-left BACK button (clean, high-contrast)
    const Color backBg = m_headerBackHovered ? Color{34, 48, 76, 250} : Color{18, 25, 42, 245};
    const Color backBorder = m_headerBackHovered ? Colors::White : WithAlpha(theme.PrimaryAccent, 180);
    context.Render.DrawRectangle(mapBackBtn.W, mapBackBtn.H,
                                 Transform2D{Vector2f{mapBackBtn.X, mapBackBtn.Y + 4.0f}}, Color{3, 5, 10, 175});
    context.Render.DrawRectangle(mapBackBtn.W, mapBackBtn.H,
                                 Transform2D{Vector2f{mapBackBtn.X, mapBackBtn.Y}}, backBg);
    context.Render.DrawRectangleOutline(mapBackBtn.W, mapBackBtn.H,
                                        Transform2D{Vector2f{mapBackBtn.X, mapBackBtn.Y}}, backBorder, 2.2f);
    DrawLeftChevron(context, Vector2f{mapBackBtn.X - 46.0f, mapBackBtn.Y}, 1.0f, Colors::White);
    context.Render.DrawTextCentered("BACK", m_fontId, 38.0f,
                                    Transform2D{Vector2f{mapBackBtn.X + 12.0f, mapBackBtn.Y - 2.0f}},
                                    Colors::White);

    // Main title next to BACK button
    const float titleX = mapBackBtn.X + mapBackBtn.W * 0.5f + 42.0f;
    context.Render.DrawText("STORY CAMPAIGN", m_fontId, 68.0f,
                            Transform2D{Vector2f{titleX, 34.0f}},
                            Color{245, 250, 255, 255});

    // Compact progression badges + overall campaign completion bar on top-right
    const float badgeY = 76.0f;
    const float badgeH = 56.0f;
    const std::string starsStr = std::to_string(campaign.GetTotalStars()) + " / " + std::to_string(campaign.GetMaxStars());
    const float starsW = 190.0f;
    const float starsCX = viewSize.X - marginX - starsW * 0.5f;
    context.Render.DrawRectangle(starsW, badgeH, Transform2D{Vector2f{starsCX, badgeY}}, Color{18, 25, 42, 245});
    context.Render.DrawRectangleOutline(starsW, badgeH, Transform2D{Vector2f{starsCX, badgeY}}, Color{255, 212, 72, 195}, 2.0f);
    DrawStarShape(context, Vector2f{starsCX - 54.0f, badgeY}, 15.0f, Color{255, 215, 65, 255}, Color{255, 245, 175, 255});
    context.Render.DrawTextCentered(starsStr, m_fontId, 36.0f,
                                    Transform2D{Vector2f{starsCX + 18.0f, badgeY - 2.0f}},
                                    Color{255, 238, 170, 255});

    const std::string stageStr = "STAGES  " + std::to_string(campaign.GetTotalClearedCount()) + " / " + std::to_string(campaign.GetNodeCount());
    const float stagesW = 248.0f;
    const float stagesCX = starsCX - starsW * 0.5f - 20.0f - stagesW * 0.5f;
    context.Render.DrawRectangle(stagesW, badgeH, Transform2D{Vector2f{stagesCX, badgeY}}, Color{18, 25, 42, 245});
    context.Render.DrawRectangleOutline(stagesW, badgeH, Transform2D{Vector2f{stagesCX, badgeY}}, WithAlpha(theme.PrimaryAccent, 180), 2.0f);
    context.Render.DrawTextCentered(stageStr, m_fontId, 34.0f,
                                    Transform2D{Vector2f{stagesCX, badgeY - 2.0f}},
                                    Color{232, 242, 255, 255});

    // Overall campaign completion bar (shows instant % mastery)
    const float pct = campaign.GetCampaignCompletionRatio();
    const int pctInt = static_cast<int>(std::round(pct * 100.0f));
    const float progW = 270.0f;
    const float progCX = stagesCX - stagesW * 0.5f - 24.0f - progW * 0.5f;
    context.Render.DrawRectangle(progW, badgeH, Transform2D{Vector2f{progCX, badgeY}}, Color{18, 25, 42, 245});
    context.Render.DrawRectangleOutline(progW, badgeH, Transform2D{Vector2f{progCX, badgeY}},
                                        pctInt >= 100 ? Color{255, 215, 72, 225} : WithAlpha(theme.PrimaryAccent, 145), 1.8f);
    context.Render.DrawText("PROGRESS", m_bodyFontId, 16.0f,
                            Transform2D{Vector2f{progCX - progW * 0.5f + 16.0f, badgeY - 20.0f}},
                            Color{174, 194, 224, 240});
    const std::string pctStr = std::to_string(pctInt) + "%";
    const Vector2f pctSz = context.Render.GetTextSize(pctStr, m_fontId, 26.0f);
    context.Render.DrawText(pctStr, m_fontId, 26.0f,
                            Transform2D{Vector2f{progCX + progW * 0.5f - pctSz.X - 16.0f, badgeY - 24.0f}},
                            pctInt >= 100 ? Color{255, 224, 92, 255} : Colors::White);
    const float barTrackW = progW - 32.0f;
    const float barY = badgeY + 12.0f;
    context.Render.DrawRectangle(barTrackW, 10.0f, Transform2D{Vector2f{progCX, barY}}, Color{10, 14, 24, 240});
    if (pct > 0.005f)
    {
        const float fillW = barTrackW * pct;
        context.Render.DrawRectangle(fillW, 10.0f,
                                     Transform2D{Vector2f{progCX - barTrackW * 0.5f + fillW * 0.5f, barY}},
                                     pctInt >= 100 ? Color{255, 215, 72, 255} : theme.PrimaryAccent);
    }

    // Crisp accent rule separating header from map
    context.Render.DrawRectangle(viewSize.X - marginX * 2.0f, 3.0f,
                                 Transform2D{Vector2f{viewSize.X * 0.5f, 132.0f}},
                                 WithAlpha(theme.PrimaryAccent, 185));
}

void StoryMapScene::RenderWorldRegions(const GameContext& context, const RectBox& mapRect) const
{
    const auto& themes = StoryData::GetChapterThemes();
    const auto& nodes = StoryData::GetCampaignNodes();
    const auto& campaign = StoryCampaignManager::Get();

    const int activeIdx = m_drawerOpen ? m_drawerNodeIndex : m_selectedNodeIndex;
    const int selectedChapter = (activeIdx >= 0 && activeIdx < static_cast<int>(nodes.size()))
                                    ? nodes[static_cast<size_t>(activeIdx)].ChapterIndex
                                    : 0;

    const float mapLeft = mapRect.X - mapRect.W * 0.5f;
    const float mapTop = mapRect.Y - mapRect.H * 0.5f;
    const float sectorGap = 20.0f;
    const int sectorCount = static_cast<int>(themes.size());
    const float availW = mapRect.W - sectorGap * static_cast<float>(std::max(0, sectorCount - 1));
    const float sectorWeights[3] = {0.52f, 0.24f, 0.24f};

    float curLeft = mapLeft;
    for (int i = 0; i < sectorCount; ++i)
    {
        const auto& t = themes[static_cast<size_t>(i)];
        const float sectorW = (sectorCount == 3) ? (availW * sectorWeights[i]) : (availW / static_cast<float>(std::max(1, sectorCount)));
        const float cx = curLeft + sectorW * 0.5f;
        curLeft += sectorW + sectorGap;
        const bool isFocused = (i == selectedChapter);

        // Subtle shadow behind sector panel
        context.Render.DrawRectangle(sectorW, mapRect.H, Transform2D{Vector2f{cx, mapRect.Y + 6.0f}}, Color{3, 5, 10, 145});

        // Clean high-contrast sector backdrop
        const Color bg = isFocused ? Color{16, 22, 36, 238} : Color{13, 17, 29, 228};
        context.Render.DrawRectangle(sectorW, mapRect.H, Transform2D{Vector2f{cx, mapRect.Y}}, bg);

        // Soft world-tinted top glow band
        const Color tintOverlay = WithAlpha(t.RegionBackdrop, isFocused ? 95 : 55);
        context.Render.DrawRectangle(sectorW - 4.0f, mapRect.H - 4.0f, Transform2D{Vector2f{cx, mapRect.Y}}, tintOverlay);

        // Sector Header Band
        const float headerH = 88.0f;
        const float headerCY = mapTop + headerH * 0.5f;
        context.Render.DrawRectangle(sectorW - 4.0f, headerH, Transform2D{Vector2f{cx, headerCY}},
                                     ScaleColor(t.PrimaryAccent, isFocused ? 0.22f : 0.13f, 240));
        context.Render.DrawRectangle(sectorW - 4.0f, 3.0f, Transform2D{Vector2f{cx, mapTop + headerH}},
                                     WithAlpha(t.PrimaryAccent, isFocused ? 220 : 100));

        // Chapter label + sector name (clear visual hierarchy)
        const float leftPad = cx - sectorW * 0.5f + 28.0f;
        context.Render.DrawText(t.ChapterLabel, m_bodyFontId, 20.0f,
                                Transform2D{Vector2f{leftPad, mapTop + 12.0f}},
                                isFocused ? t.PrimaryAccent : ScaleColor(t.PrimaryAccent, 0.85f, 230));
        context.Render.DrawText(t.SectorName, m_fontId, 44.0f,
                                Transform2D{Vector2f{leftPad, mapTop + 34.0f}},
                                Colors::White);

        // Sector clear progress pill + star mastery on top-right
        const int chCleared = campaign.GetChapterClearedCount(i);
        const int chTotal = campaign.GetChapterNodeCount(i);
        const int chStars = campaign.GetChapterStars(i);
        const int chMaxStars = std::max(1, campaign.GetChapterMaxStars(i));
        const bool chPerfect = campaign.IsChapterPerfect(i);
        const bool allCleared = (chCleared >= chTotal);

        const std::string clearStr = chPerfect ? "100%" : (std::to_string(chCleared) + " / " + std::to_string(chTotal));
        const float pillW = chPerfect ? 104.0f : 92.0f;
        const float pillH = 42.0f;
        const float pillCX = cx + sectorW * 0.5f - 28.0f - pillW * 0.5f;
        context.Render.DrawRectangle(pillW, pillH, Transform2D{Vector2f{pillCX, headerCY - 2.0f}},
                                     chPerfect ? Color{62, 50, 14, 245} : (allCleared ? Color{22, 46, 40, 238} : Color{12, 17, 28, 225}));
        context.Render.DrawRectangleOutline(pillW, pillH, Transform2D{Vector2f{pillCX, headerCY - 2.0f}},
                                            chPerfect ? Color{255, 218, 72, 250} : (allCleared ? Color{72, 224, 152, 230} : WithAlpha(t.PrimaryAccent, 130)), 2.0f);
        context.Render.DrawTextCentered(clearStr, m_fontId, 32.0f,
                                        Transform2D{Vector2f{pillCX, headerCY - 4.0f}},
                                        chPerfect ? Color{255, 230, 100, 255} : (allCleared ? Color{110, 245, 180, 255} : Color{218, 230, 248, 245}));

        // Sector star count beside clear pill
        const float starBadgeCX = pillCX - pillW * 0.5f - 66.0f;
        DrawStarShape(context, Vector2f{starBadgeCX - 28.0f, headerCY - 2.0f}, 12.0f,
                      chStars > 0 ? Color{255, 215, 65, 255} : Color{45, 56, 78, 210},
                      chStars > 0 ? Color{255, 245, 175, 255} : Color{95, 110, 140, 210});
        context.Render.DrawTextCentered(std::to_string(chStars) + "/" + std::to_string(chMaxStars), m_fontId, 30.0f,
                                        Transform2D{Vector2f{starBadgeCX + 12.0f, headerCY - 4.0f}},
                                        chStars > 0 ? Color{255, 234, 155, 255} : Color{155, 168, 195, 225});

        // Sleek chapter mastery bar along bottom of sector header
        const float chRatio = static_cast<float>(chStars) / static_cast<float>(chMaxStars);
        if (chRatio > 0.005f)
        {
            const float fillW = (sectorW - 4.0f) * chRatio;
            context.Render.DrawRectangle(fillW, 5.0f,
                                         Transform2D{Vector2f{(cx - sectorW * 0.5f + 2.0f) + fillW * 0.5f, mapTop + headerH - 1.0f}},
                                         chPerfect ? Color{255, 218, 72, 255} : t.PrimaryAccent);
        }

        // Sector border
        const Color borderCol = isFocused ? WithAlpha(t.PrimaryAccent, 225) : WithAlpha(t.PrimaryAccent, 85);
        context.Render.DrawRectangleOutline(sectorW, mapRect.H, Transform2D{Vector2f{cx, mapRect.Y}}, borderCol, isFocused ? 2.8f : 1.6f);
    }
}

void StoryMapScene::RenderPaths(const GameContext& context, const RectBox& mapRect) const
{
    const auto& nodes = StoryData::GetCampaignNodes();
    const auto& campaign = StoryCampaignManager::Get();

    for (size_t i = 0; i + 1 < nodes.size(); ++i)
    {
        const Vector2f p1 = ComputeNodeScreenPos(static_cast<int>(i), mapRect);
        const Vector2f p2 = ComputeNodeScreenPos(static_cast<int>(i + 1), mapRect);
        const bool fromCleared = campaign.IsNodeCleared(static_cast<int>(i));
        const bool toUnlocked = campaign.IsNodeUnlocked(static_cast<int>(i + 1));

        const auto& destTheme = StoryData::GetThemeForChapter(nodes[i + 1].ChapterIndex);

        if (fromCleared)
        {
            context.Render.DrawLine(p1, p2, WithAlpha(destTheme.PrimaryAccent, 75), 14.0f);
            context.Render.DrawLine(p1, p2, WithAlpha(destTheme.PrimaryAccent, 240), 5.0f);

            const float t = std::fmod(m_animTime * 0.55f + static_cast<float>(i) * 0.23f, 1.0f);
            const Vector2f pulsePos{p1.X + (p2.X - p1.X) * t, p1.Y + (p2.Y - p1.Y) * t};
            context.Render.DrawCircle(8.0f, Transform2D{pulsePos}, Color{255, 255, 255, 235});
        }
        else if (toUnlocked)
        {
            context.Render.DrawLine(p1, p2, WithAlpha(destTheme.PrimaryAccent, 145), 4.0f);
        }
        else
        {
            const int segments = 9;
            for (int s = 0; s < segments; s += 2)
            {
                const float t0 = static_cast<float>(s) / static_cast<float>(segments);
                const float t1 = static_cast<float>(std::min(s + 1, segments)) / static_cast<float>(segments);
                const Vector2f a{p1.X + (p2.X - p1.X) * t0, p1.Y + (p2.Y - p1.Y) * t0};
                const Vector2f b{p1.X + (p2.X - p1.X) * t1, p1.Y + (p2.Y - p1.Y) * t1};
                context.Render.DrawLine(a, b, Color{98, 112, 140, 150}, 3.5f);
            }
        }
    }
}

void StoryMapScene::DrawDiamondShape(const GameContext& context, const Vector2f& center, float radius,
                                     const Color& fillCol, const Color& borderCol, float borderThickness) const
{
    const Vector2f top{center.X, center.Y - radius};
    const Vector2f right{center.X + radius, center.Y};
    const Vector2f bottom{center.X, center.Y + radius};
    const Vector2f left{center.X - radius, center.Y};

    std::vector<Vertex> tris = {
        Vertex{top.X, top.Y, fillCol, 0.0f, 0.0f},
        Vertex{right.X, right.Y, fillCol, 0.0f, 0.0f},
        Vertex{bottom.X, bottom.Y, fillCol, 0.0f, 0.0f},
        Vertex{top.X, top.Y, fillCol, 0.0f, 0.0f},
        Vertex{bottom.X, bottom.Y, fillCol, 0.0f, 0.0f},
        Vertex{left.X, left.Y, fillCol, 0.0f, 0.0f}
    };
    context.Render.DrawVertices(tris, PrimitiveType::Triangles);

    context.Render.DrawLine(top, right, borderCol, borderThickness);
    context.Render.DrawLine(right, bottom, borderCol, borderThickness);
    context.Render.DrawLine(bottom, left, borderCol, borderThickness);
    context.Render.DrawLine(left, top, borderCol, borderThickness);
}

void StoryMapScene::DrawStarShape(const GameContext& context, const Vector2f& center, float outerRadius,
                                  const Color& fillCol, const Color& outlineCol) const
{
    const bool isFilled = (fillCol.r > 120 || fillCol.g > 120);
    const uint32_t starTex = isFilled ? m_uiStarFilledTexId : m_uiStarEmptyTexId;
    if (starTex != 0)
    {
        const float scale = (outerRadius * 2.55f) / 128.0f;
        SpriteComponent sp{starTex, Colors::White};
        context.Render.DrawSprite(sp, Transform2D{center, 0.0f, Vector2f{scale, scale}}, BlendMode::Alpha);
        return;
    }

    const float innerRadius = outerRadius * 0.45f;
    Vector2f pts[10];
    for (int i = 0; i < 10; ++i)
    {
        const float angle = -kPi * 0.5f + static_cast<float>(i) * (kPi / 5.0f);
        const float r = (i % 2 == 0) ? outerRadius : innerRadius;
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

    for (int i = 0; i < 10; ++i)
    {
        context.Render.DrawLine(pts[i], pts[(i + 1) % 10], outlineCol, 1.8f);
    }
}

void StoryMapScene::DrawPadlockIcon(const GameContext& context, const Vector2f& center, float scale, const Color& color) const
{
    const float bodyW = 24.0f * scale;
    const float bodyH = 19.0f * scale;
    context.Render.DrawRectangle(bodyW, bodyH, Transform2D{Vector2f{center.X, center.Y + 6.0f * scale}}, color);
    context.Render.DrawCircleOutline(8.5f * scale, Transform2D{Vector2f{center.X, center.Y - 5.0f * scale}}, color, 3.2f * scale);
}

void StoryMapScene::DrawCheckmarkIcon(const GameContext& context, const Vector2f& center, float scale, const Color& color) const
{
    const Vector2f p1{center.X - 8.5f * scale, center.Y + 0.5f * scale};
    const Vector2f p2{center.X - 2.0f * scale, center.Y + 7.0f * scale};
    const Vector2f p3{center.X + 9.5f * scale, center.Y - 6.5f * scale};
    context.Render.DrawLine(p1, p2, color, 3.2f * scale);
    context.Render.DrawLine(p2, p3, color, 3.2f * scale);
}

void StoryMapScene::DrawLeftChevron(const GameContext& context, const Vector2f& center, float scale, const Color& color) const
{
    const Vector2f top{center.X + 6.0f * scale, center.Y - 10.0f * scale};
    const Vector2f mid{center.X - 5.0f * scale, center.Y};
    const Vector2f bot{center.X + 6.0f * scale, center.Y + 10.0f * scale};
    context.Render.DrawLine(top, mid, color, 3.0f * scale);
    context.Render.DrawLine(mid, bot, color, 3.0f * scale);
}

void StoryMapScene::RenderNodes(const GameContext& context, const RectBox& mapRect) const
{
    const auto& nodes = StoryData::GetCampaignNodes();
    const auto& campaign = StoryCampaignManager::Get();
    const int activeIdx = m_drawerOpen ? m_drawerNodeIndex : m_selectedNodeIndex;
    const int lastClearedIdx = campaign.GetLastClearedNodeIndex();
    const int highestUnlockedIdx = campaign.GetHighestUnlockedNodeIndex();

    for (int i = 0; i < static_cast<int>(nodes.size()); ++i)
    {
        const auto& node = nodes[static_cast<size_t>(i)];
        const auto& theme = StoryData::GetThemeForChapter(node.ChapterIndex);
        const StoryNodeStatus status = campaign.GetNodeStatus(i);
        const bool isSelected = (i == activeIdx);
        const bool isHovered = (i == m_hoveredNodeIndex);
        const int stars = campaign.GetNodeStars(i);
        const bool isPerfect = campaign.IsNodePerfect(i);
        const bool isLastCleared = (i == lastClearedIdx);
        const bool isFrontierNext = (status == StoryNodeStatus::Available && i == highestUnlockedIdx);

        Vector2f pos = ComputeNodeScreenPos(i, mapRect);
        if (isSelected && m_lockedShakeTimer > 0.0f)
        {
            pos.X += std::sin(m_lockedShakeTimer * 55.0f) * 10.0f;
        }

        const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 4.2f + static_cast<float>(i) * 0.7f);
        const float hoverBoost = isHovered ? 4.0f : 0.0f;
        const float baseRadius = (node.ChapterIndex == 0 ? (node.IsBossNode ? 44.0f : 32.0f) : (node.IsBossNode ? 52.0f : 40.0f)) + hoverBoost;

        // Just-cleared celebratory double shockwave rings
        if (i == m_clearCelebrationNodeIndex && m_clearCelebrationTimer > 0.0f)
        {
            const float wave = std::fmod(m_animTime * 1.6f, 1.0f);
            const float ringR = baseRadius + 10.0f + wave * 78.0f;
            const uint8_t ringA = static_cast<uint8_t>((1.0f - wave) * 240.0f);
            context.Render.DrawCircleOutline(ringR, Transform2D{pos}, Color{72, 235, 160, ringA}, 5.0f);
        }

        // Newly unlocked celebratory expanding beacon ring
        if (i == m_unlockCelebrationNodeIndex && m_unlockCelebrationTimer > 0.0f)
        {
            const float wave = std::fmod(m_animTime * 1.45f, 1.0f);
            const float ringR = baseRadius + 14.0f + wave * 74.0f;
            const uint8_t ringA = static_cast<uint8_t>((1.0f - wave) * 245.0f);
            context.Render.DrawCircleOutline(ringR, Transform2D{pos}, Color{255, 225, 88, ringA}, 4.8f);
        }

        // 100% Completed (3/3 Stars) golden radiant halo
        if (isPerfect)
        {
            const float goldHaloR = baseRadius + 11.0f + pulse * 3.5f;
            context.Render.DrawCircleOutline(goldHaloR, Transform2D{pos},
                                             Color{255, 218, 72, static_cast<uint8_t>(165 + pulse * 80)}, 3.0f);
        }
        // Last Completed Node subtle emerald-cyan beacon ring
        else if (isLastCleared)
        {
            const float lastHaloR = baseRadius + 10.0f + pulse * 5.0f;
            context.Render.DrawCircleOutline(lastHaloR, Transform2D{pos},
                                             Color{72, 232, 165, static_cast<uint8_t>(120 + pulse * 95)}, 2.8f);
        }

        // Available pulse aura
        if (status == StoryNodeStatus::Available)
        {
            const float auraR = baseRadius + 10.0f + pulse * 10.0f;
            const uint8_t auraA = static_cast<uint8_t>(100.0f + pulse * 115.0f);
            context.Render.DrawCircleOutline(auraR, Transform2D{pos}, WithAlpha(theme.PrimaryAccent, auraA), 3.4f);
        }

        Color fillCol{18, 24, 38, 248};
        Color borderCol{92, 106, 134, 220};
        Color codeCol{165, 178, 205, 230};

        if (status == StoryNodeStatus::Cleared)
        {
            fillCol = node.IsBossNode ? ScaleColor(theme.SecondaryAccent, 0.50f, 250) : ScaleColor(theme.PrimaryAccent, 0.38f, 250);
            borderCol = node.IsBossNode ? Color{255, 215, 75, 255} : theme.PrimaryAccent;
            codeCol = Colors::White;
        }
        else if (status == StoryNodeStatus::Available)
        {
            fillCol = Color{22, 34, 56, 252};
            borderCol = node.IsBossNode ? Color{255, 95, 105, 255} : theme.PrimaryAccent;
            codeCol = Colors::White;
        }

        if (isHovered && !isSelected)
        {
            borderCol = Colors::White;
        }

        // Bespoke Hexagonal/Octagonal Sci-Fi Node Medallion
        const uint32_t nodeTex = (status == StoryNodeStatus::Locked) ? m_uiNodeLockedTexId
                                 : (node.IsBossNode ? m_uiNodeBossTexId
                                    : (status == StoryNodeStatus::Cleared ? m_uiNodeClearedTexId : m_uiNodeAvailTexId));
        if (nodeTex != 0)
        {
            const float medScale = (baseRadius * 2.85f) / 160.0f;
            const Color medTint = isSelected ? Colors::White
                                  : (isHovered ? Color{240, 248, 255, 255} : Color{225, 232, 245, 245});
            SpriteComponent sp{nodeTex, medTint};
            context.Render.DrawSprite(sp, Transform2D{pos, 0.0f, Vector2f{medScale, medScale}}, BlendMode::Alpha);
        }
        else if (node.IsBossNode)
        {
            DrawDiamondShape(context, Vector2f{pos.X, pos.Y + 6.0f}, baseRadius + 2.0f, Color{3, 5, 10, 160}, Color{0, 0, 0, 0}, 0.0f);
            DrawDiamondShape(context, pos, baseRadius + 7.0f, WithAlpha(borderCol, 42), WithAlpha(borderCol, 135), 2.0f);
            DrawDiamondShape(context, pos, baseRadius, fillCol, borderCol, isSelected ? 4.5f : 3.2f);
        }
        else
        {
            context.Render.DrawCircle(baseRadius + 2.0f, Transform2D{Vector2f{pos.X, pos.Y + 6.0f}}, Color{3, 5, 10, 160});
            context.Render.DrawCircle(baseRadius, Transform2D{pos}, fillCol);
            context.Render.DrawCircleOutline(baseRadius, Transform2D{pos}, borderCol, isSelected ? 4.5f : 3.2f);
        }

        // Node center content: padlock or crisp stage code
        if (status == StoryNodeStatus::Locked)
        {
            DrawPadlockIcon(context, pos, 1.0f, Color{148, 160, 188, 240});
        }
        else
        {
            context.Render.DrawTextCentered(node.Code, m_fontId, node.IsBossNode ? 40.0f : 36.0f,
                                            Transform2D{Vector2f{pos.X, pos.Y - 2.0f}},
                                            codeCol);
        }

        // Top status pill above node: NEW / NEXT / 100% / LAST CLEARED / BOSS
        float topTagY = pos.Y - baseRadius - 30.0f;
        if (node.IsBossNode)
        {
            const Color bossTagCol = (status == StoryNodeStatus::Locked)
                                         ? Color{155, 148, 172, 225}
                                         : Color{255, 105, 115, 255};
            context.Render.DrawRectangle(84.0f, 30.0f, Transform2D{Vector2f{pos.X, topTagY}}, Color{18, 12, 22, 238});
            context.Render.DrawRectangleOutline(84.0f, 30.0f, Transform2D{Vector2f{pos.X, topTagY}}, WithAlpha(bossTagCol, 210), 1.6f);
            context.Render.DrawTextCentered("BOSS", m_bodyFontId, 18.0f,
                                            Transform2D{Vector2f{pos.X, topTagY - 1.0f}},
                                            bossTagCol);
            topTagY -= 36.0f;
        }

        if (i == m_unlockCelebrationNodeIndex && m_unlockCelebrationTimer > 0.0f)
        {
            const float bob = std::sin(m_animTime * 6.0f) * 4.0f;
            context.Render.DrawRectangle(112.0f, 30.0f, Transform2D{Vector2f{pos.X, topTagY + bob}}, Color{58, 46, 12, 245});
            context.Render.DrawRectangleOutline(112.0f, 30.0f, Transform2D{Vector2f{pos.X, topTagY + bob}}, Color{255, 224, 80, 255}, 2.0f);
            context.Render.DrawTextCentered("UNLOCKED", m_bodyFontId, 16.0f,
                                            Transform2D{Vector2f{pos.X, topTagY + bob - 1.0f}},
                                            Color{255, 236, 120, 255});
        }
        else if (isFrontierNext)
        {
            const float bob = std::sin(m_animTime * 4.5f) * 3.0f;
            context.Render.DrawRectangle(86.0f, 28.0f, Transform2D{Vector2f{pos.X, topTagY + bob}}, Color{14, 34, 54, 240});
            context.Render.DrawRectangleOutline(86.0f, 28.0f, Transform2D{Vector2f{pos.X, topTagY + bob}}, theme.PrimaryAccent, 1.8f);
            context.Render.DrawTextCentered("NEXT", m_bodyFontId, 16.0f,
                                            Transform2D{Vector2f{pos.X, topTagY + bob - 1.0f}},
                                            theme.PrimaryAccent);
        }
        else if (isPerfect)
        {
            context.Render.DrawRectangle(78.0f, 28.0f, Transform2D{Vector2f{pos.X, topTagY}}, Color{58, 46, 12, 242});
            context.Render.DrawRectangleOutline(78.0f, 28.0f, Transform2D{Vector2f{pos.X, topTagY}}, Color{255, 218, 72, 245}, 1.8f);
            context.Render.DrawTextCentered("100%", m_bodyFontId, 16.0f,
                                            Transform2D{Vector2f{pos.X, topTagY - 1.0f}},
                                            Color{255, 232, 110, 255});
        }
        else if (isLastCleared)
        {
            context.Render.DrawRectangle(124.0f, 28.0f, Transform2D{Vector2f{pos.X, topTagY}}, Color{16, 44, 38, 240});
            context.Render.DrawRectangleOutline(124.0f, 28.0f, Transform2D{Vector2f{pos.X, topTagY}}, Color{72, 230, 158, 235}, 1.8f);
            context.Render.DrawTextCentered("LAST CLEARED", m_bodyFontId, 15.0f,
                                            Transform2D{Vector2f{pos.X, topTagY - 1.0f}},
                                            Color{120, 250, 190, 255});
        }

        // If node is BOTH 100% AND Last Cleared, show a clean emerald dot accent on bottom-right corner
        if (isPerfect && isLastCleared)
        {
            context.Render.DrawCircle(9.0f, Transform2D{Vector2f{pos.X + baseRadius * 0.78f, pos.Y - baseRadius * 0.72f}},
                                      Color{72, 235, 160, 255});
        }

        // Selection reticle brackets
        if (isSelected)
        {
            const float boxR = baseRadius + 16.0f + pulse * 4.0f;
            const Color selCol = (status == StoryNodeStatus::Locked) ? Color{255, 95, 105, 245} : Color{255, 222, 82, 255};
            const float corner = 16.0f;
            const float thick = 3.8f;
            context.Render.DrawLine(Vector2f{pos.X - boxR, pos.Y - boxR}, Vector2f{pos.X - boxR + corner, pos.Y - boxR}, selCol, thick);
            context.Render.DrawLine(Vector2f{pos.X - boxR, pos.Y - boxR}, Vector2f{pos.X - boxR, pos.Y - boxR + corner}, selCol, thick);
            context.Render.DrawLine(Vector2f{pos.X + boxR, pos.Y - boxR}, Vector2f{pos.X + boxR - corner, pos.Y - boxR}, selCol, thick);
            context.Render.DrawLine(Vector2f{pos.X + boxR, pos.Y - boxR}, Vector2f{pos.X + boxR, pos.Y - boxR + corner}, selCol, thick);
            context.Render.DrawLine(Vector2f{pos.X - boxR, pos.Y + boxR}, Vector2f{pos.X - boxR + corner, pos.Y + boxR}, selCol, thick);
            context.Render.DrawLine(Vector2f{pos.X - boxR, pos.Y + boxR}, Vector2f{pos.X - boxR, pos.Y + boxR - corner}, selCol, thick);
            context.Render.DrawLine(Vector2f{pos.X + boxR, pos.Y + boxR}, Vector2f{pos.X + boxR - corner, pos.Y + boxR}, selCol, thick);
            context.Render.DrawLine(Vector2f{pos.X + boxR, pos.Y + boxR}, Vector2f{pos.X + boxR, pos.Y + boxR - corner}, selCol, thick);
        }

        // Crisp star pips under cleared nodes
        float labelY = pos.Y + baseRadius + 30.0f;
        if (status == StoryNodeStatus::Cleared)
        {
            const float starY = pos.Y + baseRadius + 26.0f;
            for (int s = 0; s < 3; ++s)
            {
                const float sx = pos.X + static_cast<float>(s - 1) * 30.0f;
                const bool earned = (s < stars);
                DrawStarShape(context, Vector2f{sx, starY}, 11.5f,
                              earned ? Color{255, 215, 65, 255} : Color{22, 28, 42, 220},
                              earned ? Color{255, 245, 175, 255} : Color{110, 122, 150, 210});
            }
            labelY = starY + 30.0f;
        }

        // Readable stage name pill beneath node
        const Vector2f nameSz = context.Render.GetTextSize(node.Name, m_bodyFontId, 18.0f);
        const float pillW = std::max(110.0f, nameSz.X + 24.0f);
        context.Render.DrawRectangle(pillW, 30.0f, Transform2D{Vector2f{pos.X, labelY}},
                                     Color{10, 14, 24, isSelected ? static_cast<uint8_t>(238) : static_cast<uint8_t>(205)});
        context.Render.DrawTextCentered(node.Name, m_bodyFontId, 18.0f,
                                        Transform2D{Vector2f{pos.X, labelY - 1.0f}},
                                        (status == StoryNodeStatus::Locked) ? Color{150, 160, 184, 230} : Color{236, 244, 255, 255});
    }

    // Celebratory sparkles on just-cleared / newly-unlocked nodes
    for (const auto& sp : m_mapSparkles)
    {
        const float a = std::clamp(sp.Life / std::max(0.01f, sp.MaxLife), 0.0f, 1.0f);
        context.Render.DrawCircle(sp.Size * (0.4f + 0.6f * a), Transform2D{sp.Pos},
                                  WithAlpha(sp.Tint, static_cast<uint8_t>(a * 245.0f)));
    }
}

void StoryMapScene::RenderDetailDrawer(const GameContext& context, const RectBox& drawerRect,
                                       const RectBox& playBtn, const RectBox& backBtn, float easedT) const
{
    const auto& nodes = StoryData::GetCampaignNodes();
    if (m_drawerNodeIndex < 0 || m_drawerNodeIndex >= static_cast<int>(nodes.size()))
    {
        return;
    }

    const auto& node = nodes[static_cast<size_t>(m_drawerNodeIndex)];
    const auto& theme = StoryData::GetThemeForChapter(node.ChapterIndex);
    const auto& campaign = StoryCampaignManager::Get();
    const StoryNodeStatus status = campaign.GetNodeStatus(m_drawerNodeIndex);
    const bool isUnlocked = (status != StoryNodeStatus::Locked);
    const int earnedStars = campaign.GetNodeStars(m_drawerNodeIndex);
    const uint32_t bestScore = campaign.GetNodeBestScore(m_drawerNodeIndex);
    const auto starConditions = StoryData::GetStarConditionsForNode(node);

    const float left = drawerRect.X - drawerRect.W * 0.5f;
    const float right = drawerRect.X + drawerRect.W * 0.5f;
    const float top = drawerRect.Y - drawerRect.H * 0.5f;
    const float padX = 48.0f;
    const float contentLeft = left + padX;
    const float contentW = drawerRect.W - padX * 2.0f;

    // Bespoke retro CRT drawer frame sprite (drop shadow is integrated cleanly into the PNG!)
    (void)easedT;
    if (m_uiDrawerFrameTexId != 0)
    {
        const float sx = (drawerRect.W + 32.0f) / 480.0f;
        const float sy = (drawerRect.H + 32.0f) / 760.0f;
        SpriteComponent frameSp{m_uiDrawerFrameTexId, Colors::White};
        context.Render.DrawSprite(frameSp, Transform2D{Vector2f{drawerRect.X, drawerRect.Y}, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
    }
    else
    {
        context.Render.DrawRectangle(drawerRect.W, drawerRect.H,
                                     Transform2D{Vector2f{drawerRect.X, drawerRect.Y}},
                                     Color{14, 19, 32, 252});
        context.Render.DrawRectangleOutline(drawerRect.W, drawerRect.H,
                                            Transform2D{Vector2f{drawerRect.X, drawerRect.Y}},
                                            WithAlpha(theme.PrimaryAccent, 185), 2.2f);
    }

    // Subtle switch highlight pulse when switching between nodes
    if (m_drawerSwitchFlash > 0.01f)
    {
        context.Render.DrawRectangle(drawerRect.W - 24.0f, drawerRect.H - 24.0f,
                                     Transform2D{Vector2f{drawerRect.X, drawerRect.Y}},
                                     WithAlpha(theme.PrimaryAccent, static_cast<uint8_t>(24.0f * m_drawerSwitchFlash)));
    }

    // --- 1. TOP TAGS: SECTOR + STATUS ---
    float cursorY = top + 42.0f;

    const std::string sectorLabel = theme.ChapterLabel + "  -  " + theme.SectorName;
    context.Render.DrawText(sectorLabel, m_bodyFontId, 22.0f,
                            Transform2D{Vector2f{contentLeft, cursorY}},
                            theme.PrimaryAccent);

    const std::string statusText = (status == StoryNodeStatus::Cleared)
                                       ? "CLEARED"
                                       : (status == StoryNodeStatus::Available ? (node.IsBossNode ? "BOSS STAGE" : "AVAILABLE") : "LOCKED");
    const Color statusCol = (status == StoryNodeStatus::Cleared)
                                ? Color{72, 230, 152, 255}
                                : (status == StoryNodeStatus::Available
                                       ? (node.IsBossNode ? Color{255, 95, 115, 255} : theme.PrimaryAccent)
                                       : Color{155, 165, 190, 255});
    const Vector2f stSz = context.Render.GetTextSize(statusText, m_bodyFontId, 19.0f);
    const float stPillW = stSz.X + 30.0f;
    const float stPillH = 38.0f;
    const float stPillCX = right - padX - stPillW * 0.5f;
    context.Render.DrawRectangle(stPillW, stPillH, Transform2D{Vector2f{stPillCX, cursorY + 13.0f}}, WithAlpha(statusCol, 36));
    context.Render.DrawRectangleOutline(stPillW, stPillH, Transform2D{Vector2f{stPillCX, cursorY + 13.0f}}, WithAlpha(statusCol, 220), 1.8f);
    context.Render.DrawTextCentered(statusText, m_bodyFontId, 19.0f,
                                    Transform2D{Vector2f{stPillCX, cursorY + 12.0f}},
                                    statusCol);

    // --- 2. LEVEL NAME ---
    cursorY += 50.0f;
    const std::string levelHeading = node.Code + "  " + node.Name;
    context.Render.DrawText(levelHeading, m_fontId, 58.0f,
                            Transform2D{Vector2f{contentLeft, cursorY}},
                            Colors::White);

    // Mission summary (crisp readable arial)
    cursorY += 74.0f;
    const std::string descText = isUnlocked
                                     ? node.Briefing
                                     : "Complete the previous stage on the campaign map to unlock this mission.";
    const std::string wrappedBriefing = context.Render.WrapText(descText, contentW, m_bodyFontId, 23.0f);
    context.Render.DrawText(wrappedBriefing, m_bodyFontId, 23.0f,
                            Transform2D{Vector2f{contentLeft, cursorY}},
                            isUnlocked ? Color{205, 218, 238, 255} : Color{156, 166, 192, 245});

    // Divider
    cursorY += 98.0f;
    context.Render.DrawRectangle(contentW, 2.0f, Transform2D{Vector2f{drawerRect.X, cursorY}}, Color{48, 62, 92, 220});

    // --- 3. BEST SCORE & STARS OBTAINED ---
    cursorY += 28.0f;
    const float tileGap = 20.0f;
    const float tileW = (contentW - tileGap) * 0.5f;
    const float tileH = 148.0f;
    const float tileCY = cursorY + tileH * 0.5f;

    // Best Score Tile
    const float scoreCX = contentLeft + tileW * 0.5f;
    context.Render.DrawRectangle(tileW, tileH, Transform2D{Vector2f{scoreCX, tileCY}}, Color{19, 27, 44, 248});
    context.Render.DrawRectangleOutline(tileW, tileH, Transform2D{Vector2f{scoreCX, tileCY}}, Color{58, 76, 112, 210}, 1.8f);
    context.Render.DrawTextCentered("BEST SCORE", m_bodyFontId, 20.0f,
                                    Transform2D{Vector2f{scoreCX, cursorY + 30.0f}},
                                    Color{166, 188, 220, 255});
    const std::string bestScoreStr = (bestScore > 0) ? StoryResultsState::FormatScore(bestScore) : "---";
    context.Render.DrawTextCentered(bestScoreStr, m_fontId, 54.0f,
                                    Transform2D{Vector2f{scoreCX, cursorY + 94.0f}},
                                    (bestScore > 0) ? Colors::White : Color{120, 134, 162, 230});

    // Stars Obtained Tile
    const float starsCX = contentLeft + tileW + tileGap + tileW * 0.5f;
    context.Render.DrawRectangle(tileW, tileH, Transform2D{Vector2f{starsCX, tileCY}}, Color{19, 27, 44, 248});
    context.Render.DrawRectangleOutline(tileW, tileH, Transform2D{Vector2f{starsCX, tileCY}},
                                        earnedStars > 0 ? Color{255, 212, 72, 185} : Color{58, 76, 112, 210}, 1.8f);
    context.Render.DrawTextCentered("STARS  (" + std::to_string(earnedStars) + " / 3)", m_bodyFontId, 20.0f,
                                    Transform2D{Vector2f{starsCX, cursorY + 30.0f}},
                                    earnedStars > 0 ? Color{255, 228, 128, 255} : Color{166, 188, 220, 255});
    for (int s = 0; s < 3; ++s)
    {
        const float sx = starsCX + static_cast<float>(s - 1) * 58.0f;
        const bool earned = (s < earnedStars);
        DrawStarShape(context, Vector2f{sx, cursorY + 94.0f}, 22.0f,
                      earned ? Color{255, 215, 65, 255} : Color{22, 28, 44, 240},
                      earned ? Color{255, 245, 175, 255} : Color{102, 116, 146, 220});
    }

    // --- 4. STAR CONDITIONS ---
    cursorY += tileH + 40.0f;
    context.Render.DrawText("STAR OBJECTIVES", m_fontId, 38.0f,
                            Transform2D{Vector2f{contentLeft, cursorY}},
                            theme.PrimaryAccent);
    cursorY += 54.0f;

    const float condH = 114.0f;
    const float condGap = 16.0f;
    for (int i = 0; i < 3; ++i)
    {
        const auto& cond = starConditions[static_cast<size_t>(i)];
        const bool achieved = (earnedStars >= cond.StarIndex);
        const float rowCY = cursorY + condH * 0.5f;

        const Color rowBg = achieved ? Color{22, 40, 38, 245} : Color{18, 24, 40, 242};
        const Color rowBorder = achieved ? Color{72, 215, 142, 210} : Color{52, 66, 98, 200};
        context.Render.DrawRectangle(contentW, condH, Transform2D{Vector2f{drawerRect.X, rowCY}}, rowBg);
        context.Render.DrawRectangleOutline(contentW, condH, Transform2D{Vector2f{drawerRect.X, rowCY}}, rowBorder, 1.8f);

        // Star tier badge on left (1, 2, or 3 crisp mini stars)
        const float starBadgeCX = contentLeft + 54.0f;
        const float starSpacing = 22.0f;
        const float startSX = starBadgeCX - static_cast<float>(cond.StarIndex - 1) * (starSpacing * 0.5f);
        for (int k = 0; k < cond.StarIndex; ++k)
        {
            DrawStarShape(context, Vector2f{startSX + static_cast<float>(k) * starSpacing, rowCY}, 9.5f,
                          achieved ? Color{255, 215, 65, 255} : Color{145, 158, 186, 185},
                          achieved ? Color{255, 245, 175, 255} : Color{185, 198, 224, 210});
        }

        // Condition title & description
        const float textX = contentLeft + 114.0f;
        const float textMaxW = contentW - 190.0f;
        context.Render.DrawText(cond.Title, m_bodyFontId, 23.0f,
                                Transform2D{Vector2f{textX, cursorY + 18.0f}},
                                achieved ? Color{235, 255, 242, 255} : Colors::White);
        const std::string wrappedCond = context.Render.WrapText(cond.Description, textMaxW, m_bodyFontId, 20.0f);
        context.Render.DrawText(wrappedCond, m_bodyFontId, 20.0f,
                                Transform2D{Vector2f{textX, cursorY + 52.0f}},
                                achieved ? Color{168, 232, 198, 250} : Color{186, 202, 228, 245});

        // Achievement status circle on right
        const Vector2f checkCenter{right - padX - 36.0f, rowCY};
        if (achieved)
        {
            context.Render.DrawCircle(21.0f, Transform2D{checkCenter}, Color{46, 182, 114, 245});
            DrawCheckmarkIcon(context, checkCenter, 1.0f, Colors::White);
        }
        else
        {
            context.Render.DrawCircle(21.0f, Transform2D{checkCenter}, Color{15, 20, 34, 235});
            context.Render.DrawCircleOutline(21.0f, Transform2D{checkCenter}, Color{84, 98, 130, 210}, 2.2f);
        }

        cursorY += condH + condGap;
    }

    // --- 5. REWARDS PANEL ---
    cursorY += 16.0f;
    const float rewardH = 72.0f;
    const float rewardCY = cursorY + rewardH * 0.5f;
    context.Render.DrawRectangle(contentW, rewardH, Transform2D{Vector2f{drawerRect.X, rewardCY}}, Color{24, 26, 40, 240});
    context.Render.DrawRectangleOutline(contentW, rewardH, Transform2D{Vector2f{drawerRect.X, rewardCY}}, Color{255, 212, 82, 140}, 1.6f);

    std::string rewardLine = "REWARD   +" + std::to_string(node.CurrencyReward) + " CR";
    if (node.UnlockedUltimateIndex == 0)
    {
        rewardLine += "   |   PLASMA LVL 1 (WORKSHOP)";
    }
    if (!node.UnlockedLoreId.empty())
    {
        rewardLine += "   |   CODEX ENTRY";
    }
    if (!node.UnlockedCosmeticId.empty())
    {
        rewardLine += "   |   OBSIDIAN HULL";
    }
    context.Render.DrawTextCentered(rewardLine, m_bodyFontId, 21.0f,
                                    Transform2D{Vector2f{drawerRect.X, rewardCY - 1.0f}},
                                    Color{255, 224, 118, 255});

    // Subtle divider above action buttons
    const float footerDivY = playBtn.Y - playBtn.H * 0.5f - 34.0f;
    context.Render.DrawRectangle(contentW, 2.0f, Transform2D{Vector2f{drawerRect.X, footerDivY}}, Color{44, 58, 86, 210});

    // --- 6. ACTION BUTTONS: PLAY & BACK ---
    const bool playFocused = (m_drawerFocusedButton == 0) || m_playHovered;
    const bool backFocused = (m_drawerFocusedButton == 1) || m_drawerBackHovered;

    // PLAY button (bespoke arcade sci-fi button sprite)
    const float playLift = (isUnlocked && playFocused) ? -3.0f : 0.0f;
    const Color playText = isUnlocked ? Colors::White : Color{148, 156, 180, 235};
    const uint32_t playTex = !isUnlocked ? m_uiBtnSecondaryTexId
                             : (playFocused ? m_uiBtnPrimaryHoverTexId : m_uiBtnPrimaryTexId);
    if (playTex != 0)
    {
        const float sx = (playBtn.W + 20.0f) / 320.0f;
        const float sy = (playBtn.H + 20.0f) / 84.0f;
        SpriteComponent btnSp{playTex, isUnlocked ? Colors::White : Color{160, 165, 185, 220}};
        context.Render.DrawSprite(btnSp, Transform2D{Vector2f{playBtn.X, playBtn.Y + playLift}, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
    }
    else
    {
        context.Render.DrawRectangle(playBtn.W, playBtn.H, Transform2D{Vector2f{playBtn.X, playBtn.Y + playLift}}, theme.PrimaryAccent);
    }
    context.Render.DrawTextCentered(isUnlocked ? "PLAY" : "LOCKED", m_fontId, 46.0f,
                                    Transform2D{Vector2f{playBtn.X, playBtn.Y + playLift - 2.0f}},
                                    playText);

    // BACK button (bespoke secondary sci-fi button sprite)
    const float backLift = backFocused ? -2.0f : 0.0f;
    const uint32_t backTex = backFocused ? m_uiBtnSecondaryHoverTexId : m_uiBtnSecondaryTexId;
    if (backTex != 0)
    {
        const float sx = (backBtn.W + 20.0f) / 320.0f;
        const float sy = (backBtn.H + 20.0f) / 84.0f;
        SpriteComponent btnSp{backTex, Colors::White};
        context.Render.DrawSprite(btnSp, Transform2D{Vector2f{backBtn.X, backBtn.Y + backLift}, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
    }
    else
    {
        context.Render.DrawRectangle(backBtn.W, backBtn.H, Transform2D{Vector2f{backBtn.X, backBtn.Y + backLift}}, Color{24, 32, 50, 245});
    }
    context.Render.DrawTextCentered("BACK", m_fontId, 40.0f,
                                    Transform2D{Vector2f{backBtn.X, backBtn.Y + backLift - 2.0f}},
                                    Colors::White);
}
