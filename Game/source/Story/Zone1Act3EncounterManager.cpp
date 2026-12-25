#include "Story/Zone1Act3EncounterManager.h"
#include "Story/StoryRenderHelpers.h"
#include "Resources/ResourceManager.h"
#include "Graphics/Renderer.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr float kPlayfieldHalfW = 790.0f;
constexpr float kPlayfieldMinY  = -440.0f;
constexpr float kPlayfieldFloorY = 435.0f;
constexpr float kRadToDeg = 57.2957795f;
}

Zone1Act3EncounterManager::Zone1Act3EncounterManager()
    : m_rng(7331u)
{
    m_orbitalBricks.reserve(16);
    m_mobs.reserve(12);
    m_projectiles.reserve(24);
    m_shockwaves.reserve(16);
}

void Zone1Act3EncounterManager::LoadAssets(ResourceManager& resources)
{
    m_skirmisherTexId   = resources.LoadResource("Resources/sprite/story/zone1/z1_mob_skirmisher.png");
    m_dasherTexId       = resources.LoadResource("Resources/sprite/story/zone1/z1_mob_dasher.png");
    m_deflectorTexId    = resources.LoadResource("Resources/sprite/story/zone1/z1_mob_deflector.png");
    m_orbitalBrickTexId = resources.LoadResource("Resources/sprite/story/zone1/z1_orbital_brick.png");

    m_orbitalWaveSfxId     = resources.LoadResource("Resources/audio/sfx/z1_orbital_wave.wav");
    m_skirmisherFireSfxId  = resources.LoadResource("Resources/audio/sfx/z1_skirmisher_fire.wav");
    m_dasherChargeSfxId    = resources.LoadResource("Resources/audio/sfx/z1_dasher_charge.wav");
    m_dasherLaunchSfxId    = resources.LoadResource("Resources/audio/sfx/z1_dasher_launch.wav");
    m_deflectorBounceSfxId = resources.LoadResource("Resources/audio/sfx/z1_deflector_superbounce.wav");
    m_mobDestroySfxId      = resources.LoadResource("Resources/audio/sfx/z1_mob_destroy.wav");
    m_droneReinforceSfxId  = resources.LoadResource("Resources/audio/sfx/z1_drone_reinforce.wav");
}

void Zone1Act3EncounterManager::Reset(int stageInChapter, bool active)
{
    ClearAll();
    m_active = active;
    m_orbitalWavesEnabled = active;
    m_stageInChapter = std::clamp(stageInChapter, 7, 9);
    m_time = 0.0f;
    m_orbitalAlertTimer = 0.0f;

    // Regular orbital brick wave cadence escalates smoothly from 1-7 -> 1-8 -> 1-9
    if (m_stageInChapter == 7)
    {
        m_orbitalWaveInterval = 13.0f;
        m_orbitalWaveTimer = 6.5f;
        m_orbitalWaveCount = 3;
    }
    else if (m_stageInChapter == 8)
    {
        m_orbitalWaveInterval = 11.5f;
        m_orbitalWaveTimer = 5.8f;
        m_orbitalWaveCount = 4;
    }
    else
    {
        m_orbitalWaveInterval = 10.0f;
        m_orbitalWaveTimer = 5.0f;
        m_orbitalWaveCount = 5;
    }

    m_rng.seed(7331u + static_cast<uint32_t>(m_stageInChapter * 97));
}

void Zone1Act3EncounterManager::ResetTransientOnLifeLost()
{
    m_projectiles.clear();
    m_orbitalBricks.clear();
    m_shockwaves.clear();
    m_orbitalAlertTimer = 0.0f;
    m_orbitalWaveTimer = std::max(m_orbitalWaveTimer, 4.5f);

    // Pull any dashing/charging mobs cleanly back to patrol so respawn is fair
    for (auto& mob : m_mobs)
    {
        if (!mob.Alive) continue;
        if (mob.Kind == Act3MobKind::PlasmaDasher)
        {
            mob.Position = mob.HomePosition;
            mob.Velocity = Vector2f{0.0f, 0.0f};
            mob.ActionState = 0;
            mob.ActionTimer = 3.2f;
        }
        else if (mob.Kind == Act3MobKind::PlasmaSkirmisher)
        {
            mob.ActionState = 0;
            mob.ActionTimer = 2.6f;
        }
    }
}

void Zone1Act3EncounterManager::ClearAll()
{
    m_orbitalBricks.clear();
    m_mobs.clear();
    m_projectiles.clear();
    m_shockwaves.clear();
    m_orbitalAlertTimer = 0.0f;
}

