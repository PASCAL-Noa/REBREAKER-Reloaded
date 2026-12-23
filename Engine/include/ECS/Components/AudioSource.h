/**
 * @file AudioSource.h
 * @brief ECS component triggering sound effects or music streams through @ref AudioSystem.
 */
#pragma once
#include <cstdint>
#include <string>

/**
 * @struct AudioSource
 * @ingroup ECSComponents
 * @brief Declarative audio playback trigger processed each frame by @ref AudioSystem.
 */
struct AudioSource
{
    uint32_t    SoundId = 0;        ///< Loaded `sf::SoundBuffer` handle (used when @ref IsMusic is `false`).
    std::string MusicPath = "";     ///< Music file path (used when @ref IsMusic is `true`).
    
    float       Volume = 100.0f;    ///< Playback loudness in `[0, 100]`.
    float       Pitch = 1.0f;       ///< Playback pitch multiplier (`1.0f` = normal).
    float       Pan = 0.0f;         ///< Stereo pan in `[-1.0f, 1.0f]`.
    bool        IsMusic = false;    ///< Selects streaming music playback instead of pooled SFX.
    bool        Loop = false;       ///< Whether playback loops continuously.
    bool        PlayRequested = false; ///< Set to `true` to trigger playback on the next @ref AudioSystem tick.
    bool        StopRequested = false; ///< Set to `true` to stop playback on the next @ref AudioSystem tick.
};
