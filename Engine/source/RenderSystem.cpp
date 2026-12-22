#include "ECS/Systems/RenderSystem.h"

#include "ECS/Registry.hpp"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/BoxCollider.h"
#include "ECS/Components/CircleCollider.h"
#include "ECS/Components/TrailComponent.h"
#include "Graphics/Renderer.h"

#include <algorithm>
#include <cmath>

RenderSystem::RenderSystem(Registry& registry, Renderer& renderer) : System(registry), m_renderer(renderer) {}

void RenderSystem::OnUpdate(float dt)
{
    m_animTime += dt;
}

void RenderSystem::OnRender()
{
    // 1. Render motion trails beneath sprites
    RenderTrails();

    // 2. Render sorted sprites (with optional custom entity renderer hook)
    m_renderQueue.clear();

    m_registry.View<Transform2D, SpriteComponent>([this](const Entity e, const Transform2D& transform, const SpriteComponent& sprite)
    {
        float scaleX = transform.Scale.X;
        float scaleY = transform.Scale.Y;

        Vector2f texSize = m_renderer.GetTextureSize(sprite.TextureId);

        if (texSize.X > 0.0f && texSize.Y > 0.0f)
        {
            if (m_registry.HasComponent<BoxCollider>(e))
            {
                auto& box = m_registry.GetComponent<BoxCollider>(e);
                scaleX = (box.Size.X / texSize.X) * transform.Scale.X;
                scaleY = (box.Size.Y / texSize.Y) * transform.Scale.Y;
            }
            else if (m_registry.HasComponent<CircleCollider>(e))
            {
                auto& circle = m_registry.GetComponent<CircleCollider>(e);
                float diameter = circle.Radius * 2.0f;
                scaleX = (diameter / texSize.X) * transform.Scale.X;
                scaleY = (diameter / texSize.Y) * transform.Scale.Y;
            }
        }

        Transform2D renderTransform = transform;
        renderTransform.Scale = {scaleX, scaleY};

        m_renderQueue.push_back(RenderItem{
            .sprite = &sprite,
            .renderTransform = renderTransform,
            .worldTransform = transform,
            .layer = sprite.Layer,
            .entity = e
        });
    });

    std::stable_sort(m_renderQueue.begin(), m_renderQueue.end(), [](const RenderItem& a, const RenderItem& b)
    {
        if (a.layer != b.layer)
        {
            return a.layer < b.layer;
        }
        return a.entity < b.entity;
    });

    for (const auto& item : m_renderQueue)
    {
        if (m_customEntityRenderer &&
            m_customEntityRenderer(m_registry, m_renderer, item.entity, item.worldTransform, *item.sprite, m_animTime))
        {
            continue;
        }

        m_renderer.DrawSprite(*item.sprite, item.renderTransform, BlendMode::Alpha);
    }
}

void RenderSystem::RenderTrails()
{
    m_registry.View<TrailComponent>([this](Entity /*e*/, TrailComponent& trail)
    {
        if (m_customTrailRenderer)
        {
            m_customTrailRenderer(m_renderer, trail, m_animTime, m_trailVerticesScratch);
        }
        else
        {
            RenderDefaultRibbonTrail(trail);
        }
    });
}

void RenderSystem::RenderDefaultRibbonTrail(const TrailComponent& trail)
{
    if (trail.Points.size() < 2) return;

    m_trailVerticesScratch.clear();
    const size_t count = trail.Points.size();
    m_trailVerticesScratch.reserve(count * 2);

    const float life = std::max(0.001f, trail.Config.Lifetime);
    for (size_t i = 0; i < count; ++i)
    {
        const auto& pt = trail.Points[i];
        const float t = std::clamp(pt.Age / life, 0.0f, 1.0f);
        const float halfW = (trail.Config.FadeWidth
            ? (trail.Config.StartWidth * (1.0f - t) + trail.Config.EndWidth * t)
            : trail.Config.StartWidth) * 0.5f;

        Vector2f dir{1.0f, 0.0f};
        if (i + 1 < count)
        {
            dir = trail.Points[i + 1].Position - pt.Position;
        }
        else if (i > 0)
        {
            dir = pt.Position - trail.Points[i - 1].Position;
        }
        const float len = dir.Length();
        if (len > 0.001f) dir /= len;
        const Vector2f perp{-dir.Y, dir.X};

        Color col = Color::Lerp(trail.Config.StartColor, trail.Config.EndColor, t);
        if (trail.Config.FadeAlpha)
        {
            col = col.ScaleAlpha(1.0f - t);
        }

        m_trailVerticesScratch.push_back(Vertex{pt.Position.X + perp.X * halfW, pt.Position.Y + perp.Y * halfW, col});
        m_trailVerticesScratch.push_back(Vertex{pt.Position.X - perp.X * halfW, pt.Position.Y - perp.Y * halfW, col});
    }

    m_renderer.DrawVertices(m_trailVerticesScratch, PrimitiveType::TriangleStrip, 0u, trail.Config.Blend);
}
