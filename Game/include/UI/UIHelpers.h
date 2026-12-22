#pragma once

#include "Data/Color.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include "Graphics/Renderer.h"
#include "Math/Vector2.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

namespace UIHelpers
{
    [[nodiscard]] inline Color ScaleAlpha(Color c, float factor) noexcept
    {
        return c.ScaleAlpha(factor);
    }

    [[nodiscard]] inline Color WithAlpha(const Color& c, uint8_t alpha) noexcept
    {
        return c.WithAlpha(alpha);
    }

    [[nodiscard]] inline Color MixColor(Color a, Color b, float t) noexcept
    {
        return Color::Lerp(a, b, t);
    }

    [[nodiscard]] inline float SmoothStep(float t) noexcept
    {
        const float x = std::clamp(t, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }

    [[nodiscard]] inline float SmoothStep(float edge0, float edge1, float x) noexcept
    {
        if (edge1 <= edge0) return (x >= edge1) ? 1.0f : 0.0f;
        return SmoothStep((x - edge0) / (edge1 - edge0));
    }

    [[nodiscard]] inline bool ContainsPoint(const Vector2f& center, const Vector2f& size, const Vector2f& point) noexcept
    {
        const float halfW = size.X * 0.5f;
        const float halfH = size.Y * 0.5f;
        return point.X >= center.X - halfW && point.X <= center.X + halfW &&
               point.Y >= center.Y - halfH && point.Y <= center.Y + halfH;
    }

    [[nodiscard]] inline std::string TruncateText(const std::string& text, size_t maxChars)
    {
        if (text.size() <= maxChars) return text;
        if (maxChars <= 3) return text.substr(0, maxChars);
        return text.substr(0, maxChars - 3) + "...";
    }

    [[nodiscard]] inline std::string FormatCommas(uint32_t value)
    {
        std::string s = std::to_string(value);
        int pos = static_cast<int>(s.length()) - 3;
        while (pos > 0)
        {
            s.insert(static_cast<size_t>(pos), ",");
            pos -= 3;
        }
        return s;
    }

    [[nodiscard]] inline std::string FormatCommas(int value)
    {
        return FormatCommas(static_cast<uint32_t>(std::max(0, value)));
    }

    [[nodiscard]] inline std::string FormatTimeMMSS(int totalSeconds)
    {
        const int clamped = std::max(0, totalSeconds);
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%02d:%02d", clamped / 60, clamped % 60);
        return std::string(buf);
    }

    [[nodiscard]] inline std::string FormatTimeMMSS(float seconds)
    {
        return FormatTimeMMSS(static_cast<int>(std::max(0.0f, seconds)));
    }

    inline void DrawCornerBrackets(Renderer& r, const Vector2f& center, const Vector2f& size,
                                   float armLen, float thick, const Color& col)
    {
        const float left = center.X - size.X * 0.5f;
        const float right = center.X + size.X * 0.5f;
        const float top = center.Y - size.Y * 0.5f;
        const float bottom = center.Y + size.Y * 0.5f;

        r.DrawLine(Vector2f{left, top}, Vector2f{left + armLen, top}, col, thick);
        r.DrawLine(Vector2f{left, top}, Vector2f{left, top + armLen}, col, thick);
        r.DrawLine(Vector2f{right, top}, Vector2f{right - armLen, top}, col, thick);
        r.DrawLine(Vector2f{right, top}, Vector2f{right, top + armLen}, col, thick);
        r.DrawLine(Vector2f{left, bottom}, Vector2f{left + armLen, bottom}, col, thick);
        r.DrawLine(Vector2f{left, bottom}, Vector2f{left, bottom - armLen}, col, thick);
        r.DrawLine(Vector2f{right, bottom}, Vector2f{right - armLen, bottom}, col, thick);
        r.DrawLine(Vector2f{right, bottom}, Vector2f{right, bottom - armLen}, col, thick);
    }

    inline void DrawReliefPanel(Renderer& r, const Vector2f& center, const Vector2f& size,
                                const Color& baseFill, const Color& borderCol, float borderThick,
                                bool hovered = false, bool pressed = false, bool recessed = false)
    {
        const float offsetY = pressed ? 3.0f : (hovered ? -2.0f : 0.0f);
        const float shadowOffY = pressed ? 1.5f : (hovered ? 7.0f : 5.0f);
        const Vector2f c{center.X, center.Y + offsetY};

        if (!recessed)
        {
            r.DrawRectangle(size.X + 2.0f, size.Y + 2.0f,
                            Transform2D{Vector2f{center.X, center.Y + shadowOffY}}, Color{0, 0, 0, 145});
        }
        r.DrawRectangle(size.X, size.Y, Transform2D{c}, baseFill);

        const float bevelH = std::max(3.0f, std::min(7.0f, size.Y * 0.06f));
        const Color topStrip = recessed
            ? Color{4, 7, 14, 130}
            : Color{255, 255, 255, pressed ? static_cast<uint8_t>(14) : static_cast<uint8_t>(42)};
        const Color botStrip = recessed
            ? Color{255, 255, 255, 22}
            : Color{4, 7, 14, 145};

        r.DrawRectangle(size.X - 6.0f, bevelH,
                        Transform2D{Vector2f{c.X, c.Y - size.Y * 0.5f + bevelH * 0.5f + 2.0f}}, topStrip);
        r.DrawRectangle(size.X - 6.0f, bevelH,
                        Transform2D{Vector2f{c.X, c.Y + size.Y * 0.5f - bevelH * 0.5f - 2.0f}}, botStrip);

        r.DrawRectangleOutline(size.X - 6.0f, size.Y - 6.0f, Transform2D{c},
                               Color{255, 255, 255, pressed ? static_cast<uint8_t>(18) : static_cast<uint8_t>(30)}, 1.0f);
        r.DrawRectangleOutline(size.X, size.Y, Transform2D{c}, borderCol, borderThick);
    }

    inline void DrawStretchedSprite(Renderer& r, uint32_t texId, const Vector2f& center,
                                    float targetW, float targetH, const Color& tint = Colors::White,
                                    bool flipX = false)
    {
        if (texId == 0 || targetW <= 0.5f || targetH <= 0.5f) return;
        const Vector2f texSize = r.GetTextureSize(texId);
        if (texSize.X <= 0.5f || texSize.Y <= 0.5f) return;

        const float sx = (targetW / texSize.X) * (flipX ? -1.0f : 1.0f);
        const float sy = targetH / texSize.Y;
        r.DrawSprite(SpriteComponent{texId, tint}, Transform2D{center, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
    }
} // namespace UIHelpers
