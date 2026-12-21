#include "Scenes/StoryScene.h"
#include "Story/StoryRenderHelpers.h"
#include "ECS/Components/Transform2D.h"
#include "ECS/Components/SpriteComponent.h"
#include "AudioMixer.h"
#include "Data/Vertex.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace StoryHelpers;

// =============================================================================
// Post-Level Story Results Screen (Game Recap): Update, Layout, SFX & Rendering
// =============================================================================

StoryScene::ResultsRect StoryScene::ComputeResultsCardRect(const Vector2f& viewSize, float entranceT) const noexcept
{
    const float w = std::clamp(viewSize.X * 0.58f, 1220.0f, 1500.0f);
    const float h = std::clamp(viewSize.Y * 0.78f, 1140.0f, 1240.0f);
    const float slideOffset = (1.0f - entranceT) * 56.0f;
    return ResultsRect{viewSize.X * 0.5f, viewSize.Y * 0.5f + slideOffset, w, h};
}

StoryScene::ResultsRect StoryScene::ComputeResultsContinueButtonRect(const ResultsRect& cardRect) const noexcept
{
    const float btnW = 360.0f;
    const float btnH = 82.0f;
    const float bottomY = cardRect.Y + cardRect.H * 0.5f;
    const float btnY = bottomY - 76.0f;
    return ResultsRect{cardRect.X - 210.0f, btnY, btnW, btnH};
}

StoryScene::ResultsRect StoryScene::ComputeResultsBackButtonRect(const ResultsRect& cardRect) const noexcept
{
    const float btnW = 360.0f;
    const float btnH = 82.0f;
    const float bottomY = cardRect.Y + cardRect.H * 0.5f;
    const float btnY = bottomY - 76.0f;
    return ResultsRect{cardRect.X + 210.0f, btnY, btnW, btnH};
}

Vector2f StoryScene::ComputeResultsStarCenter(const ResultsRect& cardRect, int starIndex) const noexcept
{
    const float top = cardRect.Y - cardRect.H * 0.5f;
    const float baseY = top + 236.0f;
    const float spacing = 148.0f;
    const float arcLift = (starIndex == 1) ? -14.0f : 0.0f;
    return Vector2f{cardRect.X + static_cast<float>(starIndex - 1) * spacing, baseY + arcLift};
}

void StoryScene::SpawnResultsStarSparkles(const Vector2f& center, const Color& tint, int count)
{
    for (int i = 0; i < count; ++i)
    {
        const float angle = (static_cast<float>(i) / static_cast<float>(std::max(1, count))) * 2.0f * kPi +
                            static_cast<float>(std::rand() % 20) * 0.02f;
        const float speed = 135.0f + static_cast<float>(std::rand() % 180);
        ResultsSparkle sp{};
        sp.Pos = center;
        sp.Vel = Vector2f{std::cos(angle) * speed, std::sin(angle) * speed};
        sp.MaxLife = 0.45f + static_cast<float>(std::rand() % 25) * 0.01f;
        sp.Life = sp.MaxLife;
        sp.Size = 4.0f + static_cast<float>(std::rand() % 5);
        sp.Tint = (i % 3 == 0) ? Colors::White : tint;
        m_resultsSparkles.push_back(sp);
    }
}

