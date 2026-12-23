#include "UI/ProfileGarageState.h"
#include "Core/AchievementManager.h"
#include "Core/InputRemapManager.h"
#include "Core/LoreManager.h"
#include "Core/PlayerPrefs.h"
#include "LevelManager.h"
#include "LeaderboardManager.h"
#include "Story/StoryCampaignManager.h"
#include "PowerUps/PowerUpConfig.h"
#include <algorithm>
#include <array>
#include <random>

CosmeticSlot ProfileGarageState::TabIndexToSlot(int tabIdx) noexcept
{
    switch (tabIdx)
    {
        case 0: return CosmeticSlot::PaddleSkin;
        case 1: return CosmeticSlot::BallSkin;
        case 2: return CosmeticSlot::BallTrail;
        case 3: return CosmeticSlot::DeathEffect;
        default: return CosmeticSlot::PaddleSkin;
    }
}

const char* ProfileGarageState::SlotToShortTag(CosmeticSlot slot) noexcept
{
    switch (slot)
    {
        case CosmeticSlot::PrimaryColor:   return "COL 1";
        case CosmeticSlot::SecondaryColor: return "COL 2";
        case CosmeticSlot::PaddleSkin:     return "PADDLE";
        case CosmeticSlot::BallSkin:       return "BALL";
        case CosmeticSlot::BallTrail:      return "TRAIL";
        case CosmeticSlot::DeathEffect:    return "EXPLOSION";
        default:                           return "ITEM";
    }
}

void ProfileGarageState::Initialize()
{
    auto& pm = ProfileManager::Get();
    pm.LoadProfile();
    const int newlyUnlocked = pm.EvaluateAchievementUnlocks();
    if (newlyUnlocked > 0)
    {
        ShowToast("NEW MILESTONE UNLOCKED (+" + std::to_string(newlyUnlocked) + ")", Color{255, 220, 75, 255});
    }

    m_activeTab = 0;
    m_currentPage = 0;
    m_hoveredIndex = -1;
    m_pressedSlot = -1;
    m_colorModalOpen = false;
    m_resetModalOpen = false;
    m_colorChannel = 0;
    m_colorHoveredIndex = -1;
    m_pressedColorSwatch = -1;
    m_editingNickname = false;
    m_nicknameBuffer = pm.GetUsername();

    RefreshCategoryItems();
    SelectEquippedInCurrentTab();
    RefreshColorModalItems();
    SelectEquippedInColorModal();
}

void ProfileGarageState::UpdateTimers(float dt)
{
    if (m_toastTimer > 0.0f)
    {
        m_toastTimer = std::max(0.0f, m_toastTimer - dt);
    }
}

CosmeticSlot ProfileGarageState::GetActiveSlot() const noexcept
{
    return TabIndexToSlot(m_activeTab);
}

bool ProfileGarageState::SwitchTab(int tabIdx)
{
    tabIdx = std::clamp(tabIdx, 0, kTabCount - 1);
    if (m_activeTab == tabIdx && !m_currentItems.empty())
    {
        return false;
    }
    m_activeTab = tabIdx;
    m_hoveredIndex = -1;
    m_pressedSlot = -1;
    RefreshCategoryItems();
    SelectEquippedInCurrentTab();
    return true;
}

int ProfileGarageState::GetPageCount() const noexcept
{
    const int count = static_cast<int>(m_currentItems.size());
    if (count <= 0) return 1;
    return (count + kItemsPerPage - 1) / kItemsPerPage;
}

int ProfileGarageState::GetPageItemCount() const noexcept
{
    const int count = static_cast<int>(m_currentItems.size());
    const int start = m_currentPage * kItemsPerPage;
    if (start >= count) return 0;
    return std::min(kItemsPerPage, count - start);
}

int ProfileGarageState::GetGlobalIndexForSlot(int slotIdx) const noexcept
{
    if (slotIdx < 0 || slotIdx >= kItemsPerPage) return -1;
    const int idx = m_currentPage * kItemsPerPage + slotIdx;
    if (idx < 0 || idx >= static_cast<int>(m_currentItems.size())) return -1;
    return idx;
}

