#include "Scenes/StoryScene.h"
#include "Story/StoryRenderHelpers.h"
#include "Story/CampaignLevelConverter.h"
#include "ECS/Systems/BallSystem.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/BrickComponent.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/BoxCollider.h"
#include "ECS/Components/RigidBody.h"
#include "Factories/BrickFactory.h"
#include "AudioMixer.h"
#include "TweenEffects/TweenEffects.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace StoryHelpers;

void StoryScene::BuildStageLayout(const StoryNode& node, const StoryChapterTheme& theme)
{
    m_patrolDrones.clear();
    m_plasmaCellBricks.clear();
    m_stageBumpers.clear();
    m_act3Encounter.Reset(node.StageInChapter, node.ChapterIndex == 0 && node.SubBiome == 2 && !node.IsBossNode);
    m_stageCurrentWave = 1;
    m_stageTotalWaves = std::max(1, node.TotalWaves);
    if (auto edited = CampaignLevelConverter::LoadEditedCampaignLevel(node); edited.has_value())
    {
        m_stageTotalWaves = std::max(1, static_cast<int>(edited->GetPageCount()));
    }
    m_waveTransitionTimer = 0.0f;

    BuildStageWave(node, theme, 1);
}

void StoryScene::BuildStageWave(const StoryNode& node, const StoryChapterTheme& theme, int waveIndex)
{
    // If an editable Campaign Vault file exists for this stage (Resources/levels/campaign/CMP-X-Y.txt),
    // spawn the wave directly from it so edits made in the Level Editor apply live in Story Mode!
    if (auto editedOpt = CampaignLevelConverter::LoadEditedCampaignLevel(node); editedOpt.has_value())
    {
        const LevelData& edited = *editedOpt;
        const size_t pageIdx = static_cast<size_t>(std::clamp(waveIndex - 1, 0, static_cast<int>(edited.GetPageCount()) - 1));
        const auto& gr = edited.GetGamerules();

        m_act3Encounter.ConfigureOrbitalWaves(gr.OrbitalBrickWaves, gr.OrbitalBrickInterval, gr.OrbitalBrickWaveCount);

        for (int r = 0; r < LevelData::GRID_ROWS; ++r)
        {
            for (int c = 0; c < LevelData::GRID_COLS; ++c)
            {
                const EditorCellData cell = edited.GetCell(c, r, pageIdx);
                if (cell.Type == EditorTileType::Empty) continue;
                const Vector2f pos = edited.GetCellCenter(c, r);

                if (cell.Type == EditorTileType::OrbitalBumper)
                {
                    m_stageBumpers.push_back(StageOrbitalBumper{
                        pos, pos, cell.EntityRadius, 0.0f, 0.0f,
                        cell.MoveAmplitudeX, cell.MoveSpeed, cell.MovePhase,
                        cell.UseCustomColor ? cell.CustomColor : Color{85, 236, 255, 255}
                    });
                    continue;
                }
                if (cell.Type == EditorTileType::PlasmaSkirmisher ||
                    cell.Type == EditorTileType::PlasmaDasher ||
                    cell.Type == EditorTileType::TopWeakDeflector)
                {
                    Act3MobKind kind = Act3MobKind::PlasmaSkirmisher;
                    if (cell.Type == EditorTileType::PlasmaDasher) kind = Act3MobKind::PlasmaDasher;
                    else if (cell.Type == EditorTileType::TopWeakDeflector) kind = Act3MobKind::TopWeakDeflector;
                    m_act3Encounter.SpawnCustomMob(kind, pos, cell.MoveAmplitudeX, cell.MoveSpeed, cell.MovePhase,
                                                   cell.HitPoints, cell.EntityAttackCooldown, cell.EntityAttackSpeed,
                                                   cell.EntityDamage, cell.EntityBounceBoost);
                    continue;
                }
                if (cell.Type == EditorTileType::HazardZone)
                {
                    if (gr.HazardZones)
                    {
                        const HazardEffectType eff = (cell.HazardEffect == 1) ? HazardEffectType::CameraTilt : HazardEffectType::ScreenGlitch;
                        SpawnHazardZone(pos, Vector2f{cell.EntityRadius * 3.8f, cell.EntityRadius * 1.1f}, eff, 1.25f);
                    }
                    continue;
                }

                BrickType bType = BrickType::Light;
                bool isSpecial = false;
                uint32_t texId = m_brickTexId;
                switch (cell.Type)
                {
                case EditorTileType::Light:       bType = BrickType::Light; break;
                case EditorTileType::Medium:      bType = BrickType::Medium; break;
                case EditorTileType::Hard:        bType = BrickType::Hard; break;
                case EditorTileType::Special:     bType = BrickType::Special; isSpecial = true; break;
                case EditorTileType::Event:       bType = BrickType::Event; break;
                case EditorTileType::Metal:       bType = BrickType::Metal; break;
                case EditorTileType::Bomb:        bType = BrickType::Bomb; if (cell.VisualSkin == 1 && m_z1PlasmaCellFrames[0] != 0) texId = m_z1PlasmaCellFrames[0]; break;
                case EditorTileType::Turret:      bType = BrickType::Hard; break;
                case EditorTileType::Lantern:     bType = BrickType::Lantern; break;
                case EditorTileType::PatrolDrone: bType = BrickType::Hard; if (m_z1DroneFrames[0] != 0) texId = m_z1DroneFrames[0]; break;
                case EditorTileType::PlasmaCell:  bType = BrickType::Bomb; if (m_z1PlasmaCellFrames[0] != 0) texId = m_z1PlasmaCellFrames[0]; break;
                default: break;
                }

                Entity b = BrickFactory::Create(m_registry, pos.X, pos.Y, bType, isSpecial, texId, 0, cell.HitPoints);
                if (m_registry.HasComponent<SpriteComponent>(b))
                {
                    if (cell.Type == EditorTileType::PatrolDrone || cell.Type == EditorTileType::PlasmaCell ||
                        (cell.Type == EditorTileType::Bomb && cell.VisualSkin == 1))
                        m_registry.GetComponent<SpriteComponent>(b).Tint = Colors::White;
                    else if (cell.UseCustomColor)
                        m_registry.GetComponent<SpriteComponent>(b).Tint = cell.CustomColor;
                }
                BeginBrickDescent(b, pos.Y, 320.0f, 390.0f);

                if (cell.Type == EditorTileType::Turret)
                {
                    m_turretBricks.push_back(TurretBrick{b, cell.TurretInitialDelay, cell.TurretCooldown, theme.TurretColor});
                }
                else if (cell.Type == EditorTileType::PatrolDrone)
                {
                    m_patrolDrones.push_back(PatrolDroneBrick{
                        b, pos.X, cell.MoveAmplitudeX, cell.MoveSpeed, cell.MovePhase,
                        pos, cell.DroneSpawnMode, cell.DroneSpawnZone, cell.DroneSpecificMob
                    });
                }
                else if (cell.Type == EditorTileType::PlasmaCell || (cell.Type == EditorTileType::Bomb && cell.VisualSkin == 1))
                {
                    m_plasmaCellBricks.push_back(b);
                }

                if (bType != BrickType::Metal && bType != BrickType::Special)
                {
                    m_brickCount++;
                }
            }
        }
        return;
    }

    const int rows = 7;
    const int cols = 10;
    const float brickWidth = 96.0f;
    const float brickHeight = 28.0f;
    const float spacing = 12.0f;
    const float totalW = cols * brickWidth + (cols - 1) * spacing;
    const float startX = -totalW * 0.5f + brickWidth * 0.5f;
    const float startY = -280.0f;

    // Zone 1 progressive color palette shifts from Neon Cyan (Act I) -> Indigo/Violet (Act II) -> Plasma Magenta (Act III)
    std::array<Color, 4> pal = theme.BrickPalette;
    if (node.ChapterIndex == 0 && node.SubBiome == 1)
    {
        pal = {Color{95, 225, 255, 255}, Color{125, 135, 255, 255}, Color{178, 105, 255, 255}, Color{210, 235, 255, 255}};
    }
    else if (node.ChapterIndex == 0 && node.SubBiome == 2)
    {
        pal = {Color{225, 95, 255, 255}, Color{110, 235, 255, 255}, Color{255, 78, 185, 255}, Color{165, 115, 255, 255}};
    }

    auto spawnBrickAt = [&](int r, int c, BrickType type, uint8_t armor, const Color& tint, bool isTurret, float turretCooldown = 3.2f) -> Entity
    {
        const Vector2f pos{startX + c * (brickWidth + spacing), startY + r * (brickHeight + spacing)};
        Entity brick = BrickFactory::Create(m_registry, pos.X, pos.Y, type, false, m_brickTexId, armor);
        if (m_registry.HasComponent<SpriteComponent>(brick))
        {
            m_registry.GetComponent<SpriteComponent>(brick).Tint = tint;
        }
        BeginBrickDescent(brick, pos.Y, 320.0f, 390.0f);
        if (isTurret)
        {
            m_turretBricks.push_back(TurretBrick{brick, 3.4f + static_cast<float>(c) * 0.65f, turretCooldown, tint});
        }
        m_brickCount++;
        return brick;
    };

    auto spawnDroneAt = [&](int r, float baseX, float amp, float speed, uint8_t armor = 1)
    {
        const float y = startY + r * (brickHeight + spacing);
        const uint32_t tex = (m_z1DroneFrames[0] != 0) ? m_z1DroneFrames[0] : m_brickTexId;
        Entity drone = BrickFactory::Create(m_registry, baseX, y, BrickType::Hard, false, tex, armor);
        if (m_registry.HasComponent<SpriteComponent>(drone))
        {
            m_registry.GetComponent<SpriteComponent>(drone).Tint = Colors::White;
        }
        BeginBrickDescent(drone, y, 300.0f, 380.0f);
        m_patrolDrones.push_back(PatrolDroneBrick{
            drone, baseX, amp, speed, static_cast<float>(m_patrolDrones.size()) * 1.4f,
            Vector2f{baseX, y}, 1, node.ChapterIndex, 0
        });
        m_brickCount++;
    };

    auto spawnPlasmaCellAt = [&](int r, int c)
    {
        const Vector2f pos{startX + c * (brickWidth + spacing), startY + r * (brickHeight + spacing)};
        const uint32_t tex = (m_z1PlasmaCellFrames[0] != 0) ? m_z1PlasmaCellFrames[0] : m_brickTexId;
        Entity cell = BrickFactory::Create(m_registry, pos.X, pos.Y, BrickType::Bomb, false, tex, 0);
        if (m_registry.HasComponent<SpriteComponent>(cell))
        {
            m_registry.GetComponent<SpriteComponent>(cell).Tint = Colors::White;
        }
        BeginBrickDescent(cell, pos.Y, 320.0f, 390.0f);
        m_plasmaCellBricks.push_back(cell);
        m_brickCount++;
    };

    // Place moving orbital bumpers on Wave 1 for Zone 1 stages (dynamic obstacles starting from 1-2!)
    if (node.ChapterIndex == 0 && node.SubBiome == 2 && !node.IsBossNode)
    {
        m_act3Encounter.SpawnWaveEntities(node.StageInChapter, waveIndex);
    }

    if (waveIndex == 1 && node.ChapterIndex == 0 && !node.IsBossNode)
    {
        auto addBumper = [&](Vector2f pos, float r, float ampX, float spd, float phase, Color col) {
            m_stageBumpers.push_back(StageOrbitalBumper{pos, pos, r, 0.0f, 0.0f, ampX, spd, phase, col});
        };
        if (node.NodeIndex == 1)
        {
            addBumper(Vector2f{0.0f, 70.0f}, 28.0f, 160.0f, 1.3f, 0.0f, Color{85, 236, 255, 255});
        }
        else if (node.NodeIndex == 2 || node.NodeIndex == 3)
        {
            addBumper(Vector2f{-320.0f, 55.0f}, 30.0f, 75.0f, 1.4f, 0.0f, Color{85, 236, 255, 255});
            addBumper(Vector2f{ 320.0f, 55.0f}, 30.0f, 75.0f, 1.4f, 3.14f, Color{85, 236, 255, 255});
        }
        else if (node.NodeIndex == 4 || node.NodeIndex == 5 || node.NodeIndex == 6)
        {
            addBumper(Vector2f{-370.0f, 35.0f}, 32.0f, 95.0f, 1.6f, 0.0f, Color{180, 105, 255, 255});
            addBumper(Vector2f{ 370.0f, 35.0f}, 32.0f, 95.0f, 1.6f, 3.14f, Color{180, 105, 255, 255});
            addBumper(Vector2f{   0.0f, 92.0f}, 28.0f, 150.0f, 1.8f, 1.57f, Color{85, 236, 255, 255});
        }
        else if (node.NodeIndex >= 7 && node.NodeIndex <= 8)
        {
            addBumper(Vector2f{-410.0f, 45.0f}, 32.0f, 80.0f, 1.8f, 0.0f, Color{230, 88, 255, 255});
            addBumper(Vector2f{ 410.0f, 45.0f}, 32.0f, 80.0f, 1.8f, 3.14f, Color{230, 88, 255, 255});
            addBumper(Vector2f{-175.0f, 98.0f}, 28.0f, 110.0f, 2.0f, 1.0f, Color{85, 236, 255, 255});
            addBumper(Vector2f{ 175.0f, 98.0f}, 28.0f, 110.0f, 2.0f, 4.14f, Color{85, 236, 255, 255});
        }
    }

    // Guarantee 2-3 bright Power-Up bricks on a clean dedicated lower row so they NEVER overlap other bricks!
    if (node.ChapterIndex == 0 && !node.IsBossNode)
    {
        auto spawnPowerUpBrickAt = [&](int r, int c, const Color& tint) {
            const Vector2f pos{startX + c * (brickWidth + spacing), startY + r * (brickHeight + spacing)};
            Entity b = BrickFactory::Create(m_registry, pos.X, pos.Y, BrickType::Light, true, m_brickTexId, 0);
            if (m_registry.HasComponent<SpriteComponent>(b))
            {
                m_registry.GetComponent<SpriteComponent>(b).Tint = tint;
            }
            BeginBrickDescent(b, pos.Y, 320.0f, 390.0f);
            m_brickCount++;
        };
        spawnPowerUpBrickAt(6, 1, Color{85, 255, 195, 255});
        spawnPowerUpBrickAt(6, 8, Color{255, 224, 78, 255});
        if (waveIndex >= 2)
        {
            spawnPowerUpBrickAt(6, 4, Color{110, 235, 255, 255});
        }
    }

    switch (node.NodeIndex)
    {
    case 0: // 1-1 PERIMETER GATE (Act I — 1 Wave)
        for (int r = 0; r < 5; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                if (r == 0 && (c == 0 || c == 9)) continue;
                if (r >= 3 && (c == 4 || c == 5)) continue;
                if (r == 4 && (c == 1 || c == 8)) continue; // Reserved for Power-Up bricks
                if (r == 2 && (c == 2 || c == 7))
                    spawnBrickAt(r, c, BrickType::Hard, 1, theme.TurretColor, true, 3.8f);
                else
                    spawnBrickAt(r, c, (r == 0) ? BrickType::Hard : ((r <= 2) ? BrickType::Medium : BrickType::Light),
                                 (r == 0) ? 1 : 0, pal[static_cast<size_t>(r % 4)], false);
            }
        }
        spawnDroneAt(5, 0.0f, 220.0f, 1.4f, 1);
        break;

    case 1: // 1-2 FIREWALL CORRIDOR (Act I — 2 Waves: Pylons -> Patrol Drone Ambush)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if (c == 4 || c == 5) continue;
                    if (r == 2 && (c == 1 || c == 8))
                        spawnBrickAt(r, c, BrickType::Hard, 1, theme.TurretColor, true, 3.4f);
                    else
                        spawnBrickAt(r, c, (r == 0) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 1 : 0, pal[static_cast<size_t>((r + c) % 4)], false);
                }
        }
        else
        {
            for (int c = 1; c < cols - 1; ++c)
                spawnBrickAt(0, c, BrickType::Medium, 1, pal[static_cast<size_t>(c % 4)], false);
            spawnDroneAt(2, -220.0f, 150.0f, 1.5f, 1);
            spawnDroneAt(2,  220.0f, 150.0f, 1.5f, 1);
            spawnDroneAt(4,    0.0f, 240.0f, 1.8f, 1);
        }
        break;

    case 2: // 1-3 RELAY OUTPOST (Act I — 2 Waves: Bumpers + Unstable Plasma Cells!)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 1; c < cols - 1; ++c)
                {
                    if (r == 2 && (c == 3 || c == 6)) spawnPlasmaCellAt(r, c);
                    else if (r == 1 && (c == 1 || c == 8)) spawnBrickAt(r, c, BrickType::Hard, 1, theme.TurretColor, true, 3.3f);
                    else spawnBrickAt(r, c, (r <= 1) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 1 : 0, pal[static_cast<size_t>(r % 4)], false);
                }
        }
        else
        {
            for (int c = 2; c <= 7; ++c)
                spawnBrickAt(1, c, BrickType::Hard, 1, pal[static_cast<size_t>(c % 4)], false);
            spawnPlasmaCellAt(2, 4);
            spawnPlasmaCellAt(2, 5);
            spawnDroneAt(4, -200.0f, 160.0f, 1.7f, 1);
            spawnDroneAt(4,  200.0f, 160.0f, 1.7f, 1);
        }
        break;

    case 3: // 1-4 SKYLINE ELEVATOR (Act II Orbital Ascent — 2 Waves: V-Formation + Drone Squadron)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if (c < r || c >= cols - r) continue;
                    if (r == 1 && (c == 2 || c == 7)) spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 3.0f);
                    else spawnBrickAt(r, c, (r <= 1) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 2 : 1, pal[static_cast<size_t>(r % 4)], false);
                }
        }
        else
        {
            spawnDroneAt(1, -240.0f, 140.0f, 1.8f, 1);
            spawnDroneAt(1,  240.0f, 140.0f, 1.8f, 1);
            spawnDroneAt(3, -140.0f, 220.0f, 2.0f, 1);
            spawnDroneAt(3,  140.0f, 220.0f, 2.0f, 1);
            spawnPlasmaCellAt(2, 4);
            spawnPlasmaCellAt(2, 5);
        }
        break;

    case 4: // 1-5 STRATO-TURRET ARRAY (Act II — 2 Waves: Turret Battery + Plasma Chain)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if ((r + c) % 2 == 1 && r >= 3) continue;
                    if (r == 2 && (c == 1 || c == 4 || c == 5 || c == 8))
                        spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.9f);
                    else if (r == 1 && (c == 3 || c == 6))
                        spawnPlasmaCellAt(r, c);
                    else
                        spawnBrickAt(r, c, (r == 0) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 2 : 1, pal[static_cast<size_t>((r + c) % 4)], false);
                }
        }
        else
        {
            for (int r = 0; r < 3; ++r)
                for (int c = 1; c < cols - 1; ++c)
                {
                    if (r == 1 && (c == 2 || c == 4 || c == 5 || c == 7)) spawnPlasmaCellAt(r, c);
                    else spawnBrickAt(r, c, BrickType::Hard, 1, pal[static_cast<size_t>(r % 4)], false);
                }
            spawnDroneAt(4, 0.0f, 320.0f, 2.1f, 2);
        }
        break;

    case 5: // 1-6 ORBITAL RING GATE (Act II Finale — 3 Waves!)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 4; ++r)
                for (int c = 1; c < cols - 1; ++c)
                    spawnBrickAt(r, c, (r == 0) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 2 : 1, pal[static_cast<size_t>(r % 4)], (r == 2 && (c == 2 || c == 7)), 2.9f);
        }
        else if (waveIndex == 2)
        {
            spawnDroneAt(1, -260.0f, 140.0f, 2.0f, 1);
            spawnDroneAt(1,  260.0f, 140.0f, 2.0f, 1);
            spawnDroneAt(3, -180.0f, 200.0f, 2.2f, 2);
            spawnDroneAt(3,  180.0f, 200.0f, 2.2f, 2);
        }
        else
        {
            for (int c = 2; c <= 7; ++c) spawnBrickAt(0, c, BrickType::Hard, 2, pal[2], false);
            spawnPlasmaCellAt(1, 3);
            spawnPlasmaCellAt(1, 6);
            spawnBrickAt(2, 4, BrickType::Hard, 2, theme.TurretColor, true, 2.6f);
            spawnBrickAt(2, 5, BrickType::Hard, 2, theme.TurretColor, true, 2.6f);
        }
        break;

    case 6: // 1-7 ASTEROID DRIFT (Act III Deep Space — 2 Waves + Distortion Hazard)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if ((r * 3 + c * 2) % 4 == 0) continue;
                    if (r == 2 && (c == 2 || c == 7)) spawnPlasmaCellAt(r, c);
                    else spawnBrickAt(r, c, (r <= 1) ? BrickType::Hard : BrickType::Medium, (r == 0) ? 2 : 1, pal[static_cast<size_t>((r + c) % 4)], (r == 1 && (c == 4 || c == 5)), 2.8f);
                }
            SpawnHazardZone(Vector2f{0.0f, 165.0f}, Vector2f{195.0f, 52.0f}, HazardEffectType::ScreenGlitch, 1.25f);
        }
        else
        {
            spawnDroneAt(1, -260.0f, 160.0f, 2.2f, 2);
            spawnDroneAt(1,  260.0f, 160.0f, 2.2f, 2);
            spawnDroneAt(3,    0.0f, 340.0f, 2.4f, 2);
            spawnPlasmaCellAt(2, 3);
            spawnPlasmaCellAt(2, 6);
        }
        break;

    case 7: // 1-8 PLASMA CONDUIT (Act III — 3 Escalating Waves!)
        if (waveIndex == 1)
        {
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if (r == 1 && (c == 2 || c == 4 || c == 5 || c == 7)) spawnPlasmaCellAt(r, c);
                    else spawnBrickAt(r, c, BrickType::Hard, (r == 0) ? 2 : 1, pal[static_cast<size_t>(r % 4)], false);
                }
        }
        else if (waveIndex == 2)
        {
            for (int c = 1; c < cols - 1; ++c)
                spawnBrickAt(0, c, BrickType::Hard, 2, pal[0], (c == 2 || c == 7), 2.7f);
            spawnDroneAt(2, -220.0f, 180.0f, 2.2f, 2);
            spawnDroneAt(2,  220.0f, 180.0f, 2.2f, 2);
            spawnPlasmaCellAt(3, 4);
            spawnPlasmaCellAt(3, 5);
        }
        else
        {
            spawnDroneAt(1, -240.0f, 180.0f, 2.4f, 2);
            spawnDroneAt(1,  240.0f, 180.0f, 2.4f, 2);
            spawnDroneAt(3, -150.0f, 240.0f, 2.5f, 2);
            spawnDroneAt(3,  150.0f, 240.0f, 2.5f, 2);
            spawnPlasmaCellAt(2, 4);
            spawnPlasmaCellAt(2, 5);
        }
        break;

    case 8: // 1-9 DREADNOUGHT VANGUARD (Act III Finale — 3 Waves in Spaceship Escort Formation!)
        if (waveIndex == 1)
        {
            // Winged vanguard hull shape
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    const int distCenter = std::abs(c - 4) + (c > 4 ? -1 : 0);
                    if (r == 4 && distCenter > 1) continue;
                    if (r == 3 && distCenter > 2) continue;
                    if (r == 2 && (c == 2 || c == 7)) spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.5f);
                    else if (r == 1 && (c == 4 || c == 5)) spawnPlasmaCellAt(r, c);
                    else spawnBrickAt(r, c, BrickType::Hard, (r == 0) ? 2 : 1, pal[static_cast<size_t>((r + distCenter) % 4)], false);
                }
        }
        else if (waveIndex == 2)
        {
            for (int c = 1; c < cols - 1; ++c)
                spawnBrickAt(0, c, BrickType::Hard, 2, pal[2], (c == 1 || c == 4 || c == 5 || c == 8), 2.5f);
            spawnDroneAt(2, -260.0f, 160.0f, 2.4f, 2);
            spawnDroneAt(2,  260.0f, 160.0f, 2.4f, 2);
            spawnPlasmaCellAt(3, 3);
            spawnPlasmaCellAt(3, 6);
        }
        else
        {
            spawnDroneAt(0,    0.0f, 360.0f, 2.6f, 2);
            spawnDroneAt(2, -240.0f, 180.0f, 2.5f, 2);
            spawnDroneAt(2,  240.0f, 180.0f, 2.5f, 2);
            spawnPlasmaCellAt(1, 3);
            spawnPlasmaCellAt(1, 4);
            spawnPlasmaCellAt(1, 5);
            spawnPlasmaCellAt(1, 6);
            spawnBrickAt(3, 4, BrickType::Hard, 2, theme.TurretColor, true, 2.4f);
            spawnBrickAt(3, 5, BrickType::Hard, 2, theme.TurretColor, true, 2.4f);
        }
        break;

    case 10: // 2-1 CORRUPTED CONDUIT
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const int dist = std::abs(r - 3) + std::abs(c - 4);
                if (dist > 6) continue;
                const bool isTurret = (r == 2 && (c == 2 || c == 5 || c == 7));
                if (isTurret)
                {
                    spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.9f);
                }
                else if (r == 3 && (c == 4 || c == 5))
                {
                    spawnBrickAt(r, c, BrickType::Bomb, 0, Color{255, 90, 30, 255}, false);
                }
                else
                {
                    const BrickType t = (r <= 1) ? BrickType::Hard : ((r <= 4) ? BrickType::Medium : BrickType::Light);
                    const uint8_t armor = (r == 0) ? 2 : 1;
                    spawnBrickAt(r, c, t, armor, theme.BrickPalette[static_cast<size_t>(r % 4)], false);
                }
            }
        }
        SpawnHazardZone(Vector2f{0.0f, 175.0f}, Vector2f{210.0f, 54.0f}, HazardEffectType::ScreenGlitch, 1.3f);
        break;

    case 11: // 2-2 SLAG REACTOR
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                if (r == 6 && (c == 0 || c == 9)) continue;
                const bool isBomb = (r == 3 && (c == 2 || c == 4 || c == 5 || c == 7));
                const bool isTurret = (r == 1 && (c == 1 || c == 8)) || (r == 4 && (c == 3 || c == 6));
                if (isTurret)
                {
                    spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.7f);
                }
                else if (isBomb)
                {
                    spawnBrickAt(r, c, BrickType::Bomb, 0, Color{255, 80, 25, 255}, false);
                }
                else
                {
                    const BrickType t = (r == 0 || r == 5) ? BrickType::Hard : BrickType::Medium;
                    const uint8_t armor = (r == 0) ? 2 : 1;
                    spawnBrickAt(r, c, t, armor, theme.BrickPalette[static_cast<size_t>((r + 1) % 4)], false);
                }
            }
        }
        SpawnHazardZone(Vector2f{-250.0f, 165.0f}, Vector2f{175.0f, 52.0f}, HazardEffectType::CameraTilt, 1.3f);
        SpawnHazardZone(Vector2f{250.0f, 165.0f}, Vector2f{175.0f, 52.0f}, HazardEffectType::CameraTilt, 1.3f);
        break;

    case 13: // 3-1 ABYSSAL RELAY
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const int edge = std::min(c, cols - 1 - c);
                if (r > edge + 2) continue;
                const bool isLantern = (r == 1 && (c == 2 || c == 7)) || (r == 3 && (c == 4 || c == 5));
                const bool isTurret = (r == 2 && (c == 1 || c == 5 || c == 8));
                if (isTurret)
                {
                    spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.6f);
                }
                else if (isLantern)
                {
                    spawnBrickAt(r, c, BrickType::Lantern, 0, Color{235, 165, 255, 255}, false);
                }
                else
                {
                    const BrickType t = (r <= 1) ? BrickType::Hard : BrickType::Medium;
                    const uint8_t armor = (r == 0) ? 2 : 1;
                    spawnBrickAt(r, c, t, armor, theme.BrickPalette[static_cast<size_t>(r % 4)], false);
                }
            }
        }
        SpawnHazardZone(Vector2f{0.0f, 155.0f}, Vector2f{220.0f, 56.0f}, HazardEffectType::AllMaluses, 1.35f);
        break;

    case 14: // 3-2 SINGULARITY SPIRE
    default:
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                if (c == 3 || c == 6)
                {
                    if (r == 0 || r == 6) continue;
                }
                const bool isLantern = (r == 2 && (c == 1 || c == 8)) || (r == 4 && (c == 4 || c == 5));
                const bool isBomb = (r == 2 && (c == 4 || c == 5));
                const bool isTurret = (r == 1 && (c == 2 || c == 7)) || (r == 4 && (c == 1 || c == 8));
                if (isTurret)
                {
                    spawnBrickAt(r, c, BrickType::Hard, 2, theme.TurretColor, true, 2.4f);
                }
                else if (isBomb)
                {
                    spawnBrickAt(r, c, BrickType::Bomb, 0, Color{255, 70, 145, 255}, false);
                }
                else if (isLantern)
                {
                    spawnBrickAt(r, c, BrickType::Lantern, 0, Color{230, 165, 255, 255}, false);
                }
                else
                {
                    const BrickType t = (r <= 1 || r == 5) ? BrickType::Hard : BrickType::Medium;
                    const uint8_t armor = (r == 0) ? 2 : 1;
                    spawnBrickAt(r, c, t, armor, theme.BrickPalette[static_cast<size_t>((r + c) % 4)], false);
                }
            }
        }
        SpawnHazardZone(Vector2f{-235.0f, 155.0f}, Vector2f{180.0f, 54.0f}, HazardEffectType::ScreenGlitch, 1.3f);
        SpawnHazardZone(Vector2f{235.0f, 155.0f}, Vector2f{180.0f, 54.0f}, HazardEffectType::CameraZoomPulse, 1.3f);
        break;
    }

    m_initialBrickCount = std::max(1, m_brickCount);
}


