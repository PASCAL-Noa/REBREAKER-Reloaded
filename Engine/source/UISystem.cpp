#include "../include/ECS/Systems/UISystem.h"

#include "Core/InputManager.h"
#include "AudioMixer.h"
#include "ECS/Components/UI/CanvasComponent.h"

#include "ECS/Components/UI/ButtonComponent.h"
#include "ECS/Components/UI/DropdownComponent.h"
#include "ECS/Components/UI/PanelComponent.h"
#include "ECS/Components/UI/TextComponent.h"
#include "ECS/Components/UI/TextInputComponent.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/SpriteComponent.h"
#include "Graphics/Renderer.h"

Vector2f UISystem::GetAbsolutePosition(Registry& registry, Entity /*entity*/, const RectTransform& transform, const Vector2f& viewSize)
{
    Vector2f basePos{0.0f, 0.0f};

    if (transform.Parent != NULL_ENTITY && registry.HasComponent<RectTransform>(transform.Parent))
    {
        const auto& parentTransform = registry.GetComponent<RectTransform>(transform.Parent);
        basePos = GetAbsolutePosition(registry, transform.Parent, parentTransform, viewSize);

        // Anchor relative to parent
        switch (transform.AnchorPoint)
        {
            case Anchor::TopLeft: basePos.X -= parentTransform.Size.X / 2.0f; basePos.Y -= parentTransform.Size.Y / 2.0f; break;
            case Anchor::TopCenter: basePos.Y -= parentTransform.Size.Y / 2.0f; break;
            case Anchor::TopRight: basePos.X += parentTransform.Size.X / 2.0f; basePos.Y -= parentTransform.Size.Y / 2.0f; break;
            case Anchor::MiddleLeft: basePos.X -= parentTransform.Size.X / 2.0f; break;
            case Anchor::Center: break;
            case Anchor::MiddleRight: basePos.X += parentTransform.Size.X / 2.0f; break;
            case Anchor::BottomLeft: basePos.X -= parentTransform.Size.X / 2.0f; basePos.Y += parentTransform.Size.Y / 2.0f; break;
            case Anchor::BottomCenter: basePos.Y += parentTransform.Size.Y / 2.0f; break;
            case Anchor::BottomRight: basePos.X += parentTransform.Size.X / 2.0f; basePos.Y += parentTransform.Size.Y / 2.0f; break;
        }
    }
    else
    {
        // Anchor relative to screen
        switch (transform.AnchorPoint)
        {
            case Anchor::TopLeft: basePos = Vector2f{0.0f, 0.0f}; break;
            case Anchor::TopCenter: basePos = Vector2f{viewSize.X / 2.0f, 0.0f}; break;
            case Anchor::TopRight: basePos = Vector2f{viewSize.X, 0.0f}; break;
            case Anchor::MiddleLeft: basePos = Vector2f{0.0f, viewSize.Y / 2.0f}; break;
            case Anchor::Center: basePos = Vector2f{viewSize.X / 2.0f, viewSize.Y / 2.0f}; break;
            case Anchor::MiddleRight: basePos = Vector2f{viewSize.X, viewSize.Y / 2.0f}; break;
            case Anchor::BottomLeft: basePos = Vector2f{0.0f, viewSize.Y}; break;
            case Anchor::BottomCenter: basePos = Vector2f{viewSize.X / 2.0f, viewSize.Y}; break;
            case Anchor::BottomRight: basePos = Vector2f{viewSize.X, viewSize.Y}; break;
        }
    }

    return Vector2f{basePos.X + transform.Position.X, basePos.Y + transform.Position.Y};
}

bool UISystem::IsPointInsideRect(const Vector2f& point, const Vector2f& rectPos, const Vector2f& rectSize)
{
    float left = rectPos.X - rectSize.X / 2.0f;
    float right = rectPos.X + rectSize.X / 2.0f;
    float top = rectPos.Y - rectSize.Y / 2.0f;
    float bottom = rectPos.Y + rectSize.Y / 2.0f;

    return point.X >= left && point.X <= right && point.Y >= top && point.Y <= bottom;
}

bool UISystem::IsParentEnabled(Registry& registry, Entity entity)
{
    Entity canvasParent = entity;
    while (canvasParent != NULL_ENTITY)
    {
        if (registry.HasComponent<RectTransform>(canvasParent))
        {
            if (!registry.GetComponent<RectTransform>(canvasParent).IsActive)
                return false;
        }
        if (registry.HasComponent<CanvasComponent>(canvasParent))
        {
            if (!registry.GetComponent<CanvasComponent>(canvasParent).IsEnabled)
                return false;
            break;
        }
        if (registry.HasComponent<RectTransform>(canvasParent))
            canvasParent = registry.GetComponent<RectTransform>(canvasParent).Parent;
        else
            break;
    }
    return true;
}

