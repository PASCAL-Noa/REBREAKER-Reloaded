#include "Graphics/VideoPlayer.h"
#include "Graphics/Renderer.h"
#include "ECS/Components/Transform2D.h"

#include <SFML/Audio/SoundChannel.hpp>
#include <SFML/Audio/SoundStream.hpp>
#include <SFML/Graphics/Texture.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>

// Isolate warnings from single-header C third-party decoder (MIT-licensed pl_mpeg)
#if defined(_MSC_VER)
    #pragma warning(push, 0)
#elif defined(__clang__)
    #pragma clang diagnostic push
    #pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wall"
    #pragma GCC diagnostic ignored "-Wextra"
    #pragma GCC diagnostic ignored "-Wpedantic"
    #pragma GCC diagnostic ignored "-Wunused-parameter"
    #pragma GCC diagnostic ignored "-Wsign-compare"
    #pragma GCC diagnostic ignored "-Wconversion"
#endif

#include "pl_mpeg.h"

#if defined(_MSC_VER)
    #pragma warning(pop)
#elif defined(__clang__)
    #pragma clang diagnostic pop
#elif defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif

namespace
{
    // Lock-protected fixed-capacity PCM ring buffer feeding SFML's audio thread without per-frame allocations.
    class VideoAudioStream final : public sf::SoundStream
    {
    public:
        static constexpr size_t kChunkSamples = 4096;   // 2048 stereo frames (~46ms at 44.1kHz)
        static constexpr size_t kSilenceSamples = 512;  // 256 stereo frames (~5.8ms) when buffering

        VideoAudioStream() = default;
        ~VideoAudioStream() override
        {
            stop();
        }

        void Configure(unsigned int sampleRate)
        {
            stop();
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                const size_t capacity = static_cast<size_t>(std::max(sampleRate, 22050u)) * 2u; // ~1.0s stereo
                m_ring.assign(capacity, 0);
                m_readIdx = 0;
                m_writeIdx = 0;
                m_count = 0;
                m_endOfStream = false;
            }
            m_chunkBuffer.resize(kChunkSamples, 0);
            initialize(2, sampleRate, {sf::SoundChannel::FrontLeft, sf::SoundChannel::FrontRight});
        }

        void PushInterleavedFloat(const float* samples, size_t stereoFrameCount)
        {
            if (!samples || stereoFrameCount == 0)
            {
                return;
            }
            const size_t sampleCount = stereoFrameCount * 2u;
            std::lock_guard<std::mutex> lock(m_mutex);
            const size_t cap = m_ring.size();
            if (cap == 0)
            {
                return;
            }

            for (size_t i = 0; i < sampleCount; ++i)
            {
                const float clamped = std::clamp(samples[i], -1.0f, 1.0f);
                const auto pcm = static_cast<int16_t>(clamped * 32767.0f);
                if (m_count == cap)
                {
                    // Drop oldest sample on overflow rather than stalling main thread
                    m_readIdx = (m_readIdx + 1u) % cap;
                    --m_count;
                }
                m_ring[m_writeIdx] = pcm;
                m_writeIdx = (m_writeIdx + 1u) % cap;
                ++m_count;
            }
        }

        void ClearBuffer()
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_readIdx = 0;
            m_writeIdx = 0;
            m_count = 0;
            m_endOfStream = false;
        }

        void MarkEndOfStream()
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_endOfStream = true;
        }

    protected:
        bool onGetData(Chunk& data) override
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_count > 0)
            {
                const size_t toRead = std::min(m_count, kChunkSamples);
                const size_t cap = m_ring.size();
                const size_t firstPart = std::min(toRead, cap - m_readIdx);
                std::memcpy(m_chunkBuffer.data(), m_ring.data() + m_readIdx, firstPart * sizeof(int16_t));
                if (toRead > firstPart)
                {
                    std::memcpy(m_chunkBuffer.data() + firstPart, m_ring.data(), (toRead - firstPart) * sizeof(int16_t));
                }
                m_readIdx = (m_readIdx + toRead) % cap;
                m_count -= toRead;

                data.samples = m_chunkBuffer.data();
                data.sampleCount = toRead;
                return true;
            }

            if (m_endOfStream)
            {
                return false;
            }

            // Never return 0 samples with true (SFML stops the stream if sampleCount == 0)
            std::fill_n(m_chunkBuffer.begin(), kSilenceSamples, static_cast<int16_t>(0));
            data.samples = m_chunkBuffer.data();
            data.sampleCount = kSilenceSamples;
            return true;
        }

        void onSeek(sf::Time /*timeOffset*/) override
        {
            // Seeking is handled through VideoPlayer::Rewind()
        }

    private:
        std::mutex m_mutex;
        std::vector<int16_t> m_ring;
        std::vector<int16_t> m_chunkBuffer;
        size_t m_readIdx = 0;
        size_t m_writeIdx = 0;
        size_t m_count = 0;
        bool m_endOfStream = false;
    };
}

