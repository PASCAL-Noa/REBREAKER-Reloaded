/**
 * @file SceneTransitionType.h
 * @brief Visual transition effects available when switching between scenes.
 */
#pragma once

/**
 * @enum SceneTransitionType
 * @ingroup Render
 * @brief Identifies the visual wipe or fade overlay rendered during a scene transition.
 */
enum class SceneTransitionType
{
    None,        ///< Instant cut without a transition overlay.
    FadeBlack,   ///< Fade out to solid black and fade back in.
    FadeWhite,   ///< Flash/fade through solid white.
    CrossFade,   ///< Smooth opacity blend between scenes.
    IrisWipe,    ///< Circular iris closing and reopening.
    CurtainWipe, ///< Vertical/horizontal theater curtain wipe.
    StaticSnow   ///< Retro CRT analog static snow noise burst.
};
