/**
 * @file AudioMixer.h
 * @brief Multi-bus audio mixer supporting pooled SFX, crossfading music tracks, ducking, low-pass edit filter, and pitch warps.
 */

/**
 * @defgroup Audio Audio Module
 * @brief Sound effect playback, streaming music crossfades, bus mixing, and real-time audio effects.
 */
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <memory>

#include "ECS/Tween.h"

class ResourceManager;

/**
 * @class AudioMixer
 * @ingroup Audio
 * @brief High-level SFML-backed audio engine with Master/SFX/Music volume buses, voice pooling, crossfading, and audio ducking.
 *
 * Encapsulates OpenAL/miniaudio playback behind a pImpl for ABI stability. Call @ref Update once per frame
 * to advance volume fade tweens, ducking recovery, pitch glides, and expired voice cleanup.
 *
 * @code{.cpp}
 * AudioMixer audio(resources);
 * audio.SetMasterVolume(80.0f);
 * audio.FadeToMusic("Resources/audio/music/theme.ogg", 1.0f);
 * audio.PlaySfx(hitSfxId, 90.0f, 1.05f, -0.25f);
 * @endcode
 */
class AudioMixer
{
public:
    /**
     * @brief Constructs an audio mixer bound to a @ref ResourceManager for sound buffer lookup.
     * @param resourceManager Reference to the asset manager providing loaded `sf::SoundBuffer` instances.
     */
    explicit AudioMixer(ResourceManager& resourceManager);

    /// @brief Stops all active sound effects and music streams before shutting down.
    ~AudioMixer();

    /// @brief Non-copyable.
    AudioMixer(const AudioMixer&) = delete;
    /// @brief Non-copy-assignable.
    AudioMixer& operator=(const AudioMixer&) = delete;
    /// @brief Move constructor.
    AudioMixer(AudioMixer&&) noexcept;
    /** @brief Move assignment operator. @return Reference to this mixer. */
    AudioMixer& operator=(AudioMixer&&) noexcept;

    /**
     * @brief Advances active music fades, ducking recovery, low-pass edit-mode filter interpolation, pitch glides, and voice cleanup.
     * @param dt Frame delta time in seconds.
     */
    void    Update(float dt) const;

    /**
     * @brief Plays a one-shot sound effect from the pooled voice system with headroom scaling and per-sound cooldown.
     * @param soundId Resource handle of a loaded `sf::SoundBuffer`.
     * @param volume Relative loudness in `[0, 100]`.
     * @param pitch Playback pitch multiplier (`1.0f` = normal speed).
     * @param pan Stereo pan in `[-1.0f, 1.0f]` (`-1` = left, `0` = center, `+1` = right).
     */
    void    PlaySfx(uint32_t soundId, float volume = 100.0f, float pitch = 1.0f, float pan = 0.0f) const;

    /// @brief Immediately stops and clears all active one-shot and looping sound effects.
    void    StopSfx() const;

    /**
     * @brief Starts or updates a continuously looping sound effect keyed by @p soundId.
     * @param soundId Resource handle of a loaded `sf::SoundBuffer`.
     * @param volume Relative loudness in `[0, 100]`.
     * @param pitch Playback pitch multiplier (`1.0f` = normal).
     */
    void    PlayLoopingSfx(uint32_t soundId, float volume = 100.0f, float pitch = 1.0f) const;

    /**
     * @brief Stops and releases a currently playing looping sound effect.
     * @param soundId Resource handle previously started via @ref PlayLoopingSfx.
     */
    void    StopLoopingSfx(uint32_t soundId) const;

    /**
     * @brief Checks whether a looping sound effect is currently active.
     * @param soundId Resource handle of the looping sound.
     * @return `true` if playing, `false` otherwise.
     */
    [[nodiscard]] bool IsLoopingSfxPlaying(uint32_t soundId) const;

    /// @brief Full nominal relative music level (`100.0f`). Final loudness is centrally scaled by bus headroom, MusicVolume, MasterVolume, and ducking.
    static constexpr float kNominalMusicLevel = 100.0f;

    /**
     * @brief Immediately starts streaming a music file (or updates volume/looping if already playing the same track).
     * @param filepath Relative or absolute path to the music file (`.ogg`, `.wav`, `.flac`, `.mp3`).
     * @param volume Relative track level in `[0, kNominalMusicLevel]`.
     * @param loop Whether the track loops automatically upon completion.
     */
    void    PlayMusic(const std::string& filepath, float volume = kNominalMusicLevel, bool loop = true) const;

