#pragma once
#include "Data/Color.h"
#include "Math/Vector2.h"
#include "LevelTheme.h"
#include "ECS/Components/BossComponent.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct DialogueCard
{
    std::string SpeakerName;
    std::string SpeakerRole;
    Color       SpeakerColor{80, 220, 255, 255};
    std::string Text;
};

struct StoryChapter
{
    int         ChapterIndex = 0;       // 0-indexed (Chapter 1 = 0, Chapter 2 = 1, Chapter 3 = 2)
    std::string ChapterNumberStr = "CHAPTER 01";
    std::string Title = "SECTOR ZERO: SYSTEM BREACH";
    std::string Subtitle = "PADDLE ALLOY CALIBRATION";
    std::string Objective = "Survive hostiles, test paddle durability, and clear the defensive matrix!";
    int         CurrencyReward = 500;
    std::string UnlockedLoreId = "lore_ch1";
    std::string UnlockedCosmeticId = "";
    bool        IsBossChapter = false;

    std::vector<DialogueCard> IntroDialogue;
    std::vector<DialogueCard> OutroDialogue;
};

enum class StoryNodeStatus : uint8_t
{
    Locked = 0,
    Available = 1,
    Cleared = 2
};

struct StoryChapterTheme
{
    int         ChapterIndex = 0;
    std::string ChapterLabel;
    std::string SectorName;
    std::string BiomeSummary;

    LevelTheme  VisualTheme{};
    Color       PrimaryAccent{60, 210, 255, 255};
    Color       SecondaryAccent{30, 120, 220, 255};
    Color       RegionBackdrop{10, 24, 44, 155};
    std::array<Color, 4> BrickPalette{
        Color{80, 220, 255, 255},
        Color{45, 165, 255, 255},
        Color{95, 125, 255, 255},
        Color{190, 240, 255, 255}
    };
    Color       TurretColor{255, 65, 95, 255};
    Color       HazardColor{60, 200, 255, 255};

    Color       PaddleLightColor{90, 225, 255, 255};
    float       PaddleLightConeDeg = 95.0f;
    float       PaddleLightRange = 460.0f;
    float       PaddleLightIntensity = 0.0f; // 0 = lit arena, >0 = dynamic dark-lit spotlight

    std::string StageMusicPath;
    std::string BossMusicPath;
};

struct StoryNode
{
    int           NodeIndex = 0;       // 0..8
    int           ChapterIndex = 0;    // 0..2
    int           StageInChapter = 1;  // 1..3
    std::string   NodeId;              // Persistent key ID
    std::string   Code;                // "1-1", "1-2", "1-B", ...
    std::string   Name;
    std::string   Briefing;
    bool          IsBossNode = false;
    BossArchetype BossType = BossArchetype::OmegaArchitect;
    float         BossMaxHealth = 360.0f;
    int           CurrencyReward = 250;
    std::string   UnlockedLoreId;
    std::string   UnlockedCosmeticId;
    int           UnlockedUltimateIndex = -1; // >= 0 unlocks UltimateAbilityType Lv.1 in Workshop
    Vector2f      MapNormalizedPos{0.5f, 0.5f};
    std::string   MusicPath;
    int           TotalWaves = 1;      // Multi-phase wave count (1..3)
    int           SubBiome = 0;        // Zone 1 progression: 0=Neon City, 1=Orbital Ascent, 2=Deep Space, 3=Boss
};

struct StoryStarCondition
{
    int         StarIndex = 1; // 1..3
    std::string Title;
    std::string Description;
};

