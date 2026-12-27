#include "AudioMixer.h"
#include "Resources/ResourceManager.h"
#include <SFML/Audio.hpp>
#include <list>
#include <deque>
#include <unordered_map>
#include <chrono>
#include <thread>
#include <algorithm>
#include <iostream>
#include <memory>
#include <atomic>
#include <array>
#include <cmath>

struct SoundInstance
{
    uint32_t soundId = 0;
    std::unique_ptr<sf::Sound> sound;
    float baseVolume = 100.0f; // pre-bus volume (after headroom), rescaled on Master/SFX changes
};

struct MusicTrack
{
    std::unique_ptr<sf::Music> music;
    std::string path;
    float baseVolume = 100.0f;
    float currentVolume = 100.0f;
    std::unique_ptr<Tween<float>> volumeTween;
    bool isLooping = false;
};

struct EditModeFilterState
{
    std::atomic<float> mix{0.0f}; // 0.0 = Play Mode (full bandwidth), 1.0 = Edit Mode (muffled/softened)
};

namespace
{
    struct AudioDeviceCache
    {
        std::mutex mutex;
        std::vector<std::string> devices;
        std::optional<std::string> defaultDevice;
        std::chrono::steady_clock::time_point lastQueryTime{};
        static constexpr std::chrono::seconds kCacheTtl{4};

        void Refresh(bool force = false)
        {
            auto now = std::chrono::steady_clock::now();
            if (!force && !devices.empty() && (now - lastQueryTime) < kCacheTtl)
            {
                return;
            }
            try
            {
                devices = sf::PlaybackDevice::getAvailableDevices();
                defaultDevice = sf::PlaybackDevice::getDefaultDevice();
                lastQueryTime = now;
            }
            catch (const std::exception& e)
            {
                std::cerr << "[AudioMixer] Exception querying audio devices: " << e.what() << std::endl;
            }
            catch (...)
            {
                std::cerr << "[AudioMixer] Unknown exception querying audio devices." << std::endl;
            }
        }
    };

    AudioDeviceCache s_deviceCache;
}

struct AudioMixer::Impl
{
    ResourceManager& resourceManager;
    std::list<SoundInstance> sfxPool;
    std::unordered_map<uint32_t, std::unique_ptr<sf::Sound>> loopingSfx;
    std::unordered_map<uint32_t, float> loopingBaseVolume;
    std::unordered_map<uint32_t, std::chrono::steady_clock::time_point> lastTriggerTime;
    std::chrono::steady_clock::time_point lastAnySfxTime{};

    // Ducking state: lower music by 30-50% during heavy streaks, restoring over 0.5s
    bool duckingEnabled = true;
    float duckingMultiplier = 1.0f;      // 1.0 = normal, e.g. 0.6 = lowered by 40%
    float duckingHoldTimer = 0.0f;       // hold duration during active streak
    float duckingRestoreDuration = 0.5f; // restore smoothly over 0.5s

    // Super Mario Maker style Edit Mode treatment (softer gain + real-time 2-pole low-pass filter)
    bool editModeEnabled = false;
    float editModeMix = 0.0f;
    float editModeTargetMix = 0.0f;
    float editModeTransitionSpeed = 3.2f;
    std::shared_ptr<EditModeFilterState> filterState = std::make_shared<EditModeFilterState>();

    // Streak detection
    static constexpr std::chrono::milliseconds kStreakWindow{350};
    std::deque<std::chrono::steady_clock::time_point> recentSfxTriggers;

    MusicTrack activeTrack;
    MusicTrack fadingTrack;
    bool isMusicPaused = false;

    float masterVolume = 100.0f;
    float sfxVolume = 100.0f;
    float musicVolume = 100.0f;

    // Temporal pitch distortion / time-warp (Tempo Ball & tape stop)
    float currentMusicPitch = 1.0f;
    float targetMusicPitch = 1.0f;
    float pitchGlideSpeed = 2.0f;
    float temporalSfxMultiplier = 1.0f;

    static constexpr size_t kMaxConcurrentVoicesPerSound = 4;
    static constexpr std::chrono::milliseconds kMinTriggerCooldown{25};

    explicit Impl(ResourceManager& rm) : resourceManager(rm) {}