namespace
{
    Entity s_focusedButton = NULL_ENTITY;
    Vector2f s_lastMousePos{-9999.0f, -9999.0f};
    bool s_usingGamepadOrNav = false;
    bool s_navigationEnabled = true;

    uint32_t s_defaultHoverSound = 0;
    uint32_t s_defaultClickSound = 0;

    struct ButtonCandidate
    {
        Entity entity = NULL_ENTITY;
        Vector2f pos{0.0f, 0.0f};
    };
}

void UISystem::SetDefaultAudio(uint32_t hoverSoundId, uint32_t clickSoundId)
{
    s_defaultHoverSound = hoverSoundId;
    s_defaultClickSound = clickSoundId;
}

uint32_t UISystem::GetDefaultHoverSound()
{
    return s_defaultHoverSound;
}

uint32_t UISystem::GetDefaultClickSound()
{
    return s_defaultClickSound;
}

void UISystem::SetNavigationEnabled(bool enabled)

{
    s_navigationEnabled = enabled;
    if (!enabled)
    {
        s_usingGamepadOrNav = false;
    }
}

bool UISystem::IsNavigationEnabled()
{
    return s_navigationEnabled;
}

bool UISystem::HasOpenDropdown(Registry& registry)
{
    bool anyOpen = false;
    registry.View<CanvasComponent, DropdownComponent>([&](const Entity, const CanvasComponent& canvas, const DropdownComponent&)
    {
        if (canvas.IsEnabled) anyOpen = true;
    });
    return anyOpen;
}

bool UISystem::CloseOpenDropdowns(Registry& registry)
{
    bool closedAny = false;
    registry.View<CanvasComponent, DropdownComponent>([&](const Entity, CanvasComponent& canvas, const DropdownComponent&)
    {
        if (canvas.IsEnabled)
        {
            canvas.IsEnabled = false;
            closedAny = true;
        }
    });
    return closedAny;
}

