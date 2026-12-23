/**
 * @file Animation.h
 * @brief Sprite-sheet frame strip descriptor consumed by @ref AnimatorComponent and @ref AnimatorSystem.
 */
#pragma once
#include <string>

/**
 * @struct AnimationData
 * @ingroup ECSComponents
 * @brief Describes a uniform horizontal strip of animation frames inside a sprite sheet texture.
 */
struct AnimationData
{
    int     FrameWidth = 0;      ///< Width of a single frame in pixels.
    int     FrameHeight = 0;     ///< Height of a single frame in pixels.
    int     FrameCount = 1;      ///< Total number of sequential frames in the strip.
    float   FrameDuration = 0.1f;///< Seconds displayed per frame.
    int     StartX = 0;          ///< Top-left X pixel coordinate of frame 0 in the texture.
    int     StartY = 0;          ///< Top-left Y pixel coordinate of frame 0 in the texture.
    bool    Loop = true;         ///< Whether playback wraps back to frame 0 after the last frame.
};