    void AttachEditModeFilter(sf::Music& music) const
    {
        auto st = filterState;
        // Per-stream filter state (prevents data race / IIR crackle when activeTrack & fadingTrack crossfade simultaneously!)
        std::array<float, 8> z1{};
        std::array<float, 8> z2{};
        float startupRamp = 0.0f;
        music.setEffectProcessor([st, z1, z2, startupRamp](const float* inputFrames,
                                      unsigned int& inputFrameCount,
                                      float* outputFrames,
                                      unsigned int& outputFrameCount,
                                      unsigned int frameChannelCount) mutable {
            const unsigned int frames = std::min(inputFrameCount, outputFrameCount);
            inputFrameCount = frames;
            outputFrameCount = frames;
            if (!inputFrames || !outputFrames || frames == 0 || frameChannelCount == 0)
            {
                return;
            }

            const float mix = std::clamp(st->mix.load(std::memory_order_relaxed), 0.0f, 1.0f);
            const unsigned int maxCh = std::min(frameChannelCount, 8u);
            const float rampStep = 1.0f / 256.0f; // ~5.8ms anti-click micro-fade-in on stream start

            if (mix <= 0.001f)
            {
                if (startupRamp >= 1.0f)
                {
                    const size_t totalSamples = static_cast<size_t>(frames) * static_cast<size_t>(frameChannelCount);
                    std::copy(inputFrames, inputFrames + totalSamples, outputFrames);
                    return;
                }
                for (unsigned int f = 0; f < frames; ++f)
                {
                    startupRamp = std::min(1.0f, startupRamp + rampStep);
                    const size_t base = static_cast<size_t>(f) * static_cast<size_t>(frameChannelCount);
                    for (unsigned int ch = 0; ch < frameChannelCount; ++ch)
                    {
                        outputFrames[base + ch] = inputFrames[base + ch] * startupRamp;
                    }
                }
                return;
            }

            // Smooth 2-pole cascaded RC low-pass filter (~650 Hz warm muffled cutoff at mix=1.0)
            const float alpha = 1.0f - 0.915f * mix;
            for (unsigned int f = 0; f < frames; ++f)
            {
                startupRamp = std::min(1.0f, startupRamp + rampStep);
                const size_t base = static_cast<size_t>(f) * static_cast<size_t>(frameChannelCount);
                for (unsigned int ch = 0; ch < maxCh; ++ch)
                {
                    const float x = inputFrames[base + ch];
                    const float s1 = z1[ch] + alpha * (x - z1[ch]);
                    const float s2 = z2[ch] + alpha * (s1 - z2[ch]);
                    z1[ch] = s1;
                    z2[ch] = s2;
                    outputFrames[base + ch] = (x * (1.0f - mix) + s2 * mix) * startupRamp;
                }
                for (unsigned int ch = maxCh; ch < frameChannelCount; ++ch)
                {
                    outputFrames[base + ch] = inputFrames[base + ch] * startupRamp;
                }
            }
        });
    }

    void CleanUpSfx()
    {
        sfxPool.remove_if([](const SoundInstance& item) {
            return !item.sound || item.sound->getStatus() == sf::SoundSource::Status::Stopped;
        });
    }

    [[nodiscard]] float GetEditModeVolumeMultiplier() const noexcept
    {
        return 1.0f - (1.0f - AudioMixer::kEditModeGainMultiplier) * std::clamp(editModeMix, 0.0f, 1.0f);
    }

    [[nodiscard]] float GetEffectiveMusicVolume(float rawVolume) const
    {
        return std::clamp(rawVolume, 0.0f, 100.0f) * kMusicBusHeadroom * (musicVolume / 100.0f) * (masterVolume / 100.0f) * duckingMultiplier * GetEditModeVolumeMultiplier();
    }

    [[nodiscard]] float GetEffectiveSfxScale() const
    {
        return (sfxVolume / 100.0f) * (masterVolume / 100.0f);
    }

    void ReapplySfxVolumes()
    {
        const float scale = GetEffectiveSfxScale();
        for (auto& item : sfxPool)
        {
            if (item.sound) item.sound->setVolume(item.baseVolume * scale);
        }
        for (auto& [id, sound] : loopingSfx)
        {
            if (!sound) continue;
            const auto it = loopingBaseVolume.find(id);
            sound->setVolume((it != loopingBaseVolume.end() ? it->second : 100.0f) * scale);
        }
    }

    void ReapplyMusicVolumes()
    {
        for (MusicTrack* track : {&activeTrack, &fadingTrack})
        {
            if (track->music && track->music->getStatus() == sf::SoundSource::Status::Playing)
            {
                track->music->setVolume(GetEffectiveMusicVolume(track->currentVolume));
            }
        }
    }

    // Single mixing headroom for the whole music bus (leaves room for SFX). Never per-track.
    static constexpr float kMusicBusHeadroom = 0.6f;
};

AudioMixer::AudioMixer(ResourceManager& resourceManager)
    : mp_impl(std::make_unique<Impl>(resourceManager)) {}

AudioMixer::~AudioMixer()
{
    StopAll();
}

AudioMixer::AudioMixer(AudioMixer&&) noexcept = default;
AudioMixer& AudioMixer::operator=(AudioMixer&&) noexcept = default;