bool ProfileGarageState::NextPage()
{
    const int pages = GetPageCount();
    if (pages <= 1) return false;
    m_currentPage = (m_currentPage + 1) % pages;
    m_hoveredIndex = -1;
    m_pressedSlot = -1;
    return true;
}

bool ProfileGarageState::PrevPage()
{
    const int pages = GetPageCount();
    if (pages <= 1) return false;
    m_currentPage = (m_currentPage + pages - 1) % pages;
    m_hoveredIndex = -1;
    m_pressedSlot = -1;
    return true;
}

bool ProfileGarageState::SetPage(int pageIdx)
{
    const int pages = GetPageCount();
    const int clamped = std::clamp(pageIdx, 0, pages - 1);
    if (clamped == m_currentPage) return false;
    m_currentPage = clamped;
    m_hoveredIndex = -1;
    m_pressedSlot = -1;
    return true;
}

void ProfileGarageState::SetSelectedIndex(int globalIdx)
{
    if (m_currentItems.empty())
    {
        m_selectedIndex = -1;
        return;
    }
    m_selectedIndex = std::clamp(globalIdx, 0, static_cast<int>(m_currentItems.size()) - 1);
    m_currentPage = std::clamp(m_selectedIndex / kItemsPerPage, 0, GetPageCount() - 1);
}

const CosmeticItem* ProfileGarageState::GetInspectedItem() const noexcept
{
    if (m_hoveredIndex >= 0 && m_hoveredIndex < static_cast<int>(m_currentItems.size()))
    {
        return &m_currentItems[static_cast<size_t>(m_hoveredIndex)];
    }
    if (m_selectedIndex >= 0 && m_selectedIndex < static_cast<int>(m_currentItems.size()))
    {
        return &m_currentItems[static_cast<size_t>(m_selectedIndex)];
    }
    return nullptr;
}

ProfileActionResult ProfileGarageState::ActivateSelectedItem()
{
    if (m_selectedIndex < 0 || m_selectedIndex >= static_cast<int>(m_currentItems.size()))
    {
        return ProfileActionResult::None;
    }

    auto& pm = ProfileManager::Get();
    const CosmeticItem item = m_currentItems[static_cast<size_t>(m_selectedIndex)];
    const CosmeticSlot slot = GetActiveSlot();

    if (item.Unlocked)
    {
        if (pm.GetEquippedCosmetic(slot) == item.Id)
        {
            return ProfileActionResult::AlreadyEquipped;
        }
        pm.EquipCosmetic(slot, item.Id);
        RefreshCategoryItems();
        ShowToast("EQUIPPED: " + item.Name, GetPreviewPrimaryColor());
        return ProfileActionResult::Equipped;
    }

    if (item.UnlockType == CosmeticUnlockType::Shop)
    {
        if (PowerUpManager::Get().GetCoins() >= item.Price)
        {
            if (pm.UnlockCosmetic(item.Id))
            {
                pm.EquipCosmetic(slot, item.Id);
                RefreshCategoryItems();
                ShowToast("UNLOCKED: " + item.Name, Color{255, 220, 75, 255});
                return ProfileActionResult::UnlockedAndEquipped;
            }
        }
        const int missing = item.Price - PowerUpManager::Get().GetCoins();
        ShowToast("NEED " + std::to_string(missing) + " MORE CR", Color{255, 90, 90, 255});
        return ProfileActionResult::InsufficientFunds;
    }

    ShowToast("LOCKED: " + item.UnlockRequirement, Color{255, 185, 70, 255});
    return ProfileActionResult::MilestoneLocked;
}

void ProfileGarageState::NotifySelectedLockedItem()
{
    if (m_selectedIndex < 0 || m_selectedIndex >= static_cast<int>(m_currentItems.size())) return;
    const CosmeticItem& item = m_currentItems[static_cast<size_t>(m_selectedIndex)];
    if (item.Unlocked) return;

    if (item.UnlockType == CosmeticUnlockType::Shop)
    {
        const int coins = PowerUpManager::Get().GetCoins();
        if (coins >= item.Price)
        {
            ShowToast(item.Name + " - " + std::to_string(item.Price) + " CR (CLICK AGAIN TO BUY)", Color{255, 220, 80, 255});
        }
        else
        {
            ShowToast(item.Name + " - NEED " + std::to_string(item.Price) + " CR", Color{255, 115, 110, 255});
        }
    }
    else
    {
        const auto prog = ProfileManager::Get().GetCosmeticMilestoneProgress(item.Id);
        ShowToast(item.Name + " - " + item.UnlockRequirement + " (" + std::to_string(prog.Current) + "/" + std::to_string(prog.Target) + ")", Color{255, 190, 75, 255});
    }
}

