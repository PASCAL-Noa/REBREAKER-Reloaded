/**
 * @file GameRules.h
 * @brief Runtime boolean rule registry with optional @ref PlayerPrefs persistence.
 */
#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include <cstdint>
#include "PlayerPrefs.h"

/**
 * @enum RuleAccess
 * @ingroup EngineCore
 * @brief Determines whether a rule is user-facing/persisted or internal/session-only.
 */
enum class RuleAccess : uint8_t
{
    Public,  ///< Exposed in user settings and persisted automatically via @ref PlayerPrefs.
    Private  ///< Debug or cheat rule stored only in memory for the active session.
};

/**
 * @namespace Rule
 * @ingroup EngineCore
 * @brief Built-in rule identifier enums grouped by category bitmask (`0x1000`, `0x2000`, `0x3000`).
 */
namespace Rule
{
    /// @brief Rendering and visual quality flags.
    enum class Graphics : uint32_t
    {
        EnableShader = 0x1000, ///< Enables fullscreen post-processing shaders.
        EnableParticles,       ///< Enables GPU/CPU particle effects.
        Fullscreen             ///< Requests fullscreen display mode.
    };

    /// @brief Gameplay modifier and feature toggle flags.
    enum class Gameplay : uint32_t
    {
        Invincible = 0x2000,       ///< Prevents player damage/loss.
        InfiniteLives,             ///< Prevents lives from decrementing.
        CheatsUnlocked,            ///< Unlocks debug/cheat panels.
        InfiniteUltimate,          ///< Keeps ultimate meter permanently charged.
        ArenaEventsEnabled,        ///< Enables dynamic arena events.
        HazardZonesEnabled,        ///< Enables environmental hazard zones.
        HazardUltimateDrainEnabled,///< Enables ultimate-draining hazards.
        HazardScreenGlitchEnabled, ///< Enables screen glitch hazard distortion.
        HazardCameraTiltEnabled,   ///< Enables camera tilt hazard distortion.
        HazardZoomPulseEnabled,    ///< Enables camera zoom pulse hazard distortion.
        HazardAudioWarpEnabled,    ///< Enables temporal audio pitch warp hazard.
        UltimateLockdownEnabled,   ///< Enables EMP lockdown arena event.
        EndlessCreepingCeiling,    ///< Enables creeping ceiling pressure in endless mode.
        ManualOverride             ///< Marks gamerules as manually customized.
    };

    /// @brief Developer diagnostic flags.
    enum class Debug : uint32_t
    {
        ShowCollider = 0x3000, ///< Renders physics collider debug outlines.
        ShowFPS                ///< Displays live FPS counter overlay.
    };
}

/**
 * @struct RuleData
 * @ingroup EngineCore
 * @brief Metadata and current value of a registered boolean rule.
 */
struct RuleData
{
    std::string DisplayName; ///< Human-readable label (also used as the @ref PlayerPrefs key for public rules).
    bool        Value;       ///< Current boolean value.
    RuleAccess  Access;      ///< Persistence and visibility level.
    uint32_t    Category;    ///< Masked category identifier (`rawId & 0xF000`).
};

/**
 * @class GameRules
 * @ingroup EngineCore
 * @brief Type-safe registry of runtime boolean flags with automatic persistence for public rules.
 */
class GameRules
{
public:
    /**
     * @brief Registers a rule and initializes its value (loading from @ref PlayerPrefs if @p access is @ref RuleAccess::Public).
     * @tparam E Enum type convertible to `uint32_t`.
     * @param id Unique rule enum identifier.
     * @param name Display label and persistence key.
     * @param defaultValue Default value when no saved preference exists.
     * @param access Visibility and persistence policy.
     */
    template<typename E>
    void RegisterRule(E id, const std::string& name, bool defaultValue, RuleAccess access)
    {
        uint32_t rawId = static_cast<uint32_t>(id);
        uint32_t category = rawId & 0xF000;
        
        bool actualValue = defaultValue;
        if (access == RuleAccess::Public) {
            actualValue = PlayerPrefs::GetBool(name, defaultValue);
        }
        m_rules[rawId] = { name, actualValue, access, category };
    }

    /**
     * @brief Updates the value of a registered rule and persists it immediately if public.
     * @tparam E Enum type convertible to `uint32_t`.
     * @param id Rule enum identifier.
     * @param value New boolean state.
     */
    template<typename E>
    void SetRule(E id, bool value)
    {
        uint32_t rawId = static_cast<uint32_t>(id);
        auto it = m_rules.find(rawId);
        if (it != m_rules.end())
        {
            it->second.Value = value;
            if (it->second.Access == RuleAccess::Public) {
                PlayerPrefs::SetBool(it->second.DisplayName, value);
                PlayerPrefs::Save();
            }
        }
    }

    /**
     * @brief Queries the current value of a registered rule.
     * @tparam E Enum type convertible to `uint32_t`.
     * @param id Rule enum identifier.
     * @return Current boolean value, or `false` if the rule was never registered.
     */
    template<typename E>
    [[nodiscard]] bool GetRule(E id) const
    {
        uint32_t rawId = static_cast<uint32_t>(id);
        auto it = m_rules.find(rawId);
        if (it != m_rules.end())
        {
            return it->second.Value;
        }
        return false;
    }

    /**
     * @brief Returns a list of all registered rules marked @ref RuleAccess::Public.
     * @return Vector of public @ref RuleData entries.
     */
    [[nodiscard]] std::vector<RuleData> GetPublicRules() const;

private:
    std::unordered_map<uint32_t, RuleData> m_rules;
};