void AudioMixer::Update(float dt) const
{
    if (!mp_impl) return;

    mp_impl->CleanUpSfx();

    // 0. Ducking recovery
    if (mp_impl->duckingHoldTimer > 0.0f)
    {
        mp_impl->duckingHoldTimer -= dt;
    }
    else if (mp_impl->duckingMultiplier < 1.0f)
    {
        float speed = 1.0f / (mp_impl->duckingRestoreDuration > 0.0f ? mp_impl->duckingRestoreDuration : 0.5f);
        mp_impl->duckingMultiplier = std::min(1.0f, mp_impl->duckingMultiplier + speed * dt);
    }

    // 0.05 Super Mario Maker Edit Mode vs Play Mode smooth variant transition
    if (std::abs(mp_impl->editModeMix - mp_impl->editModeTargetMix) > 0.0005f)
    {
        const float dir = (mp_impl->editModeTargetMix > mp_impl->editModeMix) ? 1.0f : -1.0f;
        mp_impl->editModeMix = std::clamp(mp_impl->editModeMix + dir * mp_impl->editModeTransitionSpeed * dt, 0.0f, 1.0f);
        if ((dir > 0.0f && mp_impl->editModeMix > mp_impl->editModeTargetMix) ||
            (dir < 0.0f && mp_impl->editModeMix < mp_impl->editModeTargetMix))
        {
            mp_impl->editModeMix = mp_impl->editModeTargetMix;
        }
        if (mp_impl->filterState)
        {
            mp_impl->filterState->mix.store(mp_impl->editModeMix, std::memory_order_relaxed);
        }
        mp_impl->ReapplyMusicVolumes();
    }

    // 0.1 Temporal pitch distortion / time-warp glide
    if (std::abs(mp_impl->currentMusicPitch - mp_impl->targetMusicPitch) > 0.0005f)
    {
        float dir = (mp_impl->targetMusicPitch > mp_impl->currentMusicPitch) ? 1.0f : -1.0f;
        mp_impl->currentMusicPitch += dir * mp_impl->pitchGlideSpeed * dt;
        if ((dir > 0.0f && mp_impl->currentMusicPitch > mp_impl->targetMusicPitch) ||
            (dir < 0.0f && mp_impl->currentMusicPitch < mp_impl->targetMusicPitch))
        {
            mp_impl->currentMusicPitch = mp_impl->targetMusicPitch;
        }

        if (mp_impl->activeTrack.music)
        {
            mp_impl->activeTrack.music->setPitch(mp_impl->currentMusicPitch);
        }
        if (mp_impl->fadingTrack.music)
        {
            mp_impl->fadingTrack.music->setPitch(mp_impl->currentMusicPitch);
        }
    }

    // 1. Active track tween update
    if (mp_impl->activeTrack.music &&
        mp_impl->activeTrack.music->getStatus() == sf::SoundSource::Status::Playing)
    {
        if (mp_impl->activeTrack.volumeTween)
        {
            mp_impl->activeTrack.volumeTween->Update(dt);
            if (mp_impl->activeTrack.volumeTween && mp_impl->activeTrack.volumeTween->IsFinished())
            {
                mp_impl->activeTrack.volumeTween.reset();
            }
        }
        else
        {
            // Continuously apply effective volume (handles ducking and master/music volume changes)
            mp_impl->activeTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(mp_impl->activeTrack.currentVolume));
        }
    }
    else if (mp_impl->activeTrack.music &&
             mp_impl->activeTrack.music->getStatus() == sf::SoundSource::Status::Stopped)
    {
        std::unique_ptr<sf::Music> oldActive;
        {
            std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
            oldActive = std::move(mp_impl->activeTrack.music);
            mp_impl->activeTrack = MusicTrack{};
        }
        if (oldActive)
        {
            oldActive->stop();
            std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
            oldActive.reset();
        }
    }

    // 2. Fading-out track tween update
    if (mp_impl->fadingTrack.music &&
        mp_impl->fadingTrack.music->getStatus() == sf::SoundSource::Status::Playing)
    {
        if (mp_impl->fadingTrack.volumeTween)
        {
            mp_impl->fadingTrack.volumeTween->Update(dt);
            if (mp_impl->fadingTrack.volumeTween && mp_impl->fadingTrack.volumeTween->IsFinished())
            {
                mp_impl->fadingTrack.volumeTween.reset();
                std::unique_ptr<sf::Music> oldFading;
                {
                    std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
                    oldFading = std::move(mp_impl->fadingTrack.music);
                }
                mp_impl->fadingTrack = MusicTrack{};
                if (oldFading)
                {
                    oldFading->stop();
                    std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
                    oldFading.reset();
                }
            }
        }
        else
        {
            mp_impl->fadingTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(mp_impl->fadingTrack.currentVolume));
        }
    }
    else if (mp_impl->fadingTrack.music &&
             mp_impl->fadingTrack.music->getStatus() == sf::SoundSource::Status::Stopped)
    {
        std::unique_ptr<sf::Music> oldFading;
        {
            std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
            oldFading = std::move(mp_impl->fadingTrack.music);
            mp_impl->fadingTrack = MusicTrack{};
        }
        if (oldFading)
        {
            oldFading->stop();
            std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
            oldFading.reset();
        }
    }
}

