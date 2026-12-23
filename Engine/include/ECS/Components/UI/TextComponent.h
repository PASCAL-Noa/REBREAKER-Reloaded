/**
 * @file TextComponent.h
 * @brief UI text label rendering component with optional word wrapping and alignment.
 */
#pragma once
#include "Data/Color.h"
#include "Math/Vector2.h"
#include <string>
#include <cstdint>

/**
 * @struct TextComponent
 * @ingroup UI
 * @brief Renders a text label attached to a @ref RectTransform entity via @ref UISystem.
 */
struct TextComponent
{
    std::string Text = "";             ///< UTF-8 text string to display.
    uint32_t    FontId = 0;            ///< Loaded `sf::Font` resource handle.
    float       FontSize = 24.0f;      ///< Character height in logical pixels.
    Color       Tint = Colors::White;  ///< Text color.
    bool        TextCenter = true;     ///< When `true`, centers text on the widget; otherwise left-aligns.
    Vector2f    Offset = {0.0f, 0.0f}; ///< Pixel offset applied relative to the widget's resolved position.
    float       MaxWidth = 0.0f;       ///< Optional line-wrap width (`<= 0` disables automatic wrapping).
};
