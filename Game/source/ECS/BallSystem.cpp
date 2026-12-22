#include "ECS/Systems/BallSystem.h"
#include "ECS/Registry.hpp"
#include "ECS/Components/BallComponent.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/RigidBody.h"
#include "ECS/Components/CircleCollider.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/TweenComponent.h"
#include "ECS/Components/LightSourceComponent.h"
#include "PowerUps/PowerUpConfig.h"
#include "Core/ProfileManager.h"
#include "Graphics/CosmeticRenderer.h"
#include "Data/Color.h"
#include <algorithm>
#include <cmath>

BallSystem::BallSystem(Registry& registry, GameContext& context)
    : System(registry), m_context(context)
{
}

void BallSystem::OnUpdate(float dt)
{
    UpdateBallPhysics(dt);
    UpdateFireBalls(dt);
    UpdateLasers(dt);
    UpdateTrails(dt);
}

void BallSystem::SetPlayfieldBounds(float minX, float maxX, float minY, float maxY)
{
    m_boundMinX = minX;
    m_boundMaxX = maxX;
    m_boundMinY = minY;
    m_boundMaxY = maxY;
}

Entity BallSystem::CreateBall(const Vector2f& position, const Vector2f& velocity, uint32_t textureId, bool isBig, float bigScale, bool isTempo)
{
    Entity ball = m_registry.CreateEntity();
    m_registry.AddComponent<Transform2D>(ball, Transform2D{position});
    m_registry.AddComponent<CircleCollider>(ball, CircleCollider{m_ballRadius, Vector2f{0.0f, 0.0f}, false});
    m_registry.AddComponent<RigidBody>(ball, RigidBody{velocity, 1.0f, 1.0f, false});
    m_registry.AddComponent<SpriteComponent>(ball, SpriteComponent{textureId});
    m_registry.AddComponent<TweenComponent>(ball, TweenComponent{});

    BallComponent ballComp{};
    if (isBig)
    {
        ballComp.IsBig = true;
        m_registry.GetComponent<Transform2D>(ball).Scale = Vector2f{bigScale, bigScale};
    }
    if (isTempo)
    {
        m_registry.GetComponent<SpriteComponent>(ball).Tint = Color{210, 160, 255, 255};
    }
    m_registry.AddComponent<BallComponent>(ball, ballComp);

    TrailComponent trailComp{};
    if (isTempo)
    {
        trailComp.Config = TrailPresets::GetPreset(TrailCosmeticId::ElectricViolet);
    }
    else
    {
        trailComp.Config = GetActiveTrailConfig();
    }
    m_registry.AddComponent<TrailComponent>(ball, trailComp);

    LightSourceComponent lightComp{};
    lightComp.Type = LightType::Point;
    lightComp.LightColor = isTempo ? Color{210, 160, 255, 255} : ProfileManager::Get().GetEquippedPrimaryColor();
    lightComp.Radius = isBig ? 240.0f : 180.0f;
    lightComp.Intensity = 1.25f;
    lightComp.InnerRadius = 15.0f;
    m_registry.AddComponent<LightSourceComponent>(ball, lightComp);

    m_balls.push_back(ball);
    return ball;
}

void BallSystem::RegisterBall(Entity ball)
{
    if (ball == NULL_ENTITY || !m_registry.IsAlive(ball) || m_registry.IsPendingDestroy(ball))
    {
        return;
    }
    if (std::find(m_balls.begin(), m_balls.end(), ball) == m_balls.end())
    {
        m_balls.push_back(ball);
    }
    if (!m_registry.HasComponent<TrailComponent>(ball))
    {
        TrailComponent tc{};
        tc.Config = GetActiveTrailConfig();
        m_registry.AddComponent<TrailComponent>(ball, tc);
    }
    if (!m_registry.HasComponent<LightSourceComponent>(ball))
    {
        LightSourceComponent lightComp{};
        lightComp.Type = LightType::Point;
        lightComp.LightColor = ProfileManager::Get().GetEquippedPrimaryColor();
        lightComp.Radius = 180.0f;
        lightComp.Intensity = 1.25f;
        lightComp.InnerRadius = 15.0f;
        m_registry.AddComponent<LightSourceComponent>(ball, lightComp);
    }
}

