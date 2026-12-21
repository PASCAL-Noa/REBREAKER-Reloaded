#include "UI/GameplayHudFrame.h"
#include "Story/StoryRenderHelpers.h"
#include "Core/GameContext.h"
#include "Core/InputManager.h"
#include "Graphics/Renderer.h"
#include "Resources/ResourceManager.h"
#include "AudioMixer.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using StoryHelpers::WithAlpha;

void GameplayHudFrame::LoadAssets(ResourceManager& resources, uint32_t arcadeFontId, uint32_t bodyFontId,
                                  uint32_t heartRedTexId, uint32_t heartYellowTexId, uint32_t heartGreenTexId,
                                  uint32_t fireTexId)
{
    m_arcadeFontId     = arcadeFontId;
    m_bodyFontId       = (bodyFontId != 0) ? bodyFontId : arcadeFontId;
    m_heartRedTexId    = heartRedTexId;
    m_heartYellowTexId = (heartYellowTexId != 0) ? heartYellowTexId : heartRedTexId;
    m_heartGreenTexId  = (heartGreenTexId != 0) ? heartGreenTexId : m_heartYellowTexId;
    m_fireTexId        = fireTexId;

    m_slotPanelTexId     = resources.LoadResource("Resources/sprite/ui/hud/hud_slot_panel.png");
    m_bestPanelTexId     = resources.LoadResource("Resources/sprite/ui/hud/hud_best_panel.png");
    m_barHousingTexId    = resources.LoadResource("Resources/sprite/ui/hud/hud_bar_housing.png");
    m_stageBadgeTexId    = resources.LoadResource("Resources/sprite/ui/hud/hud_stage_badge.png");
    m_btnPauseTexId      = resources.LoadResource("Resources/sprite/ui/hud/hud_btn_pause.png");
    m_btnPauseHoverTexId = resources.LoadResource("Resources/sprite/ui/hud/hud_btn_pause_hover.png");

    m_hoverSfxId   = resources.LoadResource("Resources/audio/sfx/ui_hover.wav");
    m_clickSfxId   = resources.LoadResource("Resources/audio/sfx/ui_click.wav");
    m_newBestSfxId = resources.LoadResource("Resources/audio/sfx/achievement_unlock.wav");
    if (m_newBestSfxId == 0)
    {
        m_newBestSfxId = resources.LoadResource("Resources/audio/sfx/powerup_buff.wav");
    }

    m_bestSparkles.reserve(24);
}

void GameplayHudFrame::Reset()
{
    m_smoothedProgress = 0.0f;
    m_smoothedComboScale = 0.0f;
    m_lifeLostFlashTimer = 0.0f;
    m_lifeGainedFlashTimer = 0.0f;
    m_lastScore = 0;
    m_scoreBumpTimer = 0.0f;
    m_comboBumpTimer = 0.0f;
    m_lastCombo = 1;
    m_bestBaselineCaptured = false;
    m_initialBestScore = 0;
    m_hasBeatenBestThisRun = false;
    m_newBestCelebrateTimer = 0.0f;
    m_bestSparkles.clear();
    m_pauseHovered = false;
    m_ultimateHovered = false;
}

GameplayHudFrame::Layout GameplayHudFrame::ComputeLayout(const Vector2f& viewSize, float /*cameraZoom*/) noexcept
{
    Layout l;
    // Lock HUD geometry strictly to the canonical 0.75 world camera zoom & integer pixel coordinates
    // so brick-hit micro-zooms and camera shake NEVER make HUD elements tremble or shimmer!
    constexpr float kCanonicalZoom = 0.75f;
    const float worldToUi = 1.0f / kCanonicalZoom;

    const float maxTvH = viewSize.Y * 0.75f;
    const float tvH = std::min(StoryHelpers::kTvHeight * worldToUi, maxTvH);
    const float tvW = std::min(StoryHelpers::kTvWidth * worldToUi, std::min(viewSize.X * 0.92f, tvH * (16.0f / 9.0f)));
    const float cx = std::round(viewSize.X * 0.5f);
    const float cy = std::round(viewSize.Y * 0.5f);

    const float minVerticalMargin = std::max(40.0f, viewSize.Y * 0.10f);
    l.TvLeft   = std::round(std::max(0.0f, cx - tvW * 0.5f));
    l.TvRight  = std::round(std::min(viewSize.X, cx + tvW * 0.5f));
    l.TvTop    = std::round(std::max(minVerticalMargin, cy - tvH * 0.5f));
    l.TvBottom = std::round(std::min(viewSize.Y - minVerticalMargin, cy + tvH * 0.5f));

    l.TopBarY    = std::round(l.TvTop * 0.5f);
    l.BottomBarY = std::round((l.TvBottom + viewSize.Y) * 0.5f);

    const float sx   = std::clamp(viewSize.X / 2844.44f, 0.42f, 1.25f);
    const float topH = std::round(std::min(116.0f * sx, l.TvTop * 0.68f));
    const float btnH = std::round(std::min(94.0f * sx,  l.TvTop * 0.58f));
    const float botH = std::round(std::min(100.0f * sx, (viewSize.Y - l.TvBottom) * 0.64f));

    auto snapBox = [](float x, float y, float w, float h) noexcept {
        return RectBox{std::round(x), std::round(y), std::round(w), std::round(h)};
    };

    // Top Floating Retro-Arcade HUD Strip (pixel-locked, zero trembling, scales across 720p/1080p/ultrawide):
    // [ 1-1 ] [ SCORE + FLAME + xN ]   [=== LEVEL PROGRESS / BOSS HP ===]   [ BEST ] [ HEARTS ] [ || ]
    const float outerPad = std::round(86.0f * sx);
    const float badgeW   = std::round(140.0f * sx);
    const float pauseW   = std::round(136.0f * sx);

    l.StageBadge     = snapBox(outerPad + badgeW * 0.5f, l.TopBarY, badgeW, btnH);
    l.PauseBtn       = snapBox(viewSize.X - outerPad - pauseW * 0.5f, l.TopBarY, pauseW, btnH);

    const float barW = std::round(792.0f * sx);
    l.ProgressBarBox = snapBox(cx, l.TopBarY, barW, std::min(100.0f * sx, l.TvTop * 0.60f));

    const float leftStart = l.StageBadge.X + badgeW * 0.5f + 24.0f * sx;
    const float leftEnd   = l.ProgressBarBox.X - barW * 0.5f - 36.0f * sx;
    const float scoreW    = std::max(140.0f * sx, leftEnd - leftStart);
    l.ScoreComboBox       = snapBox((leftStart + leftEnd) * 0.5f, l.TopBarY, scoreW, topH);

    const float rightStart = l.ProgressBarBox.X + barW * 0.5f + 36.0f * sx;
    const float rightEnd   = l.PauseBtn.X - pauseW * 0.5f - 24.0f * sx;
    const float rightW     = std::max(160.0f * sx, rightEnd - rightStart);
    const float gap        = 20.0f * sx;
    const float bestW      = std::max(70.0f * sx, (rightW - gap) * 0.51f);
    const float heartsW    = std::max(70.0f * sx, (rightW - gap) * 0.49f);
    l.BestScoreBox         = snapBox(rightStart + bestW * 0.5f, l.TopBarY, bestW, topH);
    l.HeartsBox            = snapBox(rightEnd - heartsW * 0.5f, l.TopBarY, heartsW, topH);

    // Bottom Floating HUD: Ultimate Bar shifted LEFT + 3 Event/Power-Up Visualizers aligned to its right!
    const float botLeft = l.TvLeft;
    const float botRight = l.TvRight;
    const float botSpan = std::max(480.0f * sx, botRight - botLeft);
    const float ultGap = std::round(28.0f * sx);
    const float evGap  = std::round(18.0f * sx);
    const float ultW   = std::round(botSpan * 0.30f);
    const float evAreaW = std::max(120.0f * sx, botSpan - ultW - ultGap);
    const float evW    = std::round((evAreaW - evGap * 2.0f) / 3.0f);

    l.UltimateBox = snapBox(botLeft + ultW * 0.5f, l.BottomBarY, ultW, botH);
    const float evStartX = botLeft + ultW + ultGap;
    for (size_t i = 0; i < GameplayHudState::kMaxEventSlots; ++i)
    {
        const float ex = evStartX + static_cast<float>(i) * (evW + evGap) + evW * 0.5f;
        l.EventBoxes[i] = snapBox(ex, l.BottomBarY, evW, botH);
    }

    return l;
}

