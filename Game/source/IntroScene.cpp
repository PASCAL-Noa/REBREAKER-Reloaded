#include "Scenes/IntroScene.h"
#include "Scenes/MenuScene.h"
#include "UI/IntroSequenceState.h"
#include "Core/GameContext.h"
#include "Core/InputManager.h"
#include "Core/PlayerPrefs.h"
#include "Core/SceneManager.h"
#include "Core/GameRules.h"
#include "AudioMixer.h"
#include "Graphics/Renderer.h"
#include "Graphics/VideoPlayer.h"
#include "Resources/ResourceManager.h"
#include "ECS/Components/SpriteComponent.h"
#include "ECS/Components/Transform2D.h"
#include "Math/EasingFunctions.h"
#include <SFML/Graphics/RenderTexture.hpp>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace
{
    constexpr float kTwoPi = 6.28318530718f;
    constexpr const char* kStudioIntroVideoPath = "Resources/video/studio_intro.mpg";

    Color ScaleAlpha(Color c, float factor) noexcept
    {
        const float clamped = std::clamp(factor, 0.0f, 1.0f);
        return Color{c.r, c.g, c.b, static_cast<uint8_t>(static_cast<float>(c.a) * clamped)};
    }

    float SmoothStep(float edge0, float edge1, float x) noexcept
    {
        if (edge1 <= edge0) return (x >= edge1) ? 1.0f : 0.0f;
        const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    uint32_t NextRng(uint32_t& state) noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    float NextUnit(uint32_t& state) noexcept
    {
        return static_cast<float>(NextRng(state) & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    }

    float ComputeVideoVolume(const AudioMixer& audio) noexcept
    {
        const float bus = std::max(audio.GetMusicVolume(), audio.GetSfxVolume());
        return std::clamp(audio.GetMasterVolume() * (bus / 100.0f), 0.0f, 100.0f);
    }
}

struct IntroScene::Impl
{
    struct AmbientParticle
    {
        float X = 0.0f;
        float Y = 0.0f;
        float VelY = -20.0f;
        float Size = 2.0f;
        float Phase = 0.0f;
        bool  IsGold = false;
    };

    IntroSequenceState State;
    TVLayout           TvLayout;
    VideoPlayer        StudioVideo;
    std::unique_ptr<sf::RenderTexture> TvScreenTexture;

    std::vector<AmbientParticle> CrtEmbers;

    uint32_t FontId = 0;        // Retro CRT font (vt323)
    uint32_t FallbackFontId = 0;
    uint32_t TitleArtTexId = 0;
    uint32_t CrtShaderId = 0;
    uint32_t MenuPostShaderId = 0;

    uint32_t CrtPowerOnSfxId = 0;
    uint32_t StartConfirmSfxId = 0;
    uint32_t TvSwitchSfxId = 0;
    uint32_t TvStaticSfxId = 0;

    float VolumeKnobAngle = 0.0f;
    float ConfirmFlash = 0.0f;

    void InitParticles();
    void UpdateParticles(float dt);
    void UpdateTVLayout(const GameContext& context);

    void RenderCreatorSplash(GameContext& context) const;
    void RenderRetroTVChassis(GameContext& context) const;
    void RenderCRTBezelAndGlass(GameContext& context) const;
    void RenderTitleAttractContent(GameContext& context) const;
    void RenderCrtPowerOnOverlay(GameContext& context) const;
    void RenderTVOSD(GameContext& context) const;
};

IntroScene::IntroScene() : m_impl(std::make_unique<Impl>()) {}
IntroScene::~IntroScene() = default;

void IntroScene::Launch(SceneManager& scenes)
{
    scenes.LoadSceneInstant<IntroScene>();
}

void IntroScene::LaunchReplay(SceneManager& scenes)
{
    scenes.LoadSceneWithTransition<IntroScene>(
        SceneTransitionType::FadeBlack,
        0.50f,
        Colors::Black,
        EasingFunctions::EasingType::EaseInOutCubic
    );
}

void IntroScene::OnInit(GameContext& context)
{
    DefaultScene::OnInit(context);
    context.Audio.StopMusic();

    auto& d = *m_impl;
    d.FontId = context.Resources.LoadResource("Resources/font/vt323.ttf");
    d.FallbackFontId = context.Resources.LoadResource("Resources/font/arial.ttf");
    if (d.FallbackFontId == 0)
    {
        d.FallbackFontId = d.FontId;
    }

    d.TitleArtTexId = context.Resources.LoadResource("Resources/sprite/rebreaker_title_art.png");
    d.CrtShaderId = context.Resources.LoadResource("Resources/shaders/crt_preview.frag");
    d.MenuPostShaderId = context.Resources.LoadResource("Resources/shaders/menu_fx.frag");

    d.CrtPowerOnSfxId = context.Resources.LoadResource("Resources/audio/sfx/crt_power_on.wav");
    d.StartConfirmSfxId = context.Resources.LoadResource("Resources/audio/sfx/intro_start_confirm.wav");
    d.TvSwitchSfxId = context.Resources.LoadResource("Resources/audio/sfx/tv_switch.wav");
    d.TvStaticSfxId = context.Resources.LoadResource("Resources/audio/sfx/tv_static.wav");

    const float masterVol = context.Audio.GetMasterVolume();
    d.VolumeKnobAngle = (masterVol / 100.0f) * 270.0f - 135.0f;
    d.ConfirmFlash = 0.0f;

    // Offscreen 1390x910 CRT screen matching MenuScene pixel-for-pixel
    d.TvScreenTexture = std::make_unique<sf::RenderTexture>();
    sf::ContextSettings rtSettings;
    rtSettings.antiAliasingLevel = 4;
    (void)d.TvScreenTexture->resize(sf::Vector2u(1390, 910), rtSettings);
    d.TvScreenTexture->setSmooth(true);

    d.InitParticles();
    d.UpdateTVLayout(context);
    d.State.Init();

    // Open and start the cross-platform studio intro video (Phase 1)
    if (d.StudioVideo.Open(kStudioIntroVideoPath, false, true))
    {
        d.StudioVideo.SetVolume(ComputeVideoVolume(context.Audio));
        if (d.StudioVideo.GetDuration() > 0.1)
        {
            d.State.SetCreatorSplashDuration(static_cast<float>(d.StudioVideo.GetDuration()) + 0.25f);
        }
        d.StudioVideo.Play();
    }
}

void IntroScene::OnDestroy(GameContext& context)
{
    if (m_impl)
    {
        m_impl->StudioVideo.Close();
        m_impl->TvScreenTexture.reset();
    }
    DefaultScene::OnDestroy(context);
}

void IntroScene::Impl::InitParticles()
{
    uint32_t rng = 0x20491984u;
    CrtEmbers.clear();
    CrtEmbers.reserve(34);
    for (int i = 0; i < 34; ++i)
    {
        AmbientParticle p{};
        p.X = NextUnit(rng);
        p.Y = NextUnit(rng);
        p.VelY = -(0.025f + NextUnit(rng) * 0.045f);
        p.Size = 1.8f + NextUnit(rng) * 3.0f;
        p.Phase = NextUnit(rng) * kTwoPi;
        p.IsGold = (i % 2 == 0);
        CrtEmbers.push_back(p);
    }
}

void IntroScene::Impl::UpdateParticles(float dt)
{
    const float clampedDt = std::clamp(dt, 0.0f, 0.05f);
    for (auto& p : CrtEmbers)
    {
        p.Y += p.VelY * clampedDt;
        if (p.Y < -0.05f) p.Y = 1.05f;
    }
}

void IntroScene::Impl::UpdateTVLayout(const GameContext& context)
{
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    TvLayout.CabinetCenter = Vector2f{viewSize.X * 0.5f, viewSize.Y * 0.5f};

    const float fitScaleX = (viewSize.X * 0.97f) / 1880.0f;
    const float fitScaleY = (viewSize.Y * 0.96f) / 1040.0f;
    float baseScale = std::min(fitScaleX, fitScaleY);

    // Subtle dramatic camera push-in during TransitionToMenu
    if (State.GetPhase() == IntroPhase::TransitionToMenu)
    {
        const float p = State.GetTransitionProgress();
        const float ease = p * p * (3.0f - 2.0f * p);
        baseScale *= (1.0f + 0.025f * ease);
    }

    TvLayout.Scale = baseScale;
    TvLayout.GlassCenter = TvLayout.ToScreenPos(Vector2f{800.0f, 540.0f});
    TvLayout.GlassSize = TvLayout.ToScreenSize(Vector2f{1390.0f, 910.0f});
    TvLayout.GlassRectUV = context.Render.WorldRectToNormalizedUV(TvLayout.GlassCenter, TvLayout.GlassSize);
}

void IntroScene::OnUpdate(float dt, GameContext& context)
{
    DefaultScene::OnUpdate(dt, context);

    auto& d = *m_impl;
    const bool anyInput = context.Input.IsAnyInputTriggered();
    const IntroStepEvents events = d.State.Update(dt, anyInput);

    // Advance studio intro video during Phase 1 and transition cleanly the moment it ends
    if (d.State.GetPhase() == IntroPhase::CreatorSplash && d.StudioVideo.IsLoaded())
    {
        d.StudioVideo.SetVolume(ComputeVideoVolume(context.Audio));
        d.StudioVideo.Update(dt);
        if (d.StudioVideo.HasEnded())
        {
            d.StudioVideo.Stop();
            d.State.CompleteCreatorSplash();
        }
    }
    else if (d.StudioVideo.IsPlaying())
    {
        d.StudioVideo.Stop();
    }

    d.UpdateParticles(dt);
    d.UpdateTVLayout(context);

    if (d.ConfirmFlash > 0.0f)
    {
        d.ConfirmFlash = std::max(0.0f, d.ConfirmFlash - dt * 2.8f);
    }

    if (events.PlayCrtPowerOnSfx && d.CrtPowerOnSfxId != 0)
    {
        context.Audio.PlaySfx(d.CrtPowerOnSfxId, 74.0f, 1.0f);
    }

    if (events.SkippedToTitle)
    {
        d.StudioVideo.Stop();
        context.Audio.StopSfx();
        if (d.TvSwitchSfxId != 0) context.Audio.PlaySfx(d.TvSwitchSfxId, 26.0f, 1.05f);
        if (d.TvStaticSfxId != 0) context.Audio.PlaySfx(d.TvStaticSfxId, 16.0f, 1.0f);
    }

    if (events.StartMenuMusic)
    {
        context.Audio.FadeToMusic("Resources/audio/music/Game-menu.ogg", 1.35f, AudioMixer::kNominalMusicLevel, true);
    }

    if (events.StartConfirmed)
    {
        d.ConfirmFlash = 1.0f;
        if (d.StartConfirmSfxId != 0) context.Audio.PlaySfx(d.StartConfirmSfxId, 72.0f, 1.0f);
        if (d.TvSwitchSfxId != 0) context.Audio.PlaySfx(d.TvSwitchSfxId, 22.0f, 1.0f);
        if (d.TvStaticSfxId != 0) context.Audio.PlaySfx(d.TvStaticSfxId, 18.0f, 1.0f);
    }

    if (events.ShouldLoadMenu)
    {
        MenuScene::SetEnterFromIntro(true);
        context.Scenes.LoadSceneInstant<MenuScene>();
    }
}

void IntroScene::OnRender(GameContext& context)
{
    DefaultScene::OnRender(context);
    context.Render.ResetCamera();

    auto& d = *m_impl;
    if (d.State.GetPhase() == IntroPhase::CreatorSplash)
    {
        d.RenderCreatorSplash(context);
        return;
    }

    d.UpdateTVLayout(context);
    d.RenderRetroTVChassis(context);
    d.RenderCRTBezelAndGlass(context);

    const IntroPhase phase = d.State.GetPhase();
    const bool showScreenContent =
        phase == IntroPhase::TitleAttract ||
        phase == IntroPhase::TransitionToMenu ||
        (phase == IntroPhase::CrtPowerOn && d.State.GetPowerOnProgress() >= 0.36f);

    if (showScreenContent && d.TvScreenTexture)
    {
        d.TvScreenTexture->clear(sf::Color(8, 11, 20, 255));
        context.Render.PushRenderTarget(*d.TvScreenTexture);
        d.RenderTitleAttractContent(context);
        context.Render.PopRenderTarget();
        d.TvScreenTexture->display();

        const uint32_t crtShader = context.Rules.GetRule(Rule::Graphics::EnableShader) ? d.CrtShaderId : 0;
        context.Render.DrawRawTexture(
            d.TvScreenTexture->getTexture(),
            d.TvLayout.GlassSize.X,
            d.TvLayout.GlassSize.Y,
            Transform2D{d.TvLayout.GlassCenter},
            Colors::White,
            crtShader,
            d.State.GetTotalTime(),
            d.State.GetCrtStaticIntensity()
        );
    }

    // Subtle CRT glass reflection lines (matching MenuScene)
    const auto& L = d.TvLayout;
    context.Render.DrawLine(L.ToScreenPos(Vector2f{150.0f, 120.0f}), L.ToScreenPos(Vector2f{700.0f, 120.0f}), Color{255, 255, 255, 18}, L.ToScreenDim(2.0f));
    context.Render.DrawLine(L.ToScreenPos(Vector2f{150.0f, 130.0f}), L.ToScreenPos(Vector2f{500.0f, 130.0f}), Color{255, 255, 255, 12}, L.ToScreenDim(1.5f));

    if (phase == IntroPhase::CrtPowerOn)
    {
        d.RenderCrtPowerOnOverlay(context);
    }

    d.RenderTVOSD(context);

    // Smooth fade-in from pure black when entering CRT TV Standby
    if (phase == IntroPhase::CrtPowerOffStandby)
    {
        const float fadeIn = 1.0f - SmoothStep(0.0f, 0.55f, d.State.GetStandbyProgress());
        if (fadeIn > 0.005f)
        {
            const Vector2f viewSize = context.Render.GetLogicalViewSize();
            context.Render.DrawRectangle(
                viewSize.X * 1.1f,
                viewSize.Y * 1.1f,
                Transform2D{viewSize * 0.5f},
                ScaleAlpha(Colors::Black, fadeIn)
            );
        }
    }
}

void IntroScene::Impl::RenderCreatorSplash(GameContext& context) const
{
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float sc = std::min(viewSize.X / 1920.0f, viewSize.Y / 1080.0f);
    const float t = State.GetPhaseTime();

    // Solid pitch-black backdrop matching the studio intro video
    context.Render.DrawRectangle(viewSize.X * 1.1f, viewSize.Y * 1.1f, Transform2D{viewSize * 0.5f}, Colors::Black);

    if (StudioVideo.IsLoaded())
    {
        StudioVideo.RenderFullscreen(context.Render, VideoScaleMode::Fit, Colors::White);
    }
    else
    {
        // Minimal fallback when video asset is absent (e.g. headless environments)
        const float dur = State.GetCreatorSplashDuration();
        const float fadeIn = SmoothStep(0.15f, 0.70f, t);
        const float fadeOut = 1.0f - SmoothStep(dur - 0.65f, dur - 0.10f, t);
        const float alpha = fadeIn * fadeOut;
        if (alpha > 0.005f)
        {
            context.Render.DrawTextCentered(
                "NOA PASCAL",
                FallbackFontId,
                72.0f * sc,
                Transform2D{viewSize * 0.5f},
                ScaleAlpha(Colors::White, alpha)
            );
        }
    }
}

void IntroScene::Impl::RenderRetroTVChassis(GameContext& context) const
{
    const auto& L = TvLayout;
    const Vector2f viewSize = context.Render.GetLogicalViewSize();
    const float t = State.GetTotalTime();

    context.Render.DrawRectangle(viewSize.X * 1.05f, viewSize.Y * 1.05f, Transform2D{L.CabinetCenter}, Color{24, 18, 14, 255});

    const float bevelThickness = L.ToScreenDim(16.0f);
    context.Render.DrawRectangle(viewSize.X, bevelThickness, Transform2D{Vector2f{viewSize.X * 0.5f, bevelThickness * 0.5f}}, Color{65, 52, 42, 255});
    context.Render.DrawRectangle(bevelThickness, viewSize.Y, Transform2D{Vector2f{bevelThickness * 0.5f, viewSize.Y * 0.5f}}, Color{55, 44, 35, 255});
    context.Render.DrawRectangle(viewSize.X, bevelThickness, Transform2D{Vector2f{viewSize.X * 0.5f, viewSize.Y - bevelThickness * 0.5f}}, Color{12, 9, 7, 255});
    context.Render.DrawRectangle(bevelThickness, viewSize.Y, Transform2D{Vector2f{viewSize.X - bevelThickness * 0.5f, viewSize.Y * 0.5f}}, Color{14, 11, 8, 255});

    const float screwMargin = L.ToScreenDim(32.0f);
    const Vector2f screws[4] = {
        {screwMargin, screwMargin},
        {viewSize.X - screwMargin, screwMargin},
        {screwMargin, viewSize.Y - screwMargin},
        {viewSize.X - screwMargin, viewSize.Y - screwMargin}
    };
    for (const auto& scPos : screws)
    {
        context.Render.DrawCircle(L.ToScreenDim(5.0f), Transform2D{scPos}, Color{160, 165, 175, 255});
        context.Render.DrawLine(scPos - Vector2f{L.ToScreenDim(3.0f), 0.0f}, scPos + Vector2f{L.ToScreenDim(3.0f), 0.0f}, Color{40, 45, 55, 255}, L.ToScreenDim(1.2f));
        context.Render.DrawLine(scPos - Vector2f{0.0f, L.ToScreenDim(3.0f)}, scPos + Vector2f{0.0f, L.ToScreenDim(3.0f)}, Color{40, 45, 55, 255}, L.ToScreenDim(1.2f));
    }

    const Vector2f panelCenter = L.ToScreenPos(Vector2f{1690.0f, 540.0f});
    context.Render.DrawRectangle(L.ToScreenDim(300.0f), L.ToScreenDim(960.0f), Transform2D{panelCenter}, Color{32, 36, 44, 255});
    context.Render.DrawRectangleOutline(L.ToScreenDim(300.0f), L.ToScreenDim(960.0f), Transform2D{panelCenter}, Color{55, 62, 75, 255}, L.ToScreenDim(3.0f));

    const float sectionDividersY[5] = {175.0f, 285.0f, 435.0f, 560.0f, 835.0f};
    for (float dy : sectionDividersY)
    {
        Vector2f pA = L.ToScreenPos(Vector2f{1555.0f, dy});
        Vector2f pB = L.ToScreenPos(Vector2f{1825.0f, dy});
        context.Render.DrawLine(pA, pB, Color{15, 18, 24, 255}, L.ToScreenDim(2.5f));
        context.Render.DrawLine(pA + Vector2f{0.0f, L.ToScreenDim(2.0f)}, pB + Vector2f{0.0f, L.ToScreenDim(2.0f)}, Color{60, 68, 82, 180}, L.ToScreenDim(1.0f));
    }

    const Vector2f badgeCenter = L.ToScreenPos(Vector2f{1690.0f, 125.0f});
    context.Render.DrawRectangle(L.ToScreenDim(246.0f), L.ToScreenDim(48.0f), Transform2D{badgeCenter}, Color{42, 34, 18, 255});
    context.Render.DrawRectangleOutline(L.ToScreenDim(246.0f), L.ToScreenDim(48.0f), Transform2D{badgeCenter}, Color{220, 180, 70, 255}, L.ToScreenDim(2.0f));
    context.Render.DrawTextCentered("REBREAKER RELOADED", FontId, L.ToScreenDim(17.0f), Transform2D{badgeCenter}, Colors::Gold);

    const Vector2f pwrCenter = L.ToScreenPos(Vector2f{1690.0f, 220.0f});
    context.Render.DrawCircle(L.ToScreenDim(32.0f), Transform2D{pwrCenter}, Color{16, 18, 22, 255});
    context.Render.DrawCircleOutline(L.ToScreenDim(32.0f), Transform2D{pwrCenter}, Color{48, 54, 65, 255}, L.ToScreenDim(1.5f));
    context.Render.DrawCircle(L.ToScreenDim(24.0f), Transform2D{pwrCenter}, Color{180, 40, 45, 255});
    context.Render.DrawCircleOutline(L.ToScreenDim(24.0f), Transform2D{pwrCenter}, Color{240, 80, 85, 255}, L.ToScreenDim(2.0f));
    context.Render.DrawTextCentered("POWER", FontId, L.ToScreenDim(13.0f), Transform2D{pwrCenter + Vector2f{0.0f, L.ToScreenDim(38.0f)}}, Color{200, 210, 225, 255});

    const Vector2f ledPos = L.ToScreenPos(Vector2f{1690.0f + 68.0f, 220.0f});
    context.Render.DrawCircle(L.ToScreenDim(8.0f), Transform2D{ledPos}, Color{20, 25, 30, 255});
    if (State.IsPowerLedGreen())
    {
        context.Render.DrawCircle(L.ToScreenDim(11.0f), Transform2D{ledPos}, Color{50, 255, 75, 45});
        context.Render.DrawCircle(L.ToScreenDim(5.0f), Transform2D{ledPos}, Color{50, 255, 75, 255});
    }
    else
    {
        const uint8_t standbyRed = static_cast<uint8_t>(145 + 45 * std::sin(t * 5.0f));
        context.Render.DrawCircle(L.ToScreenDim(5.0f), Transform2D{ledPos}, Color{standbyRed, 28, 28, 255});
    }

    const Vector2f volCenter = L.ToScreenPos(Vector2f{1690.0f, 360.0f});
    context.Render.DrawTextCentered("VOLUME", FontId, L.ToScreenDim(13.0f), Transform2D{volCenter - Vector2f{0.0f, L.ToScreenDim(56.0f)}}, Color{200, 210, 225, 255});
    context.Render.DrawCircle(L.ToScreenDim(48.0f), Transform2D{volCenter}, Color{18, 20, 25, 255});
    context.Render.DrawCircleOutline(L.ToScreenDim(48.0f), Transform2D{volCenter}, Color{45, 52, 62, 255}, L.ToScreenDim(1.5f));
    context.Render.DrawCircle(L.ToScreenDim(38.0f), Transform2D{volCenter}, Color{55, 62, 72, 255});
    context.Render.DrawCircle(L.ToScreenDim(22.0f), Transform2D{volCenter}, Color{35, 40, 48, 255});

    for (int deg = -135; deg <= 135; deg += 27)
    {
        const float rad = static_cast<float>(deg) * 3.14159f / 180.0f;
        const Vector2f p1 = volCenter + Vector2f{std::cos(rad) * L.ToScreenDim(42.0f), std::sin(rad) * L.ToScreenDim(42.0f)};
        const Vector2f p2 = volCenter + Vector2f{std::cos(rad) * L.ToScreenDim(48.0f), std::sin(rad) * L.ToScreenDim(48.0f)};
        context.Render.DrawLine(p1, p2, Color{140, 150, 165, 200}, L.ToScreenDim(1.5f));
    }

    const float knotRad = VolumeKnobAngle * 3.14159f / 180.0f;
    const Vector2f notchEnd = volCenter + Vector2f{std::cos(knotRad) * L.ToScreenDim(36.0f), std::sin(knotRad) * L.ToScreenDim(36.0f)};
    context.Render.DrawLine(volCenter, notchEnd, Color{255, 160, 50, 255}, L.ToScreenDim(3.0f));
    context.Render.DrawText("MIN", FontId, L.ToScreenDim(11.0f), Transform2D{volCenter + Vector2f{L.ToScreenDim(-45.0f), L.ToScreenDim(46.0f)}}, Color{160, 170, 185, 200});
    context.Render.DrawText("MAX", FontId, L.ToScreenDim(11.0f), Transform2D{volCenter + Vector2f{L.ToScreenDim(25.0f), L.ToScreenDim(46.0f)}}, Color{160, 170, 185, 200});

    const Vector2f chUpPos = L.ToScreenPos(Vector2f{1690.0f, 472.0f});
    const Vector2f chDnPos = L.ToScreenPos(Vector2f{1690.0f, 516.0f});
    context.Render.DrawRectangle(L.ToScreenDim(130.0f), L.ToScreenDim(32.0f), Transform2D{chUpPos}, Color{42, 48, 58, 255});
    context.Render.DrawRectangleOutline(L.ToScreenDim(130.0f), L.ToScreenDim(32.0f), Transform2D{chUpPos}, Color{70, 80, 95, 255}, L.ToScreenDim(1.5f));
    context.Render.DrawTextCentered("CH +", FontId, L.ToScreenDim(16.0f), Transform2D{chUpPos - Vector2f{L.ToScreenDim(14.0f), 0.0f}}, Color{210, 220, 235, 255});
    const Vector2f triTop = chUpPos + Vector2f{L.ToScreenDim(32.0f), L.ToScreenDim(-6.0f)};
    const Vector2f triLeft = chUpPos + Vector2f{L.ToScreenDim(24.0f), L.ToScreenDim(5.0f)};
    const Vector2f triRight = chUpPos + Vector2f{L.ToScreenDim(40.0f), L.ToScreenDim(5.0f)};
    context.Render.DrawLine(triTop, triLeft, Color{220, 230, 245, 255}, L.ToScreenDim(1.8f));
    context.Render.DrawLine(triTop, triRight, Color{220, 230, 245, 255}, L.ToScreenDim(1.8f));
    context.Render.DrawLine(triLeft, triRight, Color{220, 230, 245, 255}, L.ToScreenDim(1.8f));

    context.Render.DrawRectangle(L.ToScreenDim(130.0f), L.ToScreenDim(32.0f), Transform2D{chDnPos}, Color{42, 48, 58, 255});
    context.Render.DrawRectangleOutline(L.ToScreenDim(130.0f), L.ToScreenDim(32.0f), Transform2D{chDnPos}, Color{70, 80, 95, 255}, L.ToScreenDim(1.5f));
    context.Render.DrawTextCentered("CH -", FontId, L.ToScreenDim(16.0f), Transform2D{chDnPos - Vector2f{L.ToScreenDim(14.0f), 0.0f}}, Color{210, 220, 235, 255});
    const Vector2f triBot = chDnPos + Vector2f{L.ToScreenDim(32.0f), L.ToScreenDim(6.0f)};
    const Vector2f triLeftD = chDnPos + Vector2f{L.ToScreenDim(24.0f), L.ToScreenDim(-5.0f)};
    const Vector2f triRightD = chDnPos + Vector2f{L.ToScreenDim(40.0f), L.ToScreenDim(-5.0f)};
    context.Render.DrawLine(triBot, triLeftD, Color{220, 230, 245, 255}, L.ToScreenDim(1.8f));
    context.Render.DrawLine(triBot, triRightD, Color{220, 230, 245, 255}, L.ToScreenDim(1.8f));
    context.Render.DrawLine(triLeftD, triRightD, Color{220, 230, 245, 255}, L.ToScreenDim(1.8f));

    const Vector2f spkCenter = L.ToScreenPos(Vector2f{1690.0f, 695.0f});
    context.Render.DrawCircle(L.ToScreenDim(84.0f), Transform2D{spkCenter}, Color{24, 28, 36, 255});
    context.Render.DrawCircleOutline(L.ToScreenDim(84.0f), Transform2D{spkCenter}, Color{55, 62, 75, 255}, L.ToScreenDim(2.5f));
    const float boltAngles[4] = {0.785398f, 2.35619f, 3.92699f, 5.49779f};
    for (float bAng : boltAngles)
    {
        const Vector2f boltPos = spkCenter + Vector2f{std::cos(bAng) * L.ToScreenDim(76.0f), std::sin(bAng) * L.ToScreenDim(76.0f)};
        context.Render.DrawCircle(L.ToScreenDim(3.5f), Transform2D{boltPos}, Color{160, 168, 180, 255});
        context.Render.DrawCircle(L.ToScreenDim(1.5f), Transform2D{boltPos}, Color{30, 35, 42, 255});
    }
    context.Render.DrawCircle(L.ToScreenDim(70.0f), Transform2D{spkCenter}, Color{16, 18, 24, 255});
    context.Render.DrawCircleOutline(L.ToScreenDim(70.0f), Transform2D{spkCenter}, Color{38, 44, 54, 255}, L.ToScreenDim(2.0f));
    context.Render.DrawCircle(L.ToScreenDim(60.0f), Transform2D{spkCenter}, Color{10, 12, 16, 255});
    context.Render.DrawCircleOutline(L.ToScreenDim(48.0f), Transform2D{spkCenter}, Color{32, 38, 48, 220}, L.ToScreenDim(1.2f));
    context.Render.DrawCircleOutline(L.ToScreenDim(36.0f), Transform2D{spkCenter}, Color{36, 42, 54, 220}, L.ToScreenDim(1.2f));
    context.Render.DrawCircle(L.ToScreenDim(22.0f), Transform2D{spkCenter}, Color{22, 26, 34, 255});
    context.Render.DrawCircleOutline(L.ToScreenDim(22.0f), Transform2D{spkCenter}, Color{70, 80, 95, 255}, L.ToScreenDim(1.5f));
    if (State.HasMusicStarted())
    {
        const float spkPulse = std::sin(t * 10.0f) * L.ToScreenDim(1.2f);
        context.Render.DrawCircleOutline(L.ToScreenDim(22.0f) + spkPulse, Transform2D{spkCenter}, Color{80, 160, 240, 70}, L.ToScreenDim(1.2f));
    }

    // Physical REPLAY INTRO button (idle on title screen, interactive once in MenuScene)
    const Vector2f replayPos = L.ToScreenPos(Vector2f{1690.0f, 882.0f});
    context.Render.DrawRectangle(L.ToScreenDim(238.0f), L.ToScreenDim(50.0f), Transform2D{replayPos}, Color{16, 18, 24, 255});
    context.Render.DrawRectangle(L.ToScreenDim(230.0f), L.ToScreenDim(42.0f), Transform2D{replayPos}, Color{36, 42, 52, 255});
    context.Render.DrawRectangleOutline(L.ToScreenDim(230.0f), L.ToScreenDim(42.0f), Transform2D{replayPos}, Color{68, 78, 94, 255}, L.ToScreenDim(1.5f));
    const Vector2f iconCenter = replayPos - Vector2f{L.ToScreenDim(78.0f), 0.0f};
    context.Render.DrawCircleOutline(L.ToScreenDim(11.0f), Transform2D{iconCenter}, Color{150, 175, 205, 190}, L.ToScreenDim(1.5f));
    const Vector2f pA = iconCenter + Vector2f{L.ToScreenDim(-3.5f), L.ToScreenDim(-5.5f)};
    const Vector2f pB = iconCenter + Vector2f{L.ToScreenDim(-3.5f), L.ToScreenDim(5.5f)};
    const Vector2f pC = iconCenter + Vector2f{L.ToScreenDim(6.0f), 0.0f};
    context.Render.DrawLine(pA, pB, Color{180, 205, 230, 210}, L.ToScreenDim(1.8f));
    context.Render.DrawLine(pA, pC, Color{180, 205, 230, 210}, L.ToScreenDim(1.8f));
    context.Render.DrawLine(pB, pC, Color{180, 205, 230, 210}, L.ToScreenDim(1.8f));
    context.Render.DrawTextCentered("REPLAY INTRO", FontId, L.ToScreenDim(16.0f), Transform2D{replayPos + Vector2f{L.ToScreenDim(14.0f), 0.0f}}, Color{185, 200, 220, 220});

    const Vector2f plateCenter = L.ToScreenPos(Vector2f{1690.0f, 958.0f});
    context.Render.DrawRectangle(L.ToScreenDim(230.0f), L.ToScreenDim(44.0f), Transform2D{plateCenter}, Color{22, 26, 34, 240});
    context.Render.DrawRectangleOutline(L.ToScreenDim(230.0f), L.ToScreenDim(44.0f), Transform2D{plateCenter}, Color{70, 80, 95, 200}, L.ToScreenDim(1.5f));
    context.Render.DrawTextCentered("VERSION 1.0.0", FontId, L.ToScreenDim(12.0f), Transform2D{plateCenter - Vector2f{0.0f, L.ToScreenDim(8.0f)}}, Color{190, 205, 225, 240});
    context.Render.DrawTextCentered("NOA PASCAL", FontId, L.ToScreenDim(14.0f), Transform2D{plateCenter + Vector2f{0.0f, L.ToScreenDim(9.0f)}}, Colors::Gold);
}

void IntroScene::Impl::RenderCRTBezelAndGlass(GameContext& context) const
{
    const auto& L = TvLayout;
    const bool isPowered = State.IsPowerLedGreen() &&
        (State.GetPhase() != IntroPhase::CrtPowerOn || State.GetPowerOnProgress() >= 0.36f);

    context.Render.DrawRectangle(L.ToScreenDim(1440.0f), L.ToScreenDim(960.0f), Transform2D{L.GlassCenter}, Color{18, 20, 25, 255});
    context.Render.DrawRectangleOutline(L.ToScreenDim(1440.0f), L.ToScreenDim(960.0f), Transform2D{L.GlassCenter}, Color{40, 45, 55, 255}, L.ToScreenDim(4.0f));

    const Color glassColor = isPowered ? Color{12, 16, 26, 255} : Color{5, 7, 11, 255};
    context.Render.DrawRectangle(L.GlassSize.X, L.GlassSize.Y, Transform2D{L.GlassCenter}, glassColor);

    if (!isPowered)
    {
        context.Render.DrawRectangle(
            L.GlassSize.X * 0.72f,
            L.GlassSize.Y * 0.34f,
            Transform2D{L.GlassCenter + Vector2f{-L.GlassSize.X * 0.08f, -L.GlassSize.Y * 0.22f}},
            Color{160, 190, 225, 8}
        );
    }

    context.Render.DrawRectangle(L.GlassSize.X, L.ToScreenDim(20.0f), Transform2D{L.ToScreenPos(Vector2f{800.0f, 95.0f})}, Color{5, 7, 12, 180});
    context.Render.DrawRectangle(L.GlassSize.X, L.ToScreenDim(20.0f), Transform2D{L.ToScreenPos(Vector2f{800.0f, 985.0f})}, Color{5, 7, 12, 180});
    context.Render.DrawRectangle(L.ToScreenDim(20.0f), L.GlassSize.Y, Transform2D{L.ToScreenPos(Vector2f{115.0f, 540.0f})}, Color{5, 7, 12, 180});
    context.Render.DrawRectangle(L.ToScreenDim(20.0f), L.GlassSize.Y, Transform2D{L.ToScreenPos(Vector2f{1485.0f, 540.0f})}, Color{5, 7, 12, 180});
}

void IntroScene::Impl::RenderTitleAttractContent(GameContext& context) const
{
    constexpr float kW = 1390.0f;
    constexpr float kH = 910.0f;
    constexpr Vector2f kCenter{kW * 0.5f, kH * 0.5f};
    const float t = State.GetTotalTime();

    context.Render.DrawRectangle(kW, kH, Transform2D{kCenter}, Color{8, 10, 22, 255});
    context.Render.DrawRectangle(kW, 300.0f, Transform2D{Vector2f{kCenter.X, 150.0f}}, Color{22, 16, 52, 110});
    context.Render.DrawRectangle(kW, 240.0f, Transform2D{Vector2f{kCenter.X, kH - 120.0f}}, Color{10, 24, 48, 120});

    context.Render.DrawText("CH 00  AV-1", FontId, 18.0f, Transform2D{Vector2f{45.0f, 36.0f}}, Color{75, 255, 120, 225});
    context.Render.DrawText("STEREO [NICAM] 60Hz", FontId, 16.0f, Transform2D{Vector2f{1155.0f, 36.0f}}, Color{255, 195, 70, 225});

    const Vector2f artCenter{kCenter.X, 502.0f};
    const float breath = 1.0f + 0.008f * std::sin(t * 1.6f);
    const float frameW = 948.0f;
    const float frameH = 534.0f;

    context.Render.DrawRectangle(frameW + 24.0f, frameH + 24.0f, Transform2D{artCenter + Vector2f{0.0f, 10.0f}}, Color{0, 0, 0, 175});
    context.Render.DrawRectangleOutline(frameW + 14.0f, frameH + 14.0f, Transform2D{artCenter}, Color{0, 225, 255, 55}, 6.0f);

    if (TitleArtTexId != 0)
    {
        const Vector2f texSize = context.Render.GetTextureSize(TitleArtTexId);
        if (texSize.X > 0.0f && texSize.Y > 0.0f)
        {
            SpriteComponent sprite{};
            sprite.TextureId = TitleArtTexId;
            sprite.Tint = Colors::White;
            const Vector2f scale{(frameW / texSize.X) * breath, (frameH / texSize.Y) * breath};
            context.Render.DrawSprite(sprite, Transform2D{artCenter, 0.0f, scale});
        }
    }
    else
    {
        context.Render.DrawRectangle(frameW, frameH, Transform2D{artCenter}, Color{16, 20, 42, 255});
    }

    context.Render.DrawRectangle(frameW, 110.0f, Transform2D{Vector2f{artCenter.X, artCenter.Y - frameH * 0.5f + 55.0f}}, Color{6, 8, 18, 125});
    context.Render.DrawRectangle(frameW, 96.0f, Transform2D{Vector2f{artCenter.X, artCenter.Y + frameH * 0.5f - 48.0f}}, Color{6, 8, 18, 130});

    const uint8_t borderPulse = static_cast<uint8_t>(185 + 65 * std::sin(t * 3.0f));
    context.Render.DrawRectangleOutline(frameW, frameH, Transform2D{artCenter}, Color{0, 232, 255, borderPulse}, 3.5f);
    context.Render.DrawRectangleOutline(frameW - 10.0f, frameH - 10.0f, Transform2D{artCenter}, Color{255, 90, 210, 95}, 1.5f);

    const float halfW = frameW * 0.5f;
    const float halfH = frameH * 0.5f;
    const float bracket = 28.0f;
    const Color cornerCol = Colors::Gold;
    const Vector2f corners[4] = {
        {artCenter.X - halfW, artCenter.Y - halfH},
        {artCenter.X + halfW, artCenter.Y - halfH},
        {artCenter.X - halfW, artCenter.Y + halfH},
        {artCenter.X + halfW, artCenter.Y + halfH}
    };
    const float sx[4] = {1.0f, -1.0f, 1.0f, -1.0f};
    const float sy[4] = {1.0f, 1.0f, -1.0f, -1.0f};
    for (int c = 0; c < 4; ++c)
    {
        context.Render.DrawLine(corners[c], corners[c] + Vector2f{sx[c] * bracket, 0.0f}, cornerCol, 4.0f);
        context.Render.DrawLine(corners[c], corners[c] + Vector2f{0.0f, sy[c] * bracket}, cornerCol, 4.0f);
    }

    for (const auto& e : CrtEmbers)
    {
        const float twinkle = 0.45f + 0.55f * std::sin(t * 4.0f + e.Phase);
        const Color col = e.IsGold ? Color{255, 220, 105, 165} : Color{80, 240, 255, 175};
        context.Render.DrawCircle(
            e.Size * twinkle,
            Transform2D{Vector2f{e.X * kW, e.Y * kH}},
            ScaleAlpha(col, 0.4f + 0.6f * twinkle)
        );
    }

    const Vector2f titlePos{kCenter.X, 128.0f};
    const float titleBob = std::sin(t * 2.2f) * 3.5f;
    const Vector2f logoCenter = titlePos + Vector2f{0.0f, titleBob};

    context.Render.DrawRectangle(720.0f, 128.0f, Transform2D{logoCenter + Vector2f{0.0f, 16.0f}}, Color{8, 10, 22, 165});
    context.Render.DrawTextCentered("REBREAKER", FontId, 108.0f, Transform2D{logoCenter + Vector2f{0.0f, 6.0f}}, Color{0, 0, 0, 220});
    context.Render.DrawTextCentered("REBREAKER", FontId, 108.0f, Transform2D{logoCenter + Vector2f{-4.5f, 0.0f}}, Color{0, 230, 255, 175});
    context.Render.DrawTextCentered("REBREAKER", FontId, 108.0f, Transform2D{logoCenter + Vector2f{4.5f, 0.0f}}, Color{255, 65, 195, 165});
    context.Render.DrawTextCentered("REBREAKER", FontId, 108.0f, Transform2D{logoCenter}, Colors::White);

    const Vector2f subPos = logoCenter + Vector2f{0.0f, 66.0f};
    context.Render.DrawLine(subPos + Vector2f{-295.0f, 0.0f}, subPos + Vector2f{-140.0f, 0.0f}, Color{0, 230, 255, 220}, 2.5f);
    context.Render.DrawLine(subPos + Vector2f{140.0f, 0.0f}, subPos + Vector2f{295.0f, 0.0f}, Color{0, 230, 255, 220}, 2.5f);
    context.Render.DrawRectangle(256.0f, 34.0f, Transform2D{subPos}, Color{28, 22, 12, 235});
    context.Render.DrawRectangleOutline(256.0f, 34.0f, Transform2D{subPos}, Colors::Gold, 2.2f);
    context.Render.DrawTextCentered("R E L O A D E D", FontId, 24.0f, Transform2D{subPos}, Colors::Gold);

    // Clean pulsing "PRESS ANY KEY TO START" prompt (no cluttered footer text)
    const Vector2f promptPos{kCenter.X, 826.0f};
    const bool isConfirming = (State.GetPhase() == IntroPhase::TransitionToMenu);
    const float pulse = isConfirming ? 1.0f : (0.55f + 0.45f * std::sin(t * 4.5f));
    const float chevronDrift = isConfirming ? 12.0f : (std::sin(t * 4.5f) * 6.0f);

    const Color pillFill = isConfirming
        ? Color{55, 45, 16, 245}
        : Color{12, 20, 38, 235};
    const Color pillBorder = isConfirming
        ? Colors::Gold
        : ScaleAlpha(Color{0, 235, 255, 255}, 0.55f + 0.45f * pulse);

    context.Render.DrawRectangle(540.0f, 56.0f, Transform2D{promptPos}, pillFill);
    context.Render.DrawRectangleOutline(540.0f, 56.0f, Transform2D{promptPos}, pillBorder, isConfirming ? 3.5f : 2.5f);

    const std::string promptText = isConfirming
        ? "LOADING MAIN MENU..."
        : "PRESS ANY KEY TO START";
    const Color promptColor = isConfirming
        ? Colors::Gold
        : ScaleAlpha(Colors::White, 0.65f + 0.35f * pulse);

    context.Render.DrawTextCentered(promptText, FontId, 32.0f, Transform2D{promptPos}, promptColor);

    if (!isConfirming)
    {
        const Color chevronCol = ScaleAlpha(Colors::Gold, 0.55f + 0.45f * pulse);
        context.Render.DrawTextCentered(">>", FontId, 28.0f, Transform2D{promptPos + Vector2f{-232.0f - chevronDrift, 0.0f}}, chevronCol);
        context.Render.DrawTextCentered("<<", FontId, 28.0f, Transform2D{promptPos + Vector2f{232.0f + chevronDrift, 0.0f}}, chevronCol);
    }

    if (ConfirmFlash > 0.01f)
    {
        context.Render.DrawRectangle(kW, kH, Transform2D{kCenter}, ScaleAlpha(Color{255, 240, 200, 130}, ConfirmFlash));
    }
}

void IntroScene::Impl::RenderCrtPowerOnOverlay(GameContext& context) const
{
    const auto& L = TvLayout;
    const Vector2f center = L.GlassCenter;
    const float screenW = L.GlassSize.X;
    const float screenH = L.GlassSize.Y;
    const float p = State.GetPowerOnProgress();

    if (p < 0.14f)
    {
        const float k = p / 0.14f;
        const float r = L.ToScreenDim(2.0f + 13.0f * k);
        context.Render.DrawCircle(r * 3.0f, Transform2D{center}, Color{130, 235, 255, static_cast<uint8_t>(95 * k)});
        context.Render.DrawCircle(r, Transform2D{center}, Color{245, 252, 255, 255});
        return;
    }

    if (p < 0.36f)
    {
        const float k = (p - 0.14f) / 0.22f;
        const float easeW = 1.0f - (1.0f - k) * (1.0f - k);
        const float beamW = std::max(L.ToScreenDim(16.0f), screenW * easeW);
        const float beamH = L.ToScreenDim(5.0f + 3.0f * k);

        context.Render.DrawRectangle(beamW, beamH * 4.5f, Transform2D{center}, Color{110, 230, 255, 95});
        context.Render.DrawRectangle(beamW, beamH, Transform2D{center}, Color{245, 252, 255, 255});
        return;
    }

    if (p < 0.72f)
    {
        const float k = (p - 0.36f) / 0.36f;
        const float easeH = EasingFunctions::CubicOut(k);
        const float openH = std::max(L.ToScreenDim(6.0f), screenH * easeH);
        const float maskH = (screenH - openH) * 0.5f;

        if (maskH > 1.0f)
        {
            context.Render.DrawRectangle(screenW, maskH, Transform2D{Vector2f{center.X, center.Y - (screenH + openH) * 0.25f}}, Color{4, 6, 10, 255});
            context.Render.DrawRectangle(screenW, maskH, Transform2D{Vector2f{center.X, center.Y + (screenH + openH) * 0.25f}}, Color{4, 6, 10, 255});
        }

        const float flashAlpha = (1.0f - k) * (1.0f - k);
        context.Render.DrawRectangle(screenW, openH, Transform2D{center}, ScaleAlpha(Color{230, 248, 255, 225}, flashAlpha));
        return;
    }

    const float k = (p - 0.72f) / 0.28f;
    const float residual = (1.0f - k) * 0.20f;
    if (residual > 0.005f)
    {
        context.Render.DrawRectangle(screenW, screenH, Transform2D{center}, ScaleAlpha(Color{190, 240, 255, 255}, residual));
    }
}

void IntroScene::Impl::RenderTVOSD(GameContext& context) const
{
    const auto& L = TvLayout;
    const IntroPhase phase = State.GetPhase();

    if (phase == IntroPhase::TransitionToMenu)
    {
        const Vector2f osdPos = L.ToScreenPos(Vector2f{160.0f, 165.0f});
        context.Render.DrawText("CH 01  MAIN MENU", FontId, L.ToScreenDim(32.0f), Transform2D{osdPos}, Color{75, 255, 115, 240});
    }
    else if (phase == IntroPhase::CrtPowerOn && State.GetPowerOnProgress() >= 0.52f)
    {
        const Vector2f osdPos = L.ToScreenPos(Vector2f{160.0f, 165.0f});
        context.Render.DrawText("AV-1  SIGNAL OK", FontId, L.ToScreenDim(28.0f), Transform2D{osdPos}, Color{75, 255, 115, 230});
    }
}

uint32_t IntroScene::GetPostProcessShader() const
{
    if (m_impl->State.GetPhase() == IntroPhase::CreatorSplash)
    {
        return 0;
    }
    return m_impl->MenuPostShaderId;
}

PostProcessParams IntroScene::GetPostProcessParams() const
{
    const auto& d = *m_impl;
    PostProcessParams params{};
    params.VignetteIntensity = 0.55f;
    params.VignetteColor = Color{2, 4, 9, 255};
    params.ChromaticAberration = 0.0f;
    params.FlashIntensity = d.ConfirmFlash * 0.14f;
    params.FlashColor = Color{180, 230, 255, 255};
    params.Time = d.State.GetTotalTime();
    params.GlitchIntensity = d.State.GetCrtStaticIntensity();
    params.ScanlineFlicker = 0.05f;
    return params;
}