void AudioMixer::PlaySfx(uint32_t soundId, float volume, float pitch, float pan) const
{
    if (!mp_impl) return;

    sf::SoundBuffer* buffer = mp_impl->resourceManager.Get<sf::SoundBuffer>(soundId);
    if (!buffer) return;

    mp_impl->CleanUpSfx();

    const auto now = std::chrono::steady_clock::now();

    // 1. Cooldown check per soundId to prevent acoustic harshness on simultaneous triggers
    if (auto it = mp_impl->lastTriggerTime.find(soundId); it != mp_impl->lastTriggerTime.end())
    {
        if (now - it->second < Impl::kMinTriggerCooldown)
        {
            return;
        }
    }

    // 2. Voice limiter: Count concurrent playing instances of this soundId and total active voices
    size_t count = 0;
    size_t totalActive = 0;
    for (const auto& item : mp_impl->sfxPool)
    {
        if (item.sound && item.sound->getStatus() == sf::SoundSource::Status::Playing)
        {
            totalActive++;
            if (item.soundId == soundId)
            {
                count++;
            }
        }
    }

    // If max concurrent voices reached for this sound, recycle the oldest playing voice (tail is already fading)
    if (count >= Impl::kMaxConcurrentVoicesPerSound)
    {
        for (auto it = mp_impl->sfxPool.begin(); it != mp_impl->sfxPool.end(); ++it)
        {
            if (it->soundId == soundId && it->sound && it->sound->getStatus() == sf::SoundSource::Status::Playing)
            {
                it->sound->stop();
                mp_impl->sfxPool.erase(it);
                if (totalActive > 0) --totalActive;
                break;
            }
        }
    }

    // Global voice limiter: keep max active voices <= 16 by recycling the oldest voice
    while (totalActive >= 16 && !mp_impl->sfxPool.empty())
    {
        bool erased = false;
        for (auto it = mp_impl->sfxPool.begin(); it != mp_impl->sfxPool.end(); ++it)
        {
            if (it->sound && it->sound->getStatus() == sf::SoundSource::Status::Playing)
            {
                it->sound->stop();
                mp_impl->sfxPool.erase(it);
                if (totalActive > 0) --totalActive;
                erased = true;
                break;
            }
        }
        if (!erased) break;
    }

    if (mp_impl->sfxPool.size() > 32) return;

    mp_impl->lastTriggerTime[soundId] = now;
    mp_impl->lastAnySfxTime = now;

    // 3. Audio ducking on explosion / heavy SFX streaks
    if (mp_impl->duckingEnabled)
    {
        while (!mp_impl->recentSfxTriggers.empty() &&
               (now - mp_impl->recentSfxTriggers.front()) > Impl::kStreakWindow)
        {
            mp_impl->recentSfxTriggers.pop_front();
        }
        mp_impl->recentSfxTriggers.push_back(now);

        // Streak trigger: >= 4 triggers in streak window, or very loud blast with multiple active voices
        if (mp_impl->recentSfxTriggers.size() >= 4 || (volume >= 90.0f && totalActive >= 2))
        {
            TriggerDucking(0.35f, 0.6f);
        }
    }

    // Dynamic inverse-power headroom scaling prevents multi-voice clipping distortion
    float headroom = (totalActive > 0) ? (1.0f / std::sqrt(1.0f + static_cast<float>(totalActive) * 0.65f)) : 1.0f;
    const float baseVolume = std::clamp(volume, 0.0f, 100.0f) * headroom;
    float finalVolume = baseVolume * mp_impl->GetEffectiveSfxScale();
    float clampedPan = std::clamp(pan, -1.0f, 1.0f);

    auto soundPtr = std::make_unique<sf::Sound>(*buffer);
    soundPtr->setVolume(finalVolume);
    soundPtr->setPitch(pitch * mp_impl->temporalSfxMultiplier);
    soundPtr->setPan(clampedPan);
    soundPtr->play();
    mp_impl->sfxPool.push_back(SoundInstance{soundId, std::move(soundPtr), baseVolume});
}

void AudioMixer::StopSfx() const
{
    if (!mp_impl) return;
    for (auto& item : mp_impl->sfxPool)
    {
        if (item.sound)
        {
            item.sound->stop();
        }
    }
    mp_impl->sfxPool.clear();

    for (auto& [id, sound] : mp_impl->loopingSfx)
    {
        if (sound)
        {
            sound->stop();
        }
    }
    mp_impl->loopingSfx.clear();
    mp_impl->loopingBaseVolume.clear();

    mp_impl->lastTriggerTime.clear();
    mp_impl->recentSfxTriggers.clear();
}

void AudioMixer::PlayLoopingSfx(uint32_t soundId, float volume, float pitch) const
{
    if (!mp_impl) return;

    mp_impl->loopingBaseVolume[soundId] = volume;
    const float finalVolume = volume * mp_impl->GetEffectiveSfxScale();

    auto it = mp_impl->loopingSfx.find(soundId);
    if (it != mp_impl->loopingSfx.end() && it->second)
    {
        it->second->setVolume(finalVolume);
        it->second->setPitch(pitch * mp_impl->temporalSfxMultiplier);
        if (it->second->getStatus() != sf::SoundSource::Status::Playing)
        {
            it->second->play();
        }
        return;
    }

    sf::SoundBuffer* buffer = mp_impl->resourceManager.Get<sf::SoundBuffer>(soundId);
    if (!buffer) return;

    auto snd = std::make_unique<sf::Sound>(*buffer);
    snd->setLooping(true);
    snd->setVolume(finalVolume);
    snd->setPitch(pitch * mp_impl->temporalSfxMultiplier);
    snd->play();
    mp_impl->loopingSfx[soundId] = std::move(snd);
}

void AudioMixer::StopLoopingSfx(uint32_t soundId) const
{
    if (!mp_impl) return;
    mp_impl->loopingBaseVolume.erase(soundId);
    auto it = mp_impl->loopingSfx.find(soundId);
    if (it != mp_impl->loopingSfx.end())
    {
        if (it->second)
        {
            it->second->stop();
        }
        mp_impl->loopingSfx.erase(it);
    }
}

bool AudioMixer::IsLoopingSfxPlaying(uint32_t soundId) const
{
    if (!mp_impl) return false;
    auto it = mp_impl->loopingSfx.find(soundId);
    return (it != mp_impl->loopingSfx.end() && it->second && it->second->getStatus() == sf::SoundSource::Status::Playing);
}