class StoryData
{
public:
    static std::vector<StoryChapter> GetDefaultChapters()
    {
        std::vector<StoryChapter> chapters;

        // Chapter 1: Sector Zero
        {
            StoryChapter ch;
            ch.ChapterIndex = 0;
            ch.ChapterNumberStr = "CHAPTER 01";
            ch.Title = "SECTOR ZERO: SYSTEM BREACH";
            ch.Subtitle = "ALLOY DURABILITY CALIBRATION";
            ch.Objective = "Survive hostile hazards, sustain paddle durability, and neutralize the sector!";
            ch.CurrencyReward = 500;
            ch.UnlockedLoreId = "lore_ch1";
            ch.UnlockedCosmeticId = "";
            ch.IsBossChapter = false;

            ch.IntroDialogue = {
                {
                    "OPERATOR NOVA",
                    "TACTICAL COMMAND",
                    Color{80, 220, 255, 255},
                    "Pilot, anomaly detected in Sector Zero! The grid's defense matrix has mutated into hostile hazards."
                },
                {
                    "OPERATOR NOVA",
                    "TACTICAL COMMAND",
                    Color{80, 220, 255, 255},
                    "Paddle Durability is online. Hostile projectiles and hazard zones will fracture your hull. Collect Repair Kits to mend damage."
                }
            };

            ch.OutroDialogue = {
                {
                    "OPERATOR NOVA",
                    "TACTICAL COMMAND",
                    Color{80, 220, 255, 255},
                    "Sector Zero secured! Paddle telemetry synchronized. The anomaly is retreating deeper into the foundry grid."
                }
            };

            chapters.push_back(ch);
        }

        // Chapter 2: Magma Foundry / Grid Depths
        {
            StoryChapter ch;
            ch.ChapterIndex = 1;
            ch.ChapterNumberStr = "CHAPTER 02";
            ch.Title = "MAGMA FOUNDRY: THERMAL SURGE";
            ch.Subtitle = "SHIELDING & HAZARD PROTOCOLS";
            ch.Objective = "Withstand molten hazards and shatter Pyro-Core's thermal fortifications!";
            ch.CurrencyReward = 750;
            ch.UnlockedLoreId = "lore_ch2";
            ch.UnlockedCosmeticId = "";
            ch.IsBossChapter = false;

            ch.IntroDialogue = {
                {
                    "SYSTEM AI",
                    "AUTONOMOUS NETWORK",
                    Color{255, 180, 50, 255},
                    "ALERT: Thermal conduits ruptured. Incoming molten bombardment."
                },
                {
                    "OPERATOR NOVA",
                    "TACTICAL COMMAND",
                    Color{80, 220, 255, 255},
                    "Watch the glowing hazard zones and keep your hull intact. Pyro-Core is guarding the lower forge!"
                }
            };

            ch.OutroDialogue = {
                {
                    "OPERATOR NOVA",
                    "TACTICAL COMMAND",
                    Color{80, 220, 255, 255},
                    "Foundry stabilized! Long-range scanners lock onto OMEGA-01 inside the Void Nexus."
                }
            };

            chapters.push_back(ch);
        }

        // Chapter 3: The Void Nexus - Final Boss Chapter
        {
            StoryChapter ch;
            ch.ChapterIndex = 2;
            ch.ChapterNumberStr = "CHAPTER 03";
            ch.Title = "VOID NEXUS: CONFRONTING OMEGA";
            ch.Subtitle = "MULTI-PHASE NEXUS SHOWDOWN";
            ch.Objective = "Strike OMEGA-01's exposed reactor core and survive its overdrive barrage!";
            ch.CurrencyReward = 2000;
            ch.UnlockedLoreId = "lore_ch3";
            ch.UnlockedCosmeticId = "paddle_obsidian";
            ch.IsBossChapter = true;

            ch.IntroDialogue = {
                {
                    "ARCHITECT OMEGA",
                    "NEXUS OVERLORD",
                    Color{255, 60, 60, 255},
                    "INTRUDER IDENTIFIED. YOU ARE A FRACTURE IN THE MATRIX. PREPARE FOR SYSTEM PURGE."
                },
                {
                    "OPERATOR NOVA",
                    "TACTICAL COMMAND",
                    Color{80, 220, 255, 255},
                    "Crack its shield matrix, then drive the ball straight into its glowing reactor core for critical damage!"
                }
            };

            ch.OutroDialogue = {
                {
                    "ARCHITECT OMEGA",
                    "NEXUS OVERLORD",
                    Color{255, 60, 60, 255},
                    "CRITICAL ERROR... CORE RUPTURE DETECTED... SHUTTING DOWN..."
                },
                {
                    "OPERATOR NOVA",
                    "TACTICAL COMMAND",
                    Color{80, 220, 255, 255},
                    "OMEGA-01 has fallen! The grid is restored and the Void Obsidian hull is yours."
                }
            };

            chapters.push_back(ch);
        }

        return chapters;
    }