void Zone1Act3EncounterManager::SpawnWaveEntities(int stageInChapter, int waveIndex)
{
    if (!m_active) return;

    auto addSkirmisher = [&](Vector2f home, float ampX, float spd, float phase, float firstShot) {
        Act3Mob m;
        m.Kind = Act3MobKind::PlasmaSkirmisher;
        m.Position = Vector2f{home.X, home.Y - 260.0f};
        m.HomePosition = home;
        m.HalfW = 46.0f;
        m.HalfH = 30.0f;
        m.PatrolAmpX = ampX;
        m.PatrolSpeed = spd;
        m.Phase = phase;
        m.HitPoints = 2;
        m.MaxHitPoints = 2;
        m.ActionState = 0;
        m.ActionTimer = firstShot;
        m_mobs.push_back(m);
    };

    auto addDasher = [&](Vector2f home, float ampX, float spd, float phase, float firstDash) {
        Act3Mob m;
        m.Kind = Act3MobKind::PlasmaDasher;
        m.Position = Vector2f{home.X, home.Y - 280.0f};
        m.HomePosition = home;
        m.HalfW = 34.0f;
        m.HalfH = 38.0f;
        m.PatrolAmpX = ampX;
        m.PatrolSpeed = spd;
        m.Phase = phase;
        m.HitPoints = 1;
        m.MaxHitPoints = 1;
        m.ActionState = 0;
        m.ActionTimer = firstDash;
        m_mobs.push_back(m);
    };

    auto addDeflector = [&](Vector2f home, float ampX, float spd, float phase) {
        Act3Mob m;
        m.Kind = Act3MobKind::TopWeakDeflector;
        m.Position = home;
        m.HomePosition = home;
        m.HalfW = 58.0f;
        m.HalfH = 28.0f;
        m.PatrolAmpX = ampX;
        m.PatrolSpeed = spd;
        m.Phase = phase;
        m.HitPoints = 1;
        m.MaxHitPoints = 1;
        m_mobs.push_back(m);
    };

    // Keep alive mobs from previous wave capped cleanly, then spawn wave reinforcements
    if (stageInChapter == 7) // 1-7 ASTEROID DRIFT
    {
        if (waveIndex == 1)
        {
            addSkirmisher(Vector2f{0.0f, -55.0f}, 260.0f, 1.25f, 0.0f, 2.8f);
            addDeflector(Vector2f{0.0f, 95.0f}, 240.0f, 1.10f, 1.2f);
        }
        else
        {
            addSkirmisher(Vector2f{-220.0f, -65.0f}, 160.0f, 1.45f, 0.4f, 2.4f);
            addDasher(Vector2f{240.0f, -110.0f}, 180.0f, 1.65f, 2.1f, 3.4f);
            TriggerOrbitalBrickWave(4);
        }
    }
    else if (stageInChapter == 8) // 1-8 PLASMA CONDUIT
    {
        if (waveIndex == 1)
        {
            addSkirmisher(Vector2f{-250.0f, -50.0f}, 150.0f, 1.35f, 0.0f, 2.6f);
            addDasher(Vector2f{250.0f, -100.0f}, 170.0f, 1.55f, 1.7f, 3.6f);
            addDeflector(Vector2f{0.0f, 88.0f}, 260.0f, 1.25f, 0.8f);
        }
        else if (waveIndex == 2)
        {
            addSkirmisher(Vector2f{240.0f, -70.0f}, 170.0f, 1.50f, 1.1f, 2.2f);
            addDeflector(Vector2f{-250.0f, 75.0f}, 140.0f, 1.35f, 3.14f);
            TriggerOrbitalBrickWave(5);
        }
        else
        {
            addSkirmisher(Vector2f{-220.0f, -65.0f}, 160.0f, 1.55f, 0.2f, 2.1f);
            addDasher(Vector2f{0.0f, -125.0f}, 260.0f, 1.75f, 2.4f, 3.0f);
            TriggerOrbitalBrickWave(5);
        }
    }
    else // 1-9 DREADNOUGHT VANGUARD
    {
        if (waveIndex == 1)
        {
            addSkirmisher(Vector2f{-280.0f, -45.0f}, 150.0f, 1.40f, 0.0f, 2.4f);
            addSkirmisher(Vector2f{ 280.0f, -45.0f}, 150.0f, 1.40f, 3.14f, 3.5f);
            addDeflector(Vector2f{-210.0f, 92.0f}, 130.0f, 1.25f, 0.5f);
            addDeflector(Vector2f{ 210.0f, 92.0f}, 130.0f, 1.25f, 3.64f);
        }
        else if (waveIndex == 2)
        {
            addDasher(Vector2f{-240.0f, -105.0f}, 165.0f, 1.65f, 0.3f, 2.8f);
            addDasher(Vector2f{ 240.0f, -105.0f}, 165.0f, 1.65f, 3.4f, 4.4f);
            TriggerOrbitalBrickWave(6);
        }
        else
        {
            addSkirmisher(Vector2f{0.0f, -60.0f}, 310.0f, 1.60f, 0.7f, 2.0f);
            addDasher(Vector2f{-260.0f, -115.0f}, 170.0f, 1.80f, 1.8f, 2.9f);
            addDeflector(Vector2f{0.0f, 95.0f}, 280.0f, 1.40f, 0.0f);
            TriggerOrbitalBrickWave(6);
        }
    }
}

void Zone1Act3EncounterManager::SpawnCustomMob(Act3MobKind kind, const Vector2f& homePos,
                                               float ampX, float speed, float phase, int hp,
                                               float attackCooldown, float attackSpeed, float damage,
                                               float bounceBoost)
{
    m_active = true;
    Act3Mob m;
    m.Kind = kind;
    m.HomePosition = homePos;
    m.Position = (kind == Act3MobKind::TopWeakDeflector) ? homePos : Vector2f{homePos.X, homePos.Y - 220.0f};
    m.PatrolAmpX = std::clamp(ampX, 0.0f, 420.0f);
    m.PatrolSpeed = std::clamp(speed, 0.0f, 5.0f);
    m.Phase = phase;
    m.HitPoints = std::max(1, hp);
    m.MaxHitPoints = m.HitPoints;
    m.AttackCooldown = std::clamp(attackCooldown, 1.0f, 8.0f);
    m.AttackSpeed = std::clamp(attackSpeed, 180.0f, 950.0f);
    m.AttackDamage = std::clamp(damage, 5.0f, 50.0f);
    m.BounceBoost = std::clamp(bounceBoost, 1.0f, 2.0f);
    m.ActionState = 0;
    m.ActionTimer = std::max(1.2f, m.AttackCooldown * 0.85f);

    if (kind == Act3MobKind::PlasmaSkirmisher)
    {
        m.HalfW = 46.0f;
        m.HalfH = 30.0f;
    }
    else if (kind == Act3MobKind::PlasmaDasher)
    {
        m.HalfW = 34.0f;
        m.HalfH = 38.0f;
    }
    else
    {
        m.HalfW = 58.0f;
        m.HalfH = 28.0f;
    }
    m_mobs.push_back(m);
}

uint32_t Zone1Act3EncounterManager::TriggerDroneReinforcement(const Vector2f& pos, int spawnMode, int spawnZone, int specificMob)
{
    if (spawnMode <= 0) return 0; // 0 = None

    // Zone-scoped mob catalog (prevents future worlds' mobs from leaking into Zone 1 random pools)
    Act3MobKind chosen = Act3MobKind::PlasmaSkirmisher;
    if (spawnMode == 2) // Specific mob selected in Editor
    {
        const int clamped = std::clamp(specificMob, 0, 2);
        chosen = static_cast<Act3MobKind>(clamped);
    }
    else // 1 = Zone Random (strictly constrained to spawnZone's native roster)
    {
        (void)spawnZone; // Zone 0 = Zone 1 native roster (Skirmisher, Dasher, TopWeakDeflector)
        std::uniform_int_distribution<int> dist(0, 2);
        chosen = static_cast<Act3MobKind>(dist(m_rng));
    }

    m_active = true;
    // Expanding distress beacon ring animation at the fallen drone's position
    m_shockwaves.push_back(Act3ShockwaveRing{pos, 14.0f, 175.0f, 0.0f, 0.42f, Color{255, 65, 95, 255}});
    m_shockwaves.push_back(Act3ShockwaveRing{pos, 8.0f, 125.0f, 0.0f, 0.30f, Color{255, 195, 110, 255}});

    const Vector2f home{std::clamp(pos.X, -580.0f, 580.0f), std::clamp(pos.Y, -220.0f, 95.0f)};
    if (chosen == Act3MobKind::PlasmaSkirmisher)
    {
        SpawnCustomMob(chosen, home, 180.0f, 1.45f, 0.0f, 2, 2.8f, 330.0f, 22.0f, 1.0f);
    }
    else if (chosen == Act3MobKind::PlasmaDasher)
    {
        SpawnCustomMob(chosen, home, 160.0f, 1.65f, 0.0f, 1, 2.6f, 750.0f, 26.0f, 1.0f);
    }
    else
    {
        SpawnCustomMob(chosen, Vector2f{home.X, std::max(home.Y, 60.0f)}, 200.0f, 1.25f, 0.0f, 1, 3.0f, 320.0f, 0.0f, 1.48f);
    }
    return m_droneReinforceSfxId;
}