struct VideoPlayer::Impl
{
    static constexpr double kAudioLeadTimeSeconds = 0.12;
    static constexpr float kMaxStepDt = 0.10f;

    plm_t* Plm = nullptr;
    uint32_t Width = 0;
    uint32_t Height = 0;
    double Framerate = 0.0;
    double Duration = 0.0;
    unsigned int SampleRate = 0;

    bool Loaded = false;
    bool Playing = false;
    bool Paused = false;
    bool Ended = false;
    bool Looping = false;
    bool HasAudioStream = false;
    bool AudioEnabled = true;
    bool HasDecodedVideoFrame = false;
    float Volume = 100.0f;

    std::vector<uint8_t> RgbaBuffer;
    mutable sf::Texture Texture;
    mutable bool TextureAllocated = false;
    mutable bool TextureDirty = false;

    std::unique_ptr<VideoAudioStream> AudioStream;

    ~Impl()
    {
        Shutdown();
    }

    void Shutdown()
    {
        if (AudioStream)
        {
            AudioStream->stop();
            AudioStream.reset();
        }
        if (Plm)
        {
            plm_destroy(Plm);
            Plm = nullptr;
        }
        RgbaBuffer.clear();
        TextureAllocated = false;
        TextureDirty = false;
        Width = 0;
        Height = 0;
        Framerate = 0.0;
        Duration = 0.0;
        SampleRate = 0;
        Loaded = false;
        Playing = false;
        Paused = false;
        Ended = false;
        HasAudioStream = false;
        HasDecodedVideoFrame = false;
    }

    static void OnVideoCallback(plm_t* /*self*/, plm_frame_t* frame, void* user)
    {
        auto* impl = static_cast<Impl*>(user);
        if (!impl || !frame || impl->RgbaBuffer.empty())
        {
            return;
        }
        plm_frame_to_rgba(frame, impl->RgbaBuffer.data(), static_cast<int>(impl->Width * 4u));
        impl->HasDecodedVideoFrame = true;
        impl->TextureDirty = true;
    }

    static void OnAudioCallback(plm_t* /*self*/, plm_samples_t* samples, void* user)
    {
        auto* impl = static_cast<Impl*>(user);
        if (!impl || !samples || !impl->AudioStream || !impl->AudioEnabled)
        {
            return;
        }
        impl->AudioStream->PushInterleavedFloat(samples->interleaved, static_cast<size_t>(samples->count));
    }

    void UploadTextureIfDirty() const
    {
        if (!TextureDirty || Width == 0 || Height == 0 || RgbaBuffer.empty())
        {
            return;
        }
        if (!TextureAllocated || Texture.getSize().x != Width || Texture.getSize().y != Height)
        {
            TextureAllocated = Texture.resize(sf::Vector2u{Width, Height});
            if (TextureAllocated)
            {
                Texture.setSmooth(true);
            }
        }
        if (TextureAllocated)
        {
            Texture.update(RgbaBuffer.data());
            TextureDirty = false;
        }
    }
};

VideoPlayer::VideoPlayer() : m_impl(std::make_unique<Impl>()) {}
VideoPlayer::~VideoPlayer() = default;
VideoPlayer::VideoPlayer(VideoPlayer&&) noexcept = default;
VideoPlayer& VideoPlayer::operator=(VideoPlayer&&) noexcept = default;

