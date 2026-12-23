/**
 * @file PostProcessParams.h
 * @brief Uniform parameter bundle passed to fullscreen post-processing shaders.
 */
#pragma once
#include "Data/Color.h"

/**
 * @struct PostProcessParams
 * @ingroup Render
 * @brief Configurable uniforms forwarded to the active post-process shader in @ref Renderer::EndDraw.
 */
struct PostProcessParams
{
    float ChromaticAberration = 0.005f;        ///< Radial RGB channel separation strength.
    float VignetteIntensity = 0.25f;           ///< Edge darkening vignette intensity in `[0, 1]`.
    Color VignetteColor{0, 0, 0, 255};         ///< Vignette tint color.
    float FlashIntensity = 0.0f;               ///< Fullscreen additive flash overlay strength in `[0, 1]`.
    Color FlashColor{255, 255, 255, 255};      ///< Flash overlay tint color.
    float PreviewRect[4] = {0.0f, 0.0f, 0.0f, 0.0f}; ///< Optional normalized sub-viewport `(uMin, vMin, uMax, vMax)`.
    float GlitchIntensity = 0.0f;              ///< Digital distortion / tearing strength in `[0, 1]`.
    float ScanlineFlicker = 0.0f;              ///< CRT scanline flicker modulation intensity.
    float Time = 0.0f;                         ///< Elapsed shader animation time in seconds.
    float AlarmIntensity = 0.0f;               ///< Warning border pulse intensity in `[0, 1]`.
    Color AlarmColor{255, 25, 25, 255};        ///< Warning pulse color.
};