void Zone1Act3EncounterManager::ConfigureOrbitalWaves(bool enabled, float intervalSec, int countPerWave)
{
    m_orbitalWavesEnabled = enabled;
    if (enabled) m_active = true;
    m_orbitalWaveInterval = std::clamp(intervalSec, 4.0f, 25.0f);
    m_orbitalWaveCount = std::clamp(countPerWave, 2, 10);
    m_orbitalWaveTimer = std::min(m_orbitalWaveTimer, m_orbitalWaveInterval * 0.65f);
}

void Zone1Act3EncounterManager::TriggerOrbitalBrickWave(int count)
{
    if (!m_active) return;

    m_orbitalAlertTimer = 1.35f;
    std::uniform_real_distribution<float> xDist(-660.0f, 660.0f);
    std::uniform_real_distribution<float> vxDist(-75.0f, 75.0f);
    std::uniform_real_distribution<float> vyDist(135.0f, 205.0f);
    std::uniform_real_distribution<float> spinDist(65.0f, 175.0f);

    for (int i = 0; i < count; ++i)
    {
        Act3OrbitalBrick ob;
        ob.Position = Vector2f{xDist(m_rng), -485.0f - static_cast<float>(i) * 58.0f};
        ob.Velocity = Vector2f{vxDist(m_rng), vyDist(m_rng)};
        ob.RotationDeg = static_cast<float>((i * 47) % 360);
        ob.SpinSpeed = ((i % 2 == 0) ? 1.0f : -1.0f) * spinDist(m_rng);
        ob.Alive = true;
        m_orbitalBricks.push_back(ob);
    }
}

PowerUpType Zone1Act3EncounterManager::RollRandomPowerUp()
{
    static constexpr PowerUpType kPool[5] = {
        PowerUpType::MultiBall,
        PowerUpType::ExpandPaddle,
        PowerUpType::FireBall,
        PowerUpType::BigBall,
        PowerUpType::BottomBarrier
    };
    std::uniform_int_distribution<int> dist(0, 4);
    return kPool[dist(m_rng)];
}

