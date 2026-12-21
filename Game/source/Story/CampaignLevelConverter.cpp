#include "Story/CampaignLevelConverter.h"
#include "Resources/ResourceManager.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

bool CampaignLevelConverter::IsCampaignLevelId(const std::string& levelId)
{
    return levelId.size() > 4 && levelId.compare(0, 4, "CMP-") == 0;
}

std::string CampaignLevelConverter::MakeCampaignLevelId(const StoryNode& node)
{
    return "CMP-" + node.Code;
}

std::string CampaignLevelConverter::GetCampaignLevelFilePath(const std::string& levelId,
                                                             const std::string& baseDir)
{
    return baseDir + "/" + levelId + ".txt";
}

std::optional<StoryNode> CampaignLevelConverter::FindNodeByLevelId(const std::string& levelId)
{
    const std::string code = IsCampaignLevelId(levelId) ? levelId.substr(4) : levelId;
    for (const auto& node : StoryData::GetCampaignNodes())
    {
        if (!node.IsBossNode && (node.Code == code || node.NodeId == code))
        {
            return node;
        }
    }
    return std::nullopt;
}

LevelData CampaignLevelConverter::BuildDefaultLevelDataForNode(const StoryNode& node)
{
    LevelData data;
    const auto& theme = StoryData::GetThemeForChapter(node.ChapterIndex);
    const std::string id = MakeCampaignLevelId(node);

    data.SetLevelId(id);
    std::string dispName = node.Code + " " + node.Name;
    if (dispName.size() > 22) dispName.resize(22);
    data.SetLevelName(dispName);

    // 1. Configure Theme, Background Style, Lighting & Music
    auto& thm = data.GetTheme();
    thm.Name = theme.VisualTheme.Name.empty() ? theme.SectorName : theme.VisualTheme.Name;
    thm.BgColor = theme.VisualTheme.BgBase1;
    thm.BgSecondaryColor = theme.VisualTheme.BgBase2;
    thm.AmbientColor = theme.VisualTheme.AmbientLight;
    thm.Lighting = (node.ChapterIndex == 2) ? LightingMode::PitchBlack : LightingMode::Atmospheric;
    thm.AmbientIntensity = (node.ChapterIndex == 2) ? 0.22f : 0.65f;
    thm.PaddleConeColor = theme.PaddleLightColor;
    thm.PaddleConeAngle = std::clamp(theme.PaddleLightConeDeg, 20.0f, 110.0f);
    thm.PaddleLightRange = std::clamp(theme.PaddleLightRange, 220.0f, 650.0f);
    thm.PaddleLightIntensity = (theme.PaddleLightIntensity > 0.0f) ? theme.PaddleLightIntensity : 1.15f;
    thm.VignetteIntensity = 0.22f;
    thm.VignetteColor = Color{0, 0, 0, 255};

    if (node.ChapterIndex == 0)
    {
        thm.BackgroundStageVariant = std::clamp(node.StageInChapter, 1, 9);
        if (node.SubBiome == 0)
            thm.BackgroundStyle = EditorBackgroundStyle::Zone1NeonCity;
        else if (node.SubBiome == 1)
            thm.BackgroundStyle = EditorBackgroundStyle::Zone1OrbitalAscent;
        else
            thm.BackgroundStyle = EditorBackgroundStyle::Zone1DeepSpace;
    }
    else if (node.ChapterIndex == 1)
    {
        thm.BackgroundStyle = EditorBackgroundStyle::VolcanicCore;
        thm.BackgroundStageVariant = node.StageInChapter;
    }
    else
    {
        thm.BackgroundStyle = EditorBackgroundStyle::AbyssalOcean;
        thm.BackgroundStageVariant = node.StageInChapter;
    }

    // Exact Story Mode multi-track MusicQueue (short tracks loop 2x before advancing!)
    if (node.ChapterIndex == 0)
    {
        switch (node.NodeIndex)
        {
        case 0: thm.MusicQueue = {{"Resources/audio/music/Game-1.ogg", 2}, {"Resources/audio/music/z1_ascent_orbital.wav", 1}}; break;
        case 1: thm.MusicQueue = {{"Resources/audio/music/Game-1.ogg", 2}, {"Resources/audio/music/Game-2.ogg", 2}, {"Resources/audio/music/z1_ascent_orbital.wav", 1}}; break;
        case 2: thm.MusicQueue = {{"Resources/audio/music/Game-2.ogg", 2}, {"Resources/audio/music/z1_ascent_orbital.wav", 1}, {"Resources/audio/music/Game-1.ogg", 2}}; break;
        case 3: thm.MusicQueue = {{"Resources/audio/music/z1_ascent_orbital.wav", 1}, {"Resources/audio/music/Game-1.ogg", 2}}; break;
        case 4: thm.MusicQueue = {{"Resources/audio/music/z1_ascent_orbital.wav", 1}, {"Resources/audio/music/Game-2.ogg", 2}, {"Resources/audio/music/z1_deep_space_approach.wav", 1}}; break;
        case 5: thm.MusicQueue = {{"Resources/audio/music/z1_ascent_orbital.wav", 1}, {"Resources/audio/music/z1_deep_space_approach.wav", 1}}; break;
        case 6: thm.MusicQueue = {{"Resources/audio/music/z1_deep_space_approach.wav", 1}, {"Resources/audio/music/z1_ascent_orbital.wav", 1}}; break;
        case 7: thm.MusicQueue = {{"Resources/audio/music/z1_deep_space_approach.wav", 1}, {"Resources/audio/music/Game-3.ogg", 2}, {"Resources/audio/music/z1_ascent_orbital.wav", 1}}; break;
        default: thm.MusicQueue = {{"Resources/audio/music/z1_deep_space_approach.wav", 1}, {"Resources/audio/music/z1_ascent_orbital.wav", 1}, {"Resources/audio/music/Game-3.ogg", 2}}; break;
        }
        thm.SyncPlaylistFromQueue();
    }
    else if (!node.MusicPath.empty())
    {
        thm.SetSingleTrack(node.MusicPath);
    }
    else if (!theme.StageMusicPath.empty())
    {
        thm.SetSingleTrack(theme.StageMusicPath);
    }
    thm.ClampValues();

    // Boss configuration metadata for Boss stages (1-B, 2-B, 3-B)
    if (node.IsBossNode)
    {
        auto& bc = data.GetBossConfig();
        bc.IsBossStage = true;
        bc.BossArchetypeId = std::clamp(node.ChapterIndex, 0, 2);
        bc.BossMaxHealth = std::max(240.0f, node.BossMaxHealth);
    }

    // 2. Configure Gamerules & Story Mode Event Queue (matches each stage's pacing!)
    auto& rules = data.GetGamerules();
    rules.HazardZones = true;
    rules.ArenaEvents = true;
    rules.InfiniteLives = false;
    rules.BallSpeedMult = 1.0f;
    if (node.ChapterIndex == 0 && (node.SubBiome == 2 || node.IsBossNode))
    {
        rules.OrbitalBrickWaves = true;
        rules.OrbitalBrickInterval = node.IsBossNode ? 8.5f : ((node.StageInChapter == 7) ? 10.5f : ((node.StageInChapter == 8) ? 9.0f : 7.8f));
        rules.OrbitalBrickWaveCount = node.IsBossNode ? 5 : ((node.StageInChapter == 7) ? 4 : ((node.StageInChapter == 8) ? 5 : 6));
    }

    // Populate Stage Event Queue so Story Mode events are visible & editable in Editor's Event Queue tab!
    if (node.IsBossNode)
    {
        data.AddEvent(EditorEventType::BossAlert, 8.0f);
        data.AddEvent(EditorEventType::OrbitalBrickWave, 16.0f);
        data.AddEvent(EditorEventType::HazardSurge, 28.0f);
        data.AddEvent(EditorEventType::LaserSweep, 42.0f);
    }
    else if (node.ChapterIndex == 0)
    {
        if (node.SubBiome == 0)
        {
            data.AddEvent(EditorEventType::SpeedBoost, 22.0f);
            if (node.NodeIndex >= 2) data.AddEvent(EditorEventType::HazardSurge, 40.0f);
        }
        else if (node.SubBiome == 1)
        {
            data.AddEvent(EditorEventType::LaserSweep, 18.0f);
            data.AddEvent(EditorEventType::HazardSurge, 36.0f);
        }
        else
        {
            data.AddEvent(EditorEventType::OrbitalBrickWave, 10.0f);
            data.AddEvent(EditorEventType::HazardSurge, 24.0f);
            data.AddEvent(EditorEventType::OrbitalBrickWave, 38.0f);
        }
    }
    else if (node.ChapterIndex == 1)
    {
        data.AddEvent(EditorEventType::HazardSurge, 15.0f);
        data.AddEvent(EditorEventType::BossAlert, 32.0f);
    }
    else
    {
        data.AddEvent(EditorEventType::DarknessEclipse, 14.0f);
        data.AddEvent(EditorEventType::TurretOvercharge, 30.0f);
    }

    // 3. Build Multi-Wave Pages (exact mirror of StorySceneStageBuilder layouts!)
    const int totalWaves = std::max(1, node.TotalWaves);
    data.ClearAllPages();
    for (int w = 2; w <= totalWaves; ++w)
    {
        data.AddPage(false);
    }

    std::array<Color, 4> pal = theme.BrickPalette;
    if (node.ChapterIndex == 0 && node.SubBiome == 1)
    {
        pal = {Color{95, 225, 255, 255}, Color{125, 135, 255, 255}, Color{178, 105, 255, 255}, Color{210, 235, 255, 255}};
    }
    else if (node.ChapterIndex == 0 && node.SubBiome == 2)
    {
        pal = {Color{225, 95, 255, 255}, Color{110, 235, 255, 255}, Color{255, 78, 185, 255}, Color{165, 115, 255, 255}};
    }

    const int cols = 10; // Campaign 10 cols map cleanly onto Editor cols 1..10

    for (int waveIdx = 1; waveIdx <= totalWaves; ++waveIdx)
    {
        const size_t page = static_cast<size_t>(waveIdx - 1);
        data.GetPageMutable(page).Name = "WAVE " + std::to_string(waveIdx);

        auto putBrick = [&](int r, int c10, EditorTileType type, int hp, Color tint, bool isTurret = false, float turretCd = 3.2f) {
            const int c = c10 + 1; // Center 10 columns inside 12-col editor grid
            if (r < 0 || r >= LevelData::GRID_ROWS || c < 0 || c >= LevelData::GRID_COLS) return;
            EditorCellData cell = EditorCellData::CreateDefaultForType(isTurret ? EditorTileType::Turret : type);
            cell.HitPoints = hp;
            cell.UseCustomColor = true;
            cell.CustomColor = tint;
            if (isTurret)
            {
                cell.TurretCooldown = turretCd;
                cell.TurretInitialDelay = 3.4f + static_cast<float>(c10) * 0.45f;
                cell.TurretDamage = 32.0f;
            }
            data.SetCell(c, r, cell, page);
        };

        auto putDrone = [&](int r, int c10, float ampX, float spd, int armor) {
            const int c = std::clamp(c10 + 1, 0, LevelData::GRID_COLS - 1);
            if (r < 0 || r >= LevelData::GRID_ROWS) return;
            EditorCellData cell = EditorCellData::CreateDefaultForType(EditorTileType::PatrolDrone);
            cell.HitPoints = 3 + armor;
            cell.MoveAmplitudeX = ampX;
            cell.MoveSpeed = spd;
            cell.MovePhase = static_cast<float>(c) * 0.7f;
            data.SetCell(c, r, cell, page);
        };

        auto putPlasmaCell = [&](int r, int c10) {
            const int c = c10 + 1;
            if (r < 0 || r >= LevelData::GRID_ROWS || c < 0 || c >= LevelData::GRID_COLS) return;
            EditorCellData cell = EditorCellData::CreateDefaultForType(EditorTileType::Bomb);
            cell.VisualSkin = 1; // Unified Bomb Brick with Plasma Cell skin!
            data.SetCell(c, r, cell, page);
        };

        auto putBumper = [&](int r, int c10, float radius, float ampX, float spd, float phase, Color col) {
            const int c = std::clamp(c10 + 1, 0, LevelData::GRID_COLS - 1);
            if (r < 0 || r >= LevelData::GRID_ROWS) return;
            EditorCellData cell = EditorCellData::CreateDefaultForType(EditorTileType::OrbitalBumper);
            cell.EntityRadius = radius;
            cell.MoveAmplitudeX = ampX;
            cell.MoveSpeed = spd;
            cell.MovePhase = phase;
            cell.UseCustomColor = true;
            cell.CustomColor = col;
            data.SetCell(c, r, cell, page);
        };

        auto putMob = [&](int r, int c10, EditorTileType mobType, float ampX, float spd, float phase, float cd = 2.8f) {
            const int c = std::clamp(c10 + 1, 0, LevelData::GRID_COLS - 1);
            if (r < 0 || r >= LevelData::GRID_ROWS) return;
            EditorCellData cell = EditorCellData::CreateDefaultForType(mobType);
            cell.MoveAmplitudeX = ampX;
            cell.MoveSpeed = spd;
            cell.MovePhase = phase;
            cell.EntityAttackCooldown = cd;
            data.SetCell(c, r, cell, page);
        };

        auto putHazard = [&](int r, int c10, int effectType) {
            const int c = std::clamp(c10 + 1, 0, LevelData::GRID_COLS - 1);
            if (r < 0 || r >= LevelData::GRID_ROWS) return;
            EditorCellData cell = EditorCellData::CreateDefaultForType(EditorTileType::HazardZone);
            cell.HazardEffect = effectType;
            data.SetCell(c, r, cell, page);
        };

        // Power-Up bricks on row 6 for Zone 1 stages
        if (node.ChapterIndex == 0)
        {
            putBrick(6, 1, EditorTileType::Special, 1, Color{85, 255, 195, 255});
            putBrick(6, 8, EditorTileType::Special, 1, Color{255, 224, 78, 255});
            if (waveIdx >= 2) putBrick(6, 4, EditorTileType::Special, 1, Color{110, 235, 255, 255});
        }

        // Bumpers on Wave 1 for Zone 1 stages
        if (waveIdx == 1 && node.ChapterIndex == 0)
        {
            if (node.NodeIndex == 1)
                putBumper(8, 5, 28.0f, 160.0f, 1.3f, 0.0f, Color{85, 236, 255, 255});
            else if (node.NodeIndex == 2 || node.NodeIndex == 3)
            {
                putBumper(8, 2, 30.0f, 75.0f, 1.4f, 0.0f, Color{85, 236, 255, 255});
                putBumper(8, 7, 30.0f, 75.0f, 1.4f, 3.14f, Color{85, 236, 255, 255});
            }
            else if (node.NodeIndex >= 4 && node.NodeIndex <= 6)
            {
                putBumper(7, 1, 32.0f, 95.0f, 1.6f, 0.0f, Color{180, 105, 255, 255});
                putBumper(7, 8, 32.0f, 95.0f, 1.6f, 3.14f, Color{180, 105, 255, 255});
                putBumper(8, 5, 28.0f, 150.0f, 1.8f, 1.57f, Color{85, 236, 255, 255});
            }
            else if (node.NodeIndex >= 7 && node.NodeIndex <= 8)
            {
                putBumper(7, 1, 32.0f, 80.0f, 1.8f, 0.0f, Color{230, 88, 255, 255});
                putBumper(7, 8, 32.0f, 80.0f, 1.8f, 3.14f, Color{230, 88, 255, 255});
            }
        }

        // Boss Arena editable layout (1-B Plasma Dreadnought, 2-B Pyro-Core, 3-B Omega-01)
        if (node.IsBossNode)
        {
            // Boss shield vanguard & signature bumpers + escort mobs
            for (int c = 2; c <= 7; ++c)
            {
                putBrick(1, c, EditorTileType::Hard, 6, pal[static_cast<size_t>(c % 4)], (c == 3 || c == 6), 2.5f);
            }
            putPlasmaCell(2, 2);
            putPlasmaCell(2, 7);
            putBrick(6, 1, EditorTileType::Special, 1, Color{85, 255, 195, 255});
            putBrick(6, 8, EditorTileType::Special, 1, Color{255, 224, 78, 255});
            putBumper(7, 1, 32.0f, 85.0f, 1.6f, 0.0f, Color{85, 236, 255, 255});
            putBumper(7, 8, 32.0f, 85.0f, 1.6f, 3.14f, Color{225, 90, 255, 255});
            putMob(5, 3, EditorTileType::PlasmaSkirmisher, 160.0f, 1.45f, 0.0f, 2.6f);
            putMob(5, 6, EditorTileType::PlasmaDasher, 160.0f, 1.65f, 2.2f, 3.2f);
            putMob(8, 5, EditorTileType::TopWeakDeflector, 240.0f, 1.30f, 0.8f);
            continue;
        }

        switch (node.NodeIndex)
        {
        case 0: // 1-1
            for (int r = 0; r < 5; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if (r == 0 && (c == 0 || c == 9)) continue;
                    if (r >= 3 && (c == 4 || c == 5)) continue;
                    if (r == 4 && (c == 1 || c == 8)) continue;
                    if (r == 2 && (c == 2 || c == 7))
                        putBrick(r, c, EditorTileType::Hard, 4, theme.TurretColor, true, 3.8f);
                    else
                        putBrick(r, c, (r == 0) ? EditorTileType::Hard : ((r <= 2) ? EditorTileType::Medium : EditorTileType::Light),
                                 (r == 0) ? 4 : ((r <= 2) ? 2 : 1), pal[static_cast<size_t>(r % 4)]);
                }
            putDrone(5, 5, 220.0f, 1.4f, 1);
            break;

        case 1: // 1-2
            if (waveIdx == 1)
            {
                for (int r = 0; r < 5; ++r)
                    for (int c = 0; c < cols; ++c)
                    {
                        if (c == 4 || c == 5) continue;
                        if (r == 2 && (c == 1 || c == 8))
                            putBrick(r, c, EditorTileType::Hard, 4, theme.TurretColor, true, 3.4f);
                        else
                            putBrick(r, c, (r == 0) ? EditorTileType::Hard : EditorTileType::Medium, (r == 0) ? 4 : 2, pal[static_cast<size_t>((r + c) % 4)]);
                    }
            }
            else
            {
                for (int c = 1; c < cols - 1; ++c)
                    putBrick(0, c, EditorTileType::Medium, 3, pal[static_cast<size_t>(c % 4)]);
                putDrone(2, 2, 150.0f, 1.5f, 1);
                putDrone(2, 7, 150.0f, 1.5f, 1);
                putDrone(4, 5, 240.0f, 1.8f, 1);
            }
            break;

        case 2: // 1-3
            if (waveIdx == 1)
            {
                for (int r = 0; r < 5; ++r)
                    for (int c = 1; c < cols - 1; ++c)
                    {
                        if (r == 2 && (c == 3 || c == 6)) putPlasmaCell(r, c);
                        else if (r == 1 && (c == 1 || c == 8)) putBrick(r, c, EditorTileType::Hard, 4, theme.TurretColor, true, 3.3f);
                        else putBrick(r, c, (r <= 1) ? EditorTileType::Hard : EditorTileType::Medium, (r == 0) ? 4 : 2, pal[static_cast<size_t>(r % 4)]);
                    }
            }
            else
            {
                for (int c = 2; c <= 7; ++c) putBrick(1, c, EditorTileType::Hard, 4, pal[static_cast<size_t>(c % 4)]);
                putPlasmaCell(2, 4);
                putPlasmaCell(2, 5);
                putDrone(4, 3, 160.0f, 1.7f, 1);
                putDrone(4, 6, 160.0f, 1.7f, 1);
            }
            break;

        case 3: // 1-4
            if (waveIdx == 1)
            {
                for (int r = 0; r < 5; ++r)
                    for (int c = 0; c < cols; ++c)
                    {
                        if (c < r || c >= cols - r) continue;
                        if (r == 1 && (c == 2 || c == 7)) putBrick(r, c, EditorTileType::Hard, 5, theme.TurretColor, true, 3.0f);
                        else putBrick(r, c, (r <= 1) ? EditorTileType::Hard : EditorTileType::Medium, (r == 0) ? 5 : 3, pal[static_cast<size_t>(r % 4)]);
                    }
            }
            else
            {
                putDrone(1, 2, 140.0f, 1.8f, 1);
                putDrone(1, 7, 140.0f, 1.8f, 1);
                putDrone(3, 3, 220.0f, 2.0f, 1);
                putDrone(3, 6, 220.0f, 2.0f, 1);
                putPlasmaCell(2, 4);
                putPlasmaCell(2, 5);
            }
            break;

        case 4: // 1-5
            if (waveIdx == 1)
            {
                for (int r = 0; r < 5; ++r)
                    for (int c = 0; c < cols; ++c)
                    {
                        if ((r + c) % 2 == 1 && r >= 3) continue;
                        if (r == 2 && (c == 1 || c == 4 || c == 5 || c == 8)) putBrick(r, c, EditorTileType::Hard, 5, theme.TurretColor, true, 2.9f);
                        else if (r == 1 && (c == 3 || c == 6)) putPlasmaCell(r, c);
                        else putBrick(r, c, (r == 0) ? EditorTileType::Hard : EditorTileType::Medium, (r == 0) ? 5 : 3, pal[static_cast<size_t>((r + c) % 4)]);
                    }
            }
            else
            {
                for (int r = 0; r < 3; ++r)
                    for (int c = 1; c < cols - 1; ++c)
                    {
                        if (r == 1 && (c == 2 || c == 4 || c == 5 || c == 7)) putPlasmaCell(r, c);
                        else putBrick(r, c, EditorTileType::Hard, 4, pal[static_cast<size_t>(r % 4)]);
                    }
                putDrone(4, 5, 320.0f, 2.1f, 2);
            }
            break;

        case 5: // 1-6
            if (waveIdx == 1)
            {
                for (int r = 0; r < 4; ++r)
                    for (int c = 1; c < cols - 1; ++c)
                        putBrick(r, c, (r == 0) ? EditorTileType::Hard : EditorTileType::Medium, (r == 0) ? 5 : 3, pal[static_cast<size_t>(r % 4)], (r == 2 && (c == 2 || c == 7)), 2.9f);
            }
            else if (waveIdx == 2)
            {
                putDrone(1, 2, 140.0f, 2.0f, 1);
                putDrone(1, 7, 140.0f, 2.0f, 1);
                putDrone(3, 3, 200.0f, 2.2f, 2);
                putDrone(3, 6, 200.0f, 2.2f, 2);
            }
            else
            {
                for (int c = 2; c <= 7; ++c) putBrick(0, c, EditorTileType::Hard, 5, pal[2]);
                putPlasmaCell(1, 3);
                putPlasmaCell(1, 6);
                putBrick(2, 4, EditorTileType::Hard, 5, theme.TurretColor, true, 2.6f);
                putBrick(2, 5, EditorTileType::Hard, 5, theme.TurretColor, true, 2.6f);
            }
            break;

        case 6: // 1-7 ASTEROID DRIFT (Act III — Skirmisher, Dasher, Deflector + Hazard)
            if (waveIdx == 1)
            {
                for (int r = 0; r < 5; ++r)
                    for (int c = 0; c < cols; ++c)
                    {
                        if ((r * 3 + c * 2) % 4 == 0) continue;
                        if (r == 2 && (c == 2 || c == 7)) putPlasmaCell(r, c);
                        else putBrick(r, c, (r <= 1) ? EditorTileType::Hard : EditorTileType::Medium, (r == 0) ? 5 : 3, pal[static_cast<size_t>((r + c) % 4)], (r == 1 && (c == 4 || c == 5)), 2.8f);
                    }
                putMob(7, 5, EditorTileType::PlasmaSkirmisher, 240.0f, 1.25f, 0.0f, 2.8f);
                putMob(8, 3, EditorTileType::TopWeakDeflector, 220.0f, 1.15f, 1.2f);
                putHazard(9, 5, 0);
            }
            else
            {
                putDrone(1, 2, 160.0f, 2.2f, 2);
                putDrone(1, 7, 160.0f, 2.2f, 2);
                putDrone(3, 5, 340.0f, 2.4f, 2);
                putPlasmaCell(2, 3);
                putPlasmaCell(2, 6);
                putMob(7, 2, EditorTileType::PlasmaSkirmisher, 160.0f, 1.45f, 0.4f, 2.5f);
                putMob(7, 7, EditorTileType::PlasmaDasher, 180.0f, 1.65f, 2.1f, 3.4f);
            }
            break;

        case 7: // 1-8 PLASMA CONDUIT (Act III — 3 Waves)
            if (waveIdx == 1)
            {
                for (int r = 0; r < 4; ++r)
                    for (int c = 0; c < cols; ++c)
                    {
                        if (r == 1 && (c == 2 || c == 4 || c == 5 || c == 7)) putPlasmaCell(r, c);
                        else putBrick(r, c, EditorTileType::Hard, (r == 0) ? 5 : 4, pal[static_cast<size_t>(r % 4)]);
                    }
                putMob(7, 2, EditorTileType::PlasmaSkirmisher, 150.0f, 1.35f, 0.0f, 2.6f);
                putMob(7, 7, EditorTileType::PlasmaDasher, 170.0f, 1.55f, 1.7f, 3.5f);
                putMob(8, 5, EditorTileType::TopWeakDeflector, 240.0f, 1.25f, 0.8f);
            }
            else if (waveIdx == 2)
            {
                for (int c = 1; c < cols - 1; ++c)
                    putBrick(0, c, EditorTileType::Hard, 5, pal[0], (c == 2 || c == 7), 2.7f);
                putDrone(2, 2, 180.0f, 2.2f, 2);
                putDrone(2, 7, 180.0f, 2.2f, 2);
                putPlasmaCell(3, 4);
                putPlasmaCell(3, 5);
                putMob(7, 7, EditorTileType::PlasmaSkirmisher, 170.0f, 1.50f, 1.1f, 2.4f);
                putMob(8, 2, EditorTileType::TopWeakDeflector, 140.0f, 1.35f, 3.14f);
            }
            else
            {
                putDrone(1, 2, 180.0f, 2.4f, 2);
                putDrone(1, 7, 180.0f, 2.4f, 2);
                putDrone(3, 3, 240.0f, 2.5f, 2);
                putDrone(3, 6, 240.0f, 2.5f, 2);
                putPlasmaCell(2, 4);
                putPlasmaCell(2, 5);
                putMob(7, 2, EditorTileType::PlasmaSkirmisher, 160.0f, 1.55f, 0.2f, 2.2f);
                putMob(7, 5, EditorTileType::PlasmaDasher, 240.0f, 1.75f, 2.4f, 3.0f);
            }
            break;

        case 8: // 1-9 DREADNOUGHT VANGUARD (Act III Finale — 3 Waves)
            if (waveIdx == 1)
            {
                for (int r = 0; r < 5; ++r)
                    for (int c = 0; c < cols; ++c)
                    {
                        const int distCenter = std::abs(c - 4) + (c > 4 ? -1 : 0);
                        if (r == 4 && distCenter > 1) continue;
                        if (r == 3 && distCenter > 2) continue;
                        if (r == 2 && (c == 2 || c == 7)) putBrick(r, c, EditorTileType::Hard, 5, theme.TurretColor, true, 2.5f);
                        else if (r == 1 && (c == 4 || c == 5)) putPlasmaCell(r, c);
                        else putBrick(r, c, EditorTileType::Hard, (r == 0) ? 5 : 4, pal[static_cast<size_t>((r + distCenter) % 4)]);
                    }
                putMob(7, 2, EditorTileType::PlasmaSkirmisher, 150.0f, 1.40f, 0.0f, 2.4f);
                putMob(7, 7, EditorTileType::PlasmaSkirmisher, 150.0f, 1.40f, 3.14f, 3.2f);
                putMob(8, 3, EditorTileType::TopWeakDeflector, 130.0f, 1.25f, 0.5f);
                putMob(8, 6, EditorTileType::TopWeakDeflector, 130.0f, 1.25f, 3.64f);
            }
            else if (waveIdx == 2)
            {
                for (int c = 1; c < cols - 1; ++c)
                    putBrick(0, c, EditorTileType::Hard, 5, pal[2], (c == 1 || c == 4 || c == 5 || c == 8), 2.5f);
                putDrone(2, 2, 160.0f, 2.4f, 2);
                putDrone(2, 7, 160.0f, 2.4f, 2);
                putPlasmaCell(3, 3);
                putPlasmaCell(3, 6);
                putMob(7, 2, EditorTileType::PlasmaDasher, 165.0f, 1.65f, 0.3f, 2.8f);
                putMob(7, 7, EditorTileType::PlasmaDasher, 165.0f, 1.65f, 3.4f, 4.2f);
            }
            else
            {
                putDrone(0, 5, 360.0f, 2.6f, 2);
                putDrone(2, 2, 180.0f, 2.5f, 2);
                putDrone(2, 7, 180.0f, 2.5f, 2);
                putPlasmaCell(1, 3);
                putPlasmaCell(1, 4);
                putPlasmaCell(1, 5);
                putPlasmaCell(1, 6);
                putBrick(3, 4, EditorTileType::Hard, 5, theme.TurretColor, true, 2.4f);
                putBrick(3, 5, EditorTileType::Hard, 5, theme.TurretColor, true, 2.4f);
                putMob(7, 5, EditorTileType::PlasmaSkirmisher, 290.0f, 1.60f, 0.7f, 2.1f);
                putMob(7, 2, EditorTileType::PlasmaDasher, 170.0f, 1.80f, 1.8f, 2.9f);
                putMob(8, 5, EditorTileType::TopWeakDeflector, 260.0f, 1.40f, 0.0f);
            }
            break;

        case 10: // 2-1 CORRUPTED CONDUIT
            for (int r = 0; r < 7; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if (std::abs(r - 3) + std::abs(c - 4) > 6) continue;
                    if (r == 2 && (c == 2 || c == 5 || c == 7))
                        putBrick(r, c, EditorTileType::Hard, 5, theme.TurretColor, true, 2.9f);
                    else if (r == 3 && (c == 4 || c == 5))
                        putBrick(r, c, EditorTileType::Bomb, 1, Color{255, 90, 30, 255});
                    else
                        putBrick(r, c, (r <= 1) ? EditorTileType::Hard : ((r <= 4) ? EditorTileType::Medium : EditorTileType::Light),
                                 (r == 0) ? 5 : 3, theme.BrickPalette[static_cast<size_t>(r % 4)]);
                }
            putHazard(9, 5, 0);
            break;

        case 11: // 2-2 SLAG REACTOR
            for (int r = 0; r < 7; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if (r == 6 && (c == 0 || c == 9)) continue;
                    const bool isBomb = (r == 3 && (c == 2 || c == 4 || c == 5 || c == 7));
                    const bool isTurret = (r == 1 && (c == 1 || c == 8)) || (r == 4 && (c == 3 || c == 6));
                    if (isTurret)
                        putBrick(r, c, EditorTileType::Hard, 5, theme.TurretColor, true, 2.7f);
                    else if (isBomb)
                        putBrick(r, c, EditorTileType::Bomb, 1, Color{255, 80, 25, 255});
                    else
                        putBrick(r, c, (r == 0 || r == 5) ? EditorTileType::Hard : EditorTileType::Medium,
                                 (r == 0) ? 5 : 3, theme.BrickPalette[static_cast<size_t>((r + 1) % 4)]);
                }
            putHazard(9, 2, 1);
            putHazard(9, 7, 1);
            break;

        case 13: // 3-1 ABYSSAL RELAY
            for (int r = 0; r < 7; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    const int edge = std::min(c, cols - 1 - c);
                    if (r > edge + 2) continue;
                    if (r == 2 && (c == 1 || c == 5 || c == 8))
                        putBrick(r, c, EditorTileType::Hard, 5, theme.TurretColor, true, 2.7f);
                    else if ((r == 1 && (c == 2 || c == 7)) || (r == 3 && (c == 4 || c == 5)))
                        putBrick(r, c, EditorTileType::Lantern, 1, Color{100, 235, 255, 255});
                    else
                        putBrick(r, c, (r <= 2) ? EditorTileType::Hard : EditorTileType::Medium, 4, theme.BrickPalette[static_cast<size_t>(r % 4)]);
                }
            break;

        default: // 3-2+ fallback
            for (int r = 0; r < 6; ++r)
                for (int c = 0; c < cols; ++c)
                {
                    if ((r + c) % 5 == 0) continue;
                    if (r == 2 && (c == 2 || c == 7))
                        putBrick(r, c, EditorTileType::Lantern, 1, Color{110, 235, 255, 255});
                    else if (r == 3 && (c == 1 || c == 4 || c == 5 || c == 8))
                        putBrick(r, c, EditorTileType::Hard, 5, theme.TurretColor, true, 2.6f);
                    else
                        putBrick(r, c, EditorTileType::Hard, 4, theme.BrickPalette[static_cast<size_t>((r + c) % 4)]);
                }
            break;
        }
    }

    data.SetActivePageIndex(0);
    return data;
}

