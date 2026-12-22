#pragma once
#include "UI/UIHelpers.h"
#include "Data/Color.h"
#include "Math/Vector2.h"
#include "Graphics/Renderer.h"
#include "ECS/Components/Transform2D.h"
#include <algorithm>
#include <cstdint>

namespace StoryHelpers
{
constexpr float kPi = 3.14159265359f;

// Canonical Playfield ("TV Screen") world-space boundaries matching GameScene walls
constexpr float kTvHalfWidth  = 800.0f;
constexpr float kTvHalfHeight = 450.0f;
constexpr float kTvWidth      = kTvHalfWidth * 2.0f;
constexpr float kTvHeight     = kTvHalfHeight * 2.0f;

[[nodiscard]] inline Color WithAlpha(const Color& c, uint8_t a) noexcept
{
    return UIHelpers::WithAlpha(c, a);
}

[[nodiscard]] inline Color ScaleColor(const Color& c, float factor, uint8_t alpha) noexcept
{
    auto clampU8 = [](float v) -> uint8_t {
        return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f));
    };
    return Color{
        clampU8(static_cast<float>(c.r) * factor),
        clampU8(static_cast<float>(c.g) * factor),
        clampU8(static_cast<float>(c.b) * factor),
        alpha
    };
}

inline void ReflectVelocityAlongNormal(Vector2f& vel, const Vector2f& normal) noexcept
{
    const float dot = vel.X * normal.X + vel.Y * normal.Y;
    if (dot < 0.0f)
    {
        vel.X -= 2.0f * dot * normal.X;
        vel.Y -= 2.0f * dot * normal.Y;
    }
    const float speed = vel.Length();
    if (speed < 340.0f)
    {
        const float safeSpeed = std::max(speed, 1.0f);
        vel = (vel / safeSpeed) * 380.0f;
    }
}

// Masks everything outside the [-800, +800] x [-450, +450] TV playfield in solid black
// so parallax layers, lighting glows, and background particles stay strictly inside the TV screen.
inline void DrawTvExteriorMask(Renderer& render, const Color& maskColor = Colors::Black)
{
    // Top exterior margin (HUD Score / Hearts zone)
    render.DrawRectangle(3600.0f, 1200.0f, Transform2D{Vector2f{0.0f, -kTvHalfHeight - 600.0f}}, maskColor);
    // Bottom exterior margin (Ultimate meter zone)
    render.DrawRectangle(3600.0f, 1200.0f, Transform2D{Vector2f{0.0f,  kTvHalfHeight + 600.0f}}, maskColor);
    // Left exterior margin (exact kTvHeight so translucent masks never double-blend at Y = +/-kTvHalfHeight)
    render.DrawRectangle(1200.0f, kTvHeight, Transform2D{Vector2f{-kTvHalfWidth - 600.0f, 0.0f}}, maskColor);
    // Right exterior margin
    render.DrawRectangle(1200.0f, kTvHeight, Transform2D{Vector2f{ kTvHalfWidth + 600.0f, 0.0f}}, maskColor);
}
} // namespace StoryHelpers
