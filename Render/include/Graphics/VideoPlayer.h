#pragma once

#include "Data/Color.h"
#include "Math/Vector2.h"
#include <cstdint>
#include <memory>
#include <string>

class Renderer;

enum class VideoScaleMode : uint8_t
{
    Fit = 0,     // Preserve aspect ratio inside target rect (letterbox/pillarbox)
    Cover = 1,   // Preserve aspect ratio filling target rect (crops overflow)
    Stretch = 2  // Stretch to exact target rect dimensions
};

// Lightweight, zero-dependency, cross-platform (Windows/macOS/Linux) MPEG-1/MP2 video player.
// Encapsulates decoding & synchronized audio streaming behind a pImpl for ABI stability.
class VideoPlayer
{
public:
    VideoPlayer();
    ~VideoPlayer();

    VideoPlayer(const VideoPlayer&) = delete;
    VideoPlayer& operator=(const VideoPlayer&) = delete;
    VideoPlayer(VideoPlayer&&) noexcept;
    VideoPlayer& operator=(VideoPlayer&&) noexcept;

    [[nodiscard]] bool Open(const std::string& filepath, bool loop = false, bool enableAudio = true);
    void Close();

    void Play();
    void Pause();
    void Stop();
    void Rewind();

    void Update(float dt);

    void Render(Renderer& renderer,
                const Vector2f& center,
                const Vector2f& targetSize,
                VideoScaleMode scaleMode = VideoScaleMode::Fit,
                Color tint = Colors::White) const;

    void RenderFullscreen(Renderer& renderer,
                          VideoScaleMode scaleMode = VideoScaleMode::Fit,
                          Color tint = Colors::White) const;

    void SetVolume(float volume0To100);
    void SetLooping(bool loop);

    [[nodiscard]] bool IsLoaded() const noexcept;
    [[nodiscard]] bool IsPlaying() const noexcept;
    [[nodiscard]] bool IsPaused() const noexcept;
    [[nodiscard]] bool HasEnded() const noexcept;
    [[nodiscard]] bool HasAudio() const noexcept;
    [[nodiscard]] bool HasVideoFrame() const noexcept;

    [[nodiscard]] uint32_t GetWidth() const noexcept;
    [[nodiscard]] uint32_t GetHeight() const noexcept;
    [[nodiscard]] double GetFramerate() const noexcept;
    [[nodiscard]] double GetDuration() const noexcept;
    [[nodiscard]] double GetTime() const noexcept;
    [[nodiscard]] float GetProgress() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
