#pragma once

#include <cstdint>
#include <vector>
#include "Scenes/DefaultScene.h"
#include "Math/Vector2.h"
#include "Data/Color.h"

class StoryMapScene : public DefaultScene
{
public:
    void OnInit(GameContext& context) override;
    void OnUpdate(float dt, GameContext& context) override;
    void OnRender(GameContext& context) override;
    void OnDestroy(GameContext& context) override;
    [[nodiscard]] uint32_t GetPostProcessShader() const override { return 0; }

protected:
    [[nodiscard]] bool PreservesMusicOnDestroy() const override { return true; }

private:
    struct StarParticle
    {
        float X = 0.0f;
        float Y = 0.0f;
        float Speed = 18.0f;
        float Size = 2.0f;
        float Alpha = 120.0f;
        float TwinkleFreq = 2.0f;
    };

    struct RectBox
    {
        float X = 0.0f; // Center X
        float Y = 0.0f; // Center Y
        float W = 0.0f;
        float H = 0.0f;

        [[nodiscard]] bool Contains(const Vector2f& p) const noexcept
        {
            return p.X >= (X - W * 0.5f) && p.X <= (X + W * 0.5f) &&
                   p.Y >= (Y - H * 0.5f) && p.Y <= (Y + H * 0.5f);
        }
    };

    void InitStarfield(const GameContext& context);
    void UpdateStarfield(float dt, const GameContext& context);

    void RenderBackground(const GameContext& context) const;
    void RenderHeader(const GameContext& context, const RectBox& mapBackBtn) const;
    void RenderWorldRegions(const GameContext& context, const RectBox& mapRect) const;
    void RenderPaths(const GameContext& context, const RectBox& mapRect) const;
    void RenderNodes(const GameContext& context, const RectBox& mapRect) const;
    void RenderDetailDrawer(const GameContext& context, const RectBox& drawerRect,
                            const RectBox& playBtn, const RectBox& backBtn, float easedT) const;

    void DrawStarShape(const GameContext& context, const Vector2f& center, float outerRadius,
                       const Color& fillCol, const Color& outlineCol) const;
    void DrawPadlockIcon(const GameContext& context, const Vector2f& center, float scale, const Color& color) const;
    void DrawDiamondShape(const GameContext& context, const Vector2f& center, float radius,
                          const Color& fillCol, const Color& borderCol, float borderThickness) const;
    void DrawCheckmarkIcon(const GameContext& context, const Vector2f& center, float scale, const Color& color) const;
    void DrawLeftChevron(const GameContext& context, const Vector2f& center, float scale, const Color& color) const;

    [[nodiscard]] RectBox  ComputeHeaderBackButtonRect(const Vector2f& viewSize) const noexcept;
    [[nodiscard]] RectBox  ComputeMapRect(const Vector2f& viewSize) const noexcept;
    [[nodiscard]] RectBox  ComputeDrawerRect(const Vector2f& viewSize, float easedT) const noexcept;
    [[nodiscard]] RectBox  ComputeDrawerPlayButtonRect(const RectBox& drawerRect) const noexcept;
    [[nodiscard]] RectBox  ComputeDrawerBackButtonRect(const RectBox& drawerRect) const noexcept;
    [[nodiscard]] Vector2f ComputeNodeScreenPos(int nodeIndex, const RectBox& mapRect) const;

    void OpenDrawer(int nodeIndex, GameContext& context);
    void CloseDrawer(GameContext& context);
    void DeploySelectedNode(GameContext& context);
    void ReturnToMenu(GameContext& context);

    static float EaseOutCubic(float t) noexcept;

    uint32_t m_fontId = 0;      // vt323 display font
    uint32_t m_bodyFontId = 0;  // arial crisp readable body font
    uint32_t m_clickSfxId = 0;
    uint32_t m_confirmSfxId = 0;
    uint32_t m_hoverSfxId = 0;
    uint32_t m_lockedSfxId = 0;
    uint32_t m_drawerSfxId = 0;

    // Bespoke Story Mode UI sprite assets (Resources/sprite/ui/story/)
    uint32_t m_uiDrawerFrameTexId = 0;
    uint32_t m_uiBtnPrimaryTexId = 0;
    uint32_t m_uiBtnPrimaryHoverTexId = 0;
    uint32_t m_uiBtnSecondaryTexId = 0;
    uint32_t m_uiBtnSecondaryHoverTexId = 0;
    uint32_t m_uiStarFilledTexId = 0;
    uint32_t m_uiStarEmptyTexId = 0;
    uint32_t m_uiNodeLockedTexId = 0;
    uint32_t m_uiNodeAvailTexId = 0;
    uint32_t m_uiNodeClearedTexId = 0;
    uint32_t m_uiNodeBossTexId = 0;
    uint32_t m_uiBadgePerfectTexId = 0;

    int   m_selectedNodeIndex = 0;
    int   m_hoveredNodeIndex = -1;
    bool  m_headerBackHovered = false;

    // Right-side slide-in detail drawer state
    bool  m_drawerOpen = false;
    float m_drawerProgress = 0.0f; // 0.0 = hidden, 1.0 = open
    int   m_drawerNodeIndex = 0;
    int   m_drawerFocusedButton = 0; // 0 = PLAY, 1 = BACK
    float m_drawerSwitchFlash = 0.0f;
    bool  m_playHovered = false;
    bool  m_drawerBackHovered = false;

    struct MapSparkle
    {
        Vector2f Pos{0.0f, 0.0f};
        Vector2f Vel{0.0f, 0.0f};
        float    Life = 0.0f;
        float    MaxLife = 0.8f;
        float    Size = 4.5f;
        Color    Tint{255, 224, 88, 255};
    };

    void SpawnMapSparkles(const Vector2f& center, const Color& tint, int count);

    int   m_unlockCelebrationNodeIndex = -1;
    float m_unlockCelebrationTimer = 0.0f;
    int   m_clearCelebrationNodeIndex = -1;
    float m_clearCelebrationTimer = 0.0f;
    bool  m_clearSparklesSpawned = false;
    float m_lockedShakeTimer = 0.0f;
    float m_animTime = 0.0f;
    float m_gridOffset = 0.0f;

    std::vector<StarParticle> m_stars;
    std::vector<MapSparkle>   m_mapSparkles;
};
