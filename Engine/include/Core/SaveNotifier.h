/**
 * @file SaveNotifier.h
 * @brief Lock-free global save event counter allowing UI indicators to react to disk writes.
 */
#pragma once

#include <cstdint>

/**
 * @enum SaveSource
 * @ingroup EngineCore
 * @brief Identifies which persistence subsystem triggered a save notification.
 */
enum class SaveSource : uint8_t
{
    Unknown = 0,     ///< Unspecified save origin.
    PlayerPrefs = 1, ///< Triggered by @ref PlayerPrefs::Save.
    Profile = 2,     ///< Triggered by player profile persistence.
    Leaderboard = 3  ///< Triggered by leaderboard persistence.
};

/**
 * @class SaveNotifier
 * @ingroup EngineCore
 * @brief Thread-safe monotonic notification counter signaling disk writes to HUD save-icon overlays.
 */
class SaveNotifier
{
public:
    /**
     * @brief Increments the global save sequence number and records @p source.
     * @param source Subsystem that completed a save operation.
     */
    static void Notify(SaveSource source = SaveSource::Unknown) noexcept;

    /** @brief Returns the monotonically increasing save counter. @return Total save notifications emitted. */
    [[nodiscard]] static uint64_t   GetSequence() noexcept;
    /** @brief Returns the source of the most recent save notification. @return Last @ref SaveSource value. */
    [[nodiscard]] static SaveSource GetLastSource() noexcept;

    /// @brief Resets sequence counter and source state (intended strictly for deterministic unit tests).
    static void ResetForTests() noexcept;
};