void UISystem::UpdateButtons(Registry& registry, const GameContext& context, const Vector2f& logicalMousePos, const Vector2f& viewSize)
{
    const bool isLeftMouseDown = s_navigationEnabled && context.Input.IsMouseButtonDown(MouseButton::Left);
    const bool isLeftMousePress = s_navigationEnabled && context.Input.IsMouseButtonPress(MouseButton::Left);
    const bool isLeftMouseRelease = s_navigationEnabled && context.Input.IsMouseButtonRelease(MouseButton::Left);

    const bool navUp = s_navigationEnabled && context.Input.IsMenuUpTriggered();
    const bool navDown = s_navigationEnabled && context.Input.IsMenuDownTriggered();
    const bool navLeft = s_navigationEnabled && context.Input.IsMenuLeftTriggered();
    const bool navRight = s_navigationEnabled && context.Input.IsMenuRightTriggered();
    const bool navSelect = s_navigationEnabled && context.Input.IsMenuSelectTriggered();

    // Mouse movement detection switches back to mouse mode
    float mouseDelta = std::abs(logicalMousePos.X - s_lastMousePos.X) + std::abs(logicalMousePos.Y - s_lastMousePos.Y);
    if (mouseDelta > 2.0f || isLeftMousePress || isLeftMouseDown)
    {
        s_usingGamepadOrNav = false;
        s_lastMousePos = logicalMousePos;
    }

    if (s_navigationEnabled && (navUp || navDown || navLeft || navRight || navSelect))
    {
        s_usingGamepadOrNav = true;
    }

    // Check whether a dropdown popup is currently open; if so, scope keyboard/gamepad navigation to its options
    Entity openDropdownEntity = NULL_ENTITY;
    registry.View<CanvasComponent, DropdownComponent>([&](const Entity entity, const CanvasComponent& canvas, const DropdownComponent&)
    {
        if (canvas.IsEnabled)
        {
            openDropdownEntity = entity;
        }
    });

    // Collect all active buttons
    std::vector<ButtonCandidate> candidates;
    if (s_usingGamepadOrNav && openDropdownEntity != NULL_ENTITY && registry.HasComponent<DropdownComponent>(openDropdownEntity))
    {
        auto& dd = registry.GetComponent<DropdownComponent>(openDropdownEntity);
        for (Entity optBtn : dd.OptionButtons)
        {
            if (!registry.IsAlive(optBtn) || !registry.HasComponent<RectTransform>(optBtn) || !registry.HasComponent<ButtonComponent>(optBtn))
                continue;
            const auto& transform = registry.GetComponent<RectTransform>(optBtn);
            if (!transform.IsActive) continue;
            candidates.push_back({optBtn, GetAbsolutePosition(registry, optBtn, transform, viewSize)});
        }
    }
    else
    {
        registry.View<RectTransform, ButtonComponent>([&](const Entity entity, const RectTransform& transform, ButtonComponent& button)
        {
            if (button.IgnoreMenuNavigation) return;
            if (!transform.IsActive || !IsParentEnabled(registry, transform.Parent)) return;
            if (!button.OnClick && !button.OnHoverEnter) return;

            Vector2f absolutePos = GetAbsolutePosition(registry, entity, transform, viewSize);
            candidates.push_back({entity, absolutePos});
        });
    }

    std::function<void()> onClickToCall = nullptr;
    Entity clickedEntity = NULL_ENTITY;


    if (s_usingGamepadOrNav)
    {
        if (candidates.empty())
        {
            s_focusedButton = NULL_ENTITY;
        }
        else
        {
            // Verify current focus is still in candidate list
            bool focusValid = false;
            Vector2f currPos{0.0f, 0.0f};
            for (const auto& c : candidates)
            {
                if (c.entity == s_focusedButton)
                {
                    focusValid = true;
                    currPos = c.pos;
                    break;
                }
            }

            if (!focusValid)
            {
                s_focusedButton = candidates.front().entity;
                currPos = candidates.front().pos;
            }

            if (navUp || navDown || navLeft || navRight)
            {
                // Auto-scroll an open dropdown when stepping past its visible top/bottom edges
                bool scrolledDropdown = false;
                if (openDropdownEntity != NULL_ENTITY && (navUp || navDown) &&
                    registry.HasComponent<DropdownComponent>(openDropdownEntity) &&
                    registry.HasComponent<RectTransform>(openDropdownEntity))
                {
                    auto& dd = registry.GetComponent<DropdownComponent>(openDropdownEntity);
                    if (dd.Options.size() > static_cast<size_t>(dd.MaxVisible) && !dd.OptionButtons.empty())
                    {
                        const int maxScroll = static_cast<int>(dd.Options.size()) - dd.MaxVisible;
                        int scrollDelta = 0;
                        if (navUp && s_focusedButton == dd.OptionButtons.front() && dd.ScrollOffset > 0)
                        {
                            scrollDelta = -1;
                        }
                        else if (navDown && s_focusedButton == dd.OptionButtons.back() && dd.ScrollOffset < maxScroll)
                        {
                            scrollDelta = 1;
                        }

                        if (scrollDelta != 0)
                        {
                            dd.ScrollOffset = std::clamp(dd.ScrollOffset + scrollDelta, 0, maxScroll);
                            for (size_t i = 0; i < dd.OptionButtons.size(); ++i)
                            {
                                const int index = dd.ScrollOffset + static_cast<int>(i);
                                const Entity btnEntity = dd.OptionButtons[i];
                                if (index < static_cast<int>(dd.Options.size()))
                                {
                                    registry.GetComponent<TextComponent>(btnEntity).Text = dd.Options[static_cast<size_t>(index)];
                                    auto optionText = dd.Options[static_cast<size_t>(index)];
                                    auto onSelect = dd.OnSelect;
                                    auto headBtn = dd.HeadButton;
                                    const Entity ddEntity = openDropdownEntity;
                                    registry.GetComponent<ButtonComponent>(btnEntity).OnClick = [&registry, headBtn, ddEntity, onSelect, index, optionText]() {
                                        if (onSelect) onSelect(index, optionText);
                                        if (registry.HasComponent<TextComponent>(headBtn))
                                        {
                                            registry.GetComponent<TextComponent>(headBtn).Text = optionText;
                                        }
                                        registry.GetComponent<CanvasComponent>(ddEntity).IsEnabled = false;
                                    };
                                }
                            }
                            if (dd.ScrollbarFill != NULL_ENTITY && registry.HasComponent<RectTransform>(dd.ScrollbarFill))
                            {
                                const auto& ddTransform = registry.GetComponent<RectTransform>(openDropdownEntity);
                                auto& fillTransform = registry.GetComponent<RectTransform>(dd.ScrollbarFill);
                                const float scrollableSpace = ddTransform.Size.Y - fillTransform.Size.Y;
                                const float scrollRatio = static_cast<float>(dd.ScrollOffset) / static_cast<float>(maxScroll);
                                fillTransform.Position.Y = (fillTransform.Size.Y * 0.5f) + (scrollRatio * scrollableSpace);
                            }
                            scrolledDropdown = true;
                        }
                    }
                }

                Entity bestCandidate = s_focusedButton;
                float bestScore = 1e9f;

                if (scrolledDropdown)
                {
                    // Keep focus pinned to edge button after scrolling list underneath it
                }
                else if (navUp)
                {
                    // Look for candidates above current (Y < currPos.Y - 5)
                    for (const auto& c : candidates)
                    {
                        if (c.entity == s_focusedButton) continue;
                        float dy = c.pos.Y - currPos.Y;
                        float dx = c.pos.X - currPos.X;
                        if (dy < -5.0f)
                        {
                            float score = (-dy) + 1.5f * std::abs(dx);
                            if (score < bestScore)
                            {
                                bestScore = score;
                                bestCandidate = c.entity;
                            }
                        }
                    }
                    // Wrap to bottom-most if none found above
                    if (bestCandidate == s_focusedButton)
                    {
                        float maxY = -1e9f;
                        for (const auto& c : candidates)
                        {
                            if (c.pos.Y > maxY)
                            {
                                maxY = c.pos.Y;
                                bestCandidate = c.entity;
                            }
                        }
                    }
                }
                else if (navDown)
                {
                    // Look for candidates below current (Y > currPos.Y + 5)
                    for (const auto& c : candidates)
                    {
                        if (c.entity == s_focusedButton) continue;
                        float dy = c.pos.Y - currPos.Y;
                        float dx = c.pos.X - currPos.X;
                        if (dy > 5.0f)
                        {
                            float score = dy + 1.5f * std::abs(dx);
                            if (score < bestScore)
                            {
                                bestScore = score;
                                bestCandidate = c.entity;
                            }
                        }
                    }
                    // Wrap to top-most if none found below
                    if (bestCandidate == s_focusedButton)
                    {
                        float minY = 1e9f;
                        for (const auto& c : candidates)
                        {
                            if (c.pos.Y < minY)
                            {
                                minY = c.pos.Y;
                                bestCandidate = c.entity;
                            }
                        }
                    }
                }
                else if (navLeft)
                {
                    // Look for candidates to the left (X < currPos.X - 5)
                    for (const auto& c : candidates)
                    {
                        if (c.entity == s_focusedButton) continue;
                        float dx = c.pos.X - currPos.X;
                        float dy = c.pos.Y - currPos.Y;
                        if (dx < -5.0f)
                        {
                            float score = (-dx) + 1.5f * std::abs(dy);
                            if (score < bestScore)
                            {
                                bestScore = score;
                                bestCandidate = c.entity;
                            }
                        }
                    }
                    // Wrap to right-most
                    if (bestCandidate == s_focusedButton)
                    {
                        float maxX = -1e9f;
                        for (const auto& c : candidates)
                        {
                            if (c.pos.X > maxX)
                            {
                                maxX = c.pos.X;
                                bestCandidate = c.entity;
                            }
                        }
                    }
                }
                else if (navRight)
                {
                    // Look for candidates to the right (X > currPos.X + 5)
                    for (const auto& c : candidates)
                    {
                        if (c.entity == s_focusedButton) continue;
                        float dx = c.pos.X - currPos.X;
                        float dy = c.pos.Y - currPos.Y;
                        if (dx > 5.0f)
                        {
                            float score = dx + 1.5f * std::abs(dy);
                            if (score < bestScore)
                            {
                                bestScore = score;
                                bestCandidate = c.entity;
                            }
                        }
                    }
                    // Wrap to left-most
                    if (bestCandidate == s_focusedButton)
                    {
                        float minX = 1e9f;
                        for (const auto& c : candidates)
                        {
                            if (c.pos.X < minX)
                            {
                                minX = c.pos.X;
                                bestCandidate = c.entity;
                            }
                        }
                    }
                }

                s_focusedButton = bestCandidate;
            }

            // Apply focus states to all candidates
            for (const auto& c : candidates)
            {
                if (!registry.HasComponent<ButtonComponent>(c.entity)) continue;
                auto& button = registry.GetComponent<ButtonComponent>(c.entity);
                if (c.entity == s_focusedButton)
                {
                    if (button.State != ButtonState::Hovered)
                    {
                        if (button.OnHoverEnter) button.OnHoverEnter();
                        if (!button.SuppressUniversalSfx)
                        {
                            uint32_t snd = button.HoverSoundId != 0 ? button.HoverSoundId : s_defaultHoverSound;
                            if (snd != 0) context.Audio.PlaySfx(snd, 24.0f, 1.0f);
                        }
                    }
                    button.State = ButtonState::Hovered;

                    if (navSelect)
                    {
                        button.State = ButtonState::Pressed;
                        clickedEntity = c.entity;
                        onClickToCall = button.OnClick;
                    }
                }
                else
                {
                    if (button.State == ButtonState::Hovered && button.OnHoverExit)
                    {
                        button.OnHoverExit();
                    }
                    button.State = ButtonState::Normal;
                }
            }
        }
    }
    else
    {
        // Mouse mode
        struct ButtonHitItem
        {
            Entity entity;
            int zOrder;
            int depth;
            uint32_t entityId;
        };
        std::vector<ButtonHitItem> hitList;

        registry.View<RectTransform, ButtonComponent>([&](const Entity entity, const RectTransform& transform, ButtonComponent& button)
        {
            if (!transform.IsActive || !IsParentEnabled(registry, transform.Parent))
            {
                button.State = ButtonState::Normal;
                return;
            }

            Vector2f absolutePos = GetAbsolutePosition(registry, entity, transform, viewSize);
            bool isHovered = IsPointInsideRect(logicalMousePos, absolutePos, transform.Size);

            if (isHovered)
            {
                int depth = 0;
                Entity curr = transform.Parent;
                while (curr != NULL_ENTITY && registry.HasComponent<RectTransform>(curr))
                {
                    depth++;
                    curr = registry.GetComponent<RectTransform>(curr).Parent;
                    if (depth > 64) break;
                }
                hitList.push_back(ButtonHitItem{
                    .entity = entity,
                    .zOrder = transform.ZOrder,
                    .depth = depth,
                    .entityId = static_cast<uint32_t>(entity)
                });
            }
            else
            {
                if (button.State == ButtonState::Hovered && button.OnHoverExit)
                {
                    button.OnHoverExit();
                }
                button.State = ButtonState::Normal;
            }
        });

        Entity topHovered = NULL_ENTITY;
        if (!hitList.empty())
        {
            std::stable_sort(hitList.begin(), hitList.end(), [](const ButtonHitItem& a, const ButtonHitItem& b) {
                if (a.zOrder != b.zOrder) return a.zOrder > b.zOrder;
                if (a.depth != b.depth) return a.depth > b.depth;
                return a.entityId > b.entityId;
            });
            topHovered = hitList.front().entity;
        }

        for (const auto& item : hitList)
        {
            auto& button = registry.GetComponent<ButtonComponent>(item.entity);
            if (item.entity == topHovered)
            {
                s_focusedButton = topHovered;
                if (isLeftMousePress)
                {
                    button.State = ButtonState::Pressed;
                }
                else if (isLeftMouseRelease && button.State == ButtonState::Pressed)
                {
                    button.State = ButtonState::Hovered;
                    clickedEntity = topHovered;
                    onClickToCall = button.OnClick;
                }
                else if (!isLeftMouseDown && button.State != ButtonState::Hovered)
                {
                    button.State = ButtonState::Hovered;
                    if (button.OnHoverEnter) button.OnHoverEnter();
                    if (!button.SuppressUniversalSfx)
                    {
                        uint32_t snd = button.HoverSoundId != 0 ? button.HoverSoundId : s_defaultHoverSound;
                        if (snd != 0) context.Audio.PlaySfx(snd, 24.0f, 1.0f);
                    }
                }
            }
            else
            {
                if (button.State == ButtonState::Hovered && button.OnHoverExit)
                {
                    button.OnHoverExit();
                }
                button.State = ButtonState::Normal;
            }
        }
    }

    if (clickedEntity != NULL_ENTITY && registry.HasComponent<ButtonComponent>(clickedEntity))
    {
        const auto& btn = registry.GetComponent<ButtonComponent>(clickedEntity);
        if (!btn.SuppressUniversalSfx)
        {
            uint32_t snd = btn.ClickSoundId != 0 ? btn.ClickSoundId : s_defaultClickSound;
            if (snd != 0) context.Audio.PlaySfx(snd, 32.0f, 1.0f);
        }
    }

    if (onClickToCall)
    {
        onClickToCall();
    }

}