void AudioMixer::PlayMusic(const std::string& filepath, float volume, bool loop) const
{
    if (!mp_impl) return;

    // If the exact same music is ALREADY playing, simply update volume and looping without interrupting
    if (mp_impl->activeTrack.music &&
        mp_impl->activeTrack.path == filepath &&
        mp_impl->activeTrack.music->getStatus() == sf::SoundSource::Status::Playing)
    {
        mp_impl->activeTrack.baseVolume = volume;
        mp_impl->activeTrack.currentVolume = volume;
        mp_impl->activeTrack.volumeTween.reset();
        mp_impl->activeTrack.isLooping = loop;
        mp_impl->activeTrack.music->setLooping(loop);
        mp_impl->activeTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(volume));
        return;
    }

    StopMusic();

    const std::string resolved = ResourceManager::ResolveFilePath(filepath);
    auto newMusic = std::make_unique<sf::Music>();
    bool opened = false;
    {
        std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
        opened = newMusic->openFromFile(resolved);
    }
    if (opened)
    {
        mp_impl->activeTrack.music = std::move(newMusic);
        mp_impl->activeTrack.path = filepath;
        mp_impl->activeTrack.baseVolume = volume;
        mp_impl->activeTrack.currentVolume = volume;
        mp_impl->activeTrack.volumeTween.reset();
        mp_impl->activeTrack.isLooping = loop;
        mp_impl->AttachEditModeFilter(*mp_impl->activeTrack.music);
        mp_impl->activeTrack.music->setLooping(loop);
        mp_impl->activeTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(volume));
        mp_impl->activeTrack.music->setPitch(mp_impl->currentMusicPitch);
        mp_impl->activeTrack.music->play();
    }
    else
    {
        std::cerr << "[AudioMixer] Warning: Failed to open music file \"" << filepath << "\".\n";
    }
}

void AudioMixer::FadeToMusic(const std::string& filepath, float fadeDuration, float volume, bool loop) const
{
    if (fadeDuration <= 0.05f)
    {
        PlayMusic(filepath, volume, loop);
        return;
    }

    TweenConfig<float> inConfig;
    inConfig.Start = 0.0f;
    inConfig.End = volume;
    inConfig.Duration = fadeDuration;
    inConfig.Ease = EasingFunctions::EasingType::EaseInOutSine;
    FadeToMusic(filepath, inConfig, loop);
}

void AudioMixer::FadeToMusic(const std::string& filepath, const TweenConfig<float>& inConfig, bool loop) const
{
    if (!mp_impl) return;

    // If the exact same music is ALREADY playing, adjust volume smoothly with TweenConfig
    if (mp_impl->activeTrack.music &&
        mp_impl->activeTrack.path == filepath &&
        mp_impl->activeTrack.music->getStatus() == sf::SoundSource::Status::Playing)
    {
        mp_impl->activeTrack.baseVolume = inConfig.End;
        mp_impl->activeTrack.isLooping = loop;
        mp_impl->activeTrack.music->setLooping(loop);

        // If already at the target volume, do not restart or tween to avoid micro-cuts
        if (std::abs(mp_impl->activeTrack.currentVolume - inConfig.End) < 0.5f)
        {
            mp_impl->activeTrack.currentVolume = inConfig.End;
            mp_impl->activeTrack.volumeTween.reset();
            return;
        }

        TweenConfig<float> config = inConfig;
        config.Start = mp_impl->activeTrack.currentVolume;
        config.Setter = [this](float vol) {
            if (mp_impl && mp_impl->activeTrack.music)
            {
                mp_impl->activeTrack.currentVolume = vol;
                mp_impl->activeTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(vol));
            }
        };
        mp_impl->activeTrack.volumeTween = std::make_unique<Tween<float>>(config);
        return;
    }

    // 1. Move currently active music to fadingTrack to crossfade it out using TweenConfig
    if (mp_impl->activeTrack.music)
    {
        std::unique_ptr<sf::Music> oldFading;
        {
            std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
            oldFading = std::move(mp_impl->fadingTrack.music);
        }
        if (oldFading)
        {
            oldFading->stop();
            std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
            oldFading.reset();
        }
        mp_impl->fadingTrack = std::move(mp_impl->activeTrack);
        mp_impl->activeTrack = MusicTrack{};

        if (mp_impl->fadingTrack.music &&
            mp_impl->fadingTrack.music->getStatus() == sf::SoundSource::Status::Playing)
        {
            TweenConfig<float> outConfig;
            outConfig.Start = mp_impl->fadingTrack.currentVolume;
            outConfig.End = 0.0f;
            outConfig.Duration = inConfig.Duration;
            outConfig.Ease = inConfig.Ease;
            outConfig.Setter = [this](float vol) {
                if (mp_impl && mp_impl->fadingTrack.music)
                {
                    mp_impl->fadingTrack.currentVolume = vol;
                    mp_impl->fadingTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(vol));
                }
            };
            mp_impl->fadingTrack.volumeTween = std::make_unique<Tween<float>>(outConfig);
        }
    }
    else
    {
        mp_impl->activeTrack = MusicTrack{};
    }

    // 2. Open and fade in new track using TweenConfig
    const std::string resolved = ResourceManager::ResolveFilePath(filepath);
    auto newMusic = std::make_unique<sf::Music>();
    bool opened = false;
    {
        std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
        opened = newMusic->openFromFile(resolved);
    }
    if (opened)
    {
        mp_impl->activeTrack.music = std::move(newMusic);
        mp_impl->activeTrack.path = filepath;
        mp_impl->activeTrack.baseVolume = inConfig.End;
        mp_impl->activeTrack.currentVolume = inConfig.Start;
        mp_impl->activeTrack.isLooping = loop;
        mp_impl->AttachEditModeFilter(*mp_impl->activeTrack.music);
        mp_impl->activeTrack.music->setLooping(loop);
        mp_impl->activeTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(inConfig.Start));
        mp_impl->activeTrack.music->setPitch(mp_impl->currentMusicPitch);
        mp_impl->activeTrack.music->play();

        TweenConfig<float> activeConfig = inConfig;
        activeConfig.Setter = [this](float vol) {
            if (mp_impl && mp_impl->activeTrack.music)
            {
                mp_impl->activeTrack.currentVolume = vol;
                mp_impl->activeTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(vol));
            }
        };
        mp_impl->activeTrack.volumeTween = std::make_unique<Tween<float>>(activeConfig);
    }
    else
    {
        std::cerr << "[AudioMixer] Warning: Failed to open music file \"" << filepath << "\".\n";
    }
}

