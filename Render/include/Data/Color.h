/**
 * @file Color.h
 * @brief 32-bit RGBA color value type and standard CSS/X11 named color palette.
 */
#pragma once
#include <algorithm>
#include <cstdint>

/**
 * @struct Color
 * @ingroup Render
 * @brief Lightweight 8-bit-per-channel RGBA color representation with alpha and interpolation helpers.
 */
struct Color
{
    uint8_t r = 255; ///< Red channel in `[0, 255]`.
    uint8_t g = 255; ///< Green channel in `[0, 255]`.
    uint8_t b = 255; ///< Blue channel in `[0, 255]`.
    uint8_t a = 255; ///< Alpha (opacity) channel in `[0, 255]`.

    /** @brief Defaulted component-wise equality comparison. @param other Color to compare against. @return `true` if all four channels match. */
    constexpr bool operator==(const Color& other) const = default;

    /**
     * @brief Returns a copy of this color with its alpha channel replaced.
     * @param alpha New alpha value in `[0, 255]`.
     * @return Modified @ref Color.
     */
    [[nodiscard]] constexpr Color WithAlpha(uint8_t alpha) const noexcept
    {
        return Color{r, g, b, alpha};
    }

    /**
     * @brief Returns a copy of this color with its alpha channel multiplied by @p factor.
     * @param factor Opacity multiplier clamped to `[0.0f, 1.0f]`.
     * @return Modified @ref Color.
     */
    [[nodiscard]] inline Color ScaleAlpha(float factor) const noexcept
    {
        const float clamped = std::clamp(factor, 0.0f, 1.0f);
        return Color{r, g, b, static_cast<uint8_t>(static_cast<float>(a) * clamped)};
    }

    /**
     * @brief Linearly interpolates between two colors.
     * @param from Starting color (`t = 0`).
     * @param to Destination color (`t = 1`).
     * @param t Interpolation factor clamped to `[0.0f, 1.0f]`.
     * @return Interpolated @ref Color.
     */
    [[nodiscard]] static inline Color Lerp(Color from, Color to, float t) noexcept
    {
        const float k = std::clamp(t, 0.0f, 1.0f);
        return Color{
            static_cast<uint8_t>(static_cast<float>(from.r) + static_cast<float>(to.r - from.r) * k),
            static_cast<uint8_t>(static_cast<float>(from.g) + static_cast<float>(to.g - from.g) * k),
            static_cast<uint8_t>(static_cast<float>(from.b) + static_cast<float>(to.b - from.b) * k),
            static_cast<uint8_t>(static_cast<float>(from.a) + static_cast<float>(to.a - from.a) * k)
        };
    }
};

/**
 * @namespace Colors
 * @ingroup Render
 * @brief Predefined compile-time RGBA color constants following the standard CSS/X11 color table.
 */
