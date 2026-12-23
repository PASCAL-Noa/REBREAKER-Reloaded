/**
 * @file RectTransform.h
 * @brief Resolution-independent anchored 2D UI layout component.
 */
#pragma once
#include "Math/Vector2.h"
#include "ECS/Entity.h"

/**
 * @enum Anchor
 * @ingroup UI
 * @brief 9-point screen or parent-rect anchor origin for @ref RectTransform positioning.
 */
enum class Anchor
{
    TopLeft,      ///< Top-left corner.
    TopCenter,    ///< Top edge center.
    TopRight,     ///< Top-right corner.
    MiddleLeft,   ///< Left edge middle.
    Center,       ///< Exact center.
    MiddleRight,  ///< Right edge middle.
    BottomLeft,   ///< Bottom-left corner.
    BottomCenter, ///< Bottom edge center.
    BottomRight   ///< Bottom-right corner.
};

/**
 * @struct RectTransform
 * @ingroup UI
 * @brief Positions and sizes a UI widget relative to its @ref AnchorPoint and optional @ref Parent canvas/panel entity.
 */
struct RectTransform
{
    Vector2f    Position{0.0f, 0.0f};      ///< Offset in logical pixels relative to @ref AnchorPoint.
    Vector2f    Size{100.0f, 100.0f};      ///< Widget `(width, height)` in logical pixels.
    Anchor      AnchorPoint = Anchor::Center; ///< Anchor reference point within the viewport or parent rect.
    Entity      Parent = NULL_ENTITY;      ///< Optional parent entity (e.g., canvas or container panel).
    bool        IsActive = true;           ///< Toggles visibility and interaction for this widget.
    int         ZOrder = 0;                ///< Draw and hit-test priority (higher values render on top).
};