void GameplayHudFrame::SpawnBestRecordSparkles(const RectBox& bestBox)
{
    m_bestSparkles.clear();
    constexpr int kCount = 18;
    for (int i = 0; i < kCount; ++i)
    {
        const float angle = (static_cast<float>(i) / static_cast<float>(kCount)) * 2.0f * StoryHelpers::kPi;
        const float speed = 95.0f + static_cast<float>((i * 37) % 115);
        BestSparkle sp;
        sp.Pos = Vector2f{
            bestBox.X + std::cos(angle) * (bestBox.W * 0.36f),
            bestBox.Y + std::sin(angle) * (bestBox.H * 0.30f)
        };
        sp.Vel = Vector2f{std::cos(angle) * speed, std::sin(angle) * speed - 18.0f};
        sp.MaxLife = 0.55f + static_cast<float>((i * 23) % 35) * 0.01f;
        sp.Life = sp.MaxLife;
        sp.Size = 3.5f + static_cast<float>(i % 3) * 1.4f;
        sp.Tint = (i % 3 == 0) ? Color{255, 248, 190, 255}
                               : ((i % 2 == 0) ? Color{255, 206, 65, 255} : Color{255, 162, 55, 255});
        m_bestSparkles.push_back(sp);
    }
}

GameplayHudAction GameplayHudFrame::Update(float dt, GameContext& context, const GameplayHudState& state)
{
    m_animTime += dt;
    m_flameAnimTimer += dt;

    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const Layout layout = ComputeLayout(viewSize, state.CameraZoom);

    // Smooth bar fill interpolation
    const float targetBar = state.IsBossBar
        ? std::clamp(state.BossHealthRatio, 0.0f, 1.0f)
        : std::clamp(state.LevelProgress, 0.0f, 1.0f);
    m_smoothedProgress += (targetBar - m_smoothedProgress) * std::min(1.0f, dt * 11.0f);

    // Combo flame scale & bump animation
    const float targetFlameScale = (state.ComboMultiplier > 1)
        ? std::min(1.0f + static_cast<float>(state.ComboMultiplier - 1) * 0.22f, 2.0f)
        : 0.0f;
    m_smoothedComboScale += (targetFlameScale - m_smoothedComboScale) * std::min(1.0f, dt * 10.0f);

    if (state.Score > m_lastScore)
    {
        m_scoreBumpTimer = 0.22f;
    }
    m_lastScore = state.Score;
    if (m_scoreBumpTimer > 0.0f) m_scoreBumpTimer = std::max(0.0f, m_scoreBumpTimer - dt);

    if (state.ComboMultiplier > m_lastCombo)
    {
        m_comboBumpTimer = 0.28f;
    }
    m_lastCombo = state.ComboMultiplier;
    if (m_comboBumpTimer > 0.0f) m_comboBumpTimer = std::max(0.0f, m_comboBumpTimer - dt);

    // Capture pre-run Best Score baseline once per stage/run so live HighScore updates still trigger celebration!
    if (!m_bestBaselineCaptured)
    {
        m_initialBestScore = state.BestScore;
        m_bestBaselineCaptured = true;
    }

    // Detect the exact moment the player beats their previous Best Score!
    if (!m_hasBeatenBestThisRun && m_initialBestScore > 0 && state.Score > m_initialBestScore)
    {
        m_hasBeatenBestThisRun = true;
        m_newBestCelebrateTimer = 2.4f;
        SpawnBestRecordSparkles(layout.BestScoreBox);
        if (state.AudioEnabled && m_newBestSfxId != 0)
        {
            context.Audio.PlaySfx(m_newBestSfxId, 68.0f, 1.08f);
        }
    }
    if (m_newBestCelebrateTimer > 0.0f)
    {
        m_newBestCelebrateTimer = std::max(0.0f, m_newBestCelebrateTimer - dt);
    }

    // Update golden record-broken sparkles
    for (auto it = m_bestSparkles.begin(); it != m_bestSparkles.end(); )
    {
        it->Pos += it->Vel * dt;
        it->Vel *= std::max(0.0f, 1.0f - dt * 2.6f);
        it->Life -= dt;
        if (it->Life <= 0.0f) it = m_bestSparkles.erase(it);
        else ++it;
    }

    // Life lost red flash / life gained emerald heal flash inside Hearts bay
    if (state.Lives < m_lastLives)
    {
        m_lifeLostFlashTimer = 0.45f;
    }
    else if (state.Lives > m_lastLives)
    {
        m_lifeGainedFlashTimer = 0.45f;
    }
    m_lastLives = state.Lives;
    if (m_lifeLostFlashTimer > 0.0f) m_lifeLostFlashTimer = std::max(0.0f, m_lifeLostFlashTimer - dt);
    if (m_lifeGainedFlashTimer > 0.0f) m_lifeGainedFlashTimer = std::max(0.0f, m_lifeGainedFlashTimer - dt);

    // Button hit-testing (mouse & touch via logical UI coordinates)
    const bool prevPause = m_pauseHovered;
    const bool prevUlt   = m_ultimateHovered;

    if (!state.AllowButtons)
    {
        m_pauseHovered = false;
        m_ultimateHovered = false;
        return GameplayHudAction::None;
    }

    auto [mx, my] = context.Input.GetMousePosition();
    const Vector2f mousePos{mx, my};
    m_pauseHovered    = layout.PauseBtn.Contains(mousePos);
    m_ultimateHovered = !state.IsPaused && state.UltimateReady && !state.UltimateBlocked &&
                        layout.UltimateBox.Contains(mousePos);

    if (((m_pauseHovered && !prevPause) || (m_ultimateHovered && !prevUlt)) &&
        state.AudioEnabled && m_hoverSfxId != 0)
    {
        context.Audio.PlaySfx(m_hoverSfxId, 38.0f, 1.12f);
    }

    if (context.Input.IsMouseButtonPress(MouseButton::Left))
    {
        if (m_pauseHovered)
        {
            if (state.AudioEnabled && m_clickSfxId != 0) context.Audio.PlaySfx(m_clickSfxId, 58.0f, 1.05f);
            return GameplayHudAction::TogglePause;
        }
        if (m_ultimateHovered)
        {
            return GameplayHudAction::TriggerUltimate;
        }
    }

    return GameplayHudAction::None;
}

