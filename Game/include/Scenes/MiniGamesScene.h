#pragma once

#include "Scenes/DefaultScene.h"
#include "Core/ProfileManager.h"
#include "LeaderboardManager.h"
#include "Math/Vector2.h"
#include "Data/Color.h"
#include "Data/PostProcessParams.h"
#include <array>
#include <cstdint>
#include <string>

/**
 * @brief Dedicated TV Channel 02 screen hosting unlockable Easter-Egg Mini-Games.
 *
 * Undiscovered mini-games display as encrypted cartridges ("???") with cryptic hints.
 * Once unlocked via their secret codes (NOEL26-ETHAN / NOEL26-TRISTAN), they persist
 * in ProfileManager and can be launched anytime with Keyboard, Mouse, or Gamepad.
 */
class MiniGamesScene final : public DefaultScene
{
public:
    void OnInit(GameContext& context) override;
    void OnUpdate(float dt, GameContext& context) override;
    void OnRender(GameContext& context) override;
    void OnDestroy(GameContext& context) override;

    [[nodiscard]] uint32_t          GetPostProcessShader() const override;
    [[nodiscard]] PostProcessParams GetPostProcessParams() const override;

    [[nodiscard]] int GetSelectedIndex() const noexcept { return m_selectedIndex; }

private:
    struct MiniGameEntry
    {
        MiniGameId  Id = MiniGameId::SurvivorBricks;
        const char* UnlockedTitle = "";
        const char* UnlockedSubtitle = "";
        const char* UnlockedDescription = "";
        const char* ControlsHint = "";
        const char* LockedSlotLabel = "";
        const char* CrypticHint = "";
        Color       AccentColor{0, 220, 255, 255};
    };

    static constexpr int kMiniGameCount = static_cast<int>(MiniGameId::Count);

    void LaunchSelected(GameContext& context);
    void ReturnToMenu(GameContext& context);

    void RenderBackground(const GameContext& context, const Vector2f& viewSize) const;
    void RenderCard(const GameContext& context, int index, const Vector2f& center, const Vector2f& size, bool isSelected, bool isHovered) const;
    void RenderMiniPreview(const GameContext& context, MiniGameId id, const Vector2f& center, const Vector2f& size, bool unlocked) const;
    void RenderLeaderboardModal(const GameContext& context, const Vector2f& viewSize) const;
    void OpenLeaderboardModal(int initialTabIndex, GameContext& context);

    std::array<MiniGameEntry, kMiniGameCount> m_entries{};
    std::array<float, kMiniGameCount>         m_lockedShakeTimers{0.0f, 0.0f};
    std::array<float, kMiniGameCount>         m_cardScales{1.0f, 1.0f};

    LeaderboardManager m_leaderboard;
    int      m_selectedIndex = 0;
    int      m_hoveredIndex = -1;
    bool     m_backHovered = false;
    bool     m_leaderboardBtnHovered = false;
    bool     m_showLeaderboardModal = false;
    int      m_leaderboardTabIndex = 0;
    int      m_modalHoveredTab = -1;
    bool     m_modalCloseHovered = false;
    float    m_animTime = 0.0f;

    uint32_t m_crtShaderId = 0;
    uint32_t m_fontId = 0;
    uint32_t m_bodyFontId = 0;
    uint32_t m_btnTexId = 0;
    uint32_t m_paddleTexId = 0;
    uint32_t m_ballTexId = 0;
    uint32_t m_brickTexId = 0;
    uint32_t m_orbitalBrickTexId = 0;
    uint32_t m_plasmaCellTexId = 0;
    uint32_t m_centerBumperTexId = 0;
    uint32_t m_mobileBumperTexId = 0;
    uint32_t m_skirmisherTexId = 0;
    std::array<uint32_t, 4> m_droneFrames{0, 0, 0, 0};
    uint32_t m_sfxClick = 0;
    uint32_t m_sfxSwitch = 0;
    uint32_t m_sfxError = 0;
};