void UISystem::UpdateDropdowns(Registry& registry, const GameContext& context, const Vector2f& logicalMousePos, const Vector2f& viewSize)
{
    float wheelDelta = context.Input.GetMouseWheelDelta();
    const bool rsUp = context.Input.IsGamepadRightStickUpTriggered();
    const bool rsDown = context.Input.IsGamepadRightStickDownTriggered();
    if (wheelDelta == 0.0f && !rsUp && !rsDown) return;

    registry.View<RectTransform, CanvasComponent, DropdownComponent>([&](const Entity entity, const RectTransform& transform, CanvasComponent& canvas, DropdownComponent& dropdown)
    {
        if (!canvas.IsEnabled) return;

        Vector2f absolutePos = GetAbsolutePosition(registry, entity, transform, viewSize);
        bool isHovered = IsPointInsideRect(logicalMousePos, absolutePos, transform.Size);

        if ((isHovered || rsUp || rsDown) && dropdown.Options.size() > static_cast<size_t>(dropdown.MaxVisible))
        {
            int maxScroll = static_cast<int>(dropdown.Options.size()) - dropdown.MaxVisible;
            
            if (wheelDelta > 0.0f || rsUp) dropdown.ScrollOffset--;
            if (wheelDelta < 0.0f || rsDown) dropdown.ScrollOffset++;

            if (dropdown.ScrollOffset < 0) dropdown.ScrollOffset = 0;
            if (dropdown.ScrollOffset > maxScroll) dropdown.ScrollOffset = maxScroll;

            for (size_t i = 0; i < dropdown.OptionButtons.size(); ++i)
            {
                int index = dropdown.ScrollOffset + static_cast<int>(i);
                Entity btnEntity = dropdown.OptionButtons[i];
                if (index < static_cast<int>(dropdown.Options.size()))
                {
                    registry.GetComponent<TextComponent>(btnEntity).Text = dropdown.Options[index];
                    auto optionText = dropdown.Options[index];
                    auto onSelect = dropdown.OnSelect;
                    auto headBtn = dropdown.HeadButton;
                    registry.GetComponent<ButtonComponent>(btnEntity).OnClick = [&registry, headBtn, entity, onSelect, index, optionText]() {
                        if (onSelect) onSelect(index, optionText);
                        if (registry.HasComponent<TextComponent>(headBtn)) {
                            registry.GetComponent<TextComponent>(headBtn).Text = optionText;
                        }
                        registry.GetComponent<CanvasComponent>(entity).IsEnabled = false;
                    };
                }
            }

            if (dropdown.ScrollbarFill != NULL_ENTITY && registry.HasComponent<RectTransform>(dropdown.ScrollbarFill))
            {
                auto& fillTransform = registry.GetComponent<RectTransform>(dropdown.ScrollbarFill);
                
                float totalTrackSpace = transform.Size.Y;
                float fillHeight = fillTransform.Size.Y;
                float scrollableSpace = totalTrackSpace - fillHeight;
                
                float scrollRatio = static_cast<float>(dropdown.ScrollOffset) / static_cast<float>(maxScroll);
                float newYPos = (fillHeight / 2.0f) + (scrollRatio * scrollableSpace);
                
                fillTransform.Position.Y = newYPos;
            }
        }
    });
}