namespace Colors
{
    /**
     * @name Standard Named Colors
     * @{
     */
    /// @brief Predefined CSS/X11 named RGBA color constant.
    constexpr Color AliceBlue            { 240, 248, 255, 255 };
    constexpr Color AntiqueWhite         { 250, 235, 215, 255 };
    constexpr Color Aqua                 { 0,   255, 255, 255 };
    constexpr Color Aquamarine           { 127, 255, 212, 255 };
    constexpr Color Azure                { 240, 255, 255, 255 };
    constexpr Color Beige                { 245, 245, 220, 255 };
    constexpr Color Bisque               { 255, 228, 196, 255 };
    constexpr Color Black                { 0,   0,   0,   255 };
    constexpr Color BlanchedAlmond       { 255, 235, 205, 255 };
    constexpr Color Blue                 { 0,   0,   255, 255 };
    constexpr Color BlueViolet           { 138, 43,  226, 255 };
    constexpr Color Brown                { 165, 42,  42,  255 };
    constexpr Color BurlyWood            { 222, 184, 135, 255 };
    constexpr Color CadetBlue            { 95,  158, 160, 255 };
    constexpr Color Chartreuse           { 127, 255, 0,   255 };
    constexpr Color Chocolate            { 210, 105, 30,  255 };
    constexpr Color Coral                { 255, 127, 80,  255 };
    constexpr Color CornflowerBlue       { 100, 149, 237, 255 };
    constexpr Color Cornsilk             { 255, 248, 220, 255 };
    constexpr Color Crimson              { 220, 20,  60,  255 };
    constexpr Color Cyan                 { 0,   255, 255, 255 };
    constexpr Color DarkBlue             { 0,   0,   139, 255 };
    constexpr Color DarkCyan             { 0,   139, 139, 255 };
    constexpr Color DarkGoldenRod        { 184, 134, 11,  255 };
    constexpr Color DarkGray             { 169, 169, 169, 255 };
    constexpr Color DarkGrey             { 169, 169, 169, 255 };
    constexpr Color DarkGreen            { 0,   100, 0,   255 };
    constexpr Color DarkKhaki            { 189, 183, 107, 255 };
    constexpr Color DarkMagenta          { 139, 0,   139, 255 };
    constexpr Color DarkOliveGreen       { 85,  107, 47,  255 };
    constexpr Color DarkOrange           { 255, 140, 0,   255 };
    constexpr Color DarkOrchid           { 153, 50,  204, 255 };
    constexpr Color DarkRed              { 139, 0,   0,   255 };
    constexpr Color DarkSalmon           { 233, 150, 122, 255 };
    constexpr Color DarkSeaGreen         { 143, 188, 143, 255 };
    constexpr Color DarkSlateBlue        { 72,  61,  139, 255 };
    constexpr Color DarkSlateGray        { 47,  79,  79,  255 };
    constexpr Color DarkSlateGrey        { 47,  79,  79,  255 };
    constexpr Color DarkTurquoise        { 0,   206, 209, 255 };
    constexpr Color DarkViolet           { 148, 0,   211, 255 };
    constexpr Color DeepPink             { 255, 20,  147, 255 };
    constexpr Color DeepSkyBlue          { 0,   191, 255, 255 };
    constexpr Color DimGray              { 105, 105, 105, 255 };
    constexpr Color DimGrey              { 105, 105, 105, 255 };
    constexpr Color DodgerBlue           { 30,  144, 255, 255 };
    constexpr Color FireBrick            { 178, 34,  34,  255 };
    constexpr Color FloralWhite          { 255, 250, 240, 255 };
    constexpr Color ForestGreen          { 34,  139, 34,  255 };
    constexpr Color Fuchsia              { 255, 0,   255, 255 };
    constexpr Color Gainsboro            { 220, 220, 220, 255 };
    constexpr Color GhostWhite           { 248, 248, 255, 255 };
    constexpr Color Gold                 { 255, 215, 0,   255 };
    constexpr Color GoldenRod            { 218, 165, 32,  255 };
    constexpr Color Gray                 { 128, 128, 128, 255 };
    constexpr Color Grey                 { 128, 128, 128, 255 };
    constexpr Color Green                { 0,   128, 0,   255 };
    constexpr Color GreenYellow          { 173, 255, 47,  255 };
    constexpr Color HoneyDew             { 240, 255, 240, 255 };
    constexpr Color HotPink              { 255, 105, 180, 255 };
    constexpr Color IndianRed            { 205, 92,  92,  255 };
    constexpr Color Indigo               { 75,  0,   130, 255 };
    constexpr Color Ivory                { 255, 255, 240, 255 };
    constexpr Color Khaki                { 240, 230, 140, 255 };
    constexpr Color Lavender             { 230, 230, 250, 255 };
    constexpr Color LavenderBlush        { 255, 240, 245, 255 };
    constexpr Color LawnGreen            { 124, 252, 0,   255 };
    constexpr Color LemonChiffon         { 255, 250, 205, 255 };
    constexpr Color LightBlue            { 173, 216, 230, 255 };
    constexpr Color LightCoral           { 240, 128, 128, 255 };
    constexpr Color LightCyan            { 224, 255, 255, 255 };
    constexpr Color LightGoldenRodYellow { 250, 250, 210, 255 };
    constexpr Color LightGray            { 211, 211, 211, 255 };
    constexpr Color LightGrey            { 211, 211, 211, 255 };
    constexpr Color LightGreen           { 144, 238, 144, 255 };
    constexpr Color LightPink            { 255, 182, 193, 255 };
    constexpr Color LightSalmon          { 255, 160, 122, 255 };
    constexpr Color LightSeaGreen        { 32,  178, 170, 255 };
    constexpr Color LightSkyBlue         { 135, 206, 250, 255 };
    constexpr Color LightSlateGray       { 119, 136, 153, 255 };
    constexpr Color LightSlateGrey       { 119, 136, 153, 255 };
    constexpr Color LightSteelBlue       { 176, 196, 222, 255 };
    constexpr Color LightYellow          { 255, 255, 224, 255 };
    constexpr Color Lime                 { 0,   255, 0,   255 };
    constexpr Color LimeGreen            { 50,  205, 50,  255 };
    constexpr Color Linen                { 250, 240, 230, 255 };
    constexpr Color Magenta              { 255, 0,   255, 255 };
    constexpr Color Maroon               { 128, 0,   0,   255 };
    constexpr Color MediumAquaMarine     { 102, 205, 170, 255 };
    constexpr Color MediumBlue           { 0,   0,   205, 255 };
    constexpr Color MediumOrchid         { 186, 85,  211, 255 };
    constexpr Color MediumPurple         { 147, 112, 219, 255 };
    constexpr Color MediumSeaGreen       { 60,  179, 113, 255 };
    constexpr Color MediumSlateBlue      { 123, 104, 238, 255 };
    constexpr Color MediumSpringGreen    { 0,   250, 154, 255 };
    constexpr Color MediumTurquoise      { 72,  209, 204, 255 };
    constexpr Color MediumVioletRed      { 199, 21,  133, 255 };
    constexpr Color MidnightBlue         { 25,  25,  112, 255 };
    constexpr Color MintCream            { 245, 255, 250, 255 };
    constexpr Color MistyRose            { 255, 228, 225, 255 };
    constexpr Color Moccasin             { 255, 228, 181, 255 };
    constexpr Color NavajoWhite          { 255, 222, 173, 255 };
    constexpr Color Navy                 { 0,   0,   128, 255 };
    constexpr Color OldLace              { 253, 245, 230, 255 };
    constexpr Color Olive                { 128, 128, 0,   255 };
    constexpr Color OliveDrab            { 107, 142, 35,  255 };
    constexpr Color Orange               { 255, 165, 0,   255 };
    constexpr Color OrangeRed            { 255, 69,  0,   255 };
    constexpr Color Orchid               { 218, 112, 214, 255 };
    constexpr Color PaleGoldenRod        { 238, 232, 170, 255 };
    constexpr Color PaleGreen            { 152, 251, 152, 255 };
    constexpr Color PaleTurquoise        { 175, 238, 238, 255 };
    constexpr Color PaleVioletRed        { 219, 112, 147, 255 };
    constexpr Color PapayaWhip           { 255, 239, 213, 255 };
    constexpr Color PeachPuff            { 255, 218, 185, 255 };
    constexpr Color Peru                 { 205, 133, 63,  255 };
    constexpr Color Pink                 { 255, 192, 203, 255 };
    constexpr Color Plum                 { 221, 160, 221, 255 };
    constexpr Color PowderBlue           { 176, 224, 230, 255 };
    constexpr Color Purple               { 128, 0,   128, 255 };
    constexpr Color RebeccaPurple        { 102, 51,  153, 255 };
    constexpr Color Red                  { 255, 0,   0,   255 };
    constexpr Color RosyBrown            { 188, 143, 143, 255 };
    constexpr Color RoyalBlue            { 65,  105, 225, 255 };
    constexpr Color SaddleBrown          { 139, 69,  19,  255 };
    constexpr Color Salmon               { 250, 128, 114, 255 };
    constexpr Color SandyBrown           { 244, 164, 96,  255 };
    constexpr Color SeaGreen             { 46,  139, 87,  255 };
    constexpr Color SeaShell             { 255, 245, 238, 255 };
    constexpr Color Sienna               { 160, 82,  45,  255 };
    constexpr Color Silver               { 192, 192, 192, 255 };
    constexpr Color SkyBlue              { 135, 206, 235, 255 };
    constexpr Color SlateBlue            { 106, 90,  205, 255 };
    constexpr Color SlateGray            { 112, 128, 144, 255 };
    constexpr Color SlateGrey            { 112, 128, 144, 255 };
    constexpr Color Snow                 { 255, 250, 250, 255 };
    constexpr Color SpringGreen          { 0,   255, 127, 255 };
    constexpr Color SteelBlue            { 70,  130, 180, 255 };
    constexpr Color Tan                  { 210, 180, 140, 255 };
    constexpr Color Teal                 { 0,   128, 128, 255 };
    constexpr Color Thistle              { 216, 191, 216, 255 };
    constexpr Color Tomato               { 255, 99,  71,  255 };
    constexpr Color Turquoise            { 64,  224, 208, 255 };
    constexpr Color Violet               { 238, 130, 238, 255 };
    constexpr Color Wheat                { 245, 222, 179, 255 };
    constexpr Color White                { 255, 255, 255, 255 };
    constexpr Color WhiteSmoke           { 245, 245, 245, 255 };
    constexpr Color Yellow               { 255, 255, 0,   255 };
    constexpr Color YellowGreen          { 154, 205, 50,  255 };
    constexpr Color Transparent          { 0,   0,   0,   0 };
    /** @} */
}
