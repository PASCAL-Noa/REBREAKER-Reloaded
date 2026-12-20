#include "Scenes/StoryScene.h"
#include "Story/StoryRenderHelpers.h"
#include "PowerUps/PowerUpConfig.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/BoxCollider.h"
#include "ECS/Components/CircleCollider.h"
#include "ECS/Components/RigidBody.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/BrickComponent.h"
#include "ECS/Components/PowerUpComponent.h"
#include "ECS/Components/HazardZoneComponent.h"
#include "ECS/Components/EnvironmentalProjectileComponent.h"
#include "ECS/Systems/DynamicEventSystem.h"
#include "Math/Physics.h"
#include "AudioMixer.h"
#include "Data/Vertex.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace StoryHelpers;

void StoryScene::ResetTurretsAndProjectiles()
{
    m_triangleProjectiles.clear();
    for (Entity b : m_bossBullets)
    {
        if (m_registry.IsAlive(b))
        {
            m_registry.DestroyEntityDeferred(b);
        }
    }
    m_bossBullets.clear();
    m_bossUltimatePlasmaOrbs.clear();
    m_bossPlasmaOverlayTimer = 0.0f;

    if (m_bossEntity != NULL_ENTITY && m_registry.IsAlive(m_bossEntity) &&
        m_registry.HasComponent<BossComponent>(m_bossEntity))
    {
        m_registry.GetComponent<BossComponent>(m_bossEntity).LaserBeams.clear();
    }

    float stagger = 0.0f;
    for (auto& tb : m_turretBricks)
    {
        tb.ShootTimer = std::max(tb.Cooldown, 2.2f) + stagger;
        stagger += 0.45f;
        if (m_registry.IsAlive(tb.EntityId) && m_registry.HasComponent<SpriteComponent>(tb.EntityId))
        {
            m_registry.GetComponent<SpriteComponent>(tb.EntityId).Tint = tb.BaseTint;
        }
    }
}

void StoryScene::UpdateTurretBricks(float dt, GameContext& context)
{
    if (IsCountdownActive() || IsPaddleExploding() || IsBallDying() || IsBallAttached())
    {
        return;
    }
    for (auto it = m_turretBricks.begin(); it != m_turretBricks.end(); )
    {
        if (!m_registry.IsAlive(it->EntityId) || !m_registry.HasComponent<BrickComponent>(it->EntityId) ||
            m_registry.GetComponent<BrickComponent>(it->EntityId).HitPoints == 0)
        {
            it = m_turretBricks.erase(it);
            continue;
        }

        if (m_registry.GetComponent<BrickComponent>(it->EntityId).IsDescending)
        {
            ++it;
            continue;
        }

        it->ShootTimer -= dt;

        if (it->ShootTimer <= 0.45f && m_registry.HasComponent<Transform2D>(it->EntityId))
        {
            const float pulse = 0.5f + 0.5f * std::sin(it->ShootTimer * 30.0f);
            if (m_registry.HasComponent<SpriteComponent>(it->EntityId))
            {
                m_registry.GetComponent<SpriteComponent>(it->EntityId).Tint = Color{
                    255,
                    static_cast<uint8_t>(std::min(255.0f, static_cast<float>(it->BaseTint.g) + 140.0f * pulse)),
                    static_cast<uint8_t>(std::min(255.0f, static_cast<float>(it->BaseTint.b) + 140.0f * pulse)),
                    255
                };
            }
        }

        if (it->ShootTimer <= 0.0f)
        {
            it->ShootTimer = it->Cooldown;

            if (m_registry.HasComponent<Transform2D>(it->EntityId))
            {
                const auto& bTrans = m_registry.GetComponent<Transform2D>(it->EntityId);
                const Vector2f spawnPos{bTrans.Position.X, bTrans.Position.Y + 18.0f};

                TriangleProjectile proj;
                proj.Position = spawnPos;
                proj.Velocity = Vector2f{0.0f, 210.0f + static_cast<float>(m_currentChapterIndex) * 20.0f};
                proj.Size = 16.0f;
                proj.Damage = 32.0f;
                proj.Tint = it->BaseTint;
                m_triangleProjectiles.push_back(proj);

                SpawnExplosionParticles(spawnPos, it->BaseTint, 12);
                if (m_audioEnabled && m_bossLaserSfxId != 0)
                {
                    context.Audio.PlaySfx(m_bossLaserSfxId, 55.0f, 1.45f);
                }
            }

            if (m_registry.HasComponent<SpriteComponent>(it->EntityId))
            {
                m_registry.GetComponent<SpriteComponent>(it->EntityId).Tint = it->BaseTint;
            }
        }

        ++it;
    }
}