void CampaignLevelConverter::EnsureCampaignVaultPopulated(const std::string& baseDir)
{
    std::error_code ec;
    std::filesystem::create_directories(baseDir, ec);

    for (const auto& node : StoryData::GetCampaignNodes())
    {
        if (node.IsBossNode)
        {
            // Boss stages are intentionally excluded from the Campaign Vault
            std::filesystem::remove(GetCampaignLevelFilePath(MakeCampaignLevelId(node), baseDir), ec);
            continue;
        }
        const std::string id = MakeCampaignLevelId(node);
        const std::string path = GetCampaignLevelFilePath(id, baseDir);
        if (!std::filesystem::exists(path, ec))
        {
            LevelData data = BuildDefaultLevelDataForNode(node);
            data.SaveToFile(path);
        }
    }
}

bool CampaignLevelConverter::ResetCampaignLevelToDefault(const std::string& levelId, const std::string& baseDir)
{
    auto nodeOpt = FindNodeByLevelId(levelId);
    if (!nodeOpt.has_value()) return false;

    std::error_code ec;
    std::filesystem::create_directories(baseDir, ec);
    LevelData data = BuildDefaultLevelDataForNode(*nodeOpt);
    return data.SaveToFile(GetCampaignLevelFilePath(MakeCampaignLevelId(*nodeOpt), baseDir));
}

std::optional<LevelData> CampaignLevelConverter::LoadEditedCampaignLevel(const StoryNode& node, const std::string& baseDir)
{
    if (node.IsBossNode) return std::nullopt;
    const std::string path = GetCampaignLevelFilePath(MakeCampaignLevelId(node), baseDir);
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return std::nullopt;

    LevelData data;
    if (!data.LoadFromFile(path)) return std::nullopt;
    return data;
}
