/**
 * @file AudioSystem.h
 * @brief ECS system dispatching @ref AudioSource playback requests to @ref AudioMixer.
 */
#pragma once
#include "ECS/System.h"

class AudioMixer;

/**
 * @class AudioSystem
 * @ingroup ECSSystems
 * @brief Processes entity @ref AudioSource components each tick and forwards SFX/music commands to @ref AudioMixer.
 */
class AudioSystem : public System
{
public:
    /**
     * @brief Constructs an audio system bound to @p registry and @p mixer.
     * @param registry Scene ECS registry.
     * @param mixer Active @ref AudioMixer instance.
     */
    AudioSystem(Registry& registry, AudioMixer& mixer);

    /** @brief Evaluates all @ref AudioSource components and fulfills play/stop requests. @param dt Frame delta time in seconds. */
    void OnUpdate(float dt) override;

private:
    AudioMixer& m_mixer;
};