void GameplayHudFrame::DrawStretchedSprite(Renderer& render, uint32_t texId, const Vector2f& center,
                                           float targetW, float targetH, const Color& tint, bool flipX) const
{
    if (texId == 0 || targetW <= 0.5f || targetH <= 0.5f) return;
    const Vector2f texSize = render.GetTextureSize(texId);
    if (texSize.X <= 0.5f || texSize.Y <= 0.5f) return;

    const float sx = (targetW / texSize.X) * (flipX ? -1.0f : 1.0f);
    const float sy = targetH / texSize.Y;
    render.DrawSprite(SpriteComponent{texId, tint}, Transform2D{center, 0.0f, Vector2f{sx, sy}}, BlendMode::Alpha);
}

void GameplayHudFrame::DrawTextCrisp(Renderer& render, const std::string& text, uint32_t fontId, float fontSize,
                                     const Vector2f& pos, const Color& color) const
{
    if (fontId == 0 || text.empty()) return;
    const Color shadowCol{4, 4, 10, static_cast<uint8_t>(std::min<int>(255, static_cast<int>(color.a)))};
    render.DrawText(text, fontId, fontSize, Transform2D{Vector2f{std::round(pos.X) + 2.0f, std::round(pos.Y) + 2.0f}}, shadowCol);
    render.DrawText(text, fontId, fontSize, Transform2D{Vector2f{std::round(pos.X), std::round(pos.Y)}}, color);
}

void GameplayHudFrame::DrawTextCenteredCrisp(Renderer& render, const std::string& text, uint32_t fontId, float fontSize,
                                             const Vector2f& center, const Color& color) const
{
    if (fontId == 0 || text.empty()) return;
    const Color shadowCol{4, 4, 10, static_cast<uint8_t>(std::min<int>(255, static_cast<int>(color.a)))};
    render.DrawTextCentered(text, fontId, fontSize, Transform2D{Vector2f{std::round(center.X) + 2.0f, std::round(center.Y) + 2.0f}}, shadowCol);
    render.DrawTextCentered(text, fontId, fontSize, Transform2D{Vector2f{std::round(center.X), std::round(center.Y)}}, color);
}

void GameplayHudFrame::Render(Renderer& render, const GameplayHudState& state) const
{
    const Vector2f viewSize = render.GetLogicalViewSize();
    const Layout layout = ComputeLayout(viewSize, state.CameraZoom);

    // 0. Stylized CRT / Cyber-Arcade Bezel Contour framing the active playfield (pixel-locked, zero trembling)
    RenderArenaBezelContour(render, layout, state);

    // Clean, rock-steady floating retro-arcade HUD over the seamlessly extended background
    RenderStageBadge(render, layout, state);
    RenderScoreAndComboInline(render, layout, state);
    RenderProgressOrBossBar(render, layout, state);
    RenderBestScore(render, layout, state);
    RenderHearts(render, layout, state);

    // Tactile Pause Button (top-right)
    const uint32_t pauseTex = (m_pauseHovered || state.IsPaused) ? m_btnPauseHoverTexId : m_btnPauseTexId;
    if (pauseTex != 0)
    {
        DrawStretchedSprite(render, pauseTex, Vector2f{layout.PauseBtn.X, layout.PauseBtn.Y},
                            layout.PauseBtn.W, layout.PauseBtn.H);
    }

    // Bottom Floating HUD: Ultimate Gauge (left) + 3 Event Visualizers (right)
    RenderUltimateBar(render, layout, state);
    RenderEventVisualizers(render, layout, state);
}