void StoryScene::UpdateResultsScreen(float dt, GameContext& context)
{
    if (!m_resultsState.IsActive())
    {
        return;
    }

    const StoryResultsUpdateEvents ev = m_resultsState.Update(dt);

    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const ResultsRect cardRect = ComputeResultsCardRect(viewSize, m_resultsState.GetCardEntranceProgress());
    const ResultsRect contBtn = ComputeResultsContinueButtonRect(cardRect);
    const ResultsRect backBtn = ComputeResultsBackButtonRect(cardRect);

    // Sound Design & Sparkle Bursts for staggered animations
    if (ev.StarEarnedIndex >= 0)
    {
        const Vector2f starPos = ComputeResultsStarCenter(cardRect, ev.StarEarnedIndex);
        SpawnResultsStarSparkles(starPos, Color{255, 220, 82, 255}, 14);
    }
    if (ev.RewardRevealedIndex >= 0)
    {
        const auto& rewards = m_resultsState.GetSnapshot().Rewards;
        if (ev.RewardRevealedIndex < static_cast<int>(rewards.size()))
        {
            const float top = cardRect.Y - cardRect.H * 0.5f;
            const Vector2f rewardCenter{cardRect.X, top + 962.0f};
            SpawnResultsStarSparkles(rewardCenter, rewards[static_cast<size_t>(ev.RewardRevealedIndex)].Accent, ev.RewardIsSpecial ? 14 : 8);
        }
    }

    if (m_audioEnabled)
    {
        if (ev.PlayRevealSfx && m_resultsRevealSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsRevealSfxId, 38.0f, 1.15f);
        }
        if (ev.PlayScoreTickSfx && m_resultsScoreTickSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsScoreTickSfxId, 24.0f, ev.ScoreTickPitch);
        }
        if (ev.PlayScoreCompleteSfx && m_resultsObjCheckSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsObjCheckSfxId, 44.0f, 1.24f);
        }
        if (ev.PlayNewRecordSfx && m_resultsAllStarsSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsAllStarsSfxId, 48.0f, 1.15f);
        }
        if (ev.ObjectiveValidatedIndex >= 0 && m_resultsObjCheckSfxId != 0)
        {
            const float pitch = 1.00f + static_cast<float>(ev.ObjectiveValidatedIndex) * 0.12f;
            context.Audio.PlaySfx(m_resultsObjCheckSfxId, 46.0f, pitch);
        }
        if (ev.StarEarnedIndex >= 0 && m_resultsStarSfxId != 0)
        {
            const float pitch = 0.96f + static_cast<float>(ev.StarEarnedIndex) * 0.16f;
            context.Audio.PlaySfx(m_resultsStarSfxId, 66.0f, pitch);
        }
        if (ev.PlayAllStarsFanfare && m_resultsAllStarsSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsAllStarsSfxId, 58.0f, 1.04f);
        }
        if (ev.RewardRevealedIndex >= 0)
        {
            if (ev.RewardIsSpecial && m_resultsAllStarsSfxId != 0)
            {
                context.Audio.PlaySfx(m_resultsAllStarsSfxId, 56.0f, 1.12f);
            }
            else if (m_repairSfxId != 0)
            {
                context.Audio.PlaySfx(m_repairSfxId, 52.0f, 1.05f + 0.08f * static_cast<float>(ev.RewardRevealedIndex));
            }
        }
    }

    // Update celebration sparkle particles
    for (auto it = m_resultsSparkles.begin(); it != m_resultsSparkles.end(); )
    {
        it->Pos += it->Vel * dt;
        it->Vel *= std::max(0.0f, 1.0f - dt * 2.8f);
        it->Life -= dt;
        if (it->Life <= 0.0f) it = m_resultsSparkles.erase(it);
        else ++it;
    }

    if (!m_resultsState.AreButtonsInteractive() || m_returningToMap || m_resultsState.IsContinueRequested())
    {
        return;
    }

    auto triggerContinue = [&]() {
        if (m_audioEnabled && m_resultsContinueSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsContinueSfxId, 72.0f, 1.02f);
        }
        if (HasNextLevel())
        {
            m_resultsState.RequestContinue();
        }
        else
        {
            m_resultsState.RequestBack();
            ReturnToStoryMap();
        }
    };

    auto triggerBack = [&]() {
        if (m_audioEnabled && m_resultsBackSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsBackSfxId, 64.0f, 0.94f);
        }
        m_resultsState.RequestBack();
        ReturnToStoryMap();
    };

    if (context.Input.IsMenuCancelTriggered() || context.Input.IsJoystickButtonPress(0, 1))
    {
        triggerBack();
        return;
    }

    if (context.Input.IsKeyPress(KeyCode::Left) || context.Input.IsKeyPress(KeyCode::A) ||
        context.Input.IsKeyPress(KeyCode::Right) || context.Input.IsKeyPress(KeyCode::D) ||
        context.Input.IsKeyPress(KeyCode::Tab) ||
        context.Input.IsJoystickButtonPress(0, 100) || context.Input.IsJoystickButtonPress(0, 101))
    {
        m_resultsState.SetFocusedButton(m_resultsState.GetFocusedButton() == 0 ? 1 : 0);
        if (m_audioEnabled && m_resultsHoverSfxId != 0)
        {
            context.Audio.PlaySfx(m_resultsHoverSfxId, 42.0f, 1.08f);
        }
    }

    if (context.Input.IsKeyPress(KeyCode::Enter) || context.Input.IsKeyPress(KeyCode::Space) ||
        context.Input.IsJoystickButtonPress(0, 0))
    {
        if (!m_resultsState.IsRevealComplete())
        {
            m_resultsState.FastForwardReveal();
            if (m_audioEnabled && m_resultsBackSfxId != 0)
            {
                context.Audio.PlaySfx(m_resultsBackSfxId, 48.0f, 1.15f);
            }
            return;
        }

        if (m_resultsState.GetFocusedButton() == 0) triggerContinue();
        else triggerBack();
        return;
    }

    auto [mx, my] = context.Input.GetMousePosition();
    const Vector2f mousePos{mx, my};
    const bool prevContHover = m_resultsContinueHovered;
    const bool prevBackHover = m_resultsBackHovered;

    m_resultsContinueHovered = contBtn.Contains(mousePos);
    m_resultsBackHovered = backBtn.Contains(mousePos);

    if (m_resultsContinueHovered) m_resultsState.SetFocusedButton(0);
    else if (m_resultsBackHovered) m_resultsState.SetFocusedButton(1);

    if (((m_resultsContinueHovered && !prevContHover) || (m_resultsBackHovered && !prevBackHover)) &&
        m_audioEnabled && m_resultsHoverSfxId != 0)
    {
        context.Audio.PlaySfx(m_resultsHoverSfxId, 42.0f, 1.12f);
    }

    if (context.Input.IsMouseButtonPress(MouseButton::Left))
    {
        if (m_resultsContinueHovered)
        {
            triggerContinue();
            return;
        }
        if (m_resultsBackHovered)
        {
            triggerBack();
            return;
        }
        if (!m_resultsState.IsRevealComplete())
        {
            m_resultsState.FastForwardReveal();
            if (m_audioEnabled && m_resultsBackSfxId != 0)
            {
                context.Audio.PlaySfx(m_resultsBackSfxId, 45.0f, 1.15f);
            }
        }
    }
}