void AudioMixer::FadeOutMusic(float fadeDuration) const
{
    if (fadeDuration <= 0.05f)
    {
        StopMusic();
        return;
    }

    TweenConfig<float> config;
    config.Start = mp_impl ? mp_impl->activeTrack.currentVolume : 100.0f;
    config.End = 0.0f;
    config.Duration = fadeDuration;
    config.Ease = EasingFunctions::EasingType::EaseInOutSine;
    FadeOutMusic(config);
}

void AudioMixer::FadeOutMusic(const TweenConfig<float>& config) const
{
    if (!mp_impl) return;

    if (!mp_impl->activeTrack.music ||
        mp_impl->activeTrack.music->getStatus() != sf::SoundSource::Status::Playing)
    {
        return;
    }

    if (config.Duration <= 0.05f)
    {
        StopMusic();
        return;
    }

    std::unique_ptr<sf::Music> oldFading;
    {
        std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
        oldFading = std::move(mp_impl->fadingTrack.music);
    }
    if (oldFading)
    {
        oldFading->stop();
        oldFading.reset();
    }

    mp_impl->fadingTrack = std::move(mp_impl->activeTrack);
    mp_impl->activeTrack = MusicTrack{};

    TweenConfig<float> outConfig = config;
    outConfig.Start = mp_impl->fadingTrack.currentVolume;
    outConfig.End = 0.0f;
    outConfig.Setter = [this](float vol) {
        if (mp_impl && mp_impl->fadingTrack.music)
        {
            mp_impl->fadingTrack.currentVolume = vol;
            mp_impl->fadingTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(vol));
        }
    };
    mp_impl->fadingTrack.volumeTween = std::make_unique<Tween<float>>(outConfig);
}

void AudioMixer::FadeMusicVolume(float targetVolume, float duration, EasingFunctions::EasingType ease) const
{
    if (!mp_impl || !mp_impl->activeTrack.music) return;
    if (mp_impl->activeTrack.music->getStatus() != sf::SoundSource::Status::Playing) return;

    TweenConfig<float> config;
    config.Start = mp_impl->activeTrack.currentVolume;
    config.End = targetVolume;
    config.Duration = duration;
    config.Ease = ease;
    config.Setter = [this](float vol) {
        if (mp_impl && mp_impl->activeTrack.music)
        {
            mp_impl->activeTrack.currentVolume = vol;
            mp_impl->activeTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(vol));
        }
    };
    mp_impl->activeTrack.volumeTween = std::make_unique<Tween<float>>(config);
}

void AudioMixer::StopMusic() const
{
    if (!mp_impl) return;

    std::unique_ptr<sf::Music> activeMusic;
    std::unique_ptr<sf::Music> fadingMusic;
    {
        std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
        activeMusic = std::move(mp_impl->activeTrack.music);
        mp_impl->activeTrack = MusicTrack{};

        fadingMusic = std::move(mp_impl->fadingTrack.music);
        mp_impl->fadingTrack = MusicTrack{};
    }

    if (activeMusic)
    {
        activeMusic->setVolume(0.0f);
        activeMusic->stop();
        std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
        activeMusic.reset();
    }
    if (fadingMusic)
    {
        fadingMusic->setVolume(0.0f);
        fadingMusic->stop();
        std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
        fadingMusic.reset();
    }
}

void AudioMixer::TriggerDucking(float duckAmount, float restoreDuration) const
{
    if (!mp_impl || !mp_impl->duckingEnabled) return;

    // Lower by 30-50% (default 0.40 = 40% reduction -> multiplier 0.60)
    float targetMultiplier = std::clamp(1.0f - duckAmount, 0.2f, 1.0f);
    mp_impl->duckingMultiplier = std::min(mp_impl->duckingMultiplier, targetMultiplier);
    mp_impl->duckingHoldTimer = 0.15f; // hold ducked while explosions continue
    mp_impl->duckingRestoreDuration = (restoreDuration > 0.0f) ? restoreDuration : 0.5f;

    if (mp_impl->activeTrack.music && mp_impl->activeTrack.music->getStatus() == sf::SoundSource::Status::Playing)
    {
        mp_impl->activeTrack.music->setVolume(mp_impl->GetEffectiveMusicVolume(mp_impl->activeTrack.currentVolume));
    }
}

void AudioMixer::SetDuckingEnabled(bool enabled) const
{
    if (!mp_impl) return;
    mp_impl->duckingEnabled = enabled;
    if (!enabled)
    {
        mp_impl->duckingMultiplier = 1.0f;
        mp_impl->duckingHoldTimer = 0.0f;
    }
}

bool AudioMixer::IsDuckingEnabled() const
{
    return mp_impl && mp_impl->duckingEnabled;
}

float AudioMixer::GetDuckingMultiplier() const
{
    return mp_impl ? mp_impl->duckingMultiplier : 1.0f;
}