void BallSystem::UnregisterBall(Entity ball)
{
    std::erase(m_balls, ball);
}

void BallSystem::ClearBalls(Entity preserveBall)
{
    for (Entity b : m_balls)
    {
        if (b != preserveBall && m_registry.IsAlive(b))
        {
            m_registry.DestroyEntityDeferred(b);
        }
    }
    m_balls.clear();
    if (preserveBall != NULL_ENTITY && m_registry.IsAlive(preserveBall) && !m_registry.IsPendingDestroy(preserveBall))
    {
        m_balls.push_back(preserveBall);
        if (m_registry.HasComponent<TrailComponent>(preserveBall))
        {
            m_registry.GetComponent<TrailComponent>(preserveBall).Clear();
        }
    }
    else
    {
        m_isTempoActive = false;
    }
}

void BallSystem::PruneDeadBalls()
{
    std::erase_if(m_balls, [this](Entity b) {
        return b == NULL_ENTITY || !m_registry.IsAlive(b) || m_registry.IsPendingDestroy(b);
    });
}

size_t BallSystem::GetActiveBallCount() const
{
    return static_cast<size_t>(std::count_if(m_balls.begin(), m_balls.end(), [this](Entity b) {
        return b != NULL_ENTITY && m_registry.IsAlive(b) && !m_registry.IsPendingDestroy(b);
    }));
}

bool BallSystem::HasActiveBalls() const
{
    return std::any_of(m_balls.begin(), m_balls.end(), [this](Entity b) {
        return b != NULL_ENTITY && m_registry.IsAlive(b) && !m_registry.IsPendingDestroy(b);
    });
}

std::vector<Entity> BallSystem::CollectOutOfBoundsBalls(float margin) const
{
    std::vector<Entity> outOfBounds;
    const float bottomLimit = m_boundMaxY + margin;

    for (Entity b : m_balls)
    {
        if (b == NULL_ENTITY || !m_registry.IsAlive(b) || m_registry.IsPendingDestroy(b))
        {
            continue;
        }
        if (!m_registry.HasComponent<Transform2D>(b))
        {
            continue;
        }
        if (m_registry.HasComponent<RigidBody>(b) && m_registry.GetComponent<RigidBody>(b).IsKinematic)
        {
            continue;
        }

        const auto& pos = m_registry.GetComponent<Transform2D>(b).Position;
        const bool nonFinite = !std::isfinite(pos.X) || !std::isfinite(pos.Y);
        if (nonFinite || pos.Y > bottomLimit)
        {
            outOfBounds.push_back(b);
        }
    }

    return outOfBounds;
}

void BallSystem::RegisterLaser(Entity laser)
{
    if (std::find(m_lasers.begin(), m_lasers.end(), laser) == m_lasers.end())
    {
        m_lasers.push_back(laser);
    }
}

void BallSystem::UnregisterLaser(Entity laser)
{
    std::erase(m_lasers, laser);
}

void BallSystem::ClearLasers()
{
    for (Entity laser : m_lasers)
    {
        if (m_registry.IsAlive(laser))
        {
            m_registry.DestroyEntityDeferred(laser);
        }
    }
    m_lasers.clear();
}

bool BallSystem::IsLaser(Entity entity) const
{
    return std::find(m_lasers.begin(), m_lasers.end(), entity) != m_lasers.end();
}