bool VideoPlayer::Open(const std::string& filepath, bool loop, bool enableAudio)
{
    Close();
    if (filepath.empty())
    {
        return false;
    }

    plm_t* plm = plm_create_with_filename(filepath.c_str());
    if (!plm)
    {
        return false;
    }

    if (!plm_probe(plm, 5000u * 1024u) && !plm_has_headers(plm))
    {
        plm_destroy(plm);
        return false;
    }

    const int w = plm_get_width(plm);
    const int h = plm_get_height(plm);
    if (w <= 0 || h <= 0)
    {
        plm_destroy(plm);
        return false;
    }

    auto& d = *m_impl;
    d.Plm = plm;
    d.Width = static_cast<uint32_t>(w);
    d.Height = static_cast<uint32_t>(h);
    d.Framerate = plm_get_framerate(plm);
    d.Duration = plm_get_duration(plm);
    d.Looping = loop;
    d.AudioEnabled = enableAudio;
    // plm_frame_to_rgba() writes R/G/B only and leaves alpha untouched; initialize pixels to opaque black (0, 0, 0, 255).
    const size_t rgbaByteCount = static_cast<size_t>(d.Width) * static_cast<size_t>(d.Height) * 4u;
    d.RgbaBuffer.assign(rgbaByteCount, 0u);
    for (size_t i = 3u; i < rgbaByteCount; i += 4u)
    {
        d.RgbaBuffer[i] = 255u;
    }

    plm_set_loop(plm, loop ? 1 : 0);
    plm_set_video_decode_callback(plm, &Impl::OnVideoCallback, &d);

    const int audioStreams = plm_get_num_audio_streams(plm);
    if (audioStreams > 0 && enableAudio)
    {
        plm_set_audio_enabled(plm, 1);
        plm_set_audio_stream(plm, 0);
        const int sr = plm_get_samplerate(plm);
        if (sr > 0)
        {
            d.HasAudioStream = true;
            d.SampleRate = static_cast<unsigned int>(sr);
            d.AudioStream = std::make_unique<VideoAudioStream>();
            d.AudioStream->Configure(d.SampleRate);
            d.AudioStream->setVolume(d.Volume);
            plm_set_audio_lead_time(plm, Impl::kAudioLeadTimeSeconds);
            plm_set_audio_decode_callback(plm, &Impl::OnAudioCallback, &d);
        }
        else
        {
            plm_set_audio_enabled(plm, 0);
        }
    }
    else
    {
        plm_set_audio_enabled(plm, 0);
    }

    d.Loaded = true;
    return true;
}

void VideoPlayer::Close()
{
    if (m_impl)
    {
        m_impl->Shutdown();
    }
}

void VideoPlayer::Play()
{
    auto& d = *m_impl;
    if (!d.Loaded || !d.Plm)
    {
        return;
    }

    if (d.Ended)
    {
        Rewind();
    }

    if (d.Paused)
    {
        d.Paused = false;
        d.Playing = true;
        if (d.AudioStream)
        {
            d.AudioStream->play();
        }
        return;
    }

    if (d.Playing)
    {
        return;
    }

    d.Playing = true;
    d.Paused = false;
    d.Ended = false;

    // Pre-decode frame 0 and the initial audio lead-time buffer before starting audio output
    if (!d.HasDecodedVideoFrame)
    {
        plm_decode(d.Plm, 0.001);
        if (plm_has_ended(d.Plm) != 0 && !d.Looping)
        {
            d.Ended = true;
            d.Playing = false;
            if (d.AudioStream)
            {
                d.AudioStream->MarkEndOfStream();
            }
        }
    }

    if (d.AudioStream && d.AudioEnabled)
    {
        d.AudioStream->setVolume(d.Volume);
        d.AudioStream->play();
    }
}

void VideoPlayer::Pause()
{
    auto& d = *m_impl;
    if (!d.Playing)
    {
        return;
    }
    d.Playing = false;
    d.Paused = true;
    if (d.AudioStream)
    {
        d.AudioStream->pause();
    }
}

void VideoPlayer::Stop()
{
    auto& d = *m_impl;
    if (!d.Loaded || !d.Plm)
    {
        return;
    }
    d.Playing = false;
    d.Paused = false;
    d.Ended = false;
    if (d.AudioStream)
    {
        d.AudioStream->stop();
        d.AudioStream->ClearBuffer();
    }
    plm_rewind(d.Plm);
    d.HasDecodedVideoFrame = false;
}

void VideoPlayer::Rewind()
{
    auto& d = *m_impl;
    if (!d.Loaded || !d.Plm)
    {
        return;
    }
    const bool wasPlaying = d.Playing;
    if (d.AudioStream)
    {
        d.AudioStream->stop();
        d.AudioStream->ClearBuffer();
    }
    plm_rewind(d.Plm);
    d.Ended = false;
    d.Paused = false;
    d.HasDecodedVideoFrame = false;

    if (wasPlaying)
    {
        d.Playing = false;
        Play();
    }
}

