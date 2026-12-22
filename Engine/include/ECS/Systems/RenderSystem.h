#pragma once
#include "ECS/System.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Entity.h"
#include "Graphics/Renderer.h"
#include <functional>
#include <vector>

struct SpriteComponent;
struct TrailComponent;

class RenderSystem : public System
{
public:
    using CustomEntityRenderer = std::function<bool(const Registry&, Renderer&, Entity, const Transform2D&, const SpriteComponent&, float animTime)>;
    using CustomTrailRenderer  = std::function<void(Renderer&, const TrailComponent&, float animTime, std::vector<Vertex>& scratch)>;

    RenderSystem(Registry& registry, Renderer& renderer);
    void OnUpdate(float dt) override;
    void OnRender() override;

    // Optional game-domain rendering hooks (keep Engine RenderSystem 100% game-agnostic)
    void SetCustomEntityRenderer(CustomEntityRenderer fn) { m_customEntityRenderer = std::move(fn); }
    void SetCustomTrailRenderer(CustomTrailRenderer fn) { m_customTrailRenderer = std::move(fn); }

private:
    struct RenderItem
    {
        const SpriteComponent* sprite = nullptr;
        Transform2D renderTransform;
        Transform2D worldTransform;
        int layer = 0;
        Entity entity = 0;
    };

    Renderer& m_renderer;
    std::vector<RenderItem> m_renderQueue;
    std::vector<Vertex> m_trailVerticesScratch;
    float m_animTime = 0.0f;
    CustomEntityRenderer m_customEntityRenderer;
    CustomTrailRenderer  m_customTrailRenderer;

    void RenderTrails();
    void RenderDefaultRibbonTrail(const TrailComponent& trail);
};