void StoryScene::UpdateTriangleProjectiles(float dt, GameContext& context)
{
    if (m_triangleProjectiles.empty()) return;
    if (IsCountdownActive() || IsPaddleExploding() || IsBallDying())
    {
        return;
    }

    const bool hasPaddle = m_registry.IsAlive(m_paddle) && !IsPaddleExploding() &&
                           m_registry.HasComponent<Transform2D>(m_paddle) &&
                           m_registry.HasComponent<BoxCollider>(m_paddle);

    Vector2f paddlePos{0.0f, 350.0f};
    Vector2f halfSize{60.0f, 10.0f};
    if (hasPaddle)
    {
        const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
        const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
        paddlePos = pTrans.Position;
        halfSize = pCol.GetEffectiveSize(pTrans.Scale) * 0.5f;
    }

    for (auto it = m_triangleProjectiles.begin(); it != m_triangleProjectiles.end(); )
    {
        it->Position += it->Velocity * dt;

        if (it->Position.Y > 450.0f)
        {
            it = m_triangleProjectiles.erase(it);
            continue;
        }

        if (hasPaddle && !IsPaddleExploding())
        {
            const float projW = it->Size * 0.75f;
            const float projH = it->Size * 0.85f;

            const bool hitX = (it->Position.X + projW >= paddlePos.X - halfSize.X) &&
                              (it->Position.X - projW <= paddlePos.X + halfSize.X);
            const bool hitY = (it->Position.Y + projH >= paddlePos.Y - halfSize.Y) &&
                              (it->Position.Y - projH <= paddlePos.Y + halfSize.Y + 6.0f);

            if (hitX && hitY)
            {
                const Vector2f impactPos = it->Position;
                const float dmg = it->Damage;
                it = m_triangleProjectiles.erase(it);

                DamagePaddle(dmg, impactPos, context);
                if (IsPaddleExploding())
                {
                    return;
                }
                continue;
            }
        }

        ++it;
    }
}

void StoryScene::OnPaddleShattered(GameContext& /*context*/)
{
    ResetTurretsAndProjectiles();
    m_act3Encounter.ResetTransientOnLifeLost();
    if (IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.ResetCombatTransientState();
        // If player loses a life during the 1-HP Final Stand (before floor crash), cleanly replay the Final Stand!
        auto& rt = m_bossFsm.GetRuntime();
        if (m_bossFsm.GetCurrentStateId() == BossBehaviorState::Defeated && !rt.DefeatCinematicComplete && rt.CurrentHealth > 0.0f)
        {
            rt.DefeatTimer = 0.0f;
            rt.SubStage = 0;
            rt.HostileBumpersActive = true;
            rt.IsChargingDive = false;
            rt.ChargeTelegraphActive = false;
            rt.CurrentPosition = rt.BasePosition;
        }
    }
}

void StoryScene::OnLifeLost(GameContext& /*context*/)
{
    ResetTurretsAndProjectiles();
    m_act3Encounter.ResetTransientOnLifeLost();
    if (IsPlasmaDreadnoughtEncounter())
    {
        m_plasmaArena.ResetCombatTransientState();
        auto& rt = m_bossFsm.GetRuntime();
        if (m_bossFsm.GetCurrentStateId() == BossBehaviorState::Defeated && !rt.DefeatCinematicComplete && rt.CurrentHealth > 0.0f)
        {
            rt.DefeatTimer = 0.0f;
            rt.SubStage = 0;
            rt.HostileBumpersActive = true;
            rt.IsChargingDive = false;
            rt.ChargeTelegraphActive = false;
            rt.CurrentPosition = rt.BasePosition;
        }
    }
}

void StoryScene::CheckHazardPaddleCollisions(GameContext& context)
{
    if (IsPaddleExploding() || !m_registry.IsAlive(m_paddle)) return;
    if (!m_registry.HasComponent<Transform2D>(m_paddle) || !m_registry.HasComponent<BoxCollider>(m_paddle) ||
        !m_registry.HasComponent<PaddleDurabilityComponent>(m_paddle))
        return;

    const auto& pTrans = m_registry.GetComponent<Transform2D>(m_paddle);
    const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);

    m_registry.View<Transform2D, HazardZoneComponent>([&](Entity, const Transform2D& hTrans, HazardZoneComponent& hComp)
    {
        if (!hComp.IsActive || IsPaddleExploding()) return;
        const float dx = std::abs(pTrans.Position.X - hTrans.Position.X);
        const float dy = std::abs(pTrans.Position.Y - hTrans.Position.Y);
        if (dx < (hComp.Size.X * 0.5f + pCol.GetEffectiveSize(pTrans.Scale).X * 0.5f) &&
            dy < (hComp.Size.Y * 0.5f + pCol.GetEffectiveSize(pTrans.Scale).Y * 0.5f))
        {
            DamagePaddle(14.0f, pTrans.Position, context);
        }
    });

    if (IsPaddleExploding()) return;

    if (mp_eventSystem)
    {
        for (Entity proj : mp_eventSystem->GetActiveProjectiles())
        {
            if (IsPaddleExploding()) break;
            if (!m_registry.IsAlive(proj) || !m_registry.HasComponent<Transform2D>(proj) ||
                !m_registry.HasComponent<CircleCollider>(proj) || !m_registry.HasComponent<EnvironmentalProjectileComponent>(proj))
                continue;

            const auto& epc = m_registry.GetComponent<EnvironmentalProjectileComponent>(proj);
            if (epc.IsDeflected) continue;

            const auto& mTrans = m_registry.GetComponent<Transform2D>(proj);
            const auto& mCol = m_registry.GetComponent<CircleCollider>(proj);

            if (Physics::IntersectCircleAABB(mCol, mTrans, pCol, pTrans).IsColliding)
            {
                DamagePaddle(22.0f, mTrans.Position, context);
            }
        }
    }
}

