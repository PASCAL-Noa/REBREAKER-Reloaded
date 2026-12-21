#include "Scenes/StoryMapScene.h"
#include "Scenes/StoryScene.h"
#include "Scenes/MenuScene.h"
#include "Story/StoryData.h"
#include "Story/StoryCampaignManager.h"
#include "Story/StoryResultsState.h"
#include "Story/StoryRenderHelpers.h"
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

using namespace StoryHelpers;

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

    if (newlyUnlocked >= 0 && StoryData::IsNodePlayable(newlyUnlocked))
    {
        m_unlockCelebrationNodeIndex = newlyUnlocked;
        m_unlockCelebrationTimer = 3.8f;
        m_selectedNodeIndex = newlyUnlocked;
        campaign.SetSelectedNodeIndex(newlyUnlocked);
    }
    else if (newlyCleared >= 0 && StoryData::IsNodePlayable(newlyCleared))
    {
        m_selectedNodeIndex = newlyCleared;
        campaign.SetSelectedNodeIndex(newlyCleared);
    }
    else
    {
        m_selectedNodeIndex = campaign.GetSelectedNodeIndex();
    }

    const int playableCount = std::max(1, StoryData::GetPlayableNodeCount());
    m_selectedNodeIndex = std::clamp(m_selectedNodeIndex, 0, playableCount - 1);
    campaign.SetSelectedNodeIndex(m_selectedNodeIndex);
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
    const int playableCount = StoryData::GetPlayableNodeCount();
    if (playableCount <= 0) return;

    const int clampedIdx = std::clamp(nodeIndex, 0, playableCount - 1);
    if (!StoryData::IsNodePlayable(clampedIdx)) return;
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
    if (!StoryData::IsNodePlayable(targetIndex) || !campaign.IsNodeUnlocked(targetIndex))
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
    const int nodeCount = std::min(static_cast<int>(nodes.size()), StoryData::GetPlayableNodeCount());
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

