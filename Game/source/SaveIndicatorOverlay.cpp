#include "UI/SaveIndicatorOverlay.h"
#include "Core/GameContext.h"
#include "Core/ProfileManager.h"
#include "Core/SaveNotifier.h"
#include "Data/Color.h"
#include "ECS/Components/Transform2D.h"
#include "Graphics/CosmeticRenderer.h"
#include "Graphics/Renderer.h"
#include "Resources/ResourceManager.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float kBadgeWidth   = 138.0f;
    constexpr float kBadgeHeight  = 54.0f;
    constexpr float kMarginRight  = 22.0f;
    constexpr float kMarginBottom = 20.0f;
    constexpr float kMaxStepDt    = 0.05f;

    Color ScaleAlpha(Color c, float factor) noexcept
    {
        const float clamped = std::clamp(factor, 0.0f, 1.0f);
        return Color{c.r, c.g, c.b, static_cast<uint8_t>(static_cast<float>(c.a) * clamped)};
    }

    float SmoothStep(float t) noexcept
    {
        const float x = std::clamp(t, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }
}

Vector2f SaveIndicatorOverlay::GetIndicatorSize() noexcept
{
    return Vector2f{kBadgeWidth, kBadgeHeight};
}

Vector2f SaveIndicatorOverlay::GetIndicatorCenter(const Vector2f& viewSize) noexcept
{
    return Vector2f{
        viewSize.X - kMarginRight - kBadgeWidth * 0.5f,
        viewSize.Y - kMarginBottom - kBadgeHeight * 0.5f
    };
}

void SaveIndicatorOverlay::Init(GameContext& context)
{
    m_fontId = context.Resources.LoadResource("Resources/font/vt323.ttf");
    m_ballTexId = context.Resources.LoadResource("Resources/sprite/ball.png");
    m_paddleTexId = context.Resources.LoadResource("Resources/sprite/paddle.png");
    SyncToCurrentSequence();
}

void SaveIndicatorOverlay::SyncToCurrentSequence() noexcept
{
    m_lastObservedSequence = SaveNotifier::GetSequence();
}

void SaveIndicatorOverlay::TriggerSave() noexcept
{
    if (!m_active)
    {
        m_active = true;
        m_animTime = 0.0f;
        m_alpha = 0.0f;
        m_holdRemaining = kHoldDuration;
        m_coalescedSaves = 1u;
        m_pulseTimer = 0.24f;
    }
    else
    {
        // Coalesce rapid or overlapping saves: keep bounce phase continuous (no flicker/snap)
        // and extend the visible hold window smoothly.
        m_holdRemaining = std::max(m_holdRemaining, kHoldDuration);
        ++m_coalescedSaves;
        m_pulseTimer = 0.24f;
    }
}

void SaveIndicatorOverlay::Update(float dt)
{
    const uint64_t currentSeq = SaveNotifier::GetSequence();
    if (currentSeq != m_lastObservedSequence)
    {
        m_lastObservedSequence = currentSeq;
        TriggerSave();
    }

    if (!m_active)
    {
        return;
    }

    const float clampedDt = std::clamp(dt, 0.0f, kMaxStepDt);
    m_animTime += clampedDt;

    if (m_pulseTimer > 0.0f)
    {
        m_pulseTimer = std::max(0.0f, m_pulseTimer - clampedDt);
    }

    if (m_holdRemaining > 0.0f)
    {
        m_alpha = std::min(1.0f, m_alpha + clampedDt / kFadeInDuration);
        m_holdRemaining = std::max(0.0f, m_holdRemaining - clampedDt);
    }
    else
    {
        m_alpha = std::max(0.0f, m_alpha - clampedDt / kFadeOutDuration);
        if (m_alpha <= 0.0f)
        {
            m_active = false;
            m_coalescedSaves = 0u;
            m_pulseTimer = 0.0f;
        }
    }
}

float SaveIndicatorOverlay::GetBallBounceHeight() const noexcept
{
    if (!m_active || kBouncePeriod <= 0.0f)
    {
        return 0.0f;
    }
    const float u = std::fmod(std::max(0.0f, m_animTime), kBouncePeriod) / kBouncePeriod;
    // Crisp gravity parabola: 0 at paddle impact (u=0, u=1), peaking smoothly at 1.0 (u=0.5)
    return std::clamp(4.0f * u * (1.0f - u), 0.0f, 1.0f);
}