void StoryScene::DrawResultsStar(GameContext& context, const Vector2f& center, float radius,
                                 const Color& fillCol, const Color& outlineCol) const
{
    if (radius <= 0.5f) return;

    const float innerR = radius * 0.45f;
    Vector2f pts[10];
    for (int i = 0; i < 10; ++i)
    {
        const float angle = -kPi * 0.5f + static_cast<float>(i) * (kPi / 5.0f);
        const float r = (i % 2 == 0) ? radius : innerR;
        pts[i] = Vector2f{center.X + std::cos(angle) * r, center.Y + std::sin(angle) * r};
    }

    if (fillCol.a > 0)
    {
        std::vector<Vertex> tris;
        tris.reserve(30);
        for (int i = 0; i < 10; ++i)
        {
            const Vector2f& a = pts[i];
            const Vector2f& b = pts[(i + 1) % 10];
            tris.push_back(Vertex{center.X, center.Y, fillCol, 0.0f, 0.0f});
            tris.push_back(Vertex{a.X, a.Y, fillCol, 0.0f, 0.0f});
            tris.push_back(Vertex{b.X, b.Y, fillCol, 0.0f, 0.0f});
        }
        context.Render.DrawVertices(tris, PrimitiveType::Triangles);
    }

    if (outlineCol.a > 0)
    {
        for (int i = 0; i < 10; ++i)
        {
            context.Render.DrawLine(pts[i], pts[(i + 1) % 10], outlineCol, 2.2f);
        }
    }
}

void StoryScene::DrawResultsCheckmark(GameContext& context, const Vector2f& center, float scale, const Color& color) const
{
    const Vector2f p1{center.X - 8.5f * scale, center.Y + 0.5f * scale};
    const Vector2f p2{center.X - 2.0f * scale, center.Y + 7.5f * scale};
    const Vector2f p3{center.X + 9.5f * scale, center.Y - 6.5f * scale};
    context.Render.DrawLine(p1, p2, color, 3.2f * scale);
    context.Render.DrawLine(p2, p3, color, 3.2f * scale);
}

void StoryScene::DrawResultsCross(GameContext& context, const Vector2f& center, float scale, const Color& color) const
{
    const float r = 6.5f * scale;
    context.Render.DrawLine(Vector2f{center.X - r, center.Y - r}, Vector2f{center.X + r, center.Y + r}, color, 2.4f * scale);
    context.Render.DrawLine(Vector2f{center.X + r, center.Y - r}, Vector2f{center.X - r, center.Y + r}, color, 2.4f * scale);
}