void StoryScene::HandleBrickCollision(Entity entity, Entity ballEntity, bool isLaser, bool isExplosion, int damage)
{
    GameScene::HandleBrickCollision(entity, ballEntity, isLaser, isExplosion, damage);
}

void StoryScene::SpawnPowerUpCapsule(const Vector2f& position, PowerUpType type)
{
    Entity capsule = m_registry.CreateEntity();
    m_registry.AddComponent<Transform2D>(capsule, Transform2D{position, 0.0f, Vector2f{1.0f, 1.0f}});
    m_registry.AddComponent<BoxCollider>(capsule, BoxCollider{Vector2f{36.0f, 36.0f}, Vector2f{0.0f, 0.0f}, false, true});
    m_registry.AddComponent<RigidBody>(capsule, RigidBody{Vector2f{0.0f, 220.0f}, 1.0f, 1.0f, true});
    m_registry.AddComponent<PowerUpComponent>(capsule, PowerUpComponent{type, 220.0f, false});

    uint32_t orbTex = GetPowerUpOrbTexture(type);
    Color color = (orbTex != m_brickTexId) ? Colors::White : GetPowerUpColor(type);
    m_registry.AddComponent<SpriteComponent>(capsule, SpriteComponent{orbTex, color, 3});
}


void StoryScene::RenderTurretBricks(GameContext& context)
{
    for (const auto& tb : m_turretBricks)
    {
        if (!m_registry.IsAlive(tb.EntityId) || !m_registry.HasComponent<Transform2D>(tb.EntityId))
            continue;
        if (m_registry.HasComponent<BrickComponent>(tb.EntityId) && m_registry.GetComponent<BrickComponent>(tb.EntityId).IsDescending)
            continue;

        const auto& bTrans = m_registry.GetComponent<Transform2D>(tb.EntityId);
        const Vector2f pos = bTrans.Position;

        const float triW = 14.0f;
        const float triH = 12.0f;
        std::vector<Vertex> iconVerts = {
            Vertex{pos.X - triW * 0.5f, pos.Y - triH * 0.4f, Color{255, 230, 230, 240}, 0.0f, 0.0f},
            Vertex{pos.X + triW * 0.5f, pos.Y - triH * 0.4f, Color{255, 230, 230, 240}, 0.0f, 0.0f},
            Vertex{pos.X, pos.Y + triH * 0.7f, Color{255, 255, 255, 255}, 0.0f, 0.0f}
        };
        context.Render.DrawVertices(iconVerts, PrimitiveType::Triangles);

        if (tb.ShootTimer <= 0.45f)
        {
            const float chargeRatio = 1.0f - (tb.ShootTimer / 0.45f);
            const float muzzleRadius = 8.0f + 6.0f * chargeRatio;
            context.Render.DrawCircle(muzzleRadius, Transform2D{Vector2f{pos.X, pos.Y + 14.0f}},
                                      Color{255, 95, 45, static_cast<uint8_t>(200 * chargeRatio)});
        }
    }
}

void StoryScene::RenderTriangleProjectiles(GameContext& context)
{
    for (const auto& proj : m_triangleProjectiles)
    {
        const Vector2f pos = proj.Position;
        const float w = proj.Size * 0.75f;
        const float h = proj.Size * 0.85f;

        std::vector<Vertex> verts = {
            Vertex{pos.X - w, pos.Y - h * 0.6f, proj.Tint, 0.0f, 0.0f},
            Vertex{pos.X + w, pos.Y - h * 0.6f, proj.Tint, 0.0f, 0.0f},
            Vertex{pos.X, pos.Y + h * 0.8f, Color{255, 230, 110, 255}, 0.0f, 0.0f}
        };
        context.Render.DrawVertices(verts, PrimitiveType::Triangles);

        const Color outlineCol{255, 245, 185, 255};
        context.Render.DrawLine(Vector2f{pos.X - w, pos.Y - h * 0.6f}, Vector2f{pos.X + w, pos.Y - h * 0.6f}, outlineCol, 2.0f);
        context.Render.DrawLine(Vector2f{pos.X + w, pos.Y - h * 0.6f}, Vector2f{pos.X, pos.Y + h * 0.8f}, outlineCol, 2.0f);
        context.Render.DrawLine(Vector2f{pos.X, pos.Y + h * 0.8f}, Vector2f{pos.X - w, pos.Y - h * 0.6f}, outlineCol, 2.0f);

        context.Render.DrawPointLight(pos, 45.0f, proj.Tint, 0.85f, BlendMode::Add);
    }
}