void VideoPlayer::Update(float dt)
{
    auto& d = *m_impl;
    if (!d.Loaded || !d.Plm || !d.Playing || d.Ended)
    {
        return;
    }

    const float clampedDt = std::clamp(dt, 0.0f, Impl::kMaxStepDt);
    if (clampedDt <= 0.0f)
    {
        return;
    }

    plm_decode(d.Plm, static_cast<double>(clampedDt));

    if (plm_has_ended(d.Plm) != 0 && !d.Looping)
    {
        d.Ended = true;
        d.Playing = false;
        if (d.AudioStream)
        {
            d.AudioStream->MarkEndOfStream();
        }
    }
}

void VideoPlayer::Render(Renderer& renderer,
                         const Vector2f& center,
                         const Vector2f& targetSize,
                         VideoScaleMode scaleMode,
                         Color tint) const
{
    const auto& d = *m_impl;
    if (!d.Loaded || !d.HasDecodedVideoFrame || d.Width == 0 || d.Height == 0)
    {
        return;
    }

    d.UploadTextureIfDirty();
    if (!d.TextureAllocated)
    {
        return;
    }

    const float vidW = static_cast<float>(d.Width);
    const float vidH = static_cast<float>(d.Height);
    float drawW = targetSize.X;
    float drawH = targetSize.Y;

    if (scaleMode == VideoScaleMode::Fit)
    {
        const float scale = std::min(targetSize.X / vidW, targetSize.Y / vidH);
        drawW = vidW * scale;
        drawH = vidH * scale;
    }
    else if (scaleMode == VideoScaleMode::Cover)
    {
        const float scale = std::max(targetSize.X / vidW, targetSize.Y / vidH);
        drawW = vidW * scale;
        drawH = vidH * scale;
    }

    renderer.DrawRawTexture(d.Texture, drawW, drawH, Transform2D{center}, tint);
}

void VideoPlayer::RenderFullscreen(Renderer& renderer, VideoScaleMode scaleMode, Color tint) const
{
    const Vector2f viewSize = renderer.GetLogicalViewSize();
    Render(renderer, viewSize * 0.5f, viewSize, scaleMode, tint);
}

void VideoPlayer::SetVolume(float volume0To100)
{
    auto& d = *m_impl;
    d.Volume = std::clamp(volume0To100, 0.0f, 100.0f);
    if (d.AudioStream)
    {
        d.AudioStream->setVolume(d.Volume);
    }
}

void VideoPlayer::SetLooping(bool loop)
{
    auto& d = *m_impl;
    d.Looping = loop;
    if (d.Plm)
    {
        plm_set_loop(d.Plm, loop ? 1 : 0);
    }
}

bool VideoPlayer::IsLoaded() const noexcept { return m_impl && m_impl->Loaded; }
bool VideoPlayer::IsPlaying() const noexcept { return m_impl && m_impl->Playing; }
bool VideoPlayer::IsPaused() const noexcept { return m_impl && m_impl->Paused; }
bool VideoPlayer::HasEnded() const noexcept { return m_impl && m_impl->Ended; }
bool VideoPlayer::HasAudio() const noexcept { return m_impl && m_impl->HasAudioStream; }
bool VideoPlayer::HasVideoFrame() const noexcept { return m_impl && m_impl->HasDecodedVideoFrame; }

uint32_t VideoPlayer::GetWidth() const noexcept { return m_impl ? m_impl->Width : 0u; }
uint32_t VideoPlayer::GetHeight() const noexcept { return m_impl ? m_impl->Height : 0u; }
double VideoPlayer::GetFramerate() const noexcept { return m_impl ? m_impl->Framerate : 0.0; }
double VideoPlayer::GetDuration() const noexcept { return m_impl ? m_impl->Duration : 0.0; }

double VideoPlayer::GetTime() const noexcept
{
    return (m_impl && m_impl->Plm) ? plm_get_time(m_impl->Plm) : 0.0;
}

float VideoPlayer::GetProgress() const noexcept
{
    if (!m_impl || !m_impl->Plm || m_impl->Duration <= 0.0)
    {
        return 0.0f;
    }
    return std::clamp(static_cast<float>(plm_get_time(m_impl->Plm) / m_impl->Duration), 0.0f, 1.0f);
}