Act3StepResult Zone1Act3EncounterManager::Step(float dt, bool allowCombat,
                                               const Vector2f& paddlePos, const Vector2f& paddleHalfSize,
                                               std::vector<BallPhysicsProxy>& balls)
{
    Act3StepResult out;
    if (!m_active) return out;

    m_time += dt;
    if (m_orbitalAlertTimer > 0.0f) m_orbitalAlertTimer = std::max(0.0f, m_orbitalAlertTimer - dt);

    // Animate shockwave rings even during brief pauses
    for (auto& sw : m_shockwaves)
    {
        sw.Timer += dt;
        const float t = std::clamp(sw.Timer / sw.Duration, 0.0f, 1.0f);
        sw.Radius = 24.0f + (sw.MaxRadius - 24.0f) * (1.0f - (1.0f - t) * (1.0f - t));
    }
    m_shockwaves.erase(
        std::remove_if(m_shockwaves.begin(), m_shockwaves.end(),
                       [](const Act3ShockwaveRing& s) { return s.Timer >= s.Duration; }),
        m_shockwaves.end());

    if (!allowCombat)
    {
        return out;
    }

    // 1. Periodic Orbital Brick Wave Event (non-mandatory dynamic space debris!)
    if (m_orbitalWavesEnabled)
    {
        m_orbitalWaveTimer -= dt;
        if (m_orbitalWaveTimer <= 0.0f)
        {
            m_orbitalWaveTimer = m_orbitalWaveInterval;
            TriggerOrbitalBrickWave(m_orbitalWaveCount);
            if (m_orbitalWaveSfxId != 0)
            {
                out.SfxTriggers.push_back(Act3SfxTrigger{m_orbitalWaveSfxId, 68.0f, 1.0f});
            }
        }
    }

    // 2. Update & collide Orbital Bricks (balls shatter them for score + power-up chance; paddle takes hit; floor shatters)
    for (auto& ob : m_orbitalBricks)
    {
        if (!ob.Alive) continue;
        ob.Position += ob.Velocity * dt;
        ob.RotationDeg += ob.SpinSpeed * dt;

        // Soft wall bounce so orbital bricks stay inside playfield
        if (ob.Position.X - ob.HalfW < -kPlayfieldHalfW)
        {
            ob.Position.X = -kPlayfieldHalfW + ob.HalfW;
            ob.Velocity.X = std::abs(ob.Velocity.X);
        }
        else if (ob.Position.X + ob.HalfW > kPlayfieldHalfW)
        {
            ob.Position.X = kPlayfieldHalfW - ob.HalfW;
            ob.Velocity.X = -std::abs(ob.Velocity.X);
        }

        // Ball collision -> shatter orbital brick cleanly!
        for (auto& ball : balls)
        {
            const float dx = ball.Position.X - ob.Position.X;
            const float dy = ball.Position.Y - ob.Position.Y;
            const float hitW = ob.HalfW + ball.Radius;
            const float hitH = ob.HalfH + ball.Radius;
            if (std::abs(dx) <= hitW && std::abs(dy) <= hitH)
            {
                if (std::abs(dx / hitW) > std::abs(dy / hitH))
                    ball.Velocity.X = (dx >= 0.0f) ? std::abs(ball.Velocity.X) : -std::abs(ball.Velocity.X);
                else
                    ball.Velocity.Y = (dy >= 0.0f) ? std::abs(ball.Velocity.Y) : -std::abs(ball.Velocity.Y);
                ball.Modified = true;

                ob.Alive = false;
                out.BonusScore += 120;
                out.Particles.push_back(Act3ParticleBurst{ob.Position, Color{215, 95, 255, 255}, 14});
                if (m_mobDestroySfxId != 0)
                {
                    out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 58.0f, 1.35f});
                }
                std::uniform_real_distribution<float> dropRoll(0.0f, 1.0f);
                if (dropRoll(m_rng) < 0.28f)
                {
                    out.PowerUpDrops.push_back(Act3PowerUpDrop{ob.Position, RollRandomPowerUp()});
                }
                break;
            }
        }
        if (!ob.Alive) continue;

        // Paddle collision -> shatter & damage paddle
        if (std::abs(ob.Position.X - paddlePos.X) <= (ob.HalfW + paddleHalfSize.X) &&
            std::abs(ob.Position.Y - paddlePos.Y) <= (ob.HalfH + paddleHalfSize.Y))
        {
            ob.Alive = false;
            out.PaddleDamage += 18.0f;
            out.PaddleHitPos = ob.Position;
            out.ScreenShakeIntensity = std::max(out.ScreenShakeIntensity, 7.5f);
            out.Particles.push_back(Act3ParticleBurst{ob.Position, Color{255, 95, 195, 255}, 16});
            if (m_mobDestroySfxId != 0)
            {
                out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 68.0f, 0.95f});
            }
            continue;
        }

        // Floor shatter
        if (ob.Position.Y >= kPlayfieldFloorY)
        {
            ob.Alive = false;
            out.Particles.push_back(Act3ParticleBurst{Vector2f{ob.Position.X, kPlayfieldFloorY - 6.0f}, Color{175, 95, 255, 255}, 10});
        }
    }
    m_orbitalBricks.erase(
        std::remove_if(m_orbitalBricks.begin(), m_orbitalBricks.end(),
                       [](const Act3OrbitalBrick& b) { return !b.Alive; }),
        m_orbitalBricks.end());

    // 3. Update & collide Act III Mobs (Skirmisher, Dasher, TopWeakDeflector)
    for (auto& mob : m_mobs)
    {
        if (!mob.Alive) continue;

        if (mob.HitFlashTimer > 0.0f) mob.HitFlashTimer = std::max(0.0f, mob.HitFlashTimer - dt);
        if (mob.ShieldFlashTimer > 0.0f) mob.ShieldFlashTimer = std::max(0.0f, mob.ShieldFlashTimer - dt);
        if (mob.HitCooldown > 0.0f) mob.HitCooldown = std::max(0.0f, mob.HitCooldown - dt);

        if (mob.Kind == Act3MobKind::PlasmaSkirmisher)
        {
            // Smooth entry & figure-8 orbital patrol
            const float targetX = std::clamp(mob.HomePosition.X + std::sin(m_time * mob.PatrolSpeed + mob.Phase) * mob.PatrolAmpX,
                                             -kPlayfieldHalfW + 70.0f, kPlayfieldHalfW - 70.0f);
            const float targetY = mob.HomePosition.Y + std::sin(m_time * mob.PatrolSpeed * 1.7f + mob.Phase) * 26.0f;
            mob.Position.X += (targetX - mob.Position.X) * std::min(1.0f, dt * 4.5f);
            mob.Position.Y += (targetY - mob.Position.Y) * std::min(1.0f, dt * 4.0f);

            mob.ActionTimer -= dt;
            if (mob.ActionState == 0 && mob.ActionTimer <= 0.0f)
            {
                mob.ActionState = 1; // Charging ventral plasma cannon
                mob.ActionTimer = 0.58f;
            }
            else if (mob.ActionState == 1 && mob.ActionTimer <= 0.0f)
            {
                // Fire aimed plasma projectile toward paddle!
                const Vector2f muzzle{mob.Position.X, mob.Position.Y + mob.HalfH};
                Vector2f aim = (paddlePos - muzzle).Normalized();
                if (aim.Y < 0.35f) aim = Vector2f{aim.X, 0.65f}.Normalized();
                Act3PlasmaProjectile proj;
                proj.Position = muzzle;
                proj.Velocity = aim * mob.AttackSpeed;
                proj.Radius = 11.0f;
                proj.Damage = mob.AttackDamage;
                m_projectiles.push_back(proj);

                out.Particles.push_back(Act3ParticleBurst{muzzle, Color{255, 105, 230, 255}, 8});
                if (m_skirmisherFireSfxId != 0)
                {
                    out.SfxTriggers.push_back(Act3SfxTrigger{m_skirmisherFireSfxId, 68.0f, 1.0f});
                }

                mob.ActionState = 0;
                mob.ActionTimer = mob.AttackCooldown;
            }
        }
        else if (mob.Kind == Act3MobKind::PlasmaDasher)
        {
            if (mob.ActionState == 0) // Patrol
            {
                const float targetX = std::clamp(mob.HomePosition.X + std::sin(m_time * mob.PatrolSpeed + mob.Phase) * mob.PatrolAmpX,
                                                 -kPlayfieldHalfW + 65.0f, kPlayfieldHalfW - 65.0f);
                const float targetY = mob.HomePosition.Y + std::cos(m_time * 2.1f + mob.Phase) * 18.0f;
                mob.Position.X += (targetX - mob.Position.X) * std::min(1.0f, dt * 4.5f);
                mob.Position.Y += (targetY - mob.Position.Y) * std::min(1.0f, dt * 4.5f);

                mob.ActionTimer -= dt;
                if (mob.ActionTimer <= 0.0f && mob.Position.Y > kPlayfieldMinY + 30.0f)
                {
                    mob.ActionState = 1; // Telegraph lock-on
                    mob.ActionTimer = 0.78f;
                    mob.DashTarget = paddlePos;
                    if (m_dasherChargeSfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_dasherChargeSfxId, 68.0f, 1.0f});
                    }
                }
            }
            else if (mob.ActionState == 1) // Telegraphing lock-on
            {
                // Track paddle gently for the first half of telegraph, then lock!
                if (mob.ActionTimer > 0.32f)
                {
                    mob.DashTarget.X += (paddlePos.X - mob.DashTarget.X) * std::min(1.0f, dt * 7.0f);
                    mob.DashTarget.Y = paddlePos.Y;
                }
                mob.ActionTimer -= dt;
                if (mob.ActionTimer <= 0.0f)
                {
                    mob.ActionState = 2; // Launch high-speed dash!
                    Vector2f dir = (mob.DashTarget - mob.Position).Normalized();
                    if (dir.Y < 0.45f) dir = Vector2f{dir.X, 0.75f}.Normalized();
                    const float dashSpeed = std::max(mob.AttackSpeed, 520.0f);
                    mob.Velocity = dir * dashSpeed;
                    if (m_dasherLaunchSfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_dasherLaunchSfxId, 76.0f, 1.0f});
                    }
                }
            }
            else if (mob.ActionState == 2) // Dashing toward paddle!
            {
                mob.Position += mob.Velocity * dt;

                // Hit paddle -> heavy damage + permanent destruction (no respawn!)
                if (std::abs(mob.Position.X - paddlePos.X) <= (mob.HalfW + paddleHalfSize.X) &&
                    std::abs(mob.Position.Y - paddlePos.Y) <= (mob.HalfH + paddleHalfSize.Y))
                {
                    out.PaddleDamage += mob.AttackDamage;
                    out.PaddleHitPos = mob.Position;
                    out.ScreenShakeIntensity = std::max(out.ScreenShakeIntensity, 10.0f);
                    out.Particles.push_back(Act3ParticleBurst{mob.Position, Color{255, 75, 165, 255}, 24});
                    m_shockwaves.push_back(Act3ShockwaveRing{mob.Position, 20.0f, 130.0f, 0.0f, 0.28f, Color{255, 85, 175, 255}});
                    if (m_mobDestroySfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 78.0f, 0.9f});
                    }
                    mob.Alive = false;
                }
                else if (mob.Position.Y >= kPlayfieldFloorY || std::abs(mob.Position.X) > kPlayfieldHalfW + 60.0f)
                {
                    // Crashed into floor -> explode permanently (no respawn!)
                    const Vector2f crashPos{std::clamp(mob.Position.X, -kPlayfieldHalfW, kPlayfieldHalfW), kPlayfieldFloorY - 8.0f};
                    out.Particles.push_back(Act3ParticleBurst{crashPos, Color{255, 95, 185, 255}, 18});
                    m_shockwaves.push_back(Act3ShockwaveRing{crashPos, 16.0f, 105.0f, 0.0f, 0.25f, Color{255, 95, 185, 255}});
                    if (m_mobDestroySfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 64.0f, 1.15f});
                    }
                    mob.Alive = false;
                }
            }
        }
        else if (mob.Kind == Act3MobKind::TopWeakDeflector)
        {
            // Steady horizontal patrol across mid-arena
            mob.Position.X = std::clamp(mob.HomePosition.X + std::sin(m_time * mob.PatrolSpeed + mob.Phase) * mob.PatrolAmpX,
                                        -kPlayfieldHalfW + 85.0f, kPlayfieldHalfW - 85.0f);
            mob.Position.Y = mob.HomePosition.Y + std::sin(m_time * 1.9f + mob.Phase) * 10.0f;
        }

        // Ball vs Mob collisions
        if (mob.HitCooldown > 0.0f) continue;

        for (auto& ball : balls)
        {
            const float dx = ball.Position.X - mob.Position.X;
            const float dy = ball.Position.Y - mob.Position.Y;
            const float hitW = mob.HalfW + ball.Radius;
            const float hitH = mob.HalfH + ball.Radius;
            if (std::abs(dx) > hitW || std::abs(dy) > hitH) continue;

            if (mob.Kind == Act3MobKind::TopWeakDeflector)
            {
                // Defeated ONLY when struck from ABOVE (ball above center and moving downward or landing on top core)!
                const bool hitFromTop = (ball.Position.Y < mob.Position.Y - 6.0f) &&
                                        (std::abs(dx) <= mob.HalfW * 0.92f + ball.Radius * 0.5f) &&
                                        (ball.Velocity.Y > -40.0f);
                if (hitFromTop)
                {
                    ball.Velocity.Y = -std::max(std::abs(ball.Velocity.Y), 540.0f);
                    ball.Position.Y = mob.Position.Y - hitH - 2.0f;
                    ball.Modified = true;

                    mob.Alive = false;
                    out.BonusScore += 500;
                    out.ScreenShakeIntensity = std::max(out.ScreenShakeIntensity, 8.5f);
                    out.Particles.push_back(Act3ParticleBurst{mob.Position, Color{255, 205, 85, 255}, 24});
                    m_shockwaves.push_back(Act3ShockwaveRing{mob.Position, 22.0f, 150.0f, 0.0f, 0.32f, Color{255, 210, 95, 255}});
                    out.PowerUpDrops.push_back(Act3PowerUpDrop{mob.Position, RollRandomPowerUp()});
                    if (m_mobDestroySfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 82.0f, 1.05f});
                    }
                }
                else
                {
                    // SUPER BOUNCE! Launches the ball back VERY HARD from bottom/sides!
                    Vector2f normal{dx / std::max(hitW, 1.0f), dy / std::max(hitH, 1.0f)};
                    if (normal.Length() < 0.001f) normal = Vector2f{0.0f, 1.0f};
                    normal = normal.Normalized();
                    // Ensure crisp downward/sideways launch away from the shield
                    if (dy >= -6.0f && normal.Y < 0.35f)
                    {
                        normal.Y = 0.55f;
                        normal = normal.Normalized();
                    }
                    const float superSpeed = std::clamp(ball.Velocity.Length() * mob.BounceBoost, 820.0f, 1080.0f);
                    ball.Velocity = normal * superSpeed;
                    ball.Position = mob.Position + Vector2f{normal.X * (hitW + 4.0f), normal.Y * (hitH + 4.0f)};
                    ball.Modified = true;

                    mob.ShieldFlashTimer = 0.32f;
                    mob.HitCooldown = 0.09f;
                    out.ScreenShakeIntensity = std::max(out.ScreenShakeIntensity, 5.5f);
                    out.Particles.push_back(Act3ParticleBurst{ball.Position, Color{75, 240, 255, 255}, 16});
                    m_shockwaves.push_back(Act3ShockwaveRing{mob.Position + Vector2f{0.0f, mob.HalfH * 0.6f}, 20.0f, 135.0f, 0.0f, 0.26f, Color{75, 240, 255, 255}});
                    if (m_deflectorBounceSfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_deflectorBounceSfxId, 84.0f, 1.0f});
                    }
                }
                break;
            }
            else
            {
                // Standard ball bounce + damage on Skirmisher / Dasher
                if (std::abs(dx / hitW) > std::abs(dy / hitH))
                    ball.Velocity.X = (dx >= 0.0f) ? std::abs(ball.Velocity.X) : -std::abs(ball.Velocity.X);
                else
                    ball.Velocity.Y = (dy >= 0.0f) ? std::abs(ball.Velocity.Y) : -std::abs(ball.Velocity.Y);
                ball.Modified = true;

                mob.HitPoints--;
                mob.HitFlashTimer = 0.22f;
                mob.HitCooldown = 0.12f;

                if (mob.HitPoints <= 0)
                {
                    mob.Alive = false;
                    out.BonusScore += (mob.Kind == Act3MobKind::PlasmaSkirmisher) ? 350 : 300;
                    out.ScreenShakeIntensity = std::max(out.ScreenShakeIntensity, 7.0f);
                    const Color burstCol = (mob.Kind == Act3MobKind::PlasmaSkirmisher)
                        ? Color{230, 85, 255, 255} : Color{255, 75, 165, 255};
                    out.Particles.push_back(Act3ParticleBurst{mob.Position, burstCol, 22});
                    m_shockwaves.push_back(Act3ShockwaveRing{mob.Position, 18.0f, 125.0f, 0.0f, 0.28f, burstCol});
                    if (m_mobDestroySfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 76.0f, 1.0f});
                    }
                    std::uniform_real_distribution<float> dropRoll(0.0f, 1.0f);
                    if (dropRoll(m_rng) < 0.45f)
                    {
                        out.PowerUpDrops.push_back(Act3PowerUpDrop{mob.Position, RollRandomPowerUp()});
                    }
                }
                else
                {
                    out.Particles.push_back(Act3ParticleBurst{ball.Position, Color{120, 235, 255, 255}, 10});
                    if (m_deflectorBounceSfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_deflectorBounceSfxId, 55.0f, 1.4f});
                    }
                }
                break;
            }
        }
    }
    m_mobs.erase(
        std::remove_if(m_mobs.begin(), m_mobs.end(),
                       [](const Act3Mob& m) { return !m.Alive; }),
        m_mobs.end());

    // 4. Update & collide Skirmisher Plasma Projectiles
    for (auto& proj : m_projectiles)
    {
        if (!proj.Alive) continue;
        proj.Position += proj.Velocity * dt;

        if (proj.Position.Y > kPlayfieldFloorY + 20.0f || std::abs(proj.Position.X) > kPlayfieldHalfW + 30.0f)
        {
            proj.Alive = false;
            continue;
        }

        if (std::abs(proj.Position.X - paddlePos.X) <= (proj.Radius + paddleHalfSize.X) &&
            std::abs(proj.Position.Y - paddlePos.Y) <= (proj.Radius + paddleHalfSize.Y))
        {
            proj.Alive = false;
            out.PaddleDamage += proj.Damage;
            out.PaddleHitPos = proj.Position;
            out.ScreenShakeIntensity = std::max(out.ScreenShakeIntensity, 7.0f);
            out.Particles.push_back(Act3ParticleBurst{proj.Position, Color{255, 90, 225, 255}, 14});
        }
    }
    m_projectiles.erase(
        std::remove_if(m_projectiles.begin(), m_projectiles.end(),
                       [](const Act3PlasmaProjectile& p) { return !p.Alive; }),
        m_projectiles.end());

    return out;
}

