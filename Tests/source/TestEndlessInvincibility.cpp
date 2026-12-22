#include <doctest/doctest.h>
#include "ECS/Registry.hpp"
#include "ECS/Systems/BallSystem.h"
#include "ECS/Systems/PhysicsSystem.h"
#include "ECS/GameSystemsSetup.h"
#include "ECS/Components/BallComponent.h"
#include "ECS/Components/BrickComponent.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/RigidBody.h"
#include "ECS/Components/CircleCollider.h"
#include "ECS/Components/BoxCollider.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/PaddleDurabilityComponent.h"
#include "Generators/ProceduralEndlessGenerator.h"
#include "Core/GameContext.h"
#include "Core/GameRules.h"
#include "Events/EventDispatcher.h"
#include "Events/CollisionEvent.h"
#include <cmath>
#include <limits>
#include <vector>
#include <algorithm>

namespace
{
struct HeadlessGameContext
{
    EventDispatcher Events;
    GameRules       Rules;

    uint64_t DummyInput[32]{};
    uint64_t DummyRender[32]{};
    uint64_t DummyResources[32]{};
    uint64_t DummyData[32]{};
    uint64_t DummyScenes[32]{};
    uint64_t DummyAudio[32]{};
    uint64_t DummyTime[32]{};

    GameContext Context;

    HeadlessGameContext()
        : Context{
            *reinterpret_cast<InputManager*>(DummyInput),
            *reinterpret_cast<Renderer*>(DummyRender),
            *reinterpret_cast<ResourceManager*>(DummyResources),
            *reinterpret_cast<GameData*>(DummyData),
            *reinterpret_cast<SceneManager*>(DummyScenes),
            *reinterpret_cast<AudioMixer*>(DummyAudio),
            Events,
            Rules,
            *reinterpret_cast<Timer*>(DummyTime)
        }
    {
    }
};

// Minimal faithful harness mirroring GameScene + EndlessScene bottom-wall,
// temporary defense, wave-transition, and life-loss invariants.
struct EndlessLifeHarness
{
    HeadlessGameContext Ctx;
    Registry            Reg;
    BallSystem          Balls;
    PhysicsSystem       Physics;
    ProceduralEndlessGenerator Generator;

    Entity BottomWall = NULL_ENTITY;
    Entity Paddle     = NULL_ENTITY;

    int   Lives = 3;
    bool  GameOver = false;
    bool  BallActive = true;
    int   WavesCleared = 0;

    // Temporary defense state
    bool  BottomBarrierActive = false;
    int   BottomBarrierCharges = 0;
    float BottomBarrierDuration = 0.0f;

    float GhostBallDuration = 0.0f;
    bool  GhostBallPendingExpiry = false;
    float GhostBallExpiryGraceTimer = 0.0f;

    EndlessLifeHarness()
        : Balls(Reg, Ctx.Context)
        , Physics(Reg, Ctx.Events)
    {
        GameSystems::ConfigurePhysicsSystem(Physics);
        Balls.SetPlayfieldBounds(-800.0f, 800.0f, -450.0f, 450.0f);

        // Create bottom wall matching GameScene (Y = 550, height = 200 -> top face Y = 450)
        BottomWall = Reg.CreateEntity();
        Reg.AddComponent<Transform2D>(BottomWall, Transform2D{Vector2f{0.0f, 550.0f}});
        Reg.AddComponent<BoxCollider>(BottomWall, BoxCollider{Vector2f{1600.0f, 200.0f}, Vector2f{0.0f, 0.0f}, false});
        Reg.AddComponent<RigidBody>(BottomWall, RigidBody{Vector2f{0.0f, 0.0f}, 0.0f, 1.0f, true});

        // Create paddle with durability component
        Paddle = Reg.CreateEntity();
        Reg.AddComponent<Transform2D>(Paddle, Transform2D{Vector2f{0.0f, 300.0f}});
        Reg.AddComponent<BoxCollider>(Paddle, BoxCollider{Vector2f{120.0f, 20.0f}, Vector2f{0.0f, 0.0f}, false});
        Reg.AddComponent<PaddleDurabilityComponent>(Paddle, PaddleDurabilityComponent{});

        // Subscribe to bottom-wall collisions just like GameScene::OnInit
        Ctx.Events.Subscribe<CollisionEvent>([this](const CollisionEvent& e) {
            if (!BallActive) return;
            bool isBallA = Reg.HasComponent<BallComponent>(e.EntityA);
            bool isBallB = Reg.HasComponent<BallComponent>(e.EntityB);
            if (isBallA == isBallB) return;

            Entity ball = isBallA ? e.EntityA : e.EntityB;
            Entity other = isBallA ? e.EntityB : e.EntityA;
            if (other == BottomWall && !Ctx.Rules.GetRule(Rule::Gameplay::Invincible) && !Reg.IsPendingDestroy(ball))
            {
                HandleBottomCollision(ball);
            }
        });
    }