void AudioMixer::SetMusicEditMode(bool enabled, float transitionDuration) const
{
    if (!mp_impl) return;
    mp_impl->editModeEnabled = enabled;
    mp_impl->editModeTargetMix = enabled ? 1.0f : 0.0f;
    if (transitionDuration <= 0.01f)
    {
        mp_impl->editModeMix = mp_impl->editModeTargetMix;
        if (mp_impl->filterState)
        {
            mp_impl->filterState->mix.store(mp_impl->editModeMix, std::memory_order_relaxed);
        }
        mp_impl->ReapplyMusicVolumes();
    }
    else
    {
        const float delta = std::abs(mp_impl->editModeTargetMix - mp_impl->editModeMix);
        mp_impl->editModeTransitionSpeed = (delta > 0.001f) ? (delta / transitionDuration) : (1.0f / transitionDuration);
    }
}

bool AudioMixer::IsMusicEditMode() const
{
    return mp_impl && mp_impl->editModeEnabled;
}

float AudioMixer::GetMusicEditModeMix() const
{
    return mp_impl ? mp_impl->editModeMix : 0.0f;
}

void AudioMixer::SetMasterVolume(float volume) const
{
    if (!mp_impl) return;
    mp_impl->masterVolume = std::clamp(volume, 0.0f, 100.0f);
    mp_impl->ReapplyMusicVolumes();
    mp_impl->ReapplySfxVolumes();
}

float AudioMixer::GetMasterVolume() const
{
    if (!mp_impl) return 100.0f;
    return mp_impl->masterVolume;
}

void AudioMixer::SetSfxVolume(float volume) const
{
    if (!mp_impl) return;
    mp_impl->sfxVolume = std::clamp(volume, 0.0f, 100.0f);
    mp_impl->ReapplySfxVolumes();
}

void AudioMixer::SetMusicVolume(float volume) const
{
    if (!mp_impl) return;
    mp_impl->musicVolume = std::clamp(volume, 0.0f, 100.0f);
    mp_impl->ReapplyMusicVolumes();
}

float AudioMixer::GetMusicLevel() const
{
    if (!mp_impl || !mp_impl->activeTrack.music) return 0.0f;
    return mp_impl->activeTrack.currentVolume;
}

float AudioMixer::GetEffectiveMusicGain() const
{
    if (!mp_impl) return 0.0f;
    return mp_impl->GetEffectiveMusicVolume(mp_impl->activeTrack.music ? mp_impl->activeTrack.currentVolume : kNominalMusicLevel);
}

void AudioMixer::StopAll() const
{
    StopSfx();
    StopMusic();
}

void AudioMixer::PauseMusic() const
{
    if (!mp_impl) return;
    mp_impl->isMusicPaused = true;
    for (MusicTrack* track : {&mp_impl->activeTrack, &mp_impl->fadingTrack})
    {
        if (track->music && track->music->getStatus() == sf::SoundSource::Status::Playing)
        {
            track->music->pause();
        }
    }
}

void AudioMixer::ResumeMusic() const
{
    if (!mp_impl) return;
    mp_impl->isMusicPaused = false;
    mp_impl->duckingHoldTimer = 0.0f;
    mp_impl->duckingMultiplier = 1.0f;
    for (MusicTrack* track : {&mp_impl->activeTrack, &mp_impl->fadingTrack})
    {
        if (track->music && track->music->getStatus() == sf::SoundSource::Status::Paused)
        {
            track->music->play();
        }
    }
    mp_impl->ReapplyMusicVolumes();
    mp_impl->ReapplySfxVolumes();
}

bool AudioMixer::IsMusicPaused() const
{
    if (!mp_impl) return false;
    if (mp_impl->activeTrack.music && mp_impl->activeTrack.music->getStatus() == sf::SoundSource::Status::Paused)
    {
        return true;
    }
    return mp_impl->isMusicPaused;
}

bool AudioMixer::IsMusicPlaying() const
{
    if (!mp_impl) return false;
    if (mp_impl->activeTrack.music && mp_impl->activeTrack.music->getStatus() == sf::SoundSource::Status::Playing)
        return true;
    if (mp_impl->fadingTrack.music && mp_impl->fadingTrack.music->getStatus() == sf::SoundSource::Status::Playing)
        return true;
    return false;
}

const std::string& AudioMixer::GetCurrentMusicPath() const
{
    static const std::string kEmpty;
    if (!mp_impl) return kEmpty;
    return mp_impl->activeTrack.path;
}

float AudioMixer::GetMusicTimeRemaining() const
{
    if (!mp_impl || !mp_impl->activeTrack.music) return -1.0f;
    if (mp_impl->activeTrack.music->getStatus() != sf::SoundSource::Status::Playing) return -1.0f;
    if (mp_impl->activeTrack.isLooping) return 999999.0f;

    float dur = mp_impl->activeTrack.music->getDuration().asSeconds();
    float offset = mp_impl->activeTrack.music->getPlayingOffset().asSeconds();
    return std::max(0.0f, dur - offset);
}

void AudioMixer::SetMusicLooping(bool loop) const
{
    if (!mp_impl) return;
    mp_impl->activeTrack.isLooping = loop;
    if (mp_impl->activeTrack.music)
    {
        mp_impl->activeTrack.music->setLooping(loop);
    }
}

bool AudioMixer::IsMusicLooping() const
{
    if (!mp_impl) return false;
    return mp_impl->activeTrack.isLooping;
}

float AudioMixer::GetSfxVolume() const
{
    if (!mp_impl) return 0.0f;
    return mp_impl->sfxVolume;
}