void GameplayHudFrame::RenderArenaBezelContour(Renderer& render, const Layout& layout, const GameplayHudState& state) const
{
    const float tvW = layout.TvRight - layout.TvLeft;
    const float tvH = layout.TvBottom - layout.TvTop;
    if (tvW <= 10.0f || tvH <= 10.0f) return;

    const Vector2f tvCenter{
        std::round((layout.TvLeft + layout.TvRight) * 0.5f),
        std::round((layout.TvTop + layout.TvBottom) * 0.5f)
    };

    // Reactively tint contour on life loss (crimson flash) or high combo (warm gold/cyan glow)
    Color frameColor = state.AccentColor;
    float pulse = 0.5f + 0.5f * std::sin(m_animTime * 4.5f);
    if (m_lifeLostFlashTimer > 0.0f)
    {
        frameColor = Color{255, 58, 86, 255};
    }
    else if (state.ComboMultiplier >= 5)
    {
        frameColor = Color{255, 130, 82, 255};
    }
    else if (state.ComboMultiplier >= 3)
    {
        frameColor = Color{255, 212, 78, 255};
    }

    const uint8_t outerAlpha = (m_lifeLostFlashTimer > 0.0f)
        ? static_cast<uint8_t>(160 + (m_lifeLostFlashTimer / 0.45f) * 95.0f)
        : static_cast<uint8_t>(95 + (state.ComboMultiplier >= 3 ? 55 * pulse : 20 * pulse));

    // Subtle dark outer chassis rim + crisp neon CRT playfield contour
    render.DrawRectangleOutline(tvW + 10.0f, tvH + 10.0f, Transform2D{tvCenter}, Color{8, 12, 22, 185}, 4.0f);
    render.DrawRectangleOutline(tvW + 2.0f, tvH + 2.0f, Transform2D{tvCenter}, WithAlpha(frameColor, outerAlpha), 2.0f);

    // Stylized Cyber-Arcade L-Corner Brackets anchoring the 4 corners of the CRT viewport
    const float armLen = std::clamp(tvW * 0.032f, 26.0f, 64.0f);
    const float pad = 5.0f;
    const float left = layout.TvLeft - pad;
    const float right = layout.TvRight + pad;
    const float top = layout.TvTop - pad;
    const float bottom = layout.TvBottom + pad;
    const Color cornerCol = WithAlpha(frameColor, static_cast<uint8_t>(std::min(255, static_cast<int>(outerAlpha) + 85)));

    // Top-Left
    render.DrawLine(Vector2f{left, top}, Vector2f{left + armLen, top}, cornerCol, 3.2f);
    render.DrawLine(Vector2f{left, top}, Vector2f{left, top + armLen}, cornerCol, 3.2f);
    // Top-Right
    render.DrawLine(Vector2f{right, top}, Vector2f{right - armLen, top}, cornerCol, 3.2f);
    render.DrawLine(Vector2f{right, top}, Vector2f{right, top + armLen}, cornerCol, 3.2f);
    // Bottom-Left
    render.DrawLine(Vector2f{left, bottom}, Vector2f{left + armLen, bottom}, cornerCol, 3.2f);
    render.DrawLine(Vector2f{left, bottom}, Vector2f{left, bottom - armLen}, cornerCol, 3.2f);
    // Bottom-Right
    render.DrawLine(Vector2f{right, bottom}, Vector2f{right - armLen, bottom}, cornerCol, 3.2f);
    render.DrawLine(Vector2f{right, bottom}, Vector2f{right, bottom - armLen}, cornerCol, 3.2f);
}

void GameplayHudFrame::RenderStageBadge(Renderer& render, const Layout& layout, const GameplayHudState& state) const
{
    const auto& r = layout.StageBadge;
    if (m_stageBadgeTexId != 0)
    {
        DrawStretchedSprite(render, m_stageBadgeTexId, Vector2f{r.X, r.Y}, r.W, r.H);
    }

    if (m_arcadeFontId != 0 && !state.StageCode.empty())
    {
        const Color codeCol = state.IsBossBar ? Color{255, 125, 198, 255} : Color{140, 248, 232, 255};
        DrawTextCenteredCrisp(render, state.StageCode, m_arcadeFontId, 36.0f,
                              Vector2f{r.X, r.Y + 2.0f}, codeCol);
    }
}

void GameplayHudFrame::RenderScoreAndComboInline(Renderer& render, const Layout& layout, const GameplayHudState& state) const
{
    const auto& r = layout.ScoreComboBox;
    if (m_slotPanelTexId != 0)
    {
        DrawStretchedSprite(render, m_slotPanelTexId, Vector2f{r.X, r.Y}, r.W, r.H);
    }
    if (m_arcadeFontId == 0) return;

    // Single-line classic arcade layout: [ SCORE 12450   🔥 x4 ] with score-bump & combo decay gauge
    const float leftPad = r.X - r.W * 0.5f + 26.0f;
    const float rightLimit = r.X + r.W * 0.5f - 28.0f;
    const std::string scoreLine = "SCORE " + std::to_string(state.Score);
    const float scoreBump = (m_scoreBumpTimer > 0.0f) ? (m_scoreBumpTimer / 0.22f) : 0.0f;
    const float scoreFont = 40.0f + scoreBump * 5.0f;
    const Vector2f scoreSize = render.GetTextSize(scoreLine, m_arcadeFontId, scoreFont);
    const Color scoreCol = (scoreBump > 0.15f) ? Color{175, 248, 255, 255} : Color{250, 252, 255, 255};

    DrawTextCrisp(render, scoreLine, m_arcadeFontId, scoreFont,
                  Vector2f{leftPad, r.Y - scoreSize.Y * 0.62f},
                  scoreCol);

    // Inline Animated Flame + Multiplier + Combo Decay Gauge right after Score
    const bool comboActive = (state.ComboMultiplier > 1);
    if (comboActive || m_smoothedComboScale > 0.05f)
    {
        const float flameX = std::min(leftPad + scoreSize.X + 44.0f, rightLimit - 96.0f);
        const float flameBaseY = r.Y + 20.0f;
        const float bump = (m_comboBumpTimer > 0.0f) ? (1.0f + (m_comboBumpTimer / 0.28f) * 0.25f) : 1.0f;

        if (m_fireTexId != 0)
        {
            const int frame = static_cast<int>(m_flameAnimTimer / 0.085f) % 8;
            SpriteComponent flameSp{m_fireTexId, Colors::White};
            flameSp.TextureRect = IntRect{frame * 20, 0, 20, 24};
            flameSp.Origin = Vector2f{10.0f, 22.0f};

            const float s = (1.65f + m_smoothedComboScale * 0.72f) * bump;
            render.DrawSprite(flameSp, Transform2D{Vector2f{flameX, flameBaseY}, 0.0f, Vector2f{s, s}}, BlendMode::Alpha);
        }

        if (comboActive)
        {
            const Color multCol = (state.ComboMultiplier >= 5)
                ? Color{255, 105, 82, 255}
                : ((state.ComboMultiplier >= 3) ? Color{255, 212, 72, 255} : Color{125, 244, 255, 255});
            const float multFont = 36.0f + ((m_comboBumpTimer > 0.0f) ? (m_comboBumpTimer / 0.28f) * 8.0f : 0.0f);
            DrawTextCrisp(render, "x" + std::to_string(state.ComboMultiplier), m_arcadeFontId, multFont,
                          Vector2f{flameX + 26.0f, r.Y - multFont * 0.58f}, multCol);

            // Thin neon Combo Decay Gauge beneath the combo indicator
            const float decayRatio = std::clamp(state.ComboTimerRatio, 0.0f, 1.0f);
            if (decayRatio > 0.01f)
            {
                const float gaugeW = 86.0f;
                const float gaugeH = 4.0f;
                const float gaugeX = flameX + 42.0f;
                const float gaugeY = r.Y + r.H * 0.5f - 14.0f;
                render.DrawRectangle(gaugeW, gaugeH, Transform2D{Vector2f{gaugeX, gaugeY}}, Color{18, 22, 36, 210});
                const float fillW = gaugeW * decayRatio;
                render.DrawRectangle(fillW, gaugeH,
                    Transform2D{Vector2f{gaugeX - gaugeW * 0.5f + fillW * 0.5f, gaugeY}},
                    multCol);
            }
        }
    }
}