void BallSystem::UpdateBallPhysics(float /*dt*/)
{
    PruneDeadBalls();

    const float minX = m_boundMinX + m_ballRadius;
    const float maxX = m_boundMaxX - m_ballRadius;
    const float minY = m_boundMinY + m_ballRadius;

    float minSpeed = (m_isTempoActive) ? 280.0f : 450.0f;
    if (m_customMinSpeed > 0.0f)
    {
        minSpeed = m_customMinSpeed;
    }
    const float maxBallSpeed = m_isTempoActive ? 2200.0f : 900.0f;
    constexpr float MIN_VERTICAL_SPEED = 120.0f;

    for (Entity ballEntity : m_balls)
    {
        if (!m_registry.IsAlive(ballEntity)) continue;
        if (!m_registry.HasComponent<Transform2D>(ballEntity) || !m_registry.HasComponent<RigidBody>(ballEntity))
            continue;

        auto& trans = m_registry.GetComponent<Transform2D>(ballEntity);
        auto& rb = m_registry.GetComponent<RigidBody>(ballEntity);
        if (rb.IsKinematic) continue;

        // Guard against corrupted non-finite velocities that could eject a ball out of the arena
        if (!std::isfinite(rb.Velocity.X) || !std::isfinite(rb.Velocity.Y))
        {
            rb.Velocity = Vector2f{300.0f, -400.0f}.Normalized() * minSpeed;
        }

        // Hard boundary safety clamp & bounce for all active balls
        if (std::isfinite(trans.Position.X))
        {
            if (trans.Position.X < minX)
            {
                trans.Position.X = minX;
                if (rb.Velocity.X < 0.0f) rb.Velocity.X = std::abs(rb.Velocity.X);
            }
            else if (trans.Position.X > maxX)
            {
                trans.Position.X = maxX;
                if (rb.Velocity.X > 0.0f) rb.Velocity.X = -std::abs(rb.Velocity.X);
            }
        }

        if (std::isfinite(trans.Position.Y) && trans.Position.Y < minY)
        {
            trans.Position.Y = minY;
            if (rb.Velocity.Y < 0.0f) rb.Velocity.Y = std::abs(rb.Velocity.Y);
        }

        // Enforce minimum & maximum speed
        float speed = std::sqrt(rb.Velocity.X * rb.Velocity.X + rb.Velocity.Y * rb.Velocity.Y);
        if (!std::isfinite(speed) || speed < 0.1f)
        {
            rb.Velocity = Vector2f{300.0f, -400.0f}.Normalized() * minSpeed;
            speed = minSpeed;
        }
        else if (speed < minSpeed)
        {
            rb.Velocity = (rb.Velocity / speed) * minSpeed;
            speed = minSpeed;
        }
        else if (speed > maxBallSpeed)
        {
            rb.Velocity = (rb.Velocity / speed) * maxBallSpeed;
            speed = maxBallSpeed;
        }

        // Prevent balls from getting trapped in near-horizontal trajectories
        if (std::abs(rb.Velocity.Y) < MIN_VERTICAL_SPEED)
        {
            rb.Velocity.Y = (rb.Velocity.Y >= 0.0f) ? MIN_VERTICAL_SPEED : -MIN_VERTICAL_SPEED;
            float currentSpd = std::sqrt(rb.Velocity.X * rb.Velocity.X + rb.Velocity.Y * rb.Velocity.Y);
            if (std::isfinite(currentSpd) && currentSpd > 0.1f)
            {
                rb.Velocity = (rb.Velocity / currentSpd) * speed;
            }
        }
    }
}

void BallSystem::UpdateLasers(float /*dt*/)
{
    std::erase_if(m_lasers, [this](Entity laser) {
        if (!m_registry.IsAlive(laser)) return true;
        if (m_registry.HasComponent<Transform2D>(laser))
        {
            const auto& trans = m_registry.GetComponent<Transform2D>(laser);
            if (trans.Position.Y < -460.0f)
            {
                m_registry.DestroyEntityDeferred(laser);
                return true;
            }
        }
        return false;
    });
}

