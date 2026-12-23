/**
 * @file UISystem.h
 * @brief Static ECS UI layout, hit-testing, keyboard/gamepad focus navigation, and widget rendering system.
 */
#pragma once
#include "ECS/Registry.hpp"
#include "Core/GameContext.h"
#include "ECS/Components/Transform2D.h"
#include "Math/Vector2.h"
#include "ECS/Components/UI/RectTransform.h"

/**
 * @class UISystem
 * @ingroup UI
 * @brief Updates interactive UI widgets (buttons, dropdowns, text inputs) and renders anchored UI hierarchies in Z-order.
 */
class UISystem
{
public:
    /// @brief Default constructor.
    UISystem() = default;
    /// @brief Default destructor.
    ~UISystem() = default;

    /**
     * @brief Processes pointer hover/click, keyboard/gamepad menu navigation, dropdown scrolling, and text input editing.
     * @param dt Frame delta time in seconds.
     * @param registry Scene ECS registry containing UI entities.
     * @param context Shared engine context providing input, renderer, and audio.
     */
    static void OnUpdate(float dt, Registry& registry, const GameContext& context);

    /**
     * @brief Renders all enabled UI panels, buttons, sprites, text labels, and text inputs sorted by @ref RectTransform::ZOrder.
     * @param registry Scene ECS registry containing UI entities.
     * @param context Shared engine context providing the active @ref Renderer.
     */
    static void OnRender(Registry& registry, const GameContext& context);

    /**
     * @brief Resolves a UI widget's absolute logical screen coordinates from its @ref RectTransform anchor and parent hierarchy.
     * @param registry Scene ECS registry.
     * @param entity Widget entity handle.
     * @param transform Widget's @ref RectTransform.
     * @param viewSize Current logical viewport size from @ref Renderer::GetLogicalViewSize.
     * @return Resolved absolute logical screen coordinates.
     */
    static Vector2f GetAbsolutePosition(Registry& registry, Entity entity, const RectTransform& transform, const Vector2f& viewSize);

    /** @brief Enables or disables automatic keyboard/gamepad button focus cycling. @param enabled `true` to enable navigation. */
    static void SetNavigationEnabled(bool enabled);

    /** @brief Returns whether keyboard/gamepad UI navigation is currently enabled. @return `true` if enabled. */
    static bool IsNavigationEnabled();

    /** @brief Checks whether any @ref DropdownComponent list canvas is currently open. @param registry Scene ECS registry. @return `true` if at least one dropdown is open. */
    static bool HasOpenDropdown(Registry& registry);

    /** @brief Closes all currently open @ref DropdownComponent list canvases. @param registry Scene ECS registry. @return `true` if any open dropdown was closed. */
    static bool CloseOpenDropdowns(Registry& registry);

    /**
     * @brief Configures global default hover and click SFX handles played by buttons without custom sound IDs.
     * @param hoverSoundId Loaded sound buffer handle for hover cues (`0` = silent).
     * @param clickSoundId Loaded sound buffer handle for click cues (`0` = silent).
     */
    static void SetDefaultAudio(uint32_t hoverSoundId, uint32_t clickSoundId);

    /** @brief Returns the configured default UI hover sound handle. @return Sound resource ID. */
    static uint32_t GetDefaultHoverSound();

    /** @brief Returns the configured default UI click sound handle. @return Sound resource ID. */
    static uint32_t GetDefaultClickSound();

private:
    static bool IsPointInsideRect(const Vector2f& point, const Vector2f& rectPos, const Vector2f& rectSize);
    static bool IsParentEnabled(Registry& registry, Entity entity);

    static void UpdateButtons(Registry& registry, const GameContext& context, const Vector2f& logicalMousePos, const Vector2f& viewSize);
    static void UpdateDropdowns(Registry& registry, const GameContext& context, const Vector2f& logicalMousePos, const Vector2f& viewSize);

    static void RenderPanel(Registry& registry, const GameContext& context, Entity entity, const RectTransform& transform, Transform2D& drawTransform);
    static void RenderButton(Registry& registry, const GameContext& context, Entity entity, const RectTransform& transform, Transform2D& drawTransform);
    static void RenderSprite(Registry& registry, const GameContext& context, Entity entity, const RectTransform& transform, Transform2D& drawTransform);
    static void RenderText(Registry& registry, const GameContext& context, Entity entity, const Vector2f& absolutePos);
    static void RenderTextInput(Registry& registry, const GameContext& context, Entity entity, const RectTransform& transform, Transform2D& drawTransform, const Vector2f& absolutePos);
    static void UpdateTextInputs(Registry& registry, const GameContext& context, const Vector2f& logicalMousePos, const Vector2f& viewSize);
};