void StoryScene::RenderResultsScreen(GameContext& context) const
{
    if (!m_resultsState.IsActive())
    {
        return;
    }

    const auto& snap = m_resultsState.GetSnapshot();
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float backdropT = m_resultsState.GetBackdropProgress();
    const float entranceT = m_resultsState.GetCardEntranceProgress();
    const uint8_t cardAlpha = static_cast<uint8_t>(std::clamp(entranceT * 255.0f, 0.0f, 255.0f));

    // 1. Clean darkened backdrop
    context.Render.DrawRectangle(viewSize.X, viewSize.Y,
                                 Transform2D{Vector2f{viewSize.X * 0.5f, viewSize.Y * 0.5f}},
                                 Color{6, 9, 18, static_cast<uint8_t>(backdropT * 224.0f)});

    const ResultsRect cardRect = ComputeResultsCardRect(viewSize, entranceT);
    const ResultsRect contBtn = ComputeResultsContinueButtonRect(cardRect);
    const ResultsRect backBtn = ComputeResultsBackButtonRect(cardRect);

    const float left = cardRect.X - cardRect.W * 0.5f;
    const float right = cardRect.X + cardRect.W * 0.5f;
    const float top = cardRect.Y - cardRect.H * 0.5f;
    const float padX = 68.0f;
    const float contentW = cardRect.W - padX * 2.0f;

    // 2. Main Bespoke Retro Arcade Results Frame (soft drop shadow is integrated into the PNG!)
    if (m_uiRecapFrameTexId != 0)
    {
        const float sx = (cardRect.W + 32.0f) / 920.0f;
        const float sy = (cardRect.H + 32.0f) / 660.0f;
        SpriteComponent frameSp{m_uiRecapFrameTexId, Color{255, 255, 255, cardAlpha}};
        context.Render.DrawSprite(frameSp, Transform2D{Vector2f{cardRect.X, cardRect.Y}, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
    }
    else
    {
        context.Render.DrawRectangle(cardRect.W, cardRect.H,
                                     Transform2D{Vector2f{cardRect.X, cardRect.Y}},
                                     Color{14, 19, 32, static_cast<uint8_t>(entranceT * 252.0f)});
        context.Render.DrawRectangleOutline(cardRect.W, cardRect.H,
                                            Transform2D{Vector2f{cardRect.X, cardRect.Y}},
                                            WithAlpha(snap.PrimaryAccent, static_cast<uint8_t>(entranceT * 210.0f)), 2.5f);
    }

    // 3. Header: Status Banner + Completed Level Name
    const std::string statusTag = snap.IsCampaignFinal
                                      ? "CAMPAIGN COMPLETE"
                                      : (snap.IsBossNode ? "BOSS DEFEATED" : "STAGE COMPLETE");
    const std::string headerSubtitle = snap.SectorName + "   -   " + statusTag;
    context.Render.DrawTextCentered(headerSubtitle, m_bodyFontId, 23.0f,
                                    Transform2D{Vector2f{cardRect.X, top + 48.0f}},
                                    WithAlpha(snap.PrimaryAccent, cardAlpha));

    const std::string levelTitle = snap.NodeCode + "   " + snap.NodeName;
    context.Render.DrawTextCentered(levelTitle, m_fontId, 66.0f,
                                    Transform2D{Vector2f{cardRect.X, top + 108.0f}},
                                    Color{245, 250, 255, cardAlpha});

    context.Render.DrawRectangle(contentW, 2.0f,
                                 Transform2D{Vector2f{cardRect.X, top + 160.0f}},
                                 Color{48, 64, 96, static_cast<uint8_t>(entranceT * 215.0f)});

    // 4. Progressive Star Showcase Band + New Star Record / 100% Perfect badge
    for (int i = 0; i < 3; ++i)
    {
        const Vector2f starPos = ComputeResultsStarCenter(cardRect, i);
        const float fillT = m_resultsState.GetStarFillProgress(i);
        const float popScale = m_resultsState.GetStarPopScale(i);
        const float ringT = m_resultsState.GetStarRingProgress(i);
        const float baseR = (i == 1) ? 54.0f : 46.0f;

        if (m_uiStarEmptyTexId != 0)
        {
            const float sc = (baseR * 2.55f) / 128.0f;
            SpriteComponent emptySp{m_uiStarEmptyTexId, Color{255, 255, 255, static_cast<uint8_t>(entranceT * 255.0f)}};
            context.Render.DrawSprite(emptySp, Transform2D{starPos, 0.0f, Vector2f{sc, sc}}, BlendMode::Alpha);
        }
        else
        {
            DrawResultsStar(context, starPos, baseR,
                            Color{20, 26, 42, static_cast<uint8_t>(entranceT * 230.0f)},
                            Color{86, 100, 130, static_cast<uint8_t>(entranceT * 215.0f)});
        }

        if (ringT > 0.001f)
        {
            const float ringR = baseR * 0.9f + ringT * 66.0f;
            const uint8_t ringA = static_cast<uint8_t>((1.0f - ringT) * 235.0f);
            context.Render.DrawCircleOutline(ringR, Transform2D{starPos}, Color{255, 224, 92, ringA}, 4.0f);
        }

        if (fillT > 0.001f && popScale > 0.01f)
        {
            const float drawR = baseR * popScale;
            const uint8_t fillA = static_cast<uint8_t>(std::clamp(fillT * 255.0f, 0.0f, 255.0f));
            if (m_uiStarFilledTexId != 0)
            {
                const float sc = (drawR * 2.55f) / 128.0f;
                SpriteComponent fillSp{m_uiStarFilledTexId, Color{255, 255, 255, fillA}};
                context.Render.DrawSprite(fillSp, Transform2D{starPos, 0.0f, Vector2f{sc, sc}}, BlendMode::Alpha);
            }
            else
            {
                DrawResultsStar(context, starPos, drawR,
                                Color{255, 214, 58, fillA},
                                Color{255, 248, 190, fillA});
                DrawResultsStar(context, starPos, drawR * 0.48f,
                                Color{255, 248, 200, static_cast<uint8_t>(fillA * 0.7f)},
                                Color{0, 0, 0, 0});
            }
        }
    }

    if (m_resultsState.ShouldShowNewStarRecordBadge())
    {
        const std::string starBadge = (snap.StarEval.EarnedStars >= 3) ? "100% PERFECT" : "NEW STAR RECORD";
        const float badgeX = cardRect.X + 310.0f;
        const float badgeY = top + 236.0f;
        context.Render.DrawRectangle(190.0f, 38.0f, Transform2D{Vector2f{badgeX, badgeY}}, Color{58, 46, 12, 242});
        context.Render.DrawRectangleOutline(190.0f, 38.0f, Transform2D{Vector2f{badgeX, badgeY}}, Color{255, 218, 72, 250}, 2.0f);
        context.Render.DrawTextCentered(starBadge, m_bodyFontId, 18.0f,
                                        Transform2D{Vector2f{badgeX, badgeY - 1.0f}},
                                        Color{255, 236, 125, 255});
    }

    // 5. Progressive Score Counter + NEW BEST (+delta) badge
    const float scoreLabelY = top + 314.0f;
    const float scoreValY = top + 374.0f;
    context.Render.DrawTextCentered("SCORE", m_bodyFontId, 20.0f,
                                    Transform2D{Vector2f{cardRect.X, scoreLabelY}},
                                    Color{174, 194, 226, cardAlpha});

    const std::string scoreStr = StoryResultsState::FormatScore(m_resultsState.GetDisplayedScore());
    const float scoreScale = m_resultsState.GetScorePopScale();
    context.Render.DrawTextCentered(scoreStr, m_fontId, 84.0f,
                                    Transform2D{Vector2f{cardRect.X, scoreValY}, 0.0f, Vector2f{scoreScale, scoreScale}},
                                    Color{255, 255, 255, cardAlpha});

    if (m_resultsState.ShouldShowNewBestBadge())
    {
        const Vector2f scoreSz = context.Render.GetTextSize(scoreStr, m_fontId, 84.0f);
        std::string bestLabel = "NEW BEST";
        if (snap.ScoreImprovement > 0)
        {
            bestLabel += "  +" + StoryResultsState::FormatScore(snap.ScoreImprovement);
        }
        const Vector2f bSz = context.Render.GetTextSize(bestLabel, m_bodyFontId, 19.0f);
        const float pillW = std::max(150.0f, bSz.X + 32.0f);
        const float badgeCX = cardRect.X + scoreSz.X * 0.5f + 26.0f + pillW * 0.5f;
        context.Render.DrawRectangle(pillW, 40.0f, Transform2D{Vector2f{badgeCX, scoreValY - 2.0f}}, Color{58, 46, 12, 245});
        context.Render.DrawRectangleOutline(pillW, 40.0f, Transform2D{Vector2f{badgeCX, scoreValY - 2.0f}}, Color{255, 218, 72, 250}, 2.0f);
        context.Render.DrawTextCentered(bestLabel, m_bodyFontId, 19.0f,
                                        Transform2D{Vector2f{badgeCX, scoreValY - 3.0f}},
                                        Color{255, 232, 115, 255});
    }

    // 6. Staggered Secondary Run Stats Row (4 tiles)
    const float statsTopY = top + 438.0f;
    const float statH = 92.0f;
    const float statGap = 18.0f;
    const float statW = (contentW - statGap * 3.0f) * 0.25f;

    struct StatTileInfo
    {
        std::string Label;
        std::string Value;
        Color       Accent;
    };

    const int hullPct = static_cast<int>(std::round(snap.DurabilityRatio * 100.0f));
    const std::array<StatTileInfo, 4> statTiles = {{
        {"CLEAR TIME", StoryResultsState::FormatDuration(snap.ClearTimeSeconds), snap.PrimaryAccent},
        {"LIVES LEFT", std::to_string(snap.RemainingLives) + " / 3", snap.RemainingLives >= 3 ? Color{72, 230, 152, 255} : Color{255, 210, 82, 255}},
        {"HULL", std::to_string(hullPct) + "%", hullPct >= 70 ? Color{72, 230, 152, 255} : (hullPct >= 35 ? Color{255, 210, 82, 255} : Color{255, 110, 105, 255})},
        {"MAX COMBO", "x" + std::to_string(std::max<uint32_t>(1, snap.MaxCombo)), Color{255, 185, 78, 255}}
    }};

    for (int i = 0; i < 4; ++i)
    {
        const float t = m_resultsState.GetStatRevealProgress(i);
        if (t <= 0.001f) continue;

        const float yShift = (1.0f - t) * 18.0f;
        const uint8_t a = static_cast<uint8_t>(t * 255.0f);
        const float tileCX = left + padX + statW * 0.5f + static_cast<float>(i) * (statW + statGap);
        const float tileCY = statsTopY + statH * 0.5f + yShift;

        context.Render.DrawRectangle(statW, statH, Transform2D{Vector2f{tileCX, tileCY}}, Color{20, 28, 46, static_cast<uint8_t>(t * 244.0f)});
        context.Render.DrawRectangleOutline(statW, statH, Transform2D{Vector2f{tileCX, tileCY}}, Color{58, 76, 112, static_cast<uint8_t>(t * 210.0f)}, 1.8f);
        context.Render.DrawTextCentered(statTiles[static_cast<size_t>(i)].Label, m_bodyFontId, 18.0f,
                                        Transform2D{Vector2f{tileCX, tileCY - 20.0f}},
                                        Color{166, 186, 218, a});
        context.Render.DrawTextCentered(statTiles[static_cast<size_t>(i)].Value, m_fontId, 40.0f,
                                        Transform2D{Vector2f{tileCX, tileCY + 17.0f}},
                                        WithAlpha(statTiles[static_cast<size_t>(i)].Accent, a));
    }

    // 7. Staggered Star Objectives Progress List
    const float objHeaderY = top + 550.0f;
    context.Render.DrawText("OBJECTIVES", m_fontId, 34.0f,
                            Transform2D{Vector2f{left + padX, objHeaderY}},
                            WithAlpha(snap.PrimaryAccent, cardAlpha));

    const float objStartY = top + 596.0f;
    const float objH = 74.0f;
    const float objGap = 12.0f;

    for (int i = 0; i < 3; ++i)
    {
        const float revT = m_resultsState.GetObjectiveRevealProgress(i);
        const float checkT = m_resultsState.GetObjectiveCheckProgress(i);
        const bool validated = m_resultsState.IsObjectiveValidatedVisible(i);
        const auto& cond = snap.StarConditions[static_cast<size_t>(i)];

        const float rowCY = objStartY + static_cast<float>(i) * (objH + objGap) + objH * 0.5f;
        const float xSlide = (1.0f - revT) * 28.0f;
        const uint8_t rowA = static_cast<uint8_t>(std::clamp((0.28f + 0.72f * revT) * entranceT * 255.0f, 0.0f, 255.0f));

        const Color rowBg = validated
                                ? Color{22, 42, 40, static_cast<uint8_t>(rowA * 0.96f)}
                                : Color{18, 24, 40, static_cast<uint8_t>(rowA * 0.92f)};
        const Color rowBorder = validated
                                    ? Color{72, 224, 148, rowA}
                                    : Color{52, 66, 96, static_cast<uint8_t>(rowA * 0.85f)};

        context.Render.DrawRectangle(contentW, objH, Transform2D{Vector2f{cardRect.X + xSlide, rowCY}}, rowBg);
        context.Render.DrawRectangleOutline(contentW, objH, Transform2D{Vector2f{cardRect.X + xSlide, rowCY}}, rowBorder, validated ? 2.2f : 1.6f);

        if (validated && revT < 0.99f)
        {
            const uint8_t flashA = static_cast<uint8_t>((1.0f - revT) * 70.0f);
            context.Render.DrawRectangle(contentW, objH, Transform2D{Vector2f{cardRect.X + xSlide, rowCY}}, Color{100, 255, 175, flashA});
        }

        const float starBadgeCX = left + padX + 54.0f + xSlide;
        const float miniSpacing = 22.0f;
        const float miniStartX = starBadgeCX - static_cast<float>(cond.StarIndex - 1) * (miniSpacing * 0.5f);
        for (int k = 0; k < cond.StarIndex; ++k)
        {
            DrawResultsStar(context, Vector2f{miniStartX + static_cast<float>(k) * miniSpacing, rowCY}, 9.5f,
                            validated ? Color{255, 215, 65, rowA} : Color{115, 128, 156, static_cast<uint8_t>(rowA * 0.75f)},
                            validated ? Color{255, 245, 175, rowA} : Color{155, 168, 198, static_cast<uint8_t>(rowA * 0.85f)});
        }

        const float textX = left + padX + 118.0f + xSlide;
        context.Render.DrawText(cond.Title, m_bodyFontId, 21.0f,
                                Transform2D{Vector2f{textX, rowCY - 25.0f}},
                                validated ? Color{238, 255, 245, rowA} : Color{216, 226, 244, rowA});
        context.Render.DrawText(cond.Description, m_bodyFontId, 18.0f,
                                Transform2D{Vector2f{textX, rowCY + 2.0f}},
                                validated ? Color{170, 232, 198, rowA} : Color{162, 176, 204, rowA});

        const Vector2f iconCenter{right - padX - 40.0f + xSlide, rowCY};
        if (validated)
        {
            const float scale = std::max(0.1f, checkT);
            context.Render.DrawCircle(20.0f * scale, Transform2D{iconCenter}, Color{46, 186, 118, rowA});
            DrawResultsCheckmark(context, iconCenter, scale, Color{255, 255, 255, rowA});
        }
        else if (revT >= 0.85f)
        {
            context.Render.DrawCircle(18.0f, Transform2D{iconCenter}, Color{26, 30, 44, rowA});
            context.Render.DrawCircleOutline(18.0f, Transform2D{iconCenter}, Color{96, 106, 134, rowA}, 1.8f);
            DrawResultsCross(context, iconCenter, 0.9f, Color{138, 148, 176, rowA});
        }
        else
        {
            context.Render.DrawCircleOutline(18.0f, Transform2D{iconCenter}, Color{72, 86, 118, static_cast<uint8_t>(rowA * 0.7f)}, 1.8f);
        }
    }

    // 8. Staggered Per-Reward Cards (each reward pops in with visual & audio feedback!)
    const float rewardsLabelY = top + 868.0f;
    const float rewardsRowY = top + 936.0f;
    if (!snap.Rewards.empty())
    {
        context.Render.DrawText("REWARDS", m_fontId, 30.0f,
                                Transform2D{Vector2f{left + padX, rewardsLabelY}},
                                Color{255, 224, 118, cardAlpha});

        const int count = static_cast<int>(snap.Rewards.size());
        const float rGap = 16.0f;
        const float rW = (contentW - rGap * static_cast<float>(count - 1)) / static_cast<float>(count);
        const float rH = 68.0f;

        for (int i = 0; i < count; ++i)
        {
            const float revT = m_resultsState.GetRewardRevealProgress(i);
            if (revT <= 0.005f) continue;

            const auto& item = snap.Rewards[static_cast<size_t>(i)];
            const float pop = m_resultsState.GetRewardPopScale(i);
            const uint8_t rA = static_cast<uint8_t>(std::clamp(revT * 255.0f, 0.0f, 255.0f));
            const float cx = left + padX + rW * 0.5f + static_cast<float>(i) * (rW + rGap);
            const float drawW = rW * pop;
            const float drawH = rH * pop;

            const Color bg = item.IsSpecialUnlock
                                 ? ScaleColor(item.Accent, 0.20f, static_cast<uint8_t>(revT * 246.0f))
                                 : Color{24, 28, 44, static_cast<uint8_t>(revT * 242.0f)};
            context.Render.DrawRectangle(drawW, drawH, Transform2D{Vector2f{cx, rewardsRowY}}, bg);
            context.Render.DrawRectangleOutline(drawW, drawH, Transform2D{Vector2f{cx, rewardsRowY}},
                                                WithAlpha(item.Accent, rA), item.IsSpecialUnlock ? 2.4f : 1.8f);
            if (revT < 0.95f)
            {
                context.Render.DrawRectangle(drawW, drawH, Transform2D{Vector2f{cx, rewardsRowY}},
                                             WithAlpha(item.Accent, static_cast<uint8_t>((1.0f - revT) * 90.0f)));
            }
            const float fontSize = (count >= 4) ? 16.5f : 19.0f;
            context.Render.DrawTextCentered(item.Label, m_bodyFontId, fontSize,
                                            Transform2D{Vector2f{cx, rewardsRowY - 1.0f}},
                                            WithAlpha(item.IsSpecialUnlock ? Colors::White : item.Accent, rA));
        }
    }

    // Celebratory star & reward sparkles
    for (const auto& sp : m_resultsSparkles)
    {
        const float a = std::clamp(sp.Life / std::max(0.01f, sp.MaxLife), 0.0f, 1.0f);
        context.Render.DrawCircle(sp.Size * (0.4f + 0.6f * a), Transform2D{sp.Pos},
                                  WithAlpha(sp.Tint, static_cast<uint8_t>(a * 245.0f)));
    }

    // 9. Action Buttons: CONTINUE & BACK
    const float btnAlphaF = m_resultsState.GetButtonsAlpha();
    if (btnAlphaF > 0.01f)
    {
        const uint8_t btnA = static_cast<uint8_t>(btnAlphaF * 255.0f);
        const bool contFocused = (m_resultsState.GetFocusedButton() == 0) || m_resultsContinueHovered;
        const bool backFocused = (m_resultsState.GetFocusedButton() == 1) || m_resultsBackHovered;

        context.Render.DrawRectangle(contentW, 2.0f,
                                     Transform2D{Vector2f{cardRect.X, contBtn.Y - contBtn.H * 0.5f - 24.0f}},
                                     Color{48, 64, 96, static_cast<uint8_t>(btnAlphaF * 200.0f)});

        // CONTINUE button (bespoke arcade primary button sprite)
        const float contLift = contFocused ? -3.0f : 0.0f;
        const uint32_t contTex = contFocused ? m_uiBtnPrimaryHoverTexId : m_uiBtnPrimaryTexId;
        if (contTex != 0)
        {
            const float sx = (contBtn.W + 20.0f) / 320.0f;
            const float sy = (contBtn.H + 20.0f) / 84.0f;
            SpriteComponent btnSp{contTex, Color{255, 255, 255, btnA}};
            context.Render.DrawSprite(btnSp, Transform2D{Vector2f{contBtn.X, contBtn.Y + contLift}, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
        }
        else
        {
            context.Render.DrawRectangle(contBtn.W, contBtn.H, Transform2D{Vector2f{contBtn.X, contBtn.Y + contLift}}, WithAlpha(snap.PrimaryAccent, btnA));
        }
        context.Render.DrawTextCentered("CONTINUE", m_fontId, 44.0f,
                                        Transform2D{Vector2f{contBtn.X, contBtn.Y + contLift - 2.0f}},
                                        Color{255, 255, 255, btnA});

        // BACK button (bespoke secondary button sprite)
        const float backLift = backFocused ? -3.0f : 0.0f;
        const uint32_t backTex = backFocused ? m_uiBtnSecondaryHoverTexId : m_uiBtnSecondaryTexId;
        if (backTex != 0)
        {
            const float sx = (backBtn.W + 20.0f) / 320.0f;
            const float sy = (backBtn.H + 20.0f) / 84.0f;
            SpriteComponent btnSp{backTex, Color{255, 255, 255, btnA}};
            context.Render.DrawSprite(btnSp, Transform2D{Vector2f{backBtn.X, backBtn.Y + backLift}, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
        }
        else
        {
            context.Render.DrawRectangle(backBtn.W, backBtn.H, Transform2D{Vector2f{backBtn.X, backBtn.Y + backLift}}, Color{24, 32, 50, btnA});
        }
        context.Render.DrawTextCentered("BACK", m_fontId, 44.0f,
                                        Transform2D{Vector2f{backBtn.X, backBtn.Y + backLift - 2.0f}},
                                        Color{255, 255, 255, btnA});
    }
}


void StoryScene::RenderDialogueModal(GameContext& context)
{
    const auto& chapter = m_chapters[static_cast<size_t>(m_currentChapterIndex)];
    const auto& cards = m_isIntroDialogue ? chapter.IntroDialogue : chapter.OutroDialogue;
    if (m_dialogueCardIndex >= cards.size()) return;

    const auto& card = cards[m_dialogueCardIndex];

    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float modalWidth = std::min(1440.0f, viewSize.X - 200.0f);
    const float modalHeight = 230.0f;
    const float modalCenterX = viewSize.X * 0.5f;
    const float modalCenterY = viewSize.Y - 160.0f;
    const Vector2f modalPos{modalCenterX, modalCenterY};

    context.Render.DrawRectangle(modalWidth, modalHeight, Transform2D{modalPos}, Color{12, 16, 28, 248});

    const float left = modalCenterX - modalWidth * 0.5f;
    const float right = modalCenterX + modalWidth * 0.5f;
    const float top = modalCenterY - modalHeight * 0.5f;
    const float bottom = modalCenterY + modalHeight * 0.5f;

    context.Render.DrawLine(Vector2f{left, top}, Vector2f{right, top}, card.SpeakerColor, 4.0f);
    context.Render.DrawLine(Vector2f{left, bottom}, Vector2f{right, bottom}, Color{54, 68, 96, 220}, 2.0f);
    context.Render.DrawLine(Vector2f{left, top}, Vector2f{left, bottom}, Color{54, 68, 96, 220}, 2.0f);
    context.Render.DrawLine(Vector2f{right, top}, Vector2f{right, bottom}, Color{54, 68, 96, 220}, 2.0f);

    const std::string speakerHeader = card.SpeakerName + "   -   " + card.SpeakerRole;
    context.Render.DrawText(speakerHeader,
                            m_fontId, 34.0f,
                            Transform2D{Vector2f{left + 40.0f, top + 22.0f}},
                            card.SpeakerColor);

    const std::string visibleText = card.Text.substr(0, static_cast<size_t>(std::max(0, m_dialogueVisibleChars)));
    const std::string wrappedText = context.Render.WrapText(visibleText, modalWidth - 80.0f, m_bodyFontId, 26.0f);
    context.Render.DrawText(wrappedText,
                            m_bodyFontId, 26.0f,
                            Transform2D{Vector2f{left + 40.0f, top + 76.0f}},
                            Color{236, 244, 255, 255});
}
