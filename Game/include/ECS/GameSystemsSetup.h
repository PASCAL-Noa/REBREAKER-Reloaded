#pragma once

#include "Core/ProfileManager.h"
#include "ECS/Components/BallComponent.h"
#include "ECS/Components/BoxCollider.h"
#include "ECS/Components/BrickComponent.h"
#include "ECS/Components/CircleCollider.h"
#include "ECS/Components/PaddleComponent.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/TrailComponent.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Registry.hpp"
#include "ECS/Systems/PhysicsSystem.h"
#include "ECS/Systems/RenderSystem.h"
#include "Graphics/CosmeticRenderer.h"
#include "PowerUps/PowerUpConfig.h"

namespace GameSystems
{
    inline void ConfigurePhysicsSystem(PhysicsSystem& physics)
    {
        physics.SetActiveBoxPredicate([](const Registry& reg, Entity e) -> bool {
            return reg.HasComponent<PaddleComponent>(e);
        });

        physics.SetCircleBoxIgnoreFilter([](const Registry& reg, Entity circleEntity, Entity boxEntity) -> bool {
            if (reg.HasComponent<BrickComponent>(boxEntity) &&
                reg.GetComponent<BrickComponent>(boxEntity).IsRegenerating)
            {
                return true;
            }
            if (reg.HasComponent<BallComponent>(circleEntity) &&
                reg.GetComponent<BallComponent>(circleEntity).IsStuck &&
                reg.HasComponent<PaddleComponent>(boxEntity))
            {
                return true;
            }
            return false;
        });

        physics.SetCircleBoxPierceFilter([](const Registry& reg, Entity circleEntity, Entity boxEntity) -> bool {
            // HandlePaddleCollision owns exact paddle bounce velocity & positioning;
            // skip generic ResolveCollision so it cannot double-invert Velocity.Y downward.
            if (reg.HasComponent<BallComponent>(circleEntity) && reg.HasComponent<PaddleComponent>(boxEntity))
            {
                return true;
            }
            if (!reg.HasComponent<BallComponent>(circleEntity) || !reg.HasComponent<BrickComponent>(boxEntity))
            {
                return false;
            }
            const auto& ballComp = reg.GetComponent<BallComponent>(circleEntity);
            const auto& brickComp = reg.GetComponent<BrickComponent>(boxEntity);
            if (brickComp.IsUnbreakable)
            {
                return ballComp.IsFireBall || ballComp.IsGhost;
            }
            const bool rhythmPierce = ballComp.IsRhythmBoosted &&
                brickComp.HitPoints <= static_cast<uint32_t>(PowerUpManager::Get().Sticky().GetEffectivePerforationHpThreshold());
            return (ballComp.IsBig && PowerUpManager::Get().Big().PiercesBricks) ||
                   ballComp.IsFireBall || ballComp.IsGhost || rhythmPierce;
        });
    }

    inline void ConfigureRenderSystem(RenderSystem& renderSys)
    {
        renderSys.SetCustomEntityRenderer(
            [](const Registry& reg, Renderer& renderer, Entity entity,
               const Transform2D& worldTransform, const SpriteComponent& sprite, float animTime) -> bool
            {
                const float alphaScale = static_cast<float>(sprite.Tint.a) / 255.0f;

                if (reg.HasComponent<PaddleComponent>(entity) && reg.HasComponent<BoxCollider>(entity))
                {
                    if (alphaScale > 0.01f)
                    {
                        const auto& pm = ProfileManager::Get();
                        const auto& box = reg.GetComponent<BoxCollider>(entity);
                        const Vector2f effectiveSize = box.GetEffectiveSize(worldTransform.Scale);
                        CosmeticRenderer::DrawPaddle(
                            renderer,
                            worldTransform.Position,
                            effectiveSize,
                            worldTransform.Rotation,
                            pm.GetEquippedPaddleSkinStyle(),
                            pm.GetEquippedPrimaryColor(),
                            pm.GetEquippedSecondaryColor(),
                            animTime,
                            alphaScale,
                            sprite.TextureId);
                    }
                    return true;
                }

                if (reg.HasComponent<BallComponent>(entity) && reg.HasComponent<CircleCollider>(entity))
                {
                    if (alphaScale > 0.01f)
                    {
                        const auto& pm = ProfileManager::Get();
                        const auto& circle = reg.GetComponent<CircleCollider>(entity);
                        const auto& bc = reg.GetComponent<BallComponent>(entity);
                        const float radius = circle.GetEffectiveRadius(worldTransform.Scale);
                        const bool isTempo = (sprite.Tint.r == 210 && sprite.Tint.g == 160 && sprite.Tint.b == 255);
                        CosmeticRenderer::DrawBall(
                            renderer,
                            worldTransform.Position,
                            radius,
                            pm.GetEquippedBallSkinStyle(),
                            pm.GetEquippedPrimaryColor(),
                            pm.GetEquippedSecondaryColor(),
                            animTime,
                            alphaScale,
                            bc.IsFireBall,
                            bc.IsGhost,
                            isTempo,
                            sprite.TextureId);
                    }
                    return true;
                }

                return false;
            });

        renderSys.SetCustomTrailRenderer(
            [](Renderer& renderer, const TrailComponent& trail, float animTime, std::vector<Vertex>& scratch) {
                CosmeticRenderer::RenderTrail(renderer, trail, animTime, scratch);
            });
    }
} // namespace GameSystems