    void SanitizeRulesForEndlessStart()
    {
        if (!Ctx.Rules.GetRule(Rule::Gameplay::ManualOverride))
        {
            Ctx.Rules.SetRule(Rule::Gameplay::InfiniteLives, false);
            Ctx.Rules.SetRule(Rule::Gameplay::InfiniteUltimate, false);
        }
        if (!Ctx.Rules.GetRule(Rule::Gameplay::CheatsUnlocked))
        {
            Ctx.Rules.SetRule(Rule::Gameplay::Invincible, false);
        }
    }

    void ClearTemporaryDefenses()
    {
        BottomBarrierActive = false;
        BottomBarrierCharges = 0;
        BottomBarrierDuration = 0.0f;

        GhostBallDuration = 0.0f;
        GhostBallPendingExpiry = false;
        GhostBallExpiryGraceTimer = 0.0f;

        Reg.View<BallComponent>([](Entity, BallComponent& bc) {
            bc.IsGhost = false;
        });

        auto& dur = Reg.GetComponent<PaddleDurabilityComponent>(Paddle);
        dur.CurrentShield = 0.0f;
        dur.ShieldDuration = 0.0f;
        dur.IsShieldActive = false;
        dur.InvulnerabilityTimer = 0.0f;
    }

    void AdvanceToNextWave()
    {
        ++WavesCleared;
        Reg.View<BrickComponent>([this](Entity e, BrickComponent&) {
            Reg.DestroyEntityDeferred(e);
        });
        Reg.ProcessDeferredCommands();
        ClearTemporaryDefenses();
        Generator.AdvanceWave(Reg, 0);
    }

    void HandleDeath()
    {
        if (GhostBallDuration > 0.0f) return;
        if (!BallActive) return;
        BallActive = false;

        if (!Ctx.Rules.GetRule(Rule::Gameplay::InfiniteLives))
        {
            --Lives;
        }
        if (Lives <= 0 && !Ctx.Rules.GetRule(Rule::Gameplay::InfiniteLives))
        {
            GameOver = true;
        }
        else
        {
            // Respawn fresh primary ball for continued simulation
            Balls.ClearBalls();
            Reg.ProcessDeferredCommands();
            Balls.CreateBall(Vector2f{0.0f, 100.0f}, Vector2f{200.0f, -600.0f}, 0);
            BallActive = true;
        }
    }