void BallSystem::UpdateFireBalls(float dt)
{
    const auto& fireCfg = PowerUpManager::Get().FireBall();

    for (Entity b : m_balls)
    {
        if (!m_registry.IsAlive(b) || !m_registry.HasComponent<BallComponent>(b)) continue;
        auto& bc = m_registry.GetComponent<BallComponent>(b);

        if (!m_registry.HasComponent<LightSourceComponent>(b))
        {
            m_registry.AddComponent<LightSourceComponent>(b, LightSourceComponent{});
        }
        auto& light = m_registry.GetComponent<LightSourceComponent>(b);
        light.Type = LightType::Point;
        light.IsActive = true;

        if (bc.IsFireBall)
        {
            auto& bTrans = m_registry.GetComponent<Transform2D>(b);
            Vector2f vel{0.0f, 0.0f};
            if (m_registry.HasComponent<RigidBody>(b))
            {
                vel = m_registry.GetComponent<RigidBody>(b).Velocity;
            }

            // Blazing dynamic firelight with heat oscillation and flicker
            const float flicker = 0.18f * std::sin((bc.FuseTimer + bc.TrailTimer) * 28.0f + static_cast<float>(b) * 1.5f);
            if (bc.IsFuseActive)
            {
                light.LightColor = Color{255, 95, 20, 255};
                light.Radius = 360.0f + 30.0f * flicker;
                light.Intensity = 2.1f + flicker;
                light.InnerRadius = 35.0f;
            }
            else
            {
                light.LightColor = Color{255, 150, 30, 255};
                light.Radius = 310.0f + 20.0f * flicker;
                light.Intensity = 1.75f + flicker;
                light.InnerRadius = 25.0f;
            }

            // Emit dynamic trail particles
            bc.TrailTimer += dt;
            const float trailInterval = bc.IsFuseActive ? 0.015f : 0.03f;
            while (bc.TrailTimer >= trailInterval)
            {
                bc.TrailTimer -= trailInterval;
                if (m_onFireTrail)
                {
                    m_onFireTrail(bTrans.Position, vel, bc.IsFuseActive);
                }
            }

            // If the fuse has started (first brick was pierced)
            if (bc.IsFuseActive)
            {
                bc.FuseTimer -= dt;

                // Visual warning: fast pulsating intensity and tint
                if (m_registry.HasComponent<SpriteComponent>(b))
                {
                    auto& spr = m_registry.GetComponent<SpriteComponent>(b);
                    float blink = std::sin((fireCfg.FuseDuration - bc.FuseTimer) * 22.0f);
                    if (blink > 0.0f)
                    {
                        spr.Tint = Color{255, 240, 80, 255};
                    }
                    else
                    {
                        spr.Tint = Color{255, 50, 10, 255};
                    }
                }

                if (bc.FuseTimer <= 0.0f)
                {
                    if (m_onFireExplode)
                    {
                        m_onFireExplode(b, bTrans.Position);
                    }
                }
            }
        }
        else
        {
            // Standard or Tempo ball light
            const bool isTempo = m_registry.HasComponent<SpriteComponent>(b) && (m_registry.GetComponent<SpriteComponent>(b).Tint.r == 210);
            const Color equippedLight = ProfileManager::Get().GetEquippedPrimaryColor();
            light.LightColor = isTempo ? Color{210, 160, 255, 255} : (bc.IsBig ? Color{255, 205, 140, 255} : equippedLight);
            light.Radius = bc.IsBig ? 250.0f : 180.0f;
            light.Intensity = 1.25f;
            light.InnerRadius = 15.0f;
        }
    }
}

TrailConfig BallSystem::GetActiveTrailConfig() const
{
    if (m_useProfileTrail)
    {
        return CosmeticRenderer::BuildEquippedTrailConfig(ProfileManager::Get());
    }
    return TrailPresets::GetPreset(m_activeTrailCosmetic);
}

void BallSystem::SyncTrailFromProfile()
{
    m_useProfileTrail = true;
    const TrailConfig cfg = GetActiveTrailConfig();
    for (Entity ball : m_balls)
    {
        if (m_registry.IsAlive(ball) && m_registry.HasComponent<TrailComponent>(ball))
        {
            bool isFire = m_registry.HasComponent<BallComponent>(ball) && m_registry.GetComponent<BallComponent>(ball).IsFireBall;
            if (!isFire && !m_isTempoActive)
            {
                m_registry.GetComponent<TrailComponent>(ball).Config = cfg;
            }
        }
    }
}