void Zone1Act3EncounterManager::Render(Renderer& render) const
{
    if (!m_active) return;

    using StoryHelpers::WithAlpha;

    // 1. Subtle top ceiling alert shimmer when an Orbital Brick Wave is incoming
    if (m_orbitalAlertTimer > 0.0f)
    {
        const float pulse = (0.45f + 0.55f * std::sin(m_time * 18.0f)) * std::clamp(m_orbitalAlertTimer / 0.5f, 0.0f, 1.0f);
        render.DrawRectangle(1580.0f, 10.0f, Transform2D{Vector2f{0.0f, -442.0f}},
                             Color{225, 85, 255, static_cast<uint8_t>(110.0f * pulse)}, BlendMode::Add);
    }

    // 2. Shockwave rings (Super-Bounce / Mob Shatter)
    for (const auto& sw : m_shockwaves)
    {
        const float alpha = 1.0f - std::clamp(sw.Timer / sw.Duration, 0.0f, 1.0f);
        render.DrawCircleOutline(sw.Radius, Transform2D{sw.Position},
                                 WithAlpha(sw.Tint, static_cast<uint8_t>(215.0f * alpha)), 3.5f * alpha + 1.0f);
    }

    // 3. Rotating Orbital Bricks
    for (const auto& ob : m_orbitalBricks)
    {
        if (!ob.Alive) continue;
        if (m_orbitalBrickTexId != 0)
        {
            render.DrawSprite(SpriteComponent{m_orbitalBrickTexId, Colors::White},
                              Transform2D{ob.Position, ob.RotationDeg, Vector2f{0.88f, 0.88f}}, BlendMode::Alpha);
        }
        else
        {
            render.DrawRectangle(ob.HalfW * 2.0f, ob.HalfH * 2.0f, Transform2D{ob.Position, ob.RotationDeg}, Color{36, 22, 74, 240});
            render.DrawRectangleOutline(ob.HalfW * 2.0f, ob.HalfH * 2.0f, Transform2D{ob.Position, ob.RotationDeg}, Color{220, 95, 255, 255}, 2.0f);
        }
    }

    // 4. Act III Mobs (Skirmisher, Dasher, TopWeakDeflector)
    for (const auto& mob : m_mobs)
    {
        if (!mob.Alive) continue;

        const bool flashWhite = mob.HitFlashTimer > 0.08f;
        const Color tint = flashWhite ? Color{255, 255, 255, 255} : Color{240, 246, 255, 255};

        if (mob.Kind == Act3MobKind::PlasmaSkirmisher)
        {
            // Charge glow on ventral cannon
            if (mob.ActionState == 1)
            {
                const float chargeT = 1.0f - std::clamp(mob.ActionTimer / 0.58f, 0.0f, 1.0f);
                const Vector2f muzzle{mob.Position.X, mob.Position.Y + mob.HalfH};
                render.DrawCircle(10.0f + chargeT * 14.0f, Transform2D{muzzle},
                                  Color{255, 90, 235, static_cast<uint8_t>(90.0f + chargeT * 140.0f)}, BlendMode::Add);
            }

            if (m_skirmisherTexId != 0)
            {
                const float tilt = std::cos(m_time * mob.PatrolSpeed + mob.Phase) * 6.0f;
                render.DrawSprite(SpriteComponent{m_skirmisherTexId, tint},
                                  Transform2D{mob.Position, tilt, Vector2f{0.84f, 0.84f}}, BlendMode::Alpha);
            }
            else
            {
                render.DrawCircle(mob.HalfW * 0.7f, Transform2D{mob.Position}, Color{195, 75, 255, 255});
            }

            // Tiny crisp HP pips above Skirmisher if damaged
            if (mob.HitPoints < mob.MaxHitPoints)
            {
                render.DrawRectangle(34.0f, 4.0f, Transform2D{Vector2f{mob.Position.X, mob.Position.Y - mob.HalfH - 10.0f}}, Color{255, 85, 195, 230});
            }
        }
        else if (mob.Kind == Act3MobKind::PlasmaDasher)
        {
            // Lock-on laser telegraph line toward paddle!
            if (mob.ActionState == 1)
            {
                const float pulse = 0.55f + 0.45f * std::sin(m_time * 32.0f);
                render.DrawLine(mob.Position, mob.DashTarget,
                                Color{255, 75, 165, static_cast<uint8_t>(185.0f * pulse)}, 2.5f);
                render.DrawCircleOutline(18.0f + 8.0f * pulse, Transform2D{mob.DashTarget},
                                         Color{255, 85, 175, static_cast<uint8_t>(170.0f * pulse)}, 2.0f);
            }
            else if (mob.ActionState == 2)
            {
                // High-speed dash plasma trail
                const Vector2f dir = mob.Velocity.Normalized();
                render.DrawLine(mob.Position - dir * 85.0f, mob.Position, Color{255, 85, 185, 165}, 12.0f);
                render.DrawLine(mob.Position - dir * 55.0f, mob.Position, Color{255, 225, 245, 210}, 5.0f);
            }

            float rotDeg = 0.0f;
            if (mob.ActionState == 1)
            {
                const Vector2f aim = mob.DashTarget - mob.Position;
                rotDeg = std::atan2(aim.Y, aim.X) * kRadToDeg - 90.0f;
            }
            else if (mob.ActionState == 2 && mob.Velocity.Length() > 1.0f)
            {
                rotDeg = std::atan2(mob.Velocity.Y, mob.Velocity.X) * kRadToDeg - 90.0f;
            }

            if (m_dasherTexId != 0)
            {
                render.DrawSprite(SpriteComponent{m_dasherTexId, tint},
                                  Transform2D{mob.Position, rotDeg, Vector2f{0.82f, 0.82f}}, BlendMode::Alpha);
            }
            else
            {
                render.DrawCircle(mob.HalfW, Transform2D{mob.Position}, Color{255, 75, 155, 255});
            }
        }
        else if (mob.Kind == Act3MobKind::TopWeakDeflector)
        {
            const float shieldPulse = std::clamp(mob.ShieldFlashTimer / 0.32f, 0.0f, 1.0f);
            const float scale = 0.90f * (1.0f + 0.14f * shieldPulse);

            if (shieldPulse > 0.05f)
            {
                render.DrawCircle(mob.HalfW * 1.15f, Transform2D{Vector2f{mob.Position.X, mob.Position.Y + 12.0f}},
                                  Color{75, 240, 255, static_cast<uint8_t>(110.0f * shieldPulse)}, BlendMode::Add);
            }

            if (m_deflectorTexId != 0)
            {
                render.DrawSprite(SpriteComponent{m_deflectorTexId, (shieldPulse > 0.25f) ? Colors::White : tint},
                                  Transform2D{mob.Position, 0.0f, Vector2f{scale, scale}}, BlendMode::Alpha);
            }
            else
            {
                render.DrawRectangle(mob.HalfW * 2.0f, mob.HalfH * 2.0f, Transform2D{mob.Position}, Color{45, 55, 120, 255});
            }

            // Pulsing golden shimmer on the TOP weak point so the player always reads "hit from above!"
            const float corePulse = 0.65f + 0.35f * std::sin(m_time * 5.2f + mob.Phase);
            render.DrawCircle(11.0f * corePulse, Transform2D{Vector2f{mob.Position.X, mob.Position.Y - mob.HalfH + 4.0f}},
                              Color{255, 215, 105, static_cast<uint8_t>(125.0f * corePulse)}, BlendMode::Add);
        }
    }

    // 5. Skirmisher Plasma Projectiles
    for (const auto& proj : m_projectiles)
    {
        if (!proj.Alive) continue;
        render.DrawCircle(proj.Radius * 1.75f, Transform2D{proj.Position}, Color{235, 65, 255, 95}, BlendMode::Add);
        render.DrawCircle(proj.Radius, Transform2D{proj.Position}, Color{255, 120, 245, 245}, BlendMode::Add);
        render.DrawCircle(proj.Radius * 0.48f, Transform2D{proj.Position}, Colors::White, BlendMode::Add);
    }
}

