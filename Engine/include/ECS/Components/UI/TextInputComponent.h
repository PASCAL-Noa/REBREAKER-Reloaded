/**
 * @file TextInputComponent.h
 * @brief Editable single-line UI text field component handled by @ref UISystem.
 */
#pragma once
#include <string>
#include <functional>
#include "Data/Color.h"

/**
 * @struct TextInputComponent
 * @ingroup UI
 * @brief Interactive text box supporting click focus, placeholder display, character length limit, and Enter-key submission.
 */
struct TextInputComponent
{
    std::string Text = "";                          ///< Current user-entered string.
    std::string Placeholder = "";                   ///< Hint text rendered when @ref Text is empty.
    bool        IsFocused = false;                  ///< Whether keyboard input is currently directed to this field.
    Color       DefaultColor = Color{50, 50, 50, 255}; ///< Background color when unfocused.
    Color       FocusedColor = Color{80, 80, 80, 255}; ///< Background color when focused.
    Color       TextColor = Colors::White;          ///< Text fill color.
    std::function<void(const std::string&)> OnSubmit = nullptr; ///< Callback invoked when the user presses Enter.
    size_t      MaxLength = 20;                     ///< Maximum allowed character count.
    uint32_t    FontId = 0;                         ///< Loaded `sf::Font` resource handle.
    float       FontSize = 30.0f;                   ///< Character height in logical pixels.
};