void ProfileGarageState::RandomizeEquippedLoadout()
{
    static std::mt19937 rng(std::random_device{}());
    auto& pm = ProfileManager::Get();
    const std::array<CosmeticSlot, 6> slots = {
        CosmeticSlot::PrimaryColor,
        CosmeticSlot::SecondaryColor,
        CosmeticSlot::PaddleSkin,
        CosmeticSlot::BallSkin,
        CosmeticSlot::BallTrail,
        CosmeticSlot::DeathEffect
    };

    for (CosmeticSlot slot : slots)
    {
        auto items = pm.GetCosmeticsBySlot(slot);
        std::vector<std::string> unlockedIds;
        for (const auto& it : items)
        {
            if (it.Unlocked) unlockedIds.push_back(it.Id);
        }
        if (!unlockedIds.empty())
        {
            std::uniform_int_distribution<size_t> dist(0, unlockedIds.size() - 1);
            pm.EquipCosmetic(slot, unlockedIds[dist(rng)]);
        }
    }

    RefreshCategoryItems();
    SelectEquippedInCurrentTab();
    RefreshColorModalItems();
    SelectEquippedInColorModal();
    ShowToast("LOADOUT RANDOMIZED", GetPreviewPrimaryColor());
}

void ProfileGarageState::OpenColorModal(int channel)
{
    m_colorModalOpen = true;
    m_colorChannel = std::clamp(channel, 0, 1);
    m_colorHoveredIndex = -1;
    m_pressedColorSwatch = -1;
    RefreshColorModalItems();
    SelectEquippedInColorModal();
}

void ProfileGarageState::CloseColorModal()
{
    m_colorModalOpen = false;
    m_colorHoveredIndex = -1;
    m_pressedColorSwatch = -1;
}

void ProfileGarageState::OpenResetModal()
{
    m_colorModalOpen = false;
    m_editingNickname = false;
    m_hoveredIndex = -1;
    m_pressedSlot = -1;
    m_colorHoveredIndex = -1;
    m_pressedColorSwatch = -1;
    m_resetModalOpen = true;
}

void ProfileGarageState::CloseResetModal()
{
    m_resetModalOpen = false;
}

