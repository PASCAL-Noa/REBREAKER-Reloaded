/**
 * @file Rect.h
 * @brief Integer axis-aligned rectangle primitive used for sprite-sheet texture sub-regions.
 */
#pragma once

/**
 * @struct IntRect
 * @ingroup Math
 * @brief Pixel-space integer rectangle defined by top-left origin `(Left, Top)` and dimensions `(Width, Height)`.
 */
struct IntRect
{
    int Left = 0;   ///< Left edge X coordinate in pixels.
    int Top = 0;    ///< Top edge Y coordinate in pixels.
    int Width = 0;  ///< Rectangle width in pixels.
    int Height = 0; ///< Rectangle height in pixels.

    /// @brief Constructs a zero-sized rectangle at `(0, 0)`.
    IntRect() = default;

    /**
     * @brief Constructs a rectangle with explicit origin and dimensions.
     * @param left Left edge X pixel coordinate.
     * @param top Top edge Y pixel coordinate.
     * @param width Width in pixels.
     * @param height Height in pixels.
     */
    IntRect(int left, int top, int width, int height)
        : Left(left), Top(top), Width(width), Height(height)
    {
    }
};
