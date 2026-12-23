/**
 * @file CanvasComponent.h
 * @brief Root visibility toggle component for a hierarchy of anchored UI widgets.
 */
#pragma once

/**
 * @struct CanvasComponent
 * @ingroup UI
 * @brief Marks an entity as a UI canvas root whose @ref IsEnabled flag gates update and rendering of all descendant UI elements.
 */
struct CanvasComponent
{
    bool    IsEnabled = true; ///< When `false`, hides and disables interaction for all child UI elements.
};