void UISystem::OnUpdate(float /*dt*/, Registry& registry, const GameContext& context)
{
    auto [mouseX, mouseY] = context.Input.GetMousePosition();
    const Vector2f logicalMousePos{mouseX, mouseY};
    const Vector2f viewSize = context.Render.GetLogicalViewSize();

    UpdateButtons(registry, context, logicalMousePos, viewSize);
    UpdateDropdowns(registry, context, logicalMousePos, viewSize);
    UpdateTextInputs(registry, context, logicalMousePos, viewSize);
}

void UISystem::RenderPanel(Registry& registry, const GameContext& context, Entity entity, const RectTransform& transform, Transform2D& drawTransform)
{
    if (!registry.HasComponent<PanelComponent>(entity)) return;

    const auto& panel = registry.GetComponent<PanelComponent>(entity);
    Color tint = panel.Tint;
    uint32_t tex = panel.TextureId;

    if (tex != 0)
    {
        SpriteComponent sprite{tex};
        sprite.Tint = tint;

        Vector2f texSize = context.Render.GetTextureSize(tex);
        if (texSize.X > 0 && texSize.Y > 0)
        {
            drawTransform.Scale = Vector2f{transform.Size.X / texSize.X, transform.Size.Y / texSize.Y};
        }
        context.Render.DrawSprite(sprite, drawTransform);
        drawTransform.Scale = Vector2f{1.0f, 1.0f};
    }
    else
    {
        context.Render.DrawRectangle(transform.Size.X, transform.Size.Y, drawTransform, tint);
    }
}