void ProfileGarageState::ConfirmResetData()
{
    // 0. Snapshot hardware/comfort settings (display, audio, keyboard layout & keybinds)
    // so wiping gameplay progression never breaks the player's local setup.
    const bool hadFirstLaunch = PlayerPrefs::HasKey("FirstLaunchInitialized");
    const bool firstLaunchVal = PlayerPrefs::GetBool("FirstLaunchInitialized", true);

    const bool hadKeyboardLayout = PlayerPrefs::HasKey("KeyboardLayout");
    const std::string keyboardLayoutVal = PlayerPrefs::GetString("KeyboardLayout", "");

    const bool hadDisplayMode = PlayerPrefs::HasKey("DisplayMode");
    const std::string displayModeVal = PlayerPrefs::GetString("DisplayMode", "");
    const bool hadResW = PlayerPrefs::HasKey("ResolutionWidth");
    const int resWVal = PlayerPrefs::GetInt("ResolutionWidth", 1920);
    const bool hadResH = PlayerPrefs::HasKey("ResolutionHeight");
    const int resHVal = PlayerPrefs::GetInt("ResolutionHeight", 1080);
    const bool hadWinW = PlayerPrefs::HasKey("WindowWidth");
    const int winWVal = PlayerPrefs::GetInt("WindowWidth", 1920);
    const bool hadWinH = PlayerPrefs::HasKey("WindowHeight");
    const int winHVal = PlayerPrefs::GetInt("WindowHeight", 1080);
    const bool hadFullscreen = PlayerPrefs::HasKey("Fullscreen");
    const bool fullscreenVal = PlayerPrefs::GetBool("Fullscreen", true);
    const bool hadVSync = PlayerPrefs::HasKey("VSync");
    const bool vsyncVal = PlayerPrefs::GetBool("VSync", false);

    const bool hadMasterVol = PlayerPrefs::HasKey("MasterVolume");
    const float masterVolVal = PlayerPrefs::GetFloat("MasterVolume", 80.0f);
    const bool hadSfxVol = PlayerPrefs::HasKey("SfxVolume");
    const float sfxVolVal = PlayerPrefs::GetFloat("SfxVolume", 70.0f);
    const bool hadMusicVol = PlayerPrefs::HasKey("MusicVolume");
    const float musicVolVal = PlayerPrefs::GetFloat("MusicVolume", 70.0f);
    const bool hadAudioDevice = PlayerPrefs::HasKey("Audio_Device");
    const std::string audioDeviceVal = PlayerPrefs::GetString("Audio_Device", "");

    const bool hadShader = PlayerPrefs::HasKey("EnableShader");
    const bool shaderVal = PlayerPrefs::GetBool("EnableShader", true);
    const bool hadParticles = PlayerPrefs::HasKey("EnableParticles");
    const bool particlesVal = PlayerPrefs::GetBool("EnableParticles", true);

    // 1. Wipe all persisted PlayerPrefs keys (progression, high scores, story state, etc.)
    PlayerPrefs::DeleteAll();

    // 1b. Restore preserved hardware/comfort settings & active input bindings
    if (hadFirstLaunch) PlayerPrefs::SetBool("FirstLaunchInitialized", firstLaunchVal);
    if (hadKeyboardLayout) PlayerPrefs::SetString("KeyboardLayout", keyboardLayoutVal);
    if (hadDisplayMode) PlayerPrefs::SetString("DisplayMode", displayModeVal);
    if (hadResW) PlayerPrefs::SetInt("ResolutionWidth", resWVal);
    if (hadResH) PlayerPrefs::SetInt("ResolutionHeight", resHVal);
    if (hadWinW) PlayerPrefs::SetInt("WindowWidth", winWVal);
    if (hadWinH) PlayerPrefs::SetInt("WindowHeight", winHVal);
    if (hadFullscreen) PlayerPrefs::SetBool("Fullscreen", fullscreenVal);
    if (hadVSync) PlayerPrefs::SetBool("VSync", vsyncVal);
    if (hadMasterVol) PlayerPrefs::SetFloat("MasterVolume", masterVolVal);
    if (hadSfxVol) PlayerPrefs::SetFloat("SfxVolume", sfxVolVal);
    if (hadMusicVol) PlayerPrefs::SetFloat("MusicVolume", musicVolVal);
    if (hadAudioDevice) PlayerPrefs::SetString("Audio_Device", audioDeviceVal);
    if (hadShader) PlayerPrefs::SetBool("EnableShader", shaderVal);
    if (hadParticles) PlayerPrefs::SetBool("EnableParticles", particlesVal);
    if (hadKeyboardLayout)
    {
        InputRemapManager::Get().SaveToPrefs();
    }

    // 2. Reset economy, credits & power-up upgrades to factory defaults
    PowerUpManager::Get().ResetToDefaults();

    // 3. Reset all achievement progress, unlock states, counters, and pending toasts
    AchievementManager::Get().ResetToDefaults();

    // 4. Reset profile (nickname, lifetime stats, ultimates, endless stats/perks, cosmetics) & persist profile.json
    ProfileManager::Get().ResetToDefaults();

    // 5. Reset narrative lore and story campaign map progression
    LoreManager::Get().ResetToDefaults();
    StoryCampaignManager::Get().ResetToDefaults();

    // 6. Reset campaign level unlocks and per-level high scores
    {
        LevelManager lm;
        lm.ResetProgression();
    }

    // 7. Reset global arcade leaderboard entries
    {
        LeaderboardManager lb;
        lb.ResetToDefaults();
    }

    // 8. Final flush to guarantee clean factory state on disk
    PlayerPrefs::Save();
    ProfileManager::Get().SaveProfile();

    // 9. Reset local UI state to match wiped profile defaults
    m_resetModalOpen = false;
    m_colorModalOpen = false;
    m_editingNickname = false;
    m_nicknameBuffer = ProfileManager::Get().GetUsername();
    m_hoveredIndex = -1;
    m_pressedSlot = -1;
    m_colorHoveredIndex = -1;
    m_pressedColorSwatch = -1;
    m_currentPage = 0;

    RefreshCategoryItems();
    SelectEquippedInCurrentTab();
    RefreshColorModalItems();
    SelectEquippedInColorModal();

    ShowToast("ALL SAVE DATA RESET TO DEFAULTS", Color{255, 110, 90, 255});
}