    void HandleBottomCollision(Entity ball)
    {
        if (!BallActive) return;
        if (ball == NULL_ENTITY || !Reg.IsAlive(ball) || Reg.IsPendingDestroy(ball)) return;

        const bool ghostWindow = (GhostBallDuration > 0.0f || GhostBallPendingExpiry);
        bool isGhost = (GhostBallDuration > 0.0f);
        if (Reg.HasComponent<BallComponent>(ball))
        {
            auto& bc = Reg.GetComponent<BallComponent>(ball);
            if (ghostWindow)
                isGhost = isGhost || bc.IsGhost;
            else
                bc.IsGhost = false;
        }
        if (isGhost)
        {
            auto& rb = Reg.GetComponent<RigidBody>(ball);
            auto& tr = Reg.GetComponent<Transform2D>(ball);
            tr.Position.Y = 410.0f;
            rb.Velocity.Y = -std::max(600.0f, std::abs(rb.Velocity.Y));
            return;
        }

        if (BottomBarrierActive && (BottomBarrierCharges <= 0 || BottomBarrierDuration <= 0.0f))
        {
            BottomBarrierActive = false;
            BottomBarrierCharges = 0;
            BottomBarrierDuration = 0.0f;
        }
        if (BottomBarrierActive && BottomBarrierCharges > 0 && BottomBarrierDuration > 0.0f)
        {
            auto& rb = Reg.GetComponent<RigidBody>(ball);
            auto& tr = Reg.GetComponent<Transform2D>(ball);
            tr.Position.Y = 415.0f;
            rb.Velocity.Y = -std::max(600.0f, std::abs(rb.Velocity.Y));
            --BottomBarrierCharges;
            if (BottomBarrierCharges <= 0)
            {
                BottomBarrierActive = false;
                BottomBarrierDuration = 0.0f;
            }
            return;
        }

        Balls.UnregisterBall(ball);
        Balls.PruneDeadBalls();

        if (Balls.GetActiveBallCount() > 0)
        {
            auto& rb = Reg.GetComponent<RigidBody>(ball);
            rb.Velocity = Vector2f{0.0f, 0.0f};
            rb.IsKinematic = true;
            Reg.GetComponent<CircleCollider>(ball).IsTrigger = true;
            Reg.DestroyEntityDeferred(ball);
        }
        else
        {
            Balls.ClearBalls();
            HandleDeath();
        }
    }

    void StepFrame(float dt)
    {
        if (GameOver) return;

        // Tick temporary defense timers
        if (BottomBarrierDuration > 0.0f)
        {
            BottomBarrierDuration -= dt;
            if (BottomBarrierDuration <= 0.0f)
            {
                BottomBarrierDuration = 0.0f;
                BottomBarrierActive = false;
                BottomBarrierCharges = 0;
            }
        }
        if (GhostBallDuration > 0.0f || GhostBallPendingExpiry)
        {
            if (GhostBallDuration > 0.0f)
            {
                GhostBallDuration -= dt;
                if (GhostBallDuration <= 0.0f)
                {
                    GhostBallDuration = 0.0f;
                    GhostBallPendingExpiry = true;
                }
            }
            if (GhostBallPendingExpiry)
            {
                GhostBallExpiryGraceTimer += dt;
                if (GhostBallExpiryGraceTimer >= 2.0f)
                {
                    GhostBallPendingExpiry = false;
                    GhostBallExpiryGraceTimer = 0.0f;
                    Reg.View<BallComponent>([](Entity, BallComponent& bc) {
                        bc.IsGhost = false;
                    });
                }
            }
        }

        Physics.OnUpdate(dt);
        Balls.OnUpdate(dt);

        if (BallActive)
        {
            Balls.PruneDeadBalls();
            const std::vector<Entity> oob = Balls.CollectOutOfBoundsBalls(10.0f);
            for (Entity b : oob)
            {
                if (!BallActive) break;
                if (!Ctx.Rules.GetRule(Rule::Gameplay::Invincible))
                {
                    HandleBottomCollision(b);
                }
            }
            Balls.PruneDeadBalls();
            if (BallActive && !Balls.HasActiveBalls() && !Ctx.Rules.GetRule(Rule::Gameplay::Invincible))
            {
                GhostBallDuration = 0.0f;
                GhostBallPendingExpiry = false;
                GhostBallExpiryGraceTimer = 0.0f;
                HandleDeath();
            }
        }

        Reg.ProcessDeferredCommands();
    }
};
} // namespace

