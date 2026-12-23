/**
 * @file PlayerPrefs.h
 * @brief Thread-safe JSON key-value persistence store with atomic disk writes.
 */
#pragma once

#include <string>
#include <unordered_map>

/**
 * @class PlayerPrefs
 * @ingroup EngineCore
 * @brief Static key-value storage for persisting settings, scores, and progression in a local JSON file.
 *
 * Uses atomic write-then-replace saves to protect against partial writes and notifies @ref SaveNotifier on flush.
 */
class PlayerPrefs
{
public:
    /** @brief Stores an integer value under @p key in memory. @param key Preference key. @param value Integer value. */
    static void     SetInt(const std::string& key, int value);
    /** @brief Stores a float value under @p key in memory. @param key Preference key. @param value Floating-point value. */
    static void     SetFloat(const std::string& key, float value);
    /** @brief Stores a boolean value under @p key in memory. @param key Preference key. @param value Boolean value. */
    static void     SetBool(const std::string& key, bool value);
    /** @brief Stores a string value under @p key in memory. @param key Preference key. @param value String value. */
    static void     SetString(const std::string& key, const std::string& value);

    /** @brief Reads an integer value for @p key. @param key Preference key. @param defaultValue Fallback if key is absent. @return Stored integer or @p defaultValue. */
    static int      GetInt(const std::string& key, int defaultValue = 0);
    /** @brief Reads a float value for @p key. @param key Preference key. @param defaultValue Fallback if key is absent. @return Stored float or @p defaultValue. */
    static float    GetFloat(const std::string& key, float defaultValue = 0.0f);
    /** @brief Reads a boolean value for @p key. @param key Preference key. @param defaultValue Fallback if key is absent. @return Stored bool or @p defaultValue. */
    static bool     GetBool(const std::string& key, bool defaultValue = false);
    /** @brief Reads a string value for @p key. @param key Preference key. @param defaultValue Fallback if key is absent. @return Stored string or @p defaultValue. */
    static std::string  GetString(const std::string& key, const std::string& defaultValue = "");

    /// @brief Flushes all in-memory preferences atomically to disk.
    static void     Save();
    /// @brief Loads preferences from disk into memory (creating an empty store if none exists yet).
    static void     Load();
    /// @brief Clears all in-memory keys.
    static void     DeleteAll();
    /** @brief Checks whether @p key exists in the in-memory store. @param key Preference key. @return `true` if present. */
    static bool     HasKey(const std::string& key);

    /**
     * @brief Overrides the target JSON file path (useful for isolating unit tests from live save files).
     * @param path Custom file path, or empty string to restore the default path.
     */
    static void         SetCustomFilePath(const std::string& path);

    /** @brief Returns the currently active persistence file path. @return Active JSON filepath. */
    static std::string  GetFilePath();

private:
    static const std::string    s_FilePath;
    static std::string  s_CustomFilePath;
};