void GameplayHudFrame::RenderBestScore(Renderer& render, const Layout& layout, const GameplayHudState& state) const
{
    const auto& r = layout.BestScoreBox;
    const uint32_t tex = (m_bestPanelTexId != 0) ? m_bestPanelTexId : m_slotPanelTexId;
    if (tex != 0)
    {
        DrawStretchedSprite(render, tex, Vector2f{r.X, r.Y}, r.W, r.H);
    }

    const bool celebrating = (m_newBestCelebrateTimer > 0.0f);
    const float celebT = std::clamp(m_newBestCelebrateTimer / 2.4f, 0.0f, 1.0f);
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 11.0f);

    // Golden glow burst & pulsing border when the player beats their Best Score!
    if (celebrating)
    {
        const uint8_t flashA = static_cast<uint8_t>(std::clamp((38.0f + 44.0f * pulse) * celebT, 0.0f, 95.0f));
        render.DrawRectangle(r.W + 14.0f, r.H + 12.0f, Transform2D{Vector2f{r.X, r.Y}},
                             Color{255, 212, 62, flashA}, BlendMode::Add);
        render.DrawRectangleOutline(r.W - 8.0f, r.H - 8.0f, Transform2D{Vector2f{r.X, r.Y}},
                                    Color{255, 232, 105, static_cast<uint8_t>(165 + 90 * pulse)}, 2.8f);
    }
    else if (m_hasBeatenBestThisRun)
    {
        render.DrawRectangleOutline(r.W - 10.0f, r.H - 10.0f, Transform2D{Vector2f{r.X, r.Y}},
                                    Color{255, 208, 72, 165}, 1.8f);
    }

    if (m_arcadeFontId != 0)
    {
        const float leftPad = r.X - r.W * 0.5f + 22.0f;
        const float rightEdge = r.X + r.W * 0.5f - 22.0f;

        // Top row: BEST label + crisp glowing "NEW!" tag once record is broken
        DrawTextCrisp(render, "BEST", m_bodyFontId, 20.0f,
                      Vector2f{leftPad, r.Y - 38.0f},
                      m_hasBeatenBestThisRun ? Color{255, 232, 105, 255} : Color{230, 192, 102, 240});

        if (m_hasBeatenBestThisRun)
        {
            const Color badgeBg = celebrating
                ? Color{255, static_cast<uint8_t>(188 + 55 * pulse), 45, 245}
                : Color{235, 172, 42, 225};
            const Vector2f badgePos{rightEdge - 38.0f, r.Y - 26.0f};
            render.DrawRectangle(72.0f, 24.0f, Transform2D{badgePos}, badgeBg);
            render.DrawTextCentered("NEW!", m_bodyFontId, 17.0f, Transform2D{badgePos}, Color{14, 10, 20, 255});
        }

        // Bottom row: Best Score value (pops slightly when beaten!)
        const uint32_t displayBest = std::max(state.BestScore, state.Score);
        const float bounce = celebrating ? (1.0f + std::sin(celebT * StoryHelpers::kPi * 4.0f) * 0.14f * celebT) : 1.0f;
        const float valFont = 33.0f * bounce;
        const Color valCol = celebrating
            ? Color{255, 250, 185, 255}
            : (m_hasBeatenBestThisRun ? Color{255, 228, 95, 255} : Color{250, 208, 105, 250});

        DrawTextCenteredCrisp(render, std::to_string(displayBest), m_arcadeFontId, valFont,
                              Vector2f{r.X, r.Y + 18.0f}, valCol);
    }

    // Golden celebration sparkles bursting outward from the BEST bay
    for (const auto& sp : m_bestSparkles)
    {
        const float ratio = std::clamp(sp.Life / std::max(0.01f, sp.MaxLife), 0.0f, 1.0f);
        const uint8_t a = static_cast<uint8_t>(ratio * 255.0f);
        render.DrawRectangle(sp.Size, sp.Size, Transform2D{sp.Pos, 45.0f}, WithAlpha(sp.Tint, a), BlendMode::Add);
    }
}

