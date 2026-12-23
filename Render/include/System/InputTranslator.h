/**
 * @file InputTranslator.h
 * @brief Translation helpers converting SFML keyboard and mouse enums into engine-agnostic input codes.
 */
#pragma once

#include <SFML/Window/Keyboard.hpp>
#include <SFML/Window/Mouse.hpp>
#include "Core/InputManager.h"

/**
 * @namespace InputTranslator
 * @ingroup Render
 * @brief Maps SFML backend key and mouse button enums onto @ref KeyCode and @ref MouseButton.
 */
namespace InputTranslator
{
    /**
     * @brief Converts an SFML keyboard key enum to an engine @ref KeyCode.
     * @param key SFML key code.
     * @return Corresponding engine @ref KeyCode, or @ref KeyCode::Count if unmapped.
     */
    KeyCode     TranslateKey(sf::Keyboard::Key key);

    /**
     * @brief Converts an SFML mouse button enum to an engine @ref MouseButton.
     * @param button SFML mouse button.
     * @return Corresponding engine @ref MouseButton, or @ref MouseButton::Count if unmapped.
     */
    MouseButton TranslateMouseButton(sf::Mouse::Button button);
}
