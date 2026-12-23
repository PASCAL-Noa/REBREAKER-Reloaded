/**
 * @file VideoPlayer.h
 * @brief Cross-platform MPEG-1/MP2 video playback component with synchronized audio streaming.
 */
#pragma once

#include "Data/Color.h"
#include "Math/Vector2.h"
#include <cstdint>
#include <memory>
#include <string>

class Renderer;

/**
 * @ingroup Render
 * @brief Controls aspect-ratio fitting when rendering a video frame into a target rectangle.
 */
enum class VideoScaleMode : uint8_t
{
    Fit = 0,     ///< Preserve aspect ratio inside target rect (letterbox/pillarbox).
    Cover = 1,   ///< Preserve aspect ratio filling target rect (crops overflow).
    Stretch = 2  ///< Stretch to exact target rect dimensions.
};

/**
 * @class VideoPlayer
 * @ingroup Render
 * @brief Lightweight, zero-external-codec cross-platform MPEG-1/MP2 video player backed by `pl_mpeg`.
 *
 * Encapsulates frame decoding, YCbCr-to-RGBA conversion, GPU texture upload, and synchronized
 * audio playback behind a pImpl for ABI stability across Windows, macOS, and Linux.
 */
class VideoPlayer
{
public:
    /// @brief Constructs an unloaded video player instance.
    VideoPlayer();
    /// @brief Stops playback and releases decoding buffers.
    ~VideoPlayer();

    /// @brief Non-copyable.
    VideoPlayer(const VideoPlayer&) = delete;
    /// @brief Non-copy-assignable.
    VideoPlayer& operator=(const VideoPlayer&) = delete;
    /// @brief Move constructor.
    VideoPlayer(VideoPlayer&&) noexcept;
    /** @brief Move assignment operator. @return Reference to this video player. */
    VideoPlayer& operator=(VideoPlayer&&) noexcept;

    /**
     * @brief Opens an `.mpg` (MPEG-1 video + optional MP2 audio) file for playback.
     * @param filepath Relative or absolute path to the MPEG-1 video file.
     * @param loop Whether playback restarts automatically upon reaching the end.
     * @param enableAudio Whether to decode and stream the embedded audio track.
     * @return `true` if the video opened successfully, `false` otherwise.
     */
    [[nodiscard]] bool Open(const std::string& filepath, bool loop = false, bool enableAudio = true);

    /// @brief Stops playback and frees all video/audio resources.
    void Close();

    /// @brief Starts or resumes video playback.
    void Play();
    /// @brief Pauses video and audio playback at the current timestamp.
    void Pause();
    /// @brief Stops playback and resets the stream to the beginning.
    void Stop();
    /// @brief Seeks playback back to timestamp `0.0`.
    void Rewind();

    /**
     * @brief Advances decoding and uploads new video frames to the GPU texture.
     * @param dt Frame delta time in seconds.
     */
    void Update(float dt);

    /**
     * @brief Renders the current decoded video frame centered inside a target rectangle.
     * @param renderer Active 2D renderer.
     * @param center Target rectangle center in logical coordinates.
     * @param targetSize Target rectangle `(width, height)`.
     * @param scaleMode Aspect-ratio scaling mode.
     * @param tint RGBA tint multiplier.
     */
    void Render(Renderer& renderer,
                const Vector2f& center,
                const Vector2f& targetSize,
                VideoScaleMode scaleMode = VideoScaleMode::Fit,
                Color tint = Colors::White) const;

    /**
     * @brief Renders the current decoded video frame filling the renderer's logical view.
     * @param renderer Active 2D renderer.
     * @param scaleMode Aspect-ratio scaling mode.
     * @param tint RGBA tint multiplier.
     */
    void RenderFullscreen(Renderer& renderer,
                          VideoScaleMode scaleMode = VideoScaleMode::Fit,
                          Color tint = Colors::White) const;

    /** @brief Sets the audio stream output volume in `[0.0f, 100.0f]`. @param volume0To100 Volume percentage. */
    void SetVolume(float volume0To100);
    /** @brief Enables or disables automatic looping at end-of-stream. @param loop `true` to loop. */
    void SetLooping(bool loop);

    /** @brief Returns whether a video file is currently open. @return `true` if loaded. */
    [[nodiscard]] bool IsLoaded() const noexcept;
    /** @brief Returns whether the video is actively playing. @return `true` if playing. */
    [[nodiscard]] bool IsPlaying() const noexcept;
    /** @brief Returns whether playback is paused. @return `true` if paused. */
    [[nodiscard]] bool IsPaused() const noexcept;
    /** @brief Returns whether a non-looping video has reached the end. @return `true` if ended. */
    [[nodiscard]] bool HasEnded() const noexcept;
    /** @brief Returns whether the opened stream contains an audio track. @return `true` if audio is present. */
    [[nodiscard]] bool HasAudio() const noexcept;
    /** @brief Returns whether at least one video frame has been decoded into the GPU texture. @return `true` if ready to draw. */
    [[nodiscard]] bool HasVideoFrame() const noexcept;

    /** @brief Returns the video frame width in pixels. @return Width in pixels. */
    [[nodiscard]] uint32_t GetWidth() const noexcept;
    /** @brief Returns the video frame height in pixels. @return Height in pixels. */
    [[nodiscard]] uint32_t GetHeight() const noexcept;
    /** @brief Returns the encoded video framerate in frames per second. @return Framerate (FPS). */
    [[nodiscard]] double GetFramerate() const noexcept;
    /** @brief Returns the total video duration in seconds. @return Duration in seconds. */
    [[nodiscard]] double GetDuration() const noexcept;
    /** @brief Returns the current playback timestamp in seconds. @return Current playback time. */
    [[nodiscard]] double GetTime() const noexcept;
    /** @brief Returns normalized playback progress in `[0.0f, 1.0f]`. @return Normalized progress. */
    [[nodiscard]] float GetProgress() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