void UISystem::RenderButton(Registry& registry, const GameContext& context, Entity entity, const RectTransform& transform, Transform2D& drawTransform)
{
    if (!registry.HasComponent<ButtonComponent>(entity)) return;

    if (!registry.HasComponent<PanelComponent>(entity)) return;
    const auto& panel = registry.GetComponent<PanelComponent>(entity);
    
    const auto& button = registry.GetComponent<ButtonComponent>(entity);
    Color tint = panel.Tint;
    uint32_t tex = panel.TextureId;

    if (button.State == ButtonState::Hovered)
    {
        tint = button.HoverColor;
        if (button.HoverTextureId)
            tex = button.HoverTextureId;
        else if (button.DefaultTextureId)
            tex = button.DefaultTextureId;
    }
    else if (button.State == ButtonState::Pressed)
    {
        tint = button.PressedColor;
        if (button.PressedTextureId)
            tex = button.PressedTextureId;
        else if (button.DefaultTextureId)
            tex = button.DefaultTextureId;
    }
    else
    {
        tint = button.DefaultColor;
        if (button.DefaultTextureId)
            tex = button.DefaultTextureId;
    }

    if (tex != 0)
    {
        SpriteComponent sprite{tex};
        sprite.Tint = tint;

        Vector2f texSize = context.Render.GetTextureSize(tex);
        if (texSize.X > 0 && texSize.Y > 0)
        {
            drawTransform.Scale = Vector2f{transform.Size.X / texSize.X, transform.Size.Y / texSize.Y};
        }
        context.Render.DrawSprite(sprite, drawTransform);
        drawTransform.Scale = Vector2f{1.0f, 1.0f};
    }
    else
    {
        context.Render.DrawRectangle(transform.Size.X, transform.Size.Y, drawTransform, tint);
    }

    // Crisp visual focus frame when navigating menus via keyboard or gamepad
    if (s_usingGamepadOrNav && entity == s_focusedButton && button.State == ButtonState::Hovered)
    {
        context.Render.DrawRectangleOutline(transform.Size.X + 4.0f, transform.Size.Y + 4.0f, drawTransform, Color{255, 224, 92, 235}, 2.5f);
    }
}

