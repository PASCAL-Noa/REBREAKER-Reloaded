/**
 * @file BlendMode.h
 * @brief Pixel blending modes supported by the 2D renderer.
 */

/**
 * @defgroup Render Render Module
 * @brief Windowing, 2D hardware-accelerated rendering, dynamic lighting, post-processing, and video playback.
 */
#pragma once

/**
 * @enum BlendMode
 * @ingroup Render
 * @brief Specifies how source pixels are composited onto the destination render target.
 */
enum class BlendMode
{
    Alpha,    ///< Standard alpha blending (`src * srcAlpha + dst * (1 - srcAlpha)`).
    Add,      ///< Additive blending ideal for lights, lasers, and glowing particles.
    Multiply  ///< Multiplicative blending used for lightmap compositing and shadows.
};