void GameplayHudFrame::RenderProgressOrBossBar(Renderer& render, const Layout& layout, const GameplayHudState& state) const
{
    const auto& r = layout.ProgressBarBox;
    if (m_barHousingTexId != 0)
    {
        DrawStretchedSprite(render, m_barHousingTexId, Vector2f{r.X, r.Y}, r.W, r.H);
    }

    const float ratio = std::clamp(m_smoothedProgress, 0.0f, 1.0f);
    const float pulse = 0.5f + 0.5f * std::sin(m_animTime * 8.5f);

    if (state.IsBossBar)
    {
        const float barW = r.W - 186.0f;
        const float barH = 26.0f;
        const Vector2f barCenter{r.X + 8.0f, r.Y};

        const Color borderCol = state.BossVulnerable
            ? Color{255, 224, 72, static_cast<uint8_t>(205 + 50 * pulse)}
            : (state.BossInvincible ? Color{135, 225, 255, 240} : WithAlpha(state.BossPrimaryColor, 225));

        if (state.BossVulnerable)
        {
            render.DrawRectangle(barW + 22.0f, barH + 18.0f, Transform2D{barCenter},
                                 Color{255, 215, 65, static_cast<uint8_t>(26 + 32 * pulse)}, BlendMode::Add);
        }

        render.DrawRectangle(barW + 6.0f, barH + 6.0f, Transform2D{barCenter}, Color{7, 6, 13, 250});
        render.DrawRectangleOutline(barW + 6.0f, barH + 6.0f, Transform2D{barCenter}, borderCol,
                                    state.BossVulnerable ? 2.6f : 1.8f);

        const Color fillCol = state.BossDamageFlash
            ? Color{255, 245, 245, 255}
            : (state.BossInvincible ? Color{115, 190, 240, 245}
                : (state.BossVulnerable ? Color{255, 215, 65, 255}
                    : ((state.BossRemainingPhases <= 1) ? Color{255, 58, 118, 255}
                        : ((state.BossRemainingPhases == 2) ? state.BossAccentColor : state.BossPrimaryColor))));
        if (ratio > 0.002f)
        {
            const float fillW = barW * ratio;
            const Vector2f fillPos{barCenter.X - barW * 0.5f + fillW * 0.5f, barCenter.Y};
            render.DrawRectangle(fillW, barH, Transform2D{fillPos}, fillCol);
            render.DrawRectangle(fillW, 5.0f, Transform2D{Vector2f{fillPos.X, fillPos.Y - barH * 0.28f}},
                                 Color{255, 255, 255, 115});
        }

        const float left = barCenter.X - barW * 0.5f;
        const float top = barCenter.Y - barH * 0.5f;
        const float bottom = barCenter.Y + barH * 0.5f;
        render.DrawLine(Vector2f{left + barW * 0.33f, top}, Vector2f{left + barW * 0.33f, bottom}, Color{255, 255, 255, 195}, 2.0f);
        render.DrawLine(Vector2f{left + barW * 0.66f, top}, Vector2f{left + barW * 0.66f, bottom}, Color{255, 255, 255, 195}, 2.0f);

        for (int p = 0; p < 3; ++p)
        {
            const Vector2f pipPos{r.X - r.W * 0.5f + 46.0f + static_cast<float>(p) * 20.0f, r.Y};
            const bool lit = (p < state.BossRemainingPhases);
            const Color pipCol = lit ? (state.BossVulnerable ? Color{255, 224, 72, 255} : state.BossAccentColor) : Color{58, 54, 78, 175};
            render.DrawRectangle(10.0f, 10.0f, Transform2D{pipPos, 45.0f}, lit ? pipCol : Color{12, 11, 20, 220});
            render.DrawRectangleOutline(10.0f, 10.0f, Transform2D{pipPos, 45.0f}, pipCol, 1.8f);
        }

        const Vector2f rightBadge{r.X + r.W * 0.5f - 48.0f, r.Y};
        if (state.BossGravityShiftActive)
        {
            const Vector2f gDir = state.BossGravityDir.Normalized();
            const Vector2f perp{-gDir.Y, gDir.X};
            render.DrawCircle(16.0f, Transform2D{rightBadge}, Color{24, 14, 44, 235});
            render.DrawCircleOutline(16.0f, Transform2D{rightBadge}, Color{220, 105, 255, 245}, 2.2f);
            const Vector2f tail = rightBadge - gDir * 7.0f;
            const Vector2f tip  = rightBadge + gDir * 8.0f;
            render.DrawLine(tail, tip, Color{245, 225, 255, 255}, 2.8f);
            render.DrawLine(tip - gDir * 5.0f + perp * 5.5f, tip, Color{245, 225, 255, 255}, 2.4f);
            render.DrawLine(tip - gDir * 5.0f - perp * 5.5f, tip, Color{245, 225, 255, 255}, 2.4f);
        }
        else
        {
            render.DrawCircle(11.0f, Transform2D{rightBadge}, WithAlpha(fillCol, 70), BlendMode::Add);
            render.DrawCircle(6.5f, Transform2D{rightBadge}, fillCol);
        }
    }
    else
    {
        const float barW = r.W - 154.0f;
        const float barH = 24.0f;
        const Vector2f barCenter{r.X - 24.0f, r.Y};

        render.DrawRectangle(barW + 6.0f, barH + 6.0f, Transform2D{barCenter}, Color{7, 6, 13, 250});
        render.DrawRectangleOutline(barW + 6.0f, barH + 6.0f, Transform2D{barCenter}, WithAlpha(state.AccentColor, 185), 1.8f);

        if (ratio > 0.002f)
        {
            const float fillW = barW * ratio;
            const Vector2f fillPos{barCenter.X - barW * 0.5f + fillW * 0.5f, barCenter.Y};
            const Color fillCol = (ratio >= 0.99f) ? Color{95, 255, 175, 255} : state.AccentColor;
            render.DrawRectangle(fillW, barH, Transform2D{fillPos}, fillCol);
            render.DrawRectangle(fillW, 4.5f, Transform2D{Vector2f{fillPos.X, fillPos.Y - barH * 0.28f}},
                                 Color{255, 255, 255, 125});
            if (ratio < 0.99f)
            {
                const float tipX = barCenter.X - barW * 0.5f + fillW;
                render.DrawCircle(7.0f, Transform2D{Vector2f{tipX, barCenter.Y}}, Color{225, 250, 255, 210}, BlendMode::Add);
            }
        }

        const float left = barCenter.X - barW * 0.5f;
        const float top = barCenter.Y - barH * 0.5f;
        const float bottom = barCenter.Y + barH * 0.5f;
        if (state.TotalWaves > 1)
        {
            for (int w = 1; w < state.TotalWaves; ++w)
            {
                const float tickX = left + barW * (static_cast<float>(w) / static_cast<float>(state.TotalWaves));
                render.DrawLine(Vector2f{tickX, top - 2.0f}, Vector2f{tickX, bottom + 2.0f}, Color{225, 240, 255, 210}, 2.4f);
            }
        }
        else
        {
            for (int q = 1; q <= 3; ++q)
            {
                const float tickX = left + barW * (0.25f * static_cast<float>(q));
                render.DrawLine(Vector2f{tickX, top}, Vector2f{tickX, bottom}, Color{10, 9, 18, 185}, 1.8f);
            }
        }

        if (m_arcadeFontId != 0)
        {
            const int pct = std::clamp(static_cast<int>(std::round(ratio * 100.0f)), 0, 100);
            DrawTextCenteredCrisp(render, std::to_string(pct) + "%", m_arcadeFontId, 26.0f,
                                  Vector2f{r.X + r.W * 0.5f - 48.0f, r.Y + 2.0f},
                                  Color{235, 248, 255, 250});
        }
    }
}