float AudioMixer::GetMusicVolume() const
{
    if (!mp_impl) return 0.0f;
    return mp_impl->musicVolume;
}

std::vector<std::string> AudioMixer::GetAvailableAudioDevices() const
{
    std::lock_guard<std::mutex> lock(s_deviceCache.mutex);
    s_deviceCache.Refresh(false);
    return s_deviceCache.devices;
}

std::string AudioMixer::GetCurrentAudioDevice() const
{
    auto dev = sf::PlaybackDevice::getDevice();
    return dev.value_or("Default Device");
}

bool AudioMixer::SetAudioDevice(const std::string& name) const
{
    std::string targetDevice = name;
    std::string resolvedTarget;

    {
        std::lock_guard<std::mutex> lock(s_deviceCache.mutex);
        s_deviceCache.Refresh(false);

        if (targetDevice.empty() || targetDevice == "Default Device" || targetDevice == "< DEFAULT DEVICE >")
        {
            resolvedTarget = s_deviceCache.defaultDevice.value_or("");
        }
        else
        {
            resolvedTarget = targetDevice;
        }

        auto currentDev = sf::PlaybackDevice::getDevice();
        // Check if already playing on this exact device
        if (currentDev.has_value() && !resolvedTarget.empty() && currentDev.value() == resolvedTarget)
        {
            return true;
        }
        // If no explicit device is bound and target matches default, already active
        if (!currentDev.has_value() && s_deviceCache.defaultDevice.has_value() && resolvedTarget == s_deviceCache.defaultDevice.value())
        {
            return true;
        }

        if (resolvedTarget.empty())
        {
            return true;
        }

        // Check if device is in available devices list
        auto it = std::find(s_deviceCache.devices.begin(), s_deviceCache.devices.end(), resolvedTarget);
        if (it == s_deviceCache.devices.end())
        {
            // Force refresh once in case a new device was just connected
            s_deviceCache.Refresh(true);
            it = std::find(s_deviceCache.devices.begin(), s_deviceCache.devices.end(), resolvedTarget);
            if (it == s_deviceCache.devices.end())
            {
                return false;
            }
        }
    }

    try
    {
        bool wasPlaying = false;
        sf::Time savedOffset = sf::Time::Zero;
        if (mp_impl && mp_impl->activeTrack.music)
        {
            wasPlaying = (mp_impl->activeTrack.music->getStatus() == sf::SoundSource::Status::Playing);
            if (wasPlaying)
            {
                savedOffset = mp_impl->activeTrack.music->getPlayingOffset();
            }
        }

        bool ok = false;
        {
            std::lock_guard<std::mutex> aLock(ResourceManager::GetAudioDecodeMutex());
            ok = sf::PlaybackDevice::setDevice(resolvedTarget);
        }

        // SFML 3 automatically migrates SoundSource instances upon device reinitialization.
        // As a safeguard, ensure active music continues playing smoothly if it was playing.
        if (ok && wasPlaying && mp_impl && mp_impl->activeTrack.music)
        {
            if (mp_impl->activeTrack.music->getStatus() != sf::SoundSource::Status::Playing)
            {
                mp_impl->activeTrack.music->setPlayingOffset(savedOffset);
                mp_impl->activeTrack.music->play();
            }
        }

        return ok;
    }
    catch (const std::exception& e)
    {
        std::cerr << "[AudioMixer] Exception in SetAudioDevice: " << e.what() << std::endl;
        return false;
    }
    catch (...)
    {
        std::cerr << "[AudioMixer] Unknown exception in SetAudioDevice." << std::endl;
        return false;
    }
}

void AudioMixer::SetMusicPitch(float pitch) const
{
    if (!mp_impl) return;
    mp_impl->targetMusicPitch = std::clamp(pitch, 0.1f, 3.0f);
    mp_impl->currentMusicPitch = mp_impl->targetMusicPitch;
    if (mp_impl->activeTrack.music)
    {
        mp_impl->activeTrack.music->setPitch(mp_impl->currentMusicPitch);
    }
    if (mp_impl->fadingTrack.music)
    {
        mp_impl->fadingTrack.music->setPitch(mp_impl->currentMusicPitch);
    }
}

void AudioMixer::FadeMusicPitch(float targetPitch, float duration) const
{
    if (!mp_impl) return;
    mp_impl->targetMusicPitch = std::clamp(targetPitch, 0.1f, 3.0f);
    if (duration <= 0.01f)
    {
        SetMusicPitch(targetPitch);
        return;
    }
    float delta = std::abs(mp_impl->targetMusicPitch - mp_impl->currentMusicPitch);
    mp_impl->pitchGlideSpeed = (delta > 0.0001f) ? (delta / duration) : 2.0f;
}

void AudioMixer::ResetMusicPitch(float duration) const
{
    FadeMusicPitch(1.0f, duration);
}

float AudioMixer::GetMusicPitch() const
{
    return mp_impl ? mp_impl->currentMusicPitch : 1.0f;
}

float AudioMixer::GetTargetMusicPitch() const
{
    return mp_impl ? mp_impl->targetMusicPitch : 1.0f;
}

void AudioMixer::SetTemporalSfxPitchMultiplier(float multiplier) const
{
    if (mp_impl)
    {
        mp_impl->temporalSfxMultiplier = std::clamp(multiplier, 0.1f, 3.0f);
    }
}

float AudioMixer::GetTemporalSfxPitchMultiplier() const
{
    return mp_impl ? mp_impl->temporalSfxMultiplier : 1.0f;
}