    static const std::vector<StoryChapterTheme>& GetChapterThemes()
    {
        static const std::vector<StoryChapterTheme> themes = []() {
            std::vector<StoryChapterTheme> list;

            // World 1: Sector Zero (Electric Cyan & Neon Blue)
            {
                StoryChapterTheme t;
                t.ChapterIndex = 0;
                t.ChapterLabel = "CHAPTER 1";
                t.SectorName = "SECTOR ZERO";
                t.BiomeSummary = "Cybernetic perimeter grid fortified by automated sentry turrets.";
                t.PrimaryAccent = Color{65, 220, 255, 255};
                t.SecondaryAccent = Color{40, 125, 255, 255};
                t.RegionBackdrop = Color{10, 28, 52, 165};
                t.BrickPalette = {
                    Color{75, 230, 255, 255},
                    Color{50, 165, 255, 255},
                    Color{90, 115, 255, 255},
                    Color{185, 240, 255, 255}
                };
                t.TurretColor = Color{255, 65, 105, 255};
                t.HazardColor = Color{60, 215, 255, 255};
                t.PaddleLightColor = Color{90, 225, 255, 255};
                t.PaddleLightConeDeg = 95.0f;
                t.PaddleLightRange = 460.0f;
                t.PaddleLightIntensity = 0.0f;
                t.StageMusicPath = "Resources/audio/music/Game-1.ogg";
                t.BossMusicPath = "Resources/audio/music/plasma_ultimate.wav";

                t.VisualTheme.Name = "SECTOR ZERO";
                t.VisualTheme.BgBase1 = Color{7, 14, 28, 255};
                t.VisualTheme.BgBase2 = Color{12, 24, 44, 255};
                t.VisualTheme.GridColor = Color{45, 125, 210, 30};
                t.VisualTheme.DustColor = Color{150, 230, 255, 55};
                t.VisualTheme.GridSpeed = 16.0f;
                t.VisualTheme.DustSpeedY = -18.0f;
                t.VisualTheme.ComboColors[0] = Color{7, 14, 28, 255};
                t.VisualTheme.ComboColors[1] = Color{10, 26, 46, 255};
                t.VisualTheme.ComboColors[2] = Color{14, 40, 68, 255};
                t.VisualTheme.ComboColors[3] = Color{22, 34, 82, 255};
                t.VisualTheme.ComboColors[4] = Color{36, 24, 92, 255};
                t.VisualTheme.VignetteBaseColor = Color{4, 12, 28, 255};
                t.VisualTheme.VignetteBaseIntensity = 0.28f;
                t.VisualTheme.AmbientLight = Color{255, 255, 255, 255};

                list.push_back(t);
            }

            // World 2: Magma Foundry (Volcanic Ember & Molten Gold)
            {
                StoryChapterTheme t;
                t.ChapterIndex = 1;
                t.ChapterLabel = "CHAPTER 2";
                t.SectorName = "MAGMA FOUNDRY";
                t.BiomeSummary = "Overheated industrial reactor riddled with thermal hazards and slag bunkers.";
                t.PrimaryAccent = Color{255, 145, 45, 255};
                t.SecondaryAccent = Color{235, 65, 40, 255};
                t.RegionBackdrop = Color{46, 18, 12, 165};
                t.BrickPalette = {
                    Color{255, 195, 70, 255},
                    Color{255, 120, 45, 255},
                    Color{225, 55, 45, 255},
                    Color{170, 65, 55, 255}
                };
                t.TurretColor = Color{255, 220, 75, 255};
                t.HazardColor = Color{255, 110, 35, 255};
                t.PaddleLightColor = Color{255, 170, 75, 255};
                t.PaddleLightConeDeg = 105.0f;
                t.PaddleLightRange = 520.0f;
                t.PaddleLightIntensity = 0.0f;
                t.StageMusicPath = "Resources/audio/music/Game-2.ogg";
                t.BossMusicPath = "Resources/audio/music/Game-4.ogg";

                t.VisualTheme.Name = "MAGMA FOUNDRY";
                t.VisualTheme.BgBase1 = Color{24, 9, 8, 255};
                t.VisualTheme.BgBase2 = Color{38, 14, 10, 255};
                t.VisualTheme.GridColor = Color{180, 70, 30, 32};
                t.VisualTheme.DustColor = Color{255, 175, 95, 68};
                t.VisualTheme.GridSpeed = 22.0f;
                t.VisualTheme.DustSpeedY = -36.0f;
                t.VisualTheme.ComboColors[0] = Color{24, 9, 8, 255};
                t.VisualTheme.ComboColors[1] = Color{38, 14, 10, 255};
                t.VisualTheme.ComboColors[2] = Color{56, 20, 12, 255};
                t.VisualTheme.ComboColors[3] = Color{76, 26, 14, 255};
                t.VisualTheme.ComboColors[4] = Color{98, 36, 16, 255};
                t.VisualTheme.VignetteBaseColor = Color{28, 6, 4, 255};
                t.VisualTheme.VignetteBaseIntensity = 0.34f;
                t.VisualTheme.AmbientLight = Color{255, 255, 255, 255};

                list.push_back(t);
            }

            // World 3: Void Nexus (Deep Amethyst Darkness + Neon Spotlight)
            {
                StoryChapterTheme t;
                t.ChapterIndex = 2;
                t.ChapterLabel = "CHAPTER 3";
                t.SectorName = "VOID NEXUS";
                t.BiomeSummary = "Blacked-out core chamber lit only by neon telemetry and OMEGA's energy arcs.";
                t.PrimaryAccent = Color{210, 95, 255, 255};
                t.SecondaryAccent = Color{255, 55, 115, 255};
                t.RegionBackdrop = Color{30, 12, 48, 175};
                t.BrickPalette = {
                    Color{225, 120, 255, 255},
                    Color{165, 75, 255, 255},
                    Color{255, 65, 125, 255},
                    Color{235, 210, 255, 255}
                };
                t.TurretColor = Color{255, 45, 95, 255};
                t.HazardColor = Color{215, 85, 255, 255};
                t.PaddleLightColor = Color{215, 130, 255, 255};
                t.PaddleLightConeDeg = 110.0f;
                t.PaddleLightRange = 640.0f;
                t.PaddleLightIntensity = 1.65f;
                t.StageMusicPath = "Resources/audio/music/Game-3.ogg";
                t.BossMusicPath = "Resources/audio/music/Game-4.ogg";

                t.VisualTheme.Name = "VOID NEXUS";
                t.VisualTheme.BgBase1 = Color{8, 5, 18, 255};
                t.VisualTheme.BgBase2 = Color{18, 8, 32, 255};
                t.VisualTheme.GridColor = Color{130, 50, 195, 30};
                t.VisualTheme.DustColor = Color{220, 155, 255, 58};
                t.VisualTheme.GridSpeed = 14.0f;
                t.VisualTheme.DustSpeedY = -16.0f;
                t.VisualTheme.ComboColors[0] = Color{8, 5, 18, 255};
                t.VisualTheme.ComboColors[1] = Color{16, 8, 30, 255};
                t.VisualTheme.ComboColors[2] = Color{28, 12, 48, 255};
                t.VisualTheme.ComboColors[3] = Color{44, 16, 68, 255};
                t.VisualTheme.ComboColors[4] = Color{66, 20, 86, 255};
                t.VisualTheme.VignetteBaseColor = Color{10, 2, 18, 255};
                t.VisualTheme.VignetteBaseIntensity = 0.40f;
                t.VisualTheme.AmbientLight = Color{26, 20, 42, 255}; // Atmospheric dark-lit arena

                list.push_back(t);
            }

            return list;
        }();

        return themes;
    }