void UISystem::RenderSprite(Registry& registry, const GameContext& context, Entity entity, const RectTransform& transform, Transform2D& drawTransform)
{
    if (!registry.HasComponent<SpriteComponent>(entity)) return;

    const auto& sprite = registry.GetComponent<SpriteComponent>(entity);
    float texW = context.Render.GetTextureSize(sprite.TextureId).X;
    float texH = context.Render.GetTextureSize(sprite.TextureId).Y;
    
    if (sprite.TextureRect)
    {
        texW = static_cast<float>(sprite.TextureRect->Width);
        texH = static_cast<float>(sprite.TextureRect->Height);
    }

    if (texW > 0 && texH > 0)
    {
        drawTransform.Scale = Vector2f{transform.Size.X / texW, transform.Size.Y / texH};
    }
    context.Render.DrawSprite(sprite, drawTransform);
    drawTransform.Scale = Vector2f{1.0f, 1.0f};
}

void UISystem::RenderText(Registry& registry, const GameContext& context, Entity entity, const Vector2f& absolutePos)
{
    if (!registry.HasComponent<TextComponent>(entity)) return;

    const auto& textComp = registry.GetComponent<TextComponent>(entity);
    if (!textComp.Text.empty())
    {
        std::string displayText = (textComp.MaxWidth > 0.0f)
            ? context.Render.WrapText(textComp.Text, textComp.MaxWidth, textComp.FontId, textComp.FontSize)
            : textComp.Text;

        Vector2f textPos = absolutePos + textComp.Offset;
        if (textComp.TextCenter)
        {
            context.Render.DrawTextCentered(displayText, textComp.FontId, textComp.FontSize, Transform2D{textPos}, textComp.Tint);
        }
        else
        {
            context.Render.DrawText(displayText, textComp.FontId, textComp.FontSize, Transform2D{textPos}, textComp.Tint);
        }
    }
}

void UISystem::UpdateTextInputs(Registry& registry, const GameContext& context, const Vector2f& logicalMousePos, const Vector2f& viewSize)
{
    const bool isLeftMousePress = context.Input.IsMouseButtonPress(MouseButton::Left);
    const std::string& enteredText = context.Input.GetEnteredText();
    const bool isBackspace = context.Input.IsKeyPress(KeyCode::Backspace);
    const bool isEnter = context.Input.IsKeyPress(KeyCode::Enter);

    registry.View<RectTransform, TextInputComponent>([&](const Entity entity, const RectTransform& transform, TextInputComponent& textInput)
    {
        if (!transform.IsActive || !IsParentEnabled(registry, transform.Parent)) return;

        Vector2f absolutePos = GetAbsolutePosition(registry, entity, transform, viewSize);
        bool isHovered = IsPointInsideRect(logicalMousePos, absolutePos, transform.Size);

        if (isLeftMousePress)
        {
            textInput.IsFocused = isHovered;
        }

        if (textInput.IsFocused)
        {
            if (isBackspace && !textInput.Text.empty())
            {
                textInput.Text.pop_back();
            }
            else if (isEnter)
            {
                if (textInput.OnSubmit)
                    textInput.OnSubmit(textInput.Text);
                textInput.IsFocused = false;
            }
            else if (!enteredText.empty() && textInput.Text.size() < textInput.MaxLength)
            {
                textInput.Text += enteredText;
                if (textInput.Text.size() > textInput.MaxLength) {
                    textInput.Text = textInput.Text.substr(0, textInput.MaxLength);
                }
            }
        }
    });
}