void GameplayHudFrame::RenderHearts(Renderer& render, const Layout& layout, const GameplayHudState& state) const
{
    const auto& r = layout.HeartsBox;
    if (m_slotPanelTexId != 0)
    {
        DrawStretchedSprite(render, m_slotPanelTexId, Vector2f{r.X, r.Y}, r.W, r.H);
    }

    if (m_lifeLostFlashTimer > 0.0f)
    {
        const uint8_t flashA = static_cast<uint8_t>((m_lifeLostFlashTimer / 0.45f) * 95.0f);
        render.DrawRectangle(r.W - 20.0f, r.H - 20.0f, Transform2D{Vector2f{r.X, r.Y}}, Color{255, 45, 75, flashA}, BlendMode::Add);
    }
    if (m_lifeGainedFlashTimer > 0.0f)
    {
        const uint8_t flashA = static_cast<uint8_t>((m_lifeGainedFlashTimer / 0.45f) * 95.0f);
        render.DrawRectangle(r.W - 20.0f, r.H - 20.0f, Transform2D{Vector2f{r.X, r.Y}}, Color{85, 255, 155, flashA}, BlendMode::Add);
    }

    const float spacing = std::min(92.0f, (r.W - 60.0f) / 3.0f);
    const float heartScale = std::clamp(spacing / 28.0f, 2.5f, 3.4f);

    for (int i = 0; i < 3; ++i)
    {
        const float hx = r.X + static_cast<float>(i - 1) * spacing;
        const Vector2f pos{hx, r.Y};

        int tier = 0;
        if (state.Lives > 0)
        {
            if (state.Lives <= 3)
            {
                tier = (i < state.Lives) ? 1 : 0;
            }
            else
            {
                const int extra = state.Lives - 3;
                tier = 1;
                if (extra >= i + 1) tier++;
                if (extra >= i + 4) tier++;
            }
        }

        if (tier > 0)
        {
            const uint32_t tex = (tier == 3) ? m_heartGreenTexId : ((tier == 2) ? m_heartYellowTexId : m_heartRedTexId);
            if (tex != 0)
            {
                float beat = 1.0f;
                if (state.Lives == 1 && i == 0)
                {
                    beat = 1.0f + 0.10f * std::max(0.0f, std::sin(m_animTime * 8.0f));
                }
                render.DrawSprite(SpriteComponent{tex, Colors::White},
                                  Transform2D{pos, 0.0f, Vector2f{heartScale * beat, heartScale * beat}},
                                  BlendMode::Alpha);
            }
        }
        else if (m_heartRedTexId != 0)
        {
            render.DrawSprite(SpriteComponent{m_heartRedTexId, Color{48, 44, 66, 68}},
                              Transform2D{pos, 0.0f, Vector2f{heartScale * 0.92f, heartScale * 0.92f}},
                              BlendMode::Alpha);
        }
    }
}

void GameplayHudFrame::RenderEventVisualizers(Renderer& render, const Layout& layout, const GameplayHudState& state) const
{
    for (size_t i = 0; i < GameplayHudState::kMaxEventSlots; ++i)
    {
        const auto& r = layout.EventBoxes[i];
        const auto& ev = state.Events[i];

        if (m_slotPanelTexId != 0)
        {
            DrawStretchedSprite(render, m_slotPanelTexId, Vector2f{r.X, r.Y}, r.W, r.H);
        }

        const float leftPad   = r.X - r.W * 0.5f + 22.0f;
        const float rightEdge = r.X + r.W * 0.5f - 22.0f;
        const float innerW    = std::max(40.0f, rightEdge - leftPad);

        if (ev.Active || ev.Warning)
        {
            const float pulse = 0.55f + 0.45f * std::sin(m_animTime * (ev.Warning ? 14.0f : 6.0f));
            const Color evCol = ev.Warning ? Color{255, 72, 92, 255} : ev.Tint;

            render.DrawRectangleOutline(r.W - 18.0f, r.H - 18.0f, Transform2D{Vector2f{r.X, r.Y}},
                                        WithAlpha(evCol, static_cast<uint8_t>(135 + 115 * pulse)), 2.4f);

            std::string evTitle = ev.Name.empty() ? "EVENT" : ev.Name;
            if (evTitle.size() > 14) evTitle = evTitle.substr(0, 13) + ".";
            DrawTextCrisp(render, evTitle, m_arcadeFontId, 23.0f,
                          Vector2f{leftPad, r.Y - 26.0f}, Colors::White);

            char timerBuf[24];
            std::snprintf(timerBuf, sizeof(timerBuf), "%.1fs", std::max(0.0f, ev.TimeRemaining));
            const std::string timerStr(timerBuf);
            const Vector2f tSz = render.GetTextSize(timerStr, m_arcadeFontId, 24.0f);
            DrawTextCrisp(render, timerStr, m_arcadeFontId, 24.0f,
                          Vector2f{rightEdge - tSz.X, r.Y - 26.0f}, evCol);

            // Live event countdown bar (ONLY rendered while this slot has an active/warning event)
            const float dur = std::max(0.01f, ev.Duration);
            const float remRatio = std::clamp(ev.TimeRemaining / dur, 0.0f, 1.0f);
            const float barY = r.Y + 20.0f;
            render.DrawRectangle(innerW, 9.0f, Transform2D{Vector2f{r.X, barY}}, Color{18, 16, 28, 240});
            if (remRatio > 0.005f)
            {
                const float fw = innerW * remRatio;
                render.DrawRectangle(fw, 9.0f, Transform2D{Vector2f{leftPad + fw * 0.5f, barY}}, evCol);
            }
        }
        else
        {
            // Quiet, static standby readout when slot is free (no animated bar, no extra dot)
            DrawTextCrisp(render, "EVENT " + std::to_string(i + 1), m_bodyFontId, 19.0f,
                          Vector2f{leftPad, r.Y - 12.0f}, Color{118, 114, 150, 185});
            const Vector2f dashSz = render.GetTextSize("--.-s", m_arcadeFontId, 23.0f);
            DrawTextCrisp(render, "--.-s", m_arcadeFontId, 23.0f,
                          Vector2f{rightEdge - dashSz.X, r.Y - 14.0f}, Color{94, 90, 124, 175});
        }
    }
}