    static const StoryChapterTheme& GetThemeForChapter(int chapterIndex)
    {
        const auto& themes = GetChapterThemes();
        if (chapterIndex < 0) return themes.front();
        if (chapterIndex >= static_cast<int>(themes.size())) return themes.back();
        return themes[static_cast<size_t>(chapterIndex)];
    }

    static const std::vector<StoryNode>& GetCampaignNodes()
    {
        static const std::vector<StoryNode> nodes = []() {
            const auto& themes = GetChapterThemes();
            std::vector<StoryNode> list;
            list.reserve(16);

            const std::string z1OrbitalMusic = "Resources/audio/music/z1_ascent_orbital.wav";
            const std::string z1SpaceMusic = "Resources/audio/music/z1_deep_space_approach.wav";

            // =========================================================================
            // Chapter 1: Sector Zero — 10 Progressive Stages (Neon City -> Orbital Ascent -> Deep Space -> Plasma Boss)
            // =========================================================================
            // Act I: Neon Perimeter (1-1 to 1-3)
            list.push_back(StoryNode{
                0, 0, 1, "ch1_s1", "1-1", "PERIMETER GATE",
                "Breach the outer neon lattice and neutralize the first automated sentry.",
                false, BossArchetype::PlasmaCore, 0.0f, 200, "", "", -1,
                Vector2f{0.07f, 0.78f}, themes[0].StageMusicPath, 1, 0
            });
            list.push_back(StoryNode{
                1, 0, 2, "ch1_s2", "1-2", "FIREWALL CORRIDOR",
                "Two-phase breach: shatter twin armored pylons, then intercept patrol drone bricks.",
                false, BossArchetype::PlasmaCore, 0.0f, 250, "", "", -1,
                Vector2f{0.19f, 0.78f}, themes[0].StageMusicPath, 2, 0
            });
            list.push_back(StoryNode{
                2, 0, 3, "ch1_s3", "1-3", "RELAY OUTPOST",
                "Bank shots off orbital bumpers and detonate unstable plasma cells across 2 waves.",
                false, BossArchetype::PlasmaCore, 0.0f, 300, "", "", -1,
                Vector2f{0.31f, 0.78f}, themes[0].StageMusicPath, 2, 0
            });
            // Act II: Orbital Ascent (1-4 to 1-6)
            list.push_back(StoryNode{
                3, 0, 4, "ch1_s4", "1-4", "SKYLINE ELEVATOR",
                "Ascend into the upper atmosphere through a squadron of patrolling drone bricks.",
                false, BossArchetype::PlasmaCore, 0.0f, 325, "", "", -1,
                Vector2f{0.43f, 0.78f}, z1OrbitalMusic, 2, 1
            });
            list.push_back(StoryNode{
                4, 0, 5, "ch1_s5", "1-5", "STRATO-TURRET ARRAY",
                "Navigate heavy plasma turret crossfire and chain-detonate orbital plasma cells.",
                false, BossArchetype::PlasmaCore, 0.0f, 360, "", "", -1,
                Vector2f{0.43f, 0.52f}, z1OrbitalMusic, 2, 1
            });
            list.push_back(StoryNode{
                5, 0, 6, "ch1_s6", "1-6", "ORBITAL RING GATE",
                "Three-phase assault on the orbital megastructure: Shield Wall, Drone Wing, and Plasma Core.",
                false, BossArchetype::PlasmaCore, 0.0f, 400, "", "", -1,
                Vector2f{0.25f, 0.52f}, z1OrbitalMusic, 3, 1
            });
            // Act III: Deep Space Approach (1-7 to 1-9)
            list.push_back(StoryNode{
                6, 0, 7, "ch1_s7", "1-7", "ASTEROID DRIFT",
                "Enter deep space: deflect off dual orbital bumpers while dodging fast patrol drones.",
                false, BossArchetype::PlasmaCore, 0.0f, 440, "", "", -1,
                Vector2f{0.08f, 0.52f}, z1SpaceMusic, 2, 2
            });
            list.push_back(StoryNode{
                7, 0, 8, "ch1_s8", "1-8", "PLASMA CONDUIT",
                "Three escalating waves of volatile plasma cells, fortified turrets, and shifting drones.",
                false, BossArchetype::PlasmaCore, 0.0f, 480, "", "", -1,
                Vector2f{0.14f, 0.27f}, z1SpaceMusic, 3, 2
            });
            list.push_back(StoryNode{
                8, 0, 9, "ch1_s9", "1-9", "DREADNOUGHT VANGUARD",
                "Final three-phase escort fleet guarding the Plasma Boss. Break every formation!",
                false, BossArchetype::PlasmaCore, 0.0f, 520, "", "", -1,
                Vector2f{0.30f, 0.27f}, z1SpaceMusic, 3, 2
            });
            // Stage 10: Chapter 1 Boss
            list.push_back(StoryNode{
                9, 0, 10, "ch1_boss", "1-B", "PLASMA BOSS",
                "Hostile Plasma Dreadnought in deep space. Master bumpers, gravity fields, meteors, and exposed core windows.",
                true, BossArchetype::PlasmaCore, 350.0f, 650, "lore_ch1", "", 0,
                Vector2f{0.45f, 0.27f}, themes[0].BossMusicPath, 1, 3
            });

            // Chapter 2: Magma Foundry
            list.push_back(StoryNode{
                10, 1, 1, "ch2_s1", "2-1", "CORRUPTED CONDUIT",
                "Navigate molten hazard zones and crack the diamond foundry array.",
                false, BossArchetype::PyroCore, 0.0f, 400, "", "", -1,
                Vector2f{0.60f, 0.34f}, themes[1].StageMusicPath, 1, 0
            });
            list.push_back(StoryNode{
                11, 1, 2, "ch2_s2", "2-2", "SLAG REACTOR",
                "Trigger explosive bomb chains to collapse the fortified furnace bunker.",
                false, BossArchetype::PyroCore, 0.0f, 500, "", "", -1,
                Vector2f{0.65f, 0.62f}, themes[1].StageMusicPath, 1, 0
            });
            list.push_back(StoryNode{
                12, 1, 3, "ch2_boss", "2-B", "PYRO-CORE V2",
                "Thermal Crusher boss. Dodge staggered magma beams and punish its cooling vents.",
                true, BossArchetype::PyroCore, 420.0f, 750, "lore_ch2", "", -1,
                Vector2f{0.71f, 0.38f}, themes[1].BossMusicPath, 1, 0
            });

            // Chapter 3: Void Nexus
            list.push_back(StoryNode{
                13, 2, 1, "ch3_s1", "3-1", "ABYSSAL RELAY",
                "Track targets through the pitch-dark nexus using your paddle spotlight.",
                false, BossArchetype::OmegaArchitect, 0.0f, 600, "", "", -1,
                Vector2f{0.81f, 0.62f}, themes[2].StageMusicPath, 1, 0
            });
            list.push_back(StoryNode{
                14, 2, 2, "ch3_s2", "3-2", "SINGULARITY SPIRE",
                "Dismantle twin void bastions while weathering distortion anomalies.",
                false, BossArchetype::OmegaArchitect, 0.0f, 750, "", "", -1,
                Vector2f{0.86f, 0.34f}, themes[2].StageMusicPath, 1, 0
            });
            list.push_back(StoryNode{
                15, 2, 3, "ch3_boss", "3-B", "OMEGA-01",
                "Final Boss. Survive all three phases and rupture the Nexus Architect's core.",
                true, BossArchetype::OmegaArchitect, 500.0f, 2000, "lore_ch3", "paddle_obsidian", -1,
                Vector2f{0.93f, 0.50f}, themes[2].BossMusicPath, 1, 0
            });

            return list;
        }();

        return nodes;
    }

