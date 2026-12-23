/**
 * @file RenderSystem.h
 * @brief Layer-sorted ECS sprite and motion-trail rendering system with extensible game rendering hooks.
 */
#pragma once
#include "ECS/System.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Entity.h"
#include "Graphics/Renderer.h"
#include <functional>
#include <vector>

struct SpriteComponent;
struct TrailComponent;

/**
 * @class RenderSystem
 * @ingroup ECSSystems
 * @brief Applies active @ref Camera2D transforms, draws @ref TrailComponent wakes, and renders layer-sorted @ref SpriteComponent entities.
 */
class RenderSystem : public System
{
public:
    /// @brief Optional callback overriding default sprite rendering for specialized game entities (return `true` if handled).
    using CustomEntityRenderer = std::function<bool(const Registry&, Renderer&, Entity, const Transform2D&, const SpriteComponent&, float animTime)>;
    /// @brief Optional callback customizing rendering of @ref TrailComponent wakes.
    using CustomTrailRenderer  = std::function<void(Renderer&, const TrailComponent&, float animTime, std::vector<Vertex>& scratch)>;

    /**
     * @brief Constructs a render system targeting @p renderer.
     * @param registry Scene ECS registry.
     * @param renderer Active 2D renderer.
     */
    RenderSystem(Registry& registry, Renderer& renderer);

    /** @brief Advances internal shader/trail animation clock. @param dt Frame delta time in seconds. */
    void OnUpdate(float dt) override;

    /// @brief Renders active camera view, motion trails, and layer-sorted sprites.
    void OnRender() override;

    /** @brief Registers an optional custom entity renderer hook. @param fn Callback returning `true` when custom rendering handled the entity. */
    void SetCustomEntityRenderer(CustomEntityRenderer fn) { m_customEntityRenderer = std::move(fn); }

    /** @brief Registers an optional custom trail renderer hook overriding the default ribbon trail renderer. @param fn Trail rendering callback. */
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