bool ProfileGarageState::SwitchColorChannel(int channel)
{
    channel = std::clamp(channel, 0, 1);
    if (m_colorChannel == channel && !m_colorModalItems.empty())
    {
        return false;
    }
    m_colorChannel = channel;
    m_colorHoveredIndex = -1;
    m_pressedColorSwatch = -1;
    RefreshColorModalItems();
    SelectEquippedInColorModal();
    return true;
}

void ProfileGarageState::SetColorSelectedIndex(int idx)
{
    if (m_colorModalItems.empty())
    {
        m_colorSelectedIndex = -1;
        return;
    }
    m_colorSelectedIndex = std::clamp(idx, 0, static_cast<int>(m_colorModalItems.size()) - 1);
}

const CosmeticItem* ProfileGarageState::GetInspectedColorItem() const noexcept
{
    if (m_colorHoveredIndex >= 0 && m_colorHoveredIndex < static_cast<int>(m_colorModalItems.size()))
    {
        return &m_colorModalItems[static_cast<size_t>(m_colorHoveredIndex)];
    }
    if (m_colorSelectedIndex >= 0 && m_colorSelectedIndex < static_cast<int>(m_colorModalItems.size()))
    {
        return &m_colorModalItems[static_cast<size_t>(m_colorSelectedIndex)];
    }
    return nullptr;
}

ProfileActionResult ProfileGarageState::ActivateSelectedColor()
{
    if (m_colorSelectedIndex < 0 || m_colorSelectedIndex >= static_cast<int>(m_colorModalItems.size()))
    {
        return ProfileActionResult::None;
    }

    auto& pm = ProfileManager::Get();
    const CosmeticItem item = m_colorModalItems[static_cast<size_t>(m_colorSelectedIndex)];
    const CosmeticSlot slot = (m_colorChannel == 0) ? CosmeticSlot::PrimaryColor : CosmeticSlot::SecondaryColor;

    if (item.Unlocked)
    {
        if (pm.GetEquippedCosmetic(slot) == item.Id)
        {
            return ProfileActionResult::AlreadyEquipped;
        }
        pm.EquipCosmetic(slot, item.Id);
        RefreshColorModalItems();
        ShowToast(std::string(m_colorChannel == 0 ? "COL 1: " : "COL 2: ") + item.Name, item.SwatchColor);
        return ProfileActionResult::Equipped;
    }

    if (item.UnlockType == CosmeticUnlockType::Shop)
    {
        if (PowerUpManager::Get().GetCoins() >= item.Price)
        {
            if (pm.UnlockCosmetic(item.Id))
            {
                pm.EquipCosmetic(slot, item.Id);
                RefreshColorModalItems();
                ShowToast("UNLOCKED: " + item.Name, item.SwatchColor);
                return ProfileActionResult::UnlockedAndEquipped;
            }
        }
        const int missing = item.Price - PowerUpManager::Get().GetCoins();
        ShowToast("NEED " + std::to_string(missing) + " MORE CR", Color{255, 90, 90, 255});
        return ProfileActionResult::InsufficientFunds;
    }

    ShowToast("LOCKED: " + item.UnlockRequirement, Color{255, 185, 70, 255});
    return ProfileActionResult::MilestoneLocked;
}