void UISystem::RenderTextInput(Registry& registry, const GameContext& context, Entity entity, const RectTransform& transform, Transform2D& drawTransform, const Vector2f& /*absolutePos*/)
{
    if (!registry.HasComponent<TextInputComponent>(entity)) return;

    const auto& textInput = registry.GetComponent<TextInputComponent>(entity);
    Color tint = textInput.IsFocused ? textInput.FocusedColor : textInput.DefaultColor;

    context.Render.DrawRectangle(transform.Size.X, transform.Size.Y, drawTransform, tint);
    
    std::string displayText = textInput.Text;
    Color textColor = textInput.TextColor;

    if (displayText.empty() && !textInput.IsFocused)
    {
        displayText = textInput.Placeholder;
        textColor = Color{150, 150, 150, 255}; 
    }
    else if (textInput.IsFocused)
    {
        static int frameCount = 0;
        frameCount++;
        if ((frameCount / 30) % 2 == 0)
        {
            displayText += "_";
        }
    }

    context.Render.DrawTextCentered(displayText, textInput.FontId, textInput.FontSize, drawTransform, textColor);
}

void UISystem::OnRender(Registry& registry, const GameContext& context)
{
    context.Render.ResetCamera();
    const Vector2f viewSize = context.Render.GetLogicalViewSize();

    struct UIRenderItem
    {
        Entity entity;
        int zOrder;
        int depth;
        int typePriority;
        uint32_t entityId;
    };

    static thread_local std::vector<UIRenderItem> renderList;
    renderList.clear();
    renderList.reserve(128);

    registry.View<RectTransform>([&](Entity entity, const RectTransform& transform)
    {
        if (!transform.IsActive || !IsParentEnabled(registry, transform.Parent)) return;

        int depth = 0;
        Entity curr = transform.Parent;
        while (curr != NULL_ENTITY && registry.HasComponent<RectTransform>(curr))
        {
            depth++;
            curr = registry.GetComponent<RectTransform>(curr).Parent;
            if (depth > 64) break;
        }

        // Priority order:
        // 0: Pure Panels (backgrounds, frames)
        // 1: Buttons (including buttons with built-in text label)
        // 2: Sprites
        // 3: Standalone Texts / TextInputs
        int typePriority = 0;
        if (registry.HasComponent<ButtonComponent>(entity))
        {
            typePriority = 1;
        }
        else if (registry.HasComponent<SpriteComponent>(entity))
        {
            typePriority = 2;
        }
        else if (registry.HasComponent<TextComponent>(entity) || registry.HasComponent<TextInputComponent>(entity))
        {
            typePriority = 3;
        }
        else if (registry.HasComponent<PanelComponent>(entity))
        {
            typePriority = 0;
        }

        renderList.push_back(UIRenderItem{
            .entity = entity,
            .zOrder = transform.ZOrder,
            .depth = depth,
            .typePriority = typePriority,
            .entityId = static_cast<uint32_t>(entity)
        });
    });

    std::stable_sort(renderList.begin(), renderList.end(), [](const UIRenderItem& a, const UIRenderItem& b) {
        if (a.zOrder != b.zOrder) return a.zOrder < b.zOrder;
        if (a.depth != b.depth) return a.depth < b.depth;
        if (a.typePriority != b.typePriority) return a.typePriority < b.typePriority;
        return a.entityId < b.entityId;
    });

    for (const auto& item : renderList)
    {
        Entity entity = item.entity;
        if (!registry.HasComponent<RectTransform>(entity)) continue;
        const auto& transform = registry.GetComponent<RectTransform>(entity);

        const Vector2f absolutePos = GetAbsolutePosition(registry, entity, transform, viewSize);
        Transform2D drawTransform{absolutePos};

        if (registry.HasComponent<ButtonComponent>(entity))
        {
            RenderButton(registry, context, entity, transform, drawTransform);
        }
        else if (registry.HasComponent<PanelComponent>(entity))
        {
            RenderPanel(registry, context, entity, transform, drawTransform);
        }
        
        RenderSprite(registry, context, entity, transform, drawTransform);
        RenderText(registry, context, entity, absolutePos);
        RenderTextInput(registry, context, entity, transform, drawTransform, absolutePos);
    }
}
