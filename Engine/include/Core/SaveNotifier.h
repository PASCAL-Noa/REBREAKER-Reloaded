#pragma once

#include <cstdint>

enum class SaveSource : uint8_t
{
    Unknown = 0,
    PlayerPrefs = 1,
    Profile = 2,
    Leaderboard = 3
};

// Lightweight, thread-safe global save notification channel used by persistence managers
// (PlayerPrefs, ProfileManager, LeaderboardManager) to signal disk writes to UI overlays.
class SaveNotifier
{
public:
    static void Notify(SaveSource source = SaveSource::Unknown) noexcept;

    [[nodiscard]] static uint64_t   GetSequence() noexcept;
    [[nodiscard]] static SaveSource GetLastSource() noexcept;

    static void ResetForTests() noexcept;
};
