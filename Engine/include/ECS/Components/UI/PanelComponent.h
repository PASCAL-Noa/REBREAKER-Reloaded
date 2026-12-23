/**
 * @file PanelComponent.h
 * @brief Solid or textured rectangular UI panel background component.
 */
#pragma once
#include "Data/Color.h"
#include <cstdint>

/**
 * @struct PanelComponent
 * @ingroup UI
 * @brief Renders a colored or textured rectangular backdrop sized by its entity's @ref RectTransform.
 */
struct PanelComponent
{
    Color       Tint = Colors::White; ///< Fill or texture tint color.
    uint32_t    TextureId = 0;        ///< Optional texture handle (`0` renders a solid filled rectangle).
};