void ProfileGarageState::NotifySelectedLockedColor()
{
    if (m_colorSelectedIndex < 0 || m_colorSelectedIndex >= static_cast<int>(m_colorModalItems.size())) return;
    const CosmeticItem& item = m_colorModalItems[static_cast<size_t>(m_colorSelectedIndex)];
    if (item.Unlocked) return;

    if (item.UnlockType == CosmeticUnlockType::Shop)
    {
        const int coins = PowerUpManager::Get().GetCoins();
        if (coins >= item.Price)
        {
            ShowToast(item.Name + " - " + std::to_string(item.Price) + " CR (CLICK AGAIN TO BUY)", Color{255, 220, 80, 255});
        }
        else
        {
            ShowToast(item.Name + " - NEED " + std::to_string(item.Price) + " CR", Color{255, 115, 110, 255});
        }
    }
    else
    {
        const auto prog = ProfileManager::Get().GetCosmeticMilestoneProgress(item.Id);
        ShowToast(item.Name + " - " + item.UnlockRequirement + " (" + std::to_string(prog.Current) + "/" + std::to_string(prog.Target) + ")", Color{255, 190, 75, 255});
    }
}

void ProfileGarageState::RandomizeEquippedColors()
{
    static std::mt19937 rng(std::random_device{}());
    auto& pm = ProfileManager::Get();
    for (CosmeticSlot slot : {CosmeticSlot::PrimaryColor, CosmeticSlot::SecondaryColor})
    {
        auto items = pm.GetCosmeticsBySlot(slot);
        std::vector<std::string> unlockedIds;
        for (const auto& it : items)
        {
            if (it.Unlocked) unlockedIds.push_back(it.Id);
        }
        if (!unlockedIds.empty())
        {
            std::uniform_int_distribution<size_t> dist(0, unlockedIds.size() - 1);
            pm.EquipCosmetic(slot, unlockedIds[dist(rng)]);
        }
    }
    RefreshColorModalItems();
    SelectEquippedInColorModal();
    ShowToast("COLORS RANDOMIZED", pm.GetEquippedPrimaryColor());
}

void ProfileGarageState::BeginNicknameEdit()
{
    m_editingNickname = true;
    m_nicknameBuffer = ProfileManager::Get().GetUsername();
}

void ProfileGarageState::AppendNicknameChars(const std::string& chars)
{
    for (char ch : chars)
    {
        if (ch == '|' || ch == '\r' || ch == '\n' || ch == '\t') continue;
        if (static_cast<unsigned char>(ch) >= 32 && m_nicknameBuffer.size() < 16)
        {
            m_nicknameBuffer.push_back(ch);
        }
    }
}

void ProfileGarageState::BackspaceNickname()
{
    if (!m_nicknameBuffer.empty())
    {
        m_nicknameBuffer.pop_back();
    }
}

void ProfileGarageState::CommitNicknameEdit()
{
    std::string trimmed = m_nicknameBuffer;
    while (!trimmed.empty() && trimmed.front() == ' ') trimmed.erase(trimmed.begin());
    while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
    if (trimmed.empty()) trimmed = "PLAYER";
    ProfileManager::Get().SetUsername(trimmed);
    m_nicknameBuffer = ProfileManager::Get().GetUsername();
    m_editingNickname = false;
    ShowToast("CALLSIGN UPDATED: " + m_nicknameBuffer, Color{255, 224, 85, 255});
}

void ProfileGarageState::CancelNicknameEdit()
{
    m_nicknameBuffer = ProfileManager::Get().GetUsername();
    m_editingNickname = false;
}

void ProfileGarageState::ShowToast(const std::string& text, Color color)
{
    m_toastText = text;
    m_toastColor = color;
    m_toastTimer = 2.2f;
}

Color ProfileGarageState::GetPreviewPrimaryColor() const
{
    const auto& pm = ProfileManager::Get();
    if (m_colorModalOpen && m_colorChannel == 0)
    {
        if (const CosmeticItem* it = GetInspectedColorItem())
        {
            return it->SwatchColor;
        }
    }
    return pm.GetEquippedPrimaryColor();
}

Color ProfileGarageState::GetPreviewSecondaryColor() const
{
    const auto& pm = ProfileManager::Get();
    if (m_colorModalOpen && m_colorChannel == 1)
    {
        if (const CosmeticItem* it = GetInspectedColorItem())
        {
            return it->SwatchColor;
        }
    }
    return pm.GetEquippedSecondaryColor();
}