void Zone1Act3EncounterManager::RenderLights(Renderer& render) const
{
    if (!m_active) return;

    for (const auto& ob : m_orbitalBricks)
    {
        if (!ob.Alive) continue;
        render.DrawPointLight(ob.Position, 110.0f, Color{205, 85, 255, 255}, 0.42f, BlendMode::Add);
    }

    for (const auto& mob : m_mobs)
    {
        if (!mob.Alive) continue;
        if (mob.Kind == Act3MobKind::PlasmaSkirmisher)
        {
            const float chargeBoost = (mob.ActionState == 1) ? 0.25f : 0.0f;
            render.DrawPointLight(mob.Position, 155.0f, Color{225, 85, 255, 255}, 0.48f + chargeBoost, BlendMode::Add);
        }
        else if (mob.Kind == Act3MobKind::PlasmaDasher)
        {
            const float boost = (mob.ActionState >= 1) ? 0.30f : 0.0f;
            render.DrawPointLight(mob.Position, 145.0f, Color{255, 75, 165, 255}, 0.45f + boost, BlendMode::Add);
        }
        else if (mob.Kind == Act3MobKind::TopWeakDeflector)
        {
            const float shieldFlash = std::clamp(mob.ShieldFlashTimer / 0.32f, 0.0f, 1.0f);
            render.DrawPointLight(Vector2f{mob.Position.X, mob.Position.Y + 14.0f},
                                  160.0f + shieldFlash * 95.0f, Color{75, 235, 255, 255},
                                  0.46f + shieldFlash * 0.42f, BlendMode::Add);
            render.DrawPointLight(Vector2f{mob.Position.X, mob.Position.Y - mob.HalfH},
                                  95.0f, Color{255, 200, 85, 255}, 0.40f, BlendMode::Add);
        }
    }

    for (const auto& proj : m_projectiles)
    {
        if (!proj.Alive) continue;
        render.DrawPointLight(proj.Position, 95.0f, Color{245, 95, 255, 255}, 0.48f, BlendMode::Add);
    }
}