void BallSystem::SetBallTrailCosmetic(TrailCosmeticId cosmetic)
{
    m_useProfileTrail = false;
    m_activeTrailCosmetic = cosmetic;
    for (Entity ball : m_balls)
    {
        if (m_registry.IsAlive(ball) && m_registry.HasComponent<TrailComponent>(ball))
        {
            auto& tc = m_registry.GetComponent<TrailComponent>(ball);
            bool isFire = false;
            if (m_registry.HasComponent<BallComponent>(ball))
            {
                isFire = m_registry.GetComponent<BallComponent>(ball).IsFireBall;
            }
            if (!isFire)
            {
                tc.Config = TrailPresets::GetPreset(cosmetic);
            }
        }
    }
}

void BallSystem::UpdateTrails(float dt)
{
    constexpr size_t MAX_TRAIL_POINTS = 64;
    const TrailConfig activeCfg = GetActiveTrailConfig();

    m_registry.View<Transform2D, TrailComponent>([this, dt, &activeCfg](Entity entity, Transform2D& transform, TrailComponent& trail)
    {
        // 1. Synchronize cosmetic state with ball modifiers (FireBall, TempoBall, etc.)
        if (m_registry.HasComponent<BallComponent>(entity))
        {
            const auto& bc = m_registry.GetComponent<BallComponent>(entity);
            if (bc.IsFireBall)
            {
                if (trail.Config.CosmeticId != TrailCosmeticId::FireStreak || trail.Config.Shape != TrailShape::Flame)
                {
                    trail.Config = CosmeticRenderer::BuildTrailConfig(TrailStyle::Flame, Color{255, 160, 30, 255}, Color{255, 40, 10, 255});
                }
            }
            else if (m_isTempoActive)
            {
                if (trail.Config.CosmeticId != TrailCosmeticId::ElectricViolet)
                {
                    trail.Config = TrailPresets::GetPreset(TrailCosmeticId::ElectricViolet);
                }
            }
            else
            {
                trail.Config = activeCfg;
            }
        }

        // 2. Age existing points and prune expired ones
        for (auto& pt : trail.Points)
        {
            pt.Age += dt;
        }

        while (!trail.Points.empty() && trail.Points.back().Age >= trail.Config.Lifetime)
        {
            trail.Points.pop_back();
        }

        // 3. Movement check: stationary or docked balls should not emit new points,
        // allowing existing points to naturally age and shrink away without abrupt popping.
        bool isMoving = true;
        if (m_registry.HasComponent<RigidBody>(entity))
        {
            const auto& rb = m_registry.GetComponent<RigidBody>(entity);
            if (rb.IsKinematic || rb.Velocity.LengthSquared() < 25.0f) // < 5 px/s
            {
                isMoving = false;
            }
        }

        Vector2f currentPos = transform.Position;

        if (!trail.HasRecordedFirst)
        {
            trail.LastRecordedPos = currentPos;
            trail.HasRecordedFirst = true;
            return;
        }

        if (isMoving)
        {
            Vector2f delta = currentPos - trail.LastRecordedPos;
            float dist = delta.Length();

            if (dist >= trail.Config.MinPointDistance)
            {
                // Subdivide if moving fast to prevent sharp angular kinks or gaps
                if (dist > trail.Config.MaxPointDistance && trail.Config.MaxPointDistance > 0.0f)
                {
                    int steps = static_cast<int>(std::floor(dist / trail.Config.MaxPointDistance));
                    steps = std::min(steps, 4);
                    for (int s = 1; s <= steps; ++s)
                    {
                        float alpha = static_cast<float>(s) / static_cast<float>(steps + 1);
                        Vector2f subPos = trail.LastRecordedPos + delta * alpha;
                        trail.Points.push_front(TrailPoint{subPos, 0.0f, trail.Config.StartWidth, trail.Config.StartColor});
                    }
                }

                trail.Points.push_front(TrailPoint{currentPos, 0.0f, trail.Config.StartWidth, trail.Config.StartColor});
                trail.LastRecordedPos = currentPos;

                if (trail.Points.size() > MAX_TRAIL_POINTS)
                {
                    trail.Points.resize(MAX_TRAIL_POINTS);
                }
            }
        }
        else
        {
            // Ball is stationary or docked on paddle
            trail.LastRecordedPos = currentPos;
        }
    });
}