PaddleSkinStyle ProfileGarageState::GetPreviewPaddleStyle() const
{
    const auto& pm = ProfileManager::Get();
    if (!m_colorModalOpen && GetActiveSlot() == CosmeticSlot::PaddleSkin)
    {
        if (const CosmeticItem* it = GetInspectedItem())
        {
            return ProfileManager::ResolvePaddleSkinStyle(it->Id);
        }
    }
    return pm.GetEquippedPaddleSkinStyle();
}

BallSkinStyle ProfileGarageState::GetPreviewBallStyle() const
{
    const auto& pm = ProfileManager::Get();
    if (!m_colorModalOpen && GetActiveSlot() == CosmeticSlot::BallSkin)
    {
        if (const CosmeticItem* it = GetInspectedItem())
        {
            return ProfileManager::ResolveBallSkinStyle(it->Id);
        }
    }
    return pm.GetEquippedBallSkinStyle();
}

TrailStyle ProfileGarageState::GetPreviewTrailStyle() const
{
    const auto& pm = ProfileManager::Get();
    if (!m_colorModalOpen && GetActiveSlot() == CosmeticSlot::BallTrail)
    {
        if (const CosmeticItem* it = GetInspectedItem())
        {
            return ProfileManager::ResolveTrailStyle(it->Id);
        }
    }
    return pm.GetEquippedTrailStyle();
}

DeathEffectStyle ProfileGarageState::GetPreviewDeathStyle() const
{
    const auto& pm = ProfileManager::Get();
    if (!m_colorModalOpen && GetActiveSlot() == CosmeticSlot::DeathEffect)
    {
        if (const CosmeticItem* it = GetInspectedItem())
        {
            return ProfileManager::ResolveDeathEffectStyle(it->Id);
        }
    }
    return pm.GetEquippedDeathEffectStyle();
}

void ProfileGarageState::RefreshCategoryItems()
{
    m_currentItems = ProfileManager::Get().GetCosmeticsBySlot(GetActiveSlot());
    if (m_currentItems.empty())
    {
        m_selectedIndex = -1;
        m_currentPage = 0;
    }
    else
    {
        m_selectedIndex = std::clamp(m_selectedIndex, 0, static_cast<int>(m_currentItems.size()) - 1);
        m_currentPage = std::clamp(m_currentPage, 0, GetPageCount() - 1);
    }
}

void ProfileGarageState::RefreshColorModalItems()
{
    const CosmeticSlot slot = (m_colorChannel == 0) ? CosmeticSlot::PrimaryColor : CosmeticSlot::SecondaryColor;
    m_colorModalItems = ProfileManager::Get().GetCosmeticsBySlot(slot);
    if (m_colorModalItems.empty())
    {
        m_colorSelectedIndex = -1;
    }
    else
    {
        m_colorSelectedIndex = std::clamp(m_colorSelectedIndex, 0, static_cast<int>(m_colorModalItems.size()) - 1);
    }
}

void ProfileGarageState::SelectEquippedInCurrentTab()
{
    const std::string equippedId = ProfileManager::Get().GetEquippedCosmetic(GetActiveSlot());
    m_selectedIndex = 0;
    for (int i = 0; i < static_cast<int>(m_currentItems.size()); ++i)
    {
        if (m_currentItems[static_cast<size_t>(i)].Id == equippedId)
        {
            m_selectedIndex = i;
            break;
        }
    }
    m_currentPage = std::clamp(m_selectedIndex / kItemsPerPage, 0, GetPageCount() - 1);
}

void ProfileGarageState::SelectEquippedInColorModal()
{
    const CosmeticSlot slot = (m_colorChannel == 0) ? CosmeticSlot::PrimaryColor : CosmeticSlot::SecondaryColor;
    const std::string equippedId = ProfileManager::Get().GetEquippedCosmetic(slot);
    m_colorSelectedIndex = 0;
    for (int i = 0; i < static_cast<int>(m_colorModalItems.size()); ++i)
    {
        if (m_colorModalItems[static_cast<size_t>(i)].Id == equippedId)
        {
            m_colorSelectedIndex = i;
            break;
        }
    }
}