void GameplayHudFrame::RenderUltimateBar(Renderer& render, const Layout& layout, const GameplayHudState& state) const
{
    const auto& r = layout.UltimateBox;
    if (m_barHousingTexId != 0)
    {
        DrawStretchedSprite(render, m_barHousingTexId, Vector2f{r.X, r.Y}, r.W, r.H);
    }

    const float fillRatio = std::clamp(state.UltimateRatio, 0.0f, 1.0f);
    const float readyPulse = 0.5f + 0.5f * std::sin(m_animTime * 10.0f);
    const float activePulse = 0.5f + 0.5f * std::sin(m_animTime * 9.0f);
    const bool readyBlinkOn = (std::fmod(m_animTime * 4.2f, 1.0f) < 0.58f);

    const float barW = r.W - 124.0f;
    const float barH = 30.0f;
    const Vector2f barCenter{r.X + 18.0f, r.Y};

    Color borderColor{84, 80, 118, 225};
    Color fillColor{65, 220, 255, 240};

    if (state.UltimateBlocked)
    {
        borderColor = Color{95, 215, 255, 235};
        fillColor   = Color{75, 115, 150, 200};
    }
    else if (state.UltimateDrainFlash)
    {
        const float p = 0.5f + 0.5f * std::sin(m_animTime * 20.0f);
        borderColor = Color{255, static_cast<uint8_t>(45 + 40 * p), static_cast<uint8_t>(85 * p), 255};
        fillColor   = Color{255, 65, 110, 245};
    }
    else if (state.UltimateReady)
    {
        borderColor = readyBlinkOn ? Color{255, 245, 145, 255} : Color{255, 180, 35, 235};
        fillColor   = readyBlinkOn ? Color{255, 232, 92, 255} : Color{235, 155, 28, 245};
        const uint8_t auraA = static_cast<uint8_t>((readyBlinkOn ? 62.0f : 18.0f) + (m_ultimateHovered ? 24.0f : 0.0f));
        render.DrawRectangle(barW + 28.0f, barH + 22.0f, Transform2D{barCenter},
                             Color{255, 215, 65, auraA}, BlendMode::Add);
    }
    else if (state.UltimateActive)
    {
        borderColor = Color{115, static_cast<uint8_t>(205 + 50 * activePulse), 255, 255};
        fillColor   = Color{185, 105, 255, 250};
    }

    render.DrawRectangle(barW + 6.0f, barH + 6.0f, Transform2D{barCenter}, Color{7, 6, 13, 250});
    render.DrawRectangleOutline(barW + 6.0f, barH + 6.0f, Transform2D{barCenter}, borderColor,
                                (state.UltimateReady || state.UltimateActive || state.UltimateDrainFlash) ? 2.8f : 1.8f);

    if (fillRatio > 0.005f)
    {
        const float filledW = barW * fillRatio;
        const float filledCenterX = barCenter.X - (barW - filledW) * 0.5f;
        render.DrawRectangle(filledW, barH, Transform2D{Vector2f{filledCenterX, barCenter.Y}}, fillColor);
        render.DrawRectangle(filledW, 5.0f, Transform2D{Vector2f{filledCenterX, barCenter.Y - barH * 0.28f}},
                             Color{255, 255, 255, 135});
        if (fillRatio < 0.995f)
        {
            const float tipX = barCenter.X - barW * 0.5f + filledW;
            render.DrawCircle(7.0f, Transform2D{Vector2f{tipX, barCenter.Y}}, Color{235, 250, 255, 230}, BlendMode::Add);
        }
    }

    for (int i = 1; i <= 3; ++i)
    {
        const float tickX = barCenter.X - barW * 0.5f + (barW * 0.25f * static_cast<float>(i));
        render.DrawLine(Vector2f{tickX, barCenter.Y - barH * 0.5f},
                        Vector2f{tickX, barCenter.Y + barH * 0.5f}, Color{10, 9, 18, 195}, 2.2f);
    }

    // Crisp blinking "GO!" feedback right on the Ultimate Bar once full!
    if (state.UltimateReady && !state.UltimateBlocked && m_arcadeFontId != 0)
    {
        const Color goCol = readyBlinkOn ? Color{18, 12, 24, 255} : Color{255, 252, 220, 255};
        if (readyBlinkOn)
        {
            render.DrawTextCentered("GO!", m_arcadeFontId, 30.0f, Transform2D{Vector2f{barCenter.X, barCenter.Y + 2.0f}}, goCol);
        }
        else
        {
            DrawTextCenteredCrisp(render, "GO!", m_arcadeFontId, 30.0f, Vector2f{barCenter.X, barCenter.Y + 2.0f}, goCol);
        }
    }

    const Vector2f emblemPos{r.X - r.W * 0.5f + 46.0f, r.Y};
    render.DrawCircle(17.0f, Transform2D{emblemPos}, Color{10, 9, 18, 245});
    render.DrawCircleOutline(17.0f, Transform2D{emblemPos}, borderColor, 2.4f);
    render.DrawCircle(8.5f * (0.55f + 0.45f * fillRatio), Transform2D{emblemPos}, fillColor);
    if (state.UltimateReady && !state.UltimateBlocked)
    {
        const float ringR = 19.0f + readyPulse * 11.0f;
        render.DrawCircleOutline(ringR, Transform2D{emblemPos},
                                 Color{255, 225, 85, static_cast<uint8_t>((1.0f - readyPulse) * 235.0f)}, 2.2f);
    }
}