TEST_SUITE("Endless Mode Invincibility Regression Tests (#109)")
{
    TEST_CASE("BallSystem prunes dead and pending-destroy balls and rejects invalid registrations")
    {
        HeadlessGameContext ctx;
        Registry reg;
        BallSystem balls(reg, ctx.Context);

        // Null / dead registrations must be rejected
        balls.RegisterBall(NULL_ENTITY);
        CHECK(balls.GetBallCount() == 0);
        CHECK(balls.GetActiveBallCount() == 0);
        CHECK_FALSE(balls.HasActiveBalls());

        Entity b1 = balls.CreateBall(Vector2f{0.0f, 0.0f}, Vector2f{300.0f, -500.0f}, 0);
        Entity b2 = balls.CreateBall(Vector2f{50.0f, 0.0f}, Vector2f{-300.0f, -500.0f}, 0);
        CHECK(balls.GetActiveBallCount() == 2);
        CHECK(balls.HasActiveBalls());

        // Pending-destroy ball must immediately stop counting as active
        reg.DestroyEntityDeferred(b1);
        CHECK(balls.GetActiveBallCount() == 1);
        CHECK(balls.HasActiveBalls());

        // Attempting to re-register a pending-destroy ball must be ignored
        balls.RegisterBall(b1);
        balls.PruneDeadBalls();
        CHECK(balls.GetBallCount() == 1);
        CHECK(balls.GetActiveBallCount() == 1);

        // Destroying remaining ball leaves zero active balls
        reg.DestroyEntityDeferred(b2);
        CHECK(balls.GetActiveBallCount() == 0);
        CHECK_FALSE(balls.HasActiveBalls());

        reg.ProcessDeferredCommands();
        balls.RegisterBall(b2); // Already destroyed
        balls.PruneDeadBalls();
        CHECK(balls.GetBallCount() == 0);
        CHECK_FALSE(balls.HasActiveBalls());
    }

    TEST_CASE("BallSystem detects tunneled out-of-bounds balls and sanitizes NaN velocity/position")
    {
        HeadlessGameContext ctx;
        Registry reg;
        BallSystem balls(reg, ctx.Context);
        balls.SetPlayfieldBounds(-800.0f, 800.0f, -450.0f, 450.0f);

        Entity normalBall = balls.CreateBall(Vector2f{0.0f, 100.0f}, Vector2f{300.0f, 500.0f}, 0);
        Entity tunneledBall = balls.CreateBall(Vector2f{25.0f, 720.0f}, Vector2f{0.0f, 1800.0f}, 0);
        Entity kinematicBall = balls.CreateBall(Vector2f{0.0f, 720.0f}, Vector2f{0.0f, 0.0f}, 0);
        reg.GetComponent<RigidBody>(kinematicBall).IsKinematic = true;

        std::vector<Entity> oob = balls.CollectOutOfBoundsBalls(10.0f);
        REQUIRE(oob.size() == 1);
        CHECK(oob[0] == tunneledBall);

        // Inject NaN velocity into normalBall -> BallSystem::OnUpdate must sanitize it to finite velocity
        const float nanVal = std::numeric_limits<float>::quiet_NaN();
        reg.GetComponent<RigidBody>(normalBall).Velocity = Vector2f{nanVal, nanVal};
        balls.OnUpdate(1.0f / 60.0f);

        const auto& velAfter = reg.GetComponent<RigidBody>(normalBall).Velocity;
        CHECK(std::isfinite(velAfter.X));
        CHECK(std::isfinite(velAfter.Y));
        CHECK((velAfter.X * velAfter.X + velAfter.Y * velAfter.Y) > 1.0f);

        // Inject NaN position -> CollectOutOfBoundsBalls must flag it so it can never become an invisible ghost
        reg.GetComponent<Transform2D>(normalBall).Position = Vector2f{nanVal, nanVal};
        oob = balls.CollectOutOfBoundsBalls(10.0f);
        CHECK(std::find(oob.begin(), oob.end(), normalBall) != oob.end());
    }

    TEST_CASE("Multi-wave Endless progression: losing all balls decrements lives and triggers Game Over even after power-ups and tunneled balls")
    {
        EndlessLifeHarness sim;
        sim.Generator.Reset(42u);
        sim.Generator.GenerateWave(1, sim.Reg, 0);

        // Simulate leaked rules from Editor/Sandbox before Endless starts
        sim.Ctx.Rules.SetRule(Rule::Gameplay::ManualOverride, false);
        sim.Ctx.Rules.SetRule(Rule::Gameplay::CheatsUnlocked, false);
        sim.Ctx.Rules.SetRule(Rule::Gameplay::InfiniteLives, true);
        sim.Ctx.Rules.SetRule(Rule::Gameplay::InfiniteUltimate, true);
        sim.Ctx.Rules.SetRule(Rule::Gameplay::Invincible, true);
        sim.SanitizeRulesForEndlessStart();

        CHECK_FALSE(sim.Ctx.Rules.GetRule(Rule::Gameplay::InfiniteLives));
        CHECK_FALSE(sim.Ctx.Rules.GetRule(Rule::Gameplay::InfiniteUltimate));
        CHECK_FALSE(sim.Ctx.Rules.GetRule(Rule::Gameplay::Invincible));

        // Spawn MultiBall + activate BottomBarrier + GhostBall + Paddle Shield on Wave 1
        Entity b1 = sim.Balls.CreateBall(Vector2f{-120.0f, 350.0f}, Vector2f{0.0f, 900.0f}, 0);
        Entity b2 = sim.Balls.CreateBall(Vector2f{120.0f, 350.0f}, Vector2f{0.0f, 900.0f}, 0);
        sim.BottomBarrierActive = true;
        sim.BottomBarrierCharges = 2;
        sim.BottomBarrierDuration = 10.0f;
        sim.GhostBallDuration = 4.0f;
        sim.Reg.GetComponent<BallComponent>(b1).IsGhost = true;
        sim.Reg.GetComponent<BallComponent>(b2).IsGhost = true;
        auto& paddleDur = sim.Reg.GetComponent<PaddleDurabilityComponent>(sim.Paddle);
        paddleDur.CurrentShield = 50.0f;
        paddleDur.ShieldDuration = 15.0f;
        paddleDur.IsShieldActive = true;
        paddleDur.InvulnerabilityTimer = 1.5f;

        // Advance through 12 waves (simulating an extended Endless run)
        for (int w = 0; w < 12; ++w)
        {
            sim.AdvanceToNextWave();

            // Temporary defenses MUST be cleared on every wave transition
            CHECK_FALSE(sim.BottomBarrierActive);
            CHECK(sim.BottomBarrierCharges == 0);
            CHECK(sim.BottomBarrierDuration == doctest::Approx(0.0f));
            CHECK(sim.GhostBallDuration == doctest::Approx(0.0f));
            CHECK_FALSE(sim.GhostBallPendingExpiry);
            CHECK_FALSE(sim.Reg.GetComponent<PaddleDurabilityComponent>(sim.Paddle).IsShieldActive);
            CHECK(sim.Reg.GetComponent<PaddleDurabilityComponent>(sim.Paddle).InvulnerabilityTimer == doctest::Approx(0.0f));

            sim.Reg.View<BallComponent>([](Entity, BallComponent& bc) {
                CHECK_FALSE(bc.IsGhost);
            });
        }
        CHECK(sim.Generator.GetCurrentWave() == 13);

        // Edge case 1 (Wave 13): Stale IsGhost flag + tunneled ghost ball + normal ball loss -> Life 3 -> 2
        sim.Reg.GetComponent<BallComponent>(b1).IsGhost = true; // stale flag with GhostBallDuration == 0
        sim.Reg.GetComponent<Transform2D>(b1).Position = Vector2f{0.0f, 700.0f}; // tunneled past bottom wall
        sim.Reg.GetComponent<Transform2D>(b2).Position = Vector2f{40.0f, 445.0f};
        sim.Reg.GetComponent<RigidBody>(b2).Velocity = Vector2f{0.0f, 1200.0f};

        for (int i = 0; i < 5 && sim.Lives == 3; ++i)
        {
            sim.StepFrame(1.0f / 60.0f);
        }
        CHECK(sim.Lives == 2);
        CHECK_FALSE(sim.GameOver);

        // Edge case 2 (Wave 14): BottomBarrier with 1 charge blocks once, then 2nd drop decrements Life 2 -> 1
        sim.AdvanceToNextWave();
        sim.BottomBarrierActive = true;
        sim.BottomBarrierCharges = 1;
        sim.BottomBarrierDuration = 8.0f;

        REQUIRE(sim.Balls.GetActiveBallCount() == 1);
        Entity activeBall = sim.Balls.GetBalls().front();
        sim.Reg.GetComponent<Transform2D>(activeBall).Position = Vector2f{0.0f, 442.0f};
        sim.Reg.GetComponent<RigidBody>(activeBall).Velocity = Vector2f{0.0f, 900.0f};
        sim.StepFrame(1.0f / 60.0f);

        // First drop deflected by barrier; charge exhausted
        CHECK(sim.Lives == 2);
        CHECK_FALSE(sim.BottomBarrierActive);
        CHECK(sim.BottomBarrierCharges == 0);

        // Second drop has no barrier -> Life 2 -> 1
        sim.Reg.GetComponent<Transform2D>(activeBall).Position = Vector2f{0.0f, 442.0f};
        sim.Reg.GetComponent<RigidBody>(activeBall).Velocity = Vector2f{0.0f, 900.0f};
        for (int i = 0; i < 5 && sim.Lives == 2; ++i)
        {
            sim.StepFrame(1.0f / 60.0f);
        }
        CHECK(sim.Lives == 1);
        CHECK_FALSE(sim.GameOver);

        // Edge case 3 (Wave 15): Zero-ball failsafe when all balls vanish unexpectedly -> Life 1 -> 0 & Game Over!
        sim.AdvanceToNextWave();
        REQUIRE(sim.Balls.GetActiveBallCount() == 1);
        Entity vanishedBall = sim.Balls.GetBalls().front();
        sim.Reg.DestroyEntityDeferred(vanishedBall);
        sim.Reg.ProcessDeferredCommands();

        sim.StepFrame(1.0f / 60.0f);
        CHECK(sim.Lives == 0);
        CHECK(sim.GameOver);
    }

    TEST_CASE("GhostBall expiry grace caps at 2 seconds and clears IsGhost across all balls")
    {
        EndlessLifeHarness sim;
        Entity b1 = sim.Balls.CreateBall(Vector2f{0.0f, 0.0f}, Vector2f{0.0f, -600.0f}, 0);
        Entity b2 = sim.Balls.CreateBall(Vector2f{60.0f, 0.0f}, Vector2f{0.0f, -600.0f}, 0);
        sim.Reg.GetComponent<BallComponent>(b1).IsGhost = true;
        sim.Reg.GetComponent<BallComponent>(b2).IsGhost = true;

        sim.GhostBallDuration = 0.5f;
        sim.GhostBallPendingExpiry = false;
        sim.GhostBallExpiryGraceTimer = 0.0f;

        // Tick 0.6s -> enters pending expiry
        sim.StepFrame(0.6f);
        CHECK(sim.GhostBallDuration == doctest::Approx(0.0f));
        CHECK(sim.GhostBallPendingExpiry);

        // Tick 2.1s -> grace cap expires and scrubs IsGhost on every ball
        sim.StepFrame(2.1f);
        CHECK_FALSE(sim.GhostBallPendingExpiry);
        CHECK_FALSE(sim.Reg.GetComponent<BallComponent>(b1).IsGhost);
        CHECK_FALSE(sim.Reg.GetComponent<BallComponent>(b2).IsGhost);
    }
}
