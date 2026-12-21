#pragma once
#include "Editor/LevelData.h"
#include "Story/StoryData.h"
#include <optional>
#include <string>
#include <vector>

class CampaignLevelConverter
{
public:
    static constexpr const char* kDefaultCampaignDir = "Resources/levels/campaign";

    [[nodiscard]] static bool IsCampaignLevelId(const std::string& levelId);
    [[nodiscard]] static std::string MakeCampaignLevelId(const StoryNode& node);
    [[nodiscard]] static std::string GetCampaignLevelFilePath(const std::string& levelId,
                                                              const std::string& baseDir = kDefaultCampaignDir);

    // Converts any non-boss StoryNode into a complete multi-wave editable LevelData
    [[nodiscard]] static LevelData BuildDefaultLevelDataForNode(const StoryNode& node);

    // Finds a StoryNode by its campaign level ID (e.g. "CMP-1-4") or code ("1-4")
    [[nodiscard]] static std::optional<StoryNode> FindNodeByLevelId(const std::string& levelId);

    // Ensures all non-boss campaign levels exist on disk under baseDir (does NOT overwrite user edits)
    static void EnsureCampaignVaultPopulated(const std::string& baseDir = kDefaultCampaignDir);

    // Restores a single campaign level file back to its default campaign design
    static bool ResetCampaignLevelToDefault(const std::string& levelId,
                                            const std::string& baseDir = kDefaultCampaignDir);

    // Loads a campaign node's editable LevelData from disk if present, otherwise returns nullopt
    [[nodiscard]] static std::optional<LevelData> LoadEditedCampaignLevel(const StoryNode& node,
                                                                          const std::string& baseDir = kDefaultCampaignDir);
};