void SaveIndicatorOverlay::Render(Renderer& renderer) const
{
    if (!m_active || m_alpha <= 0.004f)
    {
        return;
    }

    renderer.ResetCamera();
    const Vector2f viewSize = renderer.GetLogicalViewSize();
    const float smoothAlpha = SmoothStep(m_alpha);
    const float slideOffsetY = (1.0f - smoothAlpha) * 8.0f;

    const Vector2f baseCenter = GetIndicatorCenter(viewSize);
    const Vector2f cardCenter{baseCenter.X, baseCenter.Y + slideOffsetY};

    const auto& pm = ProfileManager::Get();
    const Color primary = pm.GetEquippedPrimaryColor();
    const Color secondary = pm.GetEquippedSecondaryColor();
    const PaddleSkinStyle paddleStyle = pm.GetEquippedPaddleSkinStyle();
    const BallSkinStyle ballStyle = pm.GetEquippedBallSkinStyle();

    const float pulseNorm = std::clamp(m_pulseTimer / 0.24f, 0.0f, 1.0f);

    // Subtle soft glow & drop shadow
    renderer.DrawRectangle(
        kBadgeWidth + 8.0f,
        kBadgeHeight + 8.0f,
        Transform2D{Vector2f{cardCenter.X, cardCenter.Y + 2.0f}},
        ScaleAlpha(primary, (0.10f + 0.14f * pulseNorm) * smoothAlpha),
        BlendMode::Add);

    renderer.DrawRectangle(
        kBadgeWidth + 2.0f,
        kBadgeHeight + 2.0f,
        Transform2D{Vector2f{cardCenter.X + 2.0f, cardCenter.Y + 4.0f}},
        ScaleAlpha(Color{3, 6, 12, 185}, smoothAlpha));

    // Compact dark translucent pill
    renderer.DrawRectangle(
        kBadgeWidth,
        kBadgeHeight,
        Transform2D{cardCenter},
        ScaleAlpha(Color{11, 17, 29, 228}, smoothAlpha));

    // Subtle top sheen
    renderer.DrawRectangle(
        kBadgeWidth - 6.0f,
        kBadgeHeight * 0.38f,
        Transform2D{Vector2f{cardCenter.X, cardCenter.Y - kBadgeHeight * 0.26f}},
        ScaleAlpha(Color{255, 255, 255, 16}, smoothAlpha));

    // Neon border
    const Color borderCol = IsFadingOut()
        ? Color{96, 250, 172, 235}
        : Color{
              static_cast<uint8_t>(std::min(255.0f, static_cast<float>(primary.r) + 45.0f * pulseNorm)),
              static_cast<uint8_t>(std::min(255.0f, static_cast<float>(primary.g) + 45.0f * pulseNorm)),
              static_cast<uint8_t>(std::min(255.0f, static_cast<float>(primary.b) + 45.0f * pulseNorm)),
              220};
    renderer.DrawRectangleOutline(
        kBadgeWidth,
        kBadgeHeight,
        Transform2D{cardCenter},
        ScaleAlpha(borderCol, smoothAlpha),
        1.8f);

    // Mini breakout animation stage (left portion of pill)
    const float stageX = cardCenter.X - kBadgeWidth * 0.5f + 30.0f;
    const float bounceH = GetBallBounceHeight();
    const float impactFactor = std::clamp(1.0f - bounceH / 0.16f, 0.0f, 1.0f);

    const float paddleBaseY = cardCenter.Y + 15.0f;
    const float paddleY = paddleBaseY + impactFactor * 2.2f;
    const Vector2f paddlePos{stageX, paddleY};

    // Baseline track under mini paddle
    renderer.DrawLine(
        Vector2f{stageX - 20.0f, paddleBaseY + 6.0f},
        Vector2f{stageX + 20.0f, paddleBaseY + 6.0f},
        ScaleAlpha(primary, 0.35f * smoothAlpha),
        1.5f);

    // Subtle contact flash on bounce impact
    if (impactFactor > 0.05f)
    {
        renderer.DrawRectangle(
            26.0f + impactFactor * 10.0f,
            3.5f,
            Transform2D{Vector2f{stageX, paddleY - 4.5f}},
            ScaleAlpha(secondary, 0.65f * impactFactor * smoothAlpha),
            BlendMode::Add);
    }

    // Mini equipped paddle
    CosmeticRenderer::DrawPaddle(
        renderer,
        paddlePos,
        Vector2f{36.0f, 7.0f},
        0.0f,
        paddleStyle,
        primary,
        secondary,
        m_animTime,
        smoothAlpha,
        m_paddleTexId);

    // Bouncing equipped breakout ball
    constexpr float kBallRadius = 7.5f;
    constexpr float kBounceAmplitude = 18.0f;
    const float ballContactY = paddleY - 3.5f - kBallRadius;
    const float ballY = ballContactY - bounceH * kBounceAmplitude;
    const Vector2f ballPos{stageX, ballY};

    // Soft additive halo behind the ball
    renderer.DrawCircle(
        kBallRadius * 1.65f,
        Transform2D{ballPos},
        ScaleAlpha(primary, 0.22f * smoothAlpha),
        BlendMode::Add);

    CosmeticRenderer::DrawBall(
        renderer,
        ballPos,
        kBallRadius,
        ballStyle,
        primary,
        secondary,
        m_animTime,
        smoothAlpha,
        false,
        false,
        false,
        m_ballTexId);

    // Compact status text on the right side of the pill
    if (m_fontId != 0)
    {
        const float textCenterX = cardCenter.X + 24.0f;
        if (IsFadingOut())
        {
            renderer.DrawTextCentered(
                "SAVED",
                m_fontId,
                20.0f,
                Transform2D{Vector2f{textCenterX, cardCenter.Y}},
                ScaleAlpha(Color{110, 255, 180, 255}, smoothAlpha));
        }
        else
        {
            const int dots = (static_cast<int>(m_animTime / 0.26f) % 3) + 1;
            const char* label = (dots == 1) ? "SAVING." : (dots == 2 ? "SAVING.." : "SAVING...");
            renderer.DrawTextCentered(
                label,
                m_fontId,
                19.0f,
                Transform2D{Vector2f{textCenterX, cardCenter.Y}},
                ScaleAlpha(Color{225, 238, 255, 245}, smoothAlpha));
        }
    }
}