void StoryScene::UpdateZone1Mechanics(float dt, GameContext& context)
{
    if (IsBossEncounter()) return;

    if (m_waveTransitionTimer > 0.0f)
    {
        m_waveTransitionTimer = std::max(0.0f, m_waveTransitionTimer - dt);
    }

    // 1. Animate & patrol Zone 1 Drone Mob-Bricks (and trigger reinforcement call on destruction!)
    const size_t droneFrame = static_cast<size_t>(m_storyAnimTime * 8.0f) % m_z1DroneFrames.size();
    const uint32_t activeDroneTex = m_z1DroneFrames[droneFrame];
    for (auto it = m_patrolDrones.begin(); it != m_patrolDrones.end(); )
    {
        if (!m_registry.IsAlive(it->EntityId) || m_registry.IsPendingDestroy(it->EntityId) ||
            !m_registry.HasComponent<Transform2D>(it->EntityId))
        {
            if (it->SpawnMode > 0)
            {
                const uint32_t sfx = m_act3Encounter.TriggerDroneReinforcement(
                    it->LastPosition, it->SpawnMode, it->SpawnZone, it->SpecificMob);
                SpawnExplosionParticles(it->LastPosition, Color{255, 70, 90, 255}, 18);
                if (m_audioEnabled && sfx != 0)
                {
                    context.Audio.PlaySfx(sfx, 78.0f, 1.0f);
                }
            }
            it = m_patrolDrones.erase(it);
            continue;
        }

        auto& trans = m_registry.GetComponent<Transform2D>(it->EntityId);
        if (!m_registry.HasComponent<BrickComponent>(it->EntityId) || !m_registry.GetComponent<BrickComponent>(it->EntityId).IsDescending)
        {
            const float targetX = std::clamp(it->BaseX + std::sin(m_storyAnimTime * it->Speed + it->Phase) * it->Amplitude, -590.0f, 590.0f);
            trans.Position.X = targetX;
        }
        it->LastPosition = trans.Position;
        if (activeDroneTex != 0 && m_registry.HasComponent<SpriteComponent>(it->EntityId))
        {
            m_registry.GetComponent<SpriteComponent>(it->EntityId).TextureId = activeDroneTex;
        }
        ++it;
    }

    // 2. Animate unstable Plasma Cell Bricks (4-frame pulsing core)
    const size_t cellFrame = static_cast<size_t>(m_storyAnimTime * 7.0f) % m_z1PlasmaCellFrames.size();
    const uint32_t activeCellTex = m_z1PlasmaCellFrames[cellFrame];
    if (activeCellTex != 0)
    {
        for (Entity e : m_plasmaCellBricks)
        {
            if (m_registry.IsAlive(e) && !m_registry.IsPendingDestroy(e) && m_registry.HasComponent<SpriteComponent>(e))
            {
                m_registry.GetComponent<SpriteComponent>(e).TextureId = activeCellTex;
            }
        }
    }
    std::erase_if(m_plasmaCellBricks, [&](Entity e) {
        return !m_registry.IsAlive(e) || m_registry.IsPendingDestroy(e);
    });

    // 3. Stage Orbital Bumpers: patrol smoothly + bounce active balls with neon flash, speed boost & SFX!
    for (auto& b : m_stageBumpers)
    {
        if (b.FlashTimer > 0.0f) b.FlashTimer = std::max(0.0f, b.FlashTimer - dt);
        if (b.HitCooldown > 0.0f) b.HitCooldown = std::max(0.0f, b.HitCooldown - dt);
        if (b.MoveAmpX > 0.5f && b.MoveSpeed > 0.01f)
        {
            b.Position.X = b.BasePosition.X + std::sin(m_storyAnimTime * b.MoveSpeed + b.MovePhase) * b.MoveAmpX;
        }
    }

    if (!m_stageBumpers.empty() && mp_ballSystem)
    {
        for (Entity ballEnt : mp_ballSystem->GetBalls())
        {
            if (!m_registry.IsAlive(ballEnt) || m_registry.IsPendingDestroy(ballEnt)) continue;
            if (!m_registry.HasComponent<Transform2D>(ballEnt) || !m_registry.HasComponent<RigidBody>(ballEnt)) continue;
            auto& trans = m_registry.GetComponent<Transform2D>(ballEnt);
            auto& rb = m_registry.GetComponent<RigidBody>(ballEnt);
            const float ballR = 14.0f;

            for (auto& b : m_stageBumpers)
            {
                if (b.HitCooldown > 0.0f) continue;
                const Vector2f diff = trans.Position - b.Position;
                const float distSq = diff.X * diff.X + diff.Y * diff.Y;
                const float hitR = b.Radius + ballR;
                if (distSq <= hitR * hitR)
                {
                    const float dist = std::max(std::sqrt(distSq), 0.001f);
                    const Vector2f n = diff / dist;
                    const float speed = std::clamp(rb.Velocity.Length() * 1.08f, 520.0f, 860.0f);
                    trans.Position = b.Position + n * (hitR + 2.0f);
                    rb.Velocity = n * speed;
                    if (std::abs(rb.Velocity.Y) < 160.0f)
                    {
                        rb.Velocity.Y = (rb.Velocity.Y >= 0.0f) ? 180.0f : -180.0f;
                        rb.Velocity = rb.Velocity.Normalized() * speed;
                    }
                    b.FlashTimer = 0.25f;
                    b.HitCooldown = 0.08f;
                    m_scoreManager.AddScore(40);
                    SpawnExplosionParticles(b.Position + n * b.Radius, b.Accent, 10);
                    if (m_audioEnabled && m_z1BumperSfxId != 0)
                    {
                        context.Audio.PlaySfx(m_z1BumperSfxId, 72.0f, 1.0f);
                    }
                    break;
                }
            }
        }
    }

    // 3b. Zone 1 Act III (1-7..1-9) Orbital Brick Waves & Plasma Boss-inspired Mobs (Skirmisher, Dasher, Top-Weak Deflector)
    if (m_act3Encounter.IsActive())
    {
        Vector2f paddlePos{0.0f, 350.0f};
        Vector2f paddleHalfSize{62.0f, 12.0f};
        const bool hasPaddle = m_registry.IsAlive(m_paddle) && !IsPaddleExploding() &&
                               m_registry.HasComponent<Transform2D>(m_paddle) &&
                               m_registry.HasComponent<BoxCollider>(m_paddle);
        if (hasPaddle)
        {
            const auto& pTr = m_registry.GetComponent<Transform2D>(m_paddle);
            const auto& pCol = m_registry.GetComponent<BoxCollider>(m_paddle);
            paddlePos = pTr.Position;
            paddleHalfSize = pCol.GetEffectiveSize(pTr.Scale) * 0.5f;
        }

        std::vector<BallPhysicsProxy> ballProxies;
        std::vector<Entity> ballEntities;
        if (mp_ballSystem)
        {
            for (Entity ballEnt : mp_ballSystem->GetBalls())
            {
                if (!m_registry.IsAlive(ballEnt) || m_registry.IsPendingDestroy(ballEnt)) continue;
                if (!m_registry.HasComponent<Transform2D>(ballEnt) || !m_registry.HasComponent<RigidBody>(ballEnt)) continue;
                const auto& tr = m_registry.GetComponent<Transform2D>(ballEnt);
                const auto& rb = m_registry.GetComponent<RigidBody>(ballEnt);
                BallPhysicsProxy proxy;
                proxy.Key = static_cast<uint32_t>(ballEnt);
                proxy.Position = tr.Position;
                proxy.Velocity = rb.Velocity;
                proxy.Radius = 14.0f;
                ballProxies.push_back(proxy);
                ballEntities.push_back(ballEnt);
            }
        }

        const bool allowCombat = !IsCountdownActive() && !IsPaddleExploding() && !IsBallDying() && !IsBallAttached();
        const Act3StepResult res = m_act3Encounter.Step(dt, allowCombat, paddlePos, paddleHalfSize, ballProxies);

        for (size_t i = 0; i < ballProxies.size(); ++i)
        {
            if (!ballProxies[i].Modified) continue;
            Entity ballEnt = ballEntities[i];
            if (!m_registry.IsAlive(ballEnt)) continue;
            m_registry.GetComponent<Transform2D>(ballEnt).Position = ballProxies[i].Position;
            m_registry.GetComponent<RigidBody>(ballEnt).Velocity = ballProxies[i].Velocity;
        }

        if (res.BonusScore > 0)
        {
            m_scoreManager.AddScore(res.BonusScore);
        }
        for (const auto& p : res.Particles)
        {
            SpawnExplosionParticles(p.Position, p.Tint, p.Count);
        }
        for (const auto& drop : res.PowerUpDrops)
        {
            SpawnPowerUpCapsule(drop.Position, drop.Type);
        }
        if (m_audioEnabled)
        {
            for (const auto& sfx : res.SfxTriggers)
            {
                if (sfx.SfxId != 0) context.Audio.PlaySfx(sfx.SfxId, sfx.Volume, sfx.Pitch);
            }
        }
        if (res.ScreenShakeIntensity > 0.1f)
        {
            TweenEffects::Shake(m_registry, m_camera, 0.20f, res.ScreenShakeIntensity);
        }

        // Laser Power-Up hits against Act III mobs & orbital bricks
        if (allowCombat && mp_ballSystem)
        {
            auto& lasers = mp_ballSystem->GetLasers();
            if (!lasers.empty())
            {
                std::vector<std::pair<uint32_t, Vector2f>> laserPositions;
                laserPositions.reserve(lasers.size());
                for (Entity lEnt : lasers)
                {
                    if (m_registry.IsAlive(lEnt) && !m_registry.IsPendingDestroy(lEnt) && m_registry.HasComponent<Transform2D>(lEnt))
                    {
                        laserPositions.emplace_back(static_cast<uint32_t>(lEnt), m_registry.GetComponent<Transform2D>(lEnt).Position);
                    }
                }
                std::vector<uint32_t> consumed;
                const Act3StepResult lRes = m_act3Encounter.CheckLaserHits(laserPositions, consumed);
                for (uint32_t id : consumed)
                {
                    Entity lEnt = static_cast<Entity>(id);
                    if (m_registry.IsAlive(lEnt)) m_registry.DestroyEntityDeferred(lEnt);
                    std::erase(lasers, lEnt);
                }
                if (lRes.BonusScore > 0) m_scoreManager.AddScore(lRes.BonusScore);
                for (const auto& p : lRes.Particles) SpawnExplosionParticles(p.Position, p.Tint, p.Count);
                for (const auto& drop : lRes.PowerUpDrops) SpawnPowerUpCapsule(drop.Position, drop.Type);
                if (m_audioEnabled)
                {
                    for (const auto& sfx : lRes.SfxTriggers)
                        if (sfx.SfxId != 0) context.Audio.PlaySfx(sfx.SfxId, sfx.Volume, sfx.Pitch);
                }
                if (lRes.ScreenShakeIntensity > 0.1f) TweenEffects::Shake(m_registry, m_camera, 0.20f, lRes.ScreenShakeIntensity);
            }
        }
        if (res.PaddleDamage > 0.0f && hasPaddle && !IsPaddleExploding())
        {
            DamagePaddle(res.PaddleDamage, res.PaddleHitPos, context);
        }
    }

    // 4. Authoritative live-brick sync: guarantees waves & stages NEVER get stuck when all visible bricks are cleared!
    {
        int liveBricks = 0;
        m_registry.View<BrickComponent>([&](Entity e, BrickComponent& bc) {
            if (!m_registry.IsAlive(e) || m_registry.IsPendingDestroy(e)) return;
            if (bc.IsUnbreakable || bc.IsSpecial || bc.Type == BrickType::Special || bc.IsRegenerating || bc.HitPoints == 0) return;
            if (!m_registry.HasComponent<Transform2D>(e) || !m_registry.HasComponent<BoxCollider>(e)) return;
            const auto& tr = m_registry.GetComponent<Transform2D>(e);
            if (!bc.IsDescending && (std::abs(tr.Position.X) > 820.0f || tr.Position.Y < -480.0f || tr.Position.Y > 460.0f))
            {
                m_registry.DestroyEntityDeferred(e);
                return;
            }
            liveBricks++;
        });
        m_brickCount = liveBricks;
    }

    // 4b. Per-stage playlist jukebox progression (short tracks < 20s loop twice, then crossfade to next track!)
    if (m_musicEnabled && m_stagePlaylist.size() > 1)
    {
        m_stageTrackElapsed += dt;
        if (m_stageTrackElapsed >= m_stageTrackDuration)
        {
            m_stageTrackElapsed = 0.0f;
            m_stagePlaylistIndex = (m_stagePlaylistIndex + 1) % m_stagePlaylist.size();
            m_activeMusicPath = m_stagePlaylist[m_stagePlaylistIndex];
            m_stageTrackDuration = GetStageTrackPlayDuration(m_activeMusicPath);
            context.Audio.FadeToMusic(m_activeMusicPath, 1.0f, AudioMixer::kNominalMusicLevel, true);
        }
    }

    // 5. Multi-Phase Stage Wave Advancement (spawns bricks + NEW non-brick entities: bumpers, hazards, power-ups & projectiles!)
    if (!IsCountdownActive() && m_brickCount <= 0 && m_stageCurrentWave < m_stageTotalWaves)
    {
        if (m_currentNodeIndex >= 0 && m_currentNodeIndex < static_cast<int>(m_nodes.size()))
        {
            m_stageCurrentWave++;
            m_waveTransitionTimer = 1.6f;

            // Award +1 life on wave advance (capped at 9)
            if (m_lives < 9)
            {
                ++m_lives;
                StoryCampaignManager::Get().SetCurrentRunLives(m_lives);
                context.Events.Publish(LivesChangedEvent(m_lives));
            }

            const auto& node = m_nodes[static_cast<size_t>(m_currentNodeIndex)];
            const auto& theme = StoryData::GetThemeForChapter(node.ChapterIndex);

            BuildStageWave(node, theme, m_stageCurrentWave);

            // Spawn NEW non-brick entities on wave advance (dynamic moving bumper + hazard zone + bonus power-ups!)
            const float bumperY = (m_stageCurrentWave == 2) ? 105.0f : 65.0f;
            const Color bumperCol = (m_stageCurrentWave == 2) ? Color{225, 95, 255, 255} : Color{85, 240, 255, 255};
            m_stageBumpers.push_back(StageOrbitalBumper{
                Vector2f{0.0f, bumperY}, Vector2f{0.0f, bumperY}, 30.0f, 0.25f, 0.0f,
                210.0f, 1.9f, static_cast<float>(m_stageCurrentWave) * 1.5f, bumperCol
            });
            SpawnHazardZone(Vector2f{(m_stageCurrentWave % 2 == 0) ? -220.0f : 220.0f, 175.0f},
                            Vector2f{170.0f, 48.0f}, HazardEffectType::ScreenGlitch, 1.15f);
            SpawnPowerUpCapsule(Vector2f{-140.0f, -260.0f}, PowerUpType::MultiBall);
            SpawnPowerUpCapsule(Vector2f{ 140.0f, -290.0f}, (m_stageCurrentWave % 2 == 0) ? PowerUpType::FireBall : PowerUpType::ExpandPaddle);

            // Celebratory wave transition feedback
            TweenEffects::Shake(m_registry, m_camera, 0.22f, 8.0f);
            TriggerPostProcessFlash(0.020f, 0.35f, Color{95, 235, 255, 255}, 0.14f, Color{215, 95, 255, 255});
            if (m_audioEnabled && m_z1WaveAdvanceSfxId != 0)
            {
                context.Audio.PlaySfx(m_z1WaveAdvanceSfxId, 80.0f, 1.0f + 0.08f * static_cast<float>(m_stageCurrentWave - 2));
            }
        }
    }
}

void StoryScene::RenderZone1Obstacles(GameContext& context) const
{
    if (IsBossEncounter()) return;
    for (const auto& b : m_stageBumpers)
    {
        const float flash = std::clamp(b.FlashTimer / 0.25f, 0.0f, 1.0f);
        const float scale = (b.Radius * 2.25f * (1.0f + 0.18f * flash)) / 96.0f;
        if (m_z1BumperTexId != 0)
        {
            SpriteComponent sp{m_z1BumperTexId, (flash > 0.15f) ? Colors::White : Color{235, 245, 255, 255}};
            context.Render.DrawSprite(sp, Transform2D{b.Position, m_storyAnimTime * 28.0f, Vector2f{scale, scale}}, BlendMode::Alpha);
        }
        else
        {
            context.Render.DrawCircle(b.Radius, Transform2D{b.Position}, Color{24, 28, 54, 245});
            context.Render.DrawCircleOutline(b.Radius, Transform2D{b.Position}, b.Accent, 3.0f);
        }
    }

    if (m_act3Encounter.IsActive())
    {
        m_act3Encounter.Render(context.Render);
    }
}