    static std::array<StoryStarCondition, 3> GetStarConditionsForNode(const StoryNode& node)
    {
        return {
            StoryStarCondition{
                1,
                node.IsBossNode ? "Boss Neutralized" : "Sector Cleared",
                node.IsBossNode ? "Defeat " + node.Name + " to complete the stage" : "Destroy all bricks in the stage"
            },
            StoryStarCondition{
                2,
                "Hull Stability",
                "Finish with at least 2 lives and 35% hull"
            },
            StoryStarCondition{
                3,
                "Flawless Execution",
                "Finish with at least 3 lives and 70% hull"
            }
        };
    }

    // Only Chapter 1 (1-1 through Boss 1-B) is currently playable; Chapters 2 & 3 are masked as COMING SOON.
    [[nodiscard]] static constexpr bool IsChapterPlayable(int chapterIndex) noexcept
    {
        return chapterIndex == 0;
    }

    [[nodiscard]] static bool IsNodePlayable(int nodeIndex)
    {
        const auto& nodes = GetCampaignNodes();
        if (nodeIndex < 0 || nodeIndex >= static_cast<int>(nodes.size())) return false;
        return IsChapterPlayable(nodes[static_cast<size_t>(nodeIndex)].ChapterIndex);
    }

    [[nodiscard]] static int GetPlayableNodeCount()
    {
        const auto& nodes = GetCampaignNodes();
        int count = 0;
        for (const auto& n : nodes)
        {
            if (IsChapterPlayable(n.ChapterIndex)) ++count;
        }
        return count;
    }
};