    /// @brief Deleted overload preventing accidental `bool` -> `float` implicit conversions for the volume argument.
    void    PlayMusic(const std::string& filepath, bool loop) const = delete;

    /**
     * @brief Smoothly crossfades from the active music track into a new music file.
     * @param filepath Path to the new music file.
     * @param fadeDuration Crossfade duration in seconds.
     * @param volume Target relative track level in `[0, kNominalMusicLevel]`.
     * @param loop Whether the new track should loop.
     */
    void    FadeToMusic(const std::string& filepath, float fadeDuration = 1.5f, float volume = kNominalMusicLevel, bool loop = true) const;

    /// @brief Deleted overload preventing accidental `bool` -> `float` implicit conversions.
    void    FadeToMusic(const std::string& filepath, bool loop) const = delete;

    /**
     * @brief Smoothly crossfades to a new music file using a custom @ref TweenConfig easing profile.
     * @param filepath Path to the new music file.
     * @param config Tween configuration defining start/end volume, duration, and easing curve.
     * @param loop Whether the new track should loop.
     */
    void    FadeToMusic(const std::string& filepath, const TweenConfig<float>& config, bool loop = true) const;

    /**
     * @brief Smoothly fades out and stops the active music track.
     * @param fadeDuration Fade-out duration in seconds.
     */
    void    FadeOutMusic(float fadeDuration = 1.0f) const;

    /**
     * @brief Smoothly fades out the active music track using a custom @ref TweenConfig.
     * @param config Tween configuration for the fade-out curve.
     */
    void    FadeOutMusic(const TweenConfig<float>& config) const;

    /**
     * @brief Smoothly tweens the active music track's relative volume without changing tracks.
     * @param targetVolume Target relative level in `[0, kNominalMusicLevel]`.
     * @param duration Transition duration in seconds.
     * @param ease Easing curve to apply.
     */
    void    FadeMusicVolume(float targetVolume, float duration = 1.0f, EasingFunctions::EasingType ease = EasingFunctions::EasingType::Linear) const;

    /// @brief Immediately stops and destroys both active and fading music streams.
    void    StopMusic() const;

    /// @brief Pauses active and fading music streams without destroying them, preserving playback offset across long pauses.
    void    PauseMusic() const;

    /// @brief Resumes paused music streams and reapplies effective Master/Music/SFX bus volumes.
    void    ResumeMusic() const;

    /** @brief Checks whether music playback is currently paused. @return `true` if paused, `false` otherwise. */
    [[nodiscard]] bool IsMusicPaused() const;

    /** @brief Returns the current relative level (`0..100`) of the active music track. @return Relative music level. */
    [[nodiscard]] float GetMusicLevel() const;

    /** @brief Returns the final effective gain (`0..100`) sent to the audio device after bus headroom, volume sliders, and ducking. @return Effective music gain. */
    [[nodiscard]] float GetEffectiveMusicGain() const;

    /**
     * @brief Temporarily lowers the music bus volume so loud SFX bursts cut through cleanly.
     * @param duckAmount Fractional volume reduction in `[0.0f, 0.8f]` (e.g., `0.4f` reduces music by 40%).
     * @param restoreDuration Seconds over which music volume smoothly recovers after the hold window.
     */
    void    TriggerDucking(float duckAmount = 0.4f, float restoreDuration = 0.5f) const;

    /** @brief Enables or disables automatic and manual music ducking. @param enabled `true` to enable ducking. */
    void    SetDuckingEnabled(bool enabled) const;
    /** @brief Returns whether music ducking is enabled. @return `true` if enabled. */
    [[nodiscard]] bool  IsDuckingEnabled() const;
    /** @brief Returns the current ducking gain multiplier (`1.0f` = unducked). @return Current ducking multiplier. */
    [[nodiscard]] float GetDuckingMultiplier() const;

    /// @brief Music gain multiplier applied when Edit Mode low-pass treatment is fully engaged.
    static constexpr float kEditModeGainMultiplier = 0.48f;

