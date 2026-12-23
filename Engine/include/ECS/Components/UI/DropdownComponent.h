/**
 * @file DropdownComponent.h
 * @brief Scrollable dropdown selection list component managed by @ref UISystem.
 */
#pragma once
#include "ECS/Entity.h"
#include <vector>
#include <string>
#include <functional>

/**
 * @struct DropdownComponent
 * @ingroup UI
 * @brief Tracks scrollable option labels, child button entities, scrollbar thumb, and selection callback for a dropdown menu.
 */
struct DropdownComponent
{
    int     ScrollOffset = 0;                                        ///< Index of the topmost visible option.
    int     MaxVisible = 5;                                          ///< Maximum number of visible option rows.
    std::vector<std::string>    Options;                             ///< Full list of selectable option strings.
    std::vector<Entity>     OptionButtons;                           ///< Pool of child button entities displaying visible options.
    Entity  HeadButton = NULL_ENTITY;                                ///< Parent toggle button that opens/closes this dropdown.
    std::function<void(int, std::string)>   OnSelect = nullptr;      ///< Callback invoked as `(optionIndex, optionLabel)` on selection.
    Entity  ScrollbarFill = NULL_ENTITY;                             ///< Optional visual scrollbar thumb entity.
};