Act3StepResult Zone1Act3EncounterManager::ApplyAreaDamage(const Vector2f& center, float radius, int damage, bool respectCooldown)
{
    Act3StepResult out;
    if (!m_active || damage <= 0) return out;

    const float r = std::max(8.0f, radius);

    // 1. Shatter orbital bricks inside blast radius
    for (auto& ob : m_orbitalBricks)
    {
        if (!ob.Alive) continue;
        const float closestX = std::clamp(center.X, ob.Position.X - ob.HalfW, ob.Position.X + ob.HalfW);
        const float closestY = std::clamp(center.Y, ob.Position.Y - ob.HalfH, ob.Position.Y + ob.HalfH);
        const float dx = center.X - closestX;
        const float dy = center.Y - closestY;
        if (dx * dx + dy * dy <= r * r)
        {
            ob.Alive = false;
            out.BonusScore += 120;
            out.Particles.push_back(Act3ParticleBurst{ob.Position, Color{215, 95, 255, 255}, 14});
            if (m_mobDestroySfxId != 0)
            {
                out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 58.0f, 1.35f});
            }
        }
    }
    m_orbitalBricks.erase(
        std::remove_if(m_orbitalBricks.begin(), m_orbitalBricks.end(),
                       [](const Act3OrbitalBrick& b) { return !b.Alive; }),
        m_orbitalBricks.end());

    // 2. Damage all Act III Mobs (Skirmisher, Dasher, TopWeakDeflector — power-ups & ultimates pierce armor!)
    for (auto& mob : m_mobs)
    {
        if (!mob.Alive) continue;
        if (respectCooldown && mob.HitCooldown > 0.0f) continue;

        const float closestX = std::clamp(center.X, mob.Position.X - mob.HalfW, mob.Position.X + mob.HalfW);
        const float closestY = std::clamp(center.Y, mob.Position.Y - mob.HalfH, mob.Position.Y + mob.HalfH);
        const float dx = center.X - closestX;
        const float dy = center.Y - closestY;
        if (dx * dx + dy * dy <= r * r)
        {
            mob.HitPoints -= damage;
            mob.HitFlashTimer = 0.22f;
            mob.HitCooldown = respectCooldown ? 0.14f : 0.06f;

            if (mob.HitPoints <= 0)
            {
                mob.Alive = false;
                out.BonusScore += 350;
                out.ScreenShakeIntensity = std::max(out.ScreenShakeIntensity, 7.0f);
                out.Particles.push_back(Act3ParticleBurst{mob.Position, Color{255, 115, 245, 255}, 24});
                m_shockwaves.push_back(Act3ShockwaveRing{mob.Position, 20.0f, 128.0f, 0.0f, 0.30f, Color{235, 115, 255, 255}});
                if (m_mobDestroySfxId != 0)
                {
                    out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 72.0f, 1.0f});
                }
                std::uniform_real_distribution<float> dropRoll(0.0f, 1.0f);
                if (dropRoll(m_rng) < 0.45f)
                {
                    out.PowerUpDrops.push_back(Act3PowerUpDrop{mob.Position, RollRandomPowerUp()});
                }
            }
            else
            {
                out.BonusScore += 100;
                out.Particles.push_back(Act3ParticleBurst{mob.Position, Color{255, 210, 120, 255}, 10});
                if (m_mobDestroySfxId != 0)
                {
                    out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 52.0f, 1.45f});
                }
            }
        }
    }
    m_mobs.erase(
        std::remove_if(m_mobs.begin(), m_mobs.end(),
                       [](const Act3Mob& m) { return !m.Alive; }),
        m_mobs.end());

    return out;
}

