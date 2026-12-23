/**
 * @file AnimatorComponent.h
 * @brief ECS component driving frame-based 2D sprite sheet playback.
 */

/**
 * @defgroup ECSComponents ECS Components
 * @ingroup ECS
 * @brief Plain-old-data and lightweight ECS components representing transforms, rendering, physics, audio, and UI.
 */
#pragma once

#include "Graphics/Animation.h"

/**
 * @struct AnimatorComponent
 * @ingroup ECSComponents
 * @brief Stores active sprite-sheet animation playback state updated by @ref AnimatorSystem.
 */
struct AnimatorComponent
{
    AnimationData   CurrentAnimation; ///< Currently playing animation clip definition.
    
    float   CurrentTime = 0.0f;       ///< Accumulated time on the current frame in seconds.
    int     CurrentFrame = 0;         ///< Zero-based frame index in `[0, AnimationData::FrameCount)`.
    bool    IsPlaying = false;        ///< Whether playback advances each tick.

    /**
     * @brief Starts playing a new @ref AnimationData clip from frame 0.
     * @param anim Animation clip definition to play.
     */
    void Play(const AnimationData& anim)
    {
        CurrentAnimation = anim;
        CurrentTime = 0.0f;
        CurrentFrame = 0;
        IsPlaying = true;
    }
};