    /**
     * @brief Smoothly transitions the active music stream between Play Mode (full bandwidth) and Edit Mode (softened + 2-pole low-pass filter).
     * @param enabled `true` to engage muffled Edit Mode treatment, `false` to restore full clarity.
     * @param transitionDuration Transition blend time in seconds.
     */
    void    SetMusicEditMode(bool enabled, float transitionDuration = 0.32f) const;
    /** @brief Returns whether Edit Mode music filtering is currently enabled. @return `true` if enabled. */
    [[nodiscard]] bool  IsMusicEditMode() const;
    /** @brief Returns the current Edit Mode filter blend factor in `[0.0f, 1.0f]`. @return Current blend mix. */
    [[nodiscard]] float GetMusicEditModeMix() const;

    /** @brief Immediately sets the playback pitch of active/fading music streams. @param pitch Pitch ratio clamped to `[0.1f, 3.0f]`. */
    void    SetMusicPitch(float pitch) const;
    /**
     * @brief Smoothly glides the music playback pitch toward @p targetPitch.
     * @param targetPitch Destination pitch ratio clamped to `[0.1f, 3.0f]`.
     * @param duration Glide duration in seconds.
     */
    void    FadeMusicPitch(float targetPitch, float duration = 0.5f) const;
    /** @brief Smoothly glides music pitch back to `1.0f`. @param duration Restore duration in seconds. */
    void    ResetMusicPitch(float duration = 0.5f) const;
    /** @brief Returns the current instantaneous music pitch ratio. @return Current music pitch. */
    [[nodiscard]] float GetMusicPitch() const;
    /** @brief Returns the target music pitch ratio being glided toward. @return Target music pitch. */
    [[nodiscard]] float GetTargetMusicPitch() const;
    /** @brief Sets a global temporal pitch multiplier applied to newly triggered SFX. @param multiplier Pitch multiplier clamped to `[0.1f, 3.0f]`. */
    void    SetTemporalSfxPitchMultiplier(float multiplier) const;
    /** @brief Returns the current global temporal SFX pitch multiplier. @return SFX pitch multiplier. */
    [[nodiscard]] float GetTemporalSfxPitchMultiplier() const;

    /** @brief Sets the master output volume bus (`0..100`). @param volume Master volume percentage. */
    void    SetMasterVolume(float volume) const;
    /** @brief Sets the sound effects volume bus (`0..100`). @param volume SFX volume percentage. */
    void    SetSfxVolume(float volume) const;
    /** @brief Sets the music volume bus (`0..100`). @param volume Music volume percentage. */
    void    SetMusicVolume(float volume) const;
    /// @brief Stops all sound effects and music immediately.
    void    StopAll() const;

    /** @brief Returns the master volume percentage (`0..100`). @return Master volume. */
    [[nodiscard]] float GetMasterVolume() const;
    /** @brief Returns the SFX volume percentage (`0..100`). @return SFX volume. */
    [[nodiscard]] float GetSfxVolume() const;
    /** @brief Returns the music volume percentage (`0..100`). @return Music volume. */
    [[nodiscard]] float GetMusicVolume() const;

    /** @brief Returns whether any active or crossfading music stream is currently playing. @return `true` if music is playing. */
    [[nodiscard]] bool  IsMusicPlaying() const;
    /** @brief Returns the filepath of the currently active music stream. @return Active track filepath, or empty string if stopped. */
    [[nodiscard]] const std::string& GetCurrentMusicPath() const;
    /** @brief Returns remaining playback time in seconds for non-looping music (`-1.0f` if stopped, very large if looping). @return Remaining seconds. */
    [[nodiscard]] float GetMusicTimeRemaining() const;
    /** @brief Updates looping behavior on the currently active music stream. @param loop `true` to loop continuously. */
    void                SetMusicLooping(bool loop) const;
    /** @brief Returns whether the active music track is configured to loop. @return `true` if looping. */
    [[nodiscard]] bool  IsMusicLooping() const;

    /** @brief Enumerates available audio playback output devices on the host OS. @return List of device names. */
    [[nodiscard]] std::vector<std::string> GetAvailableAudioDevices() const;
    /** @brief Returns the currently active playback output device name. @return Active device name. */
    [[nodiscard]] std::string GetCurrentAudioDevice() const;
    /**
     * @brief Switches the audio playback backend to the specified output device.
     * @param name Target device name from @ref GetAvailableAudioDevices, or `"Default Device"` / empty string for system default.
     * @return `true` if the device switch succeeded, `false` otherwise.
     */
    bool SetAudioDevice(const std::string& name) const;
private:
    struct  Impl;
    std::unique_ptr<Impl> mp_impl;
};