Act3StepResult Zone1Act3EncounterManager::ApplySegmentDamage(const std::vector<Vector2f>& nodes, float radius, int damage)
{
    Act3StepResult out;
    if (!m_active || nodes.empty() || damage <= 0) return out;

    const float r = std::max(16.0f, radius);
    const float rSq = r * r;

    auto pointNearBox = [&](const Vector2f& pt, const Vector2f& boxPos, float halfW, float halfH) -> bool {
        const float cx = std::clamp(pt.X, boxPos.X - halfW, boxPos.X + halfW);
        const float cy = std::clamp(pt.Y, boxPos.Y - halfH, boxPos.Y + halfH);
        const float dx = pt.X - cx;
        const float dy = pt.Y - cy;
        return (dx * dx + dy * dy <= rSq);
    };

    for (auto& ob : m_orbitalBricks)
    {
        if (!ob.Alive) continue;
        for (const auto& pt : nodes)
        {
            if (pointNearBox(pt, ob.Position, ob.HalfW, ob.HalfH))
            {
                ob.Alive = false;
                out.BonusScore += 120;
                out.Particles.push_back(Act3ParticleBurst{ob.Position, Color{255, 235, 110, 255}, 14});
                if (m_mobDestroySfxId != 0)
                {
                    out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 58.0f, 1.35f});
                }
                break;
            }
        }
    }
    m_orbitalBricks.erase(
        std::remove_if(m_orbitalBricks.begin(), m_orbitalBricks.end(),
                       [](const Act3OrbitalBrick& b) { return !b.Alive; }),
        m_orbitalBricks.end());

    for (auto& mob : m_mobs)
    {
        if (!mob.Alive) continue;
        bool hit = false;
        for (const auto& pt : nodes)
        {
            if (pointNearBox(pt, mob.Position, mob.HalfW + 14.0f, mob.HalfH + 14.0f))
            {
                hit = true;
                break;
            }
        }
        if (!hit) continue;

        mob.HitPoints -= damage;
        mob.HitFlashTimer = 0.24f;
        mob.HitCooldown = 0.08f;
        if (mob.HitPoints <= 0)
        {
            mob.Alive = false;
            out.BonusScore += 350;
            out.ScreenShakeIntensity = std::max(out.ScreenShakeIntensity, 7.5f);
            out.Particles.push_back(Act3ParticleBurst{mob.Position, Color{255, 240, 120, 255}, 24});
            m_shockwaves.push_back(Act3ShockwaveRing{mob.Position, 20.0f, 136.0f, 0.0f, 0.30f, Color{255, 240, 110, 255}});
            if (m_mobDestroySfxId != 0)
            {
                out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 74.0f, 1.05f});
            }
            std::uniform_real_distribution<float> dropRoll(0.0f, 1.0f);
            if (dropRoll(m_rng) < 0.45f)
            {
                out.PowerUpDrops.push_back(Act3PowerUpDrop{mob.Position, RollRandomPowerUp()});
            }
        }
        else
        {
            out.BonusScore += 100;
            out.Particles.push_back(Act3ParticleBurst{mob.Position, Color{255, 240, 120, 255}, 12});
        }
    }
    m_mobs.erase(
        std::remove_if(m_mobs.begin(), m_mobs.end(),
                       [](const Act3Mob& m) { return !m.Alive; }),
        m_mobs.end());

    return out;
}

Act3StepResult Zone1Act3EncounterManager::CheckLaserHits(const std::vector<std::pair<uint32_t, Vector2f>>& lasers, std::vector<uint32_t>& outConsumedLasers)
{
    Act3StepResult out;
    outConsumedLasers.clear();
    if (!m_active || lasers.empty()) return out;

    for (const auto& [laserId, lPos] : lasers)
    {
        bool consumed = false;

        for (auto& ob : m_orbitalBricks)
        {
            if (!ob.Alive) continue;
            if (std::abs(lPos.X - ob.Position.X) <= (ob.HalfW + 8.0f) &&
                std::abs(lPos.Y - ob.Position.Y) <= (ob.HalfH + 14.0f))
            {
                ob.Alive = false;
                consumed = true;
                out.BonusScore += 120;
                out.Particles.push_back(Act3ParticleBurst{ob.Position, Color{255, 95, 235, 255}, 12});
                if (m_mobDestroySfxId != 0)
                {
                    out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 55.0f, 1.4f});
                }
                break;
            }
        }
        if (consumed)
        {
            outConsumedLasers.push_back(laserId);
            continue;
        }

        for (auto& mob : m_mobs)
        {
            if (!mob.Alive) continue;
            if (std::abs(lPos.X - mob.Position.X) <= (mob.HalfW + 8.0f) &&
                std::abs(lPos.Y - mob.Position.Y) <= (mob.HalfH + 14.0f))
            {
                consumed = true;
                mob.HitPoints -= 1;
                mob.HitFlashTimer = 0.18f;
                if (mob.HitPoints <= 0)
                {
                    mob.Alive = false;
                    out.BonusScore += 350;
                    out.ScreenShakeIntensity = std::max(out.ScreenShakeIntensity, 6.0f);
                    out.Particles.push_back(Act3ParticleBurst{mob.Position, Color{255, 95, 195, 255}, 22});
                    m_shockwaves.push_back(Act3ShockwaveRing{mob.Position, 18.0f, 120.0f, 0.0f, 0.28f, Color{255, 110, 225, 255}});
                    if (m_mobDestroySfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 70.0f, 1.0f});
                    }
                    std::uniform_real_distribution<float> dropRoll(0.0f, 1.0f);
                    if (dropRoll(m_rng) < 0.40f)
                    {
                        out.PowerUpDrops.push_back(Act3PowerUpDrop{mob.Position, RollRandomPowerUp()});
                    }
                }
                else
                {
                    out.BonusScore += 80;
                    out.Particles.push_back(Act3ParticleBurst{lPos, Color{255, 220, 120, 255}, 8});
                    if (m_mobDestroySfxId != 0)
                    {
                        out.SfxTriggers.push_back(Act3SfxTrigger{m_mobDestroySfxId, 50.0f, 1.5f});
                    }
                }
                break;
            }
        }
        if (consumed)
        {
            outConsumedLasers.push_back(laserId);
        }
    }

    m_orbitalBricks.erase(
        std::remove_if(m_orbitalBricks.begin(), m_orbitalBricks.end(),
                       [](const Act3OrbitalBrick& b) { return !b.Alive; }),
        m_orbitalBricks.end());
    m_mobs.erase(
        std::remove_if(m_mobs.begin(), m_mobs.end(),
                       [](const Act3Mob& m) { return !m.Alive; }),
        m_mobs.end());

    return out;
}
