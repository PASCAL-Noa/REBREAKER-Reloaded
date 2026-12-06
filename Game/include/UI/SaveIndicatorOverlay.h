#pragma once

#include "Math/Vector2.h"
#include <cstdint>

struct GameContext;
class Renderer;

// Lightweight global autosave feedback overlay rendered at the Application level
// so it persists smoothly across scene transitions and coalesces rapid disk writes.
class SaveIndicatorOverlay
{
public:
    static constexpr float kFadeInDuration  = 0.16f;
    static constexpr float kHoldDuration    = 1.55f;
    static constexpr float kFadeOutDuration = 0.35f;
    static constexpr float kBouncePeriod    = 0.52f;

    SaveIndicatorOverlay() = default;

    void Init(GameContext& context);
    void SyncToCurrentSequence() noexcept;
    void TriggerSave() noexcept;

    void Update(float dt);
    void Render(Renderer& renderer) const;

    [[nodiscard]] bool     IsActive() const noexcept { return m_active; }
    [[nodiscard]] bool     IsFadingOut() const noexcept { return m_active && m_holdRemaining <= 0.0f; }
    [[nodiscard]] float    GetAlpha() const noexcept { return m_alpha; }
    [[nodiscard]] float    GetAnimTime() const noexcept { return m_animTime; }
    [[nodiscard]] float    GetHoldRemaining() const noexcept { return m_holdRemaining; }
    [[nodiscard]] uint32_t GetCoalescedSaveCount() const noexcept { return m_coalescedSaves; }
    [[nodiscard]] float    GetBallBounceHeight() const noexcept;

    [[nodiscard]] static Vector2f GetIndicatorSize() noexcept;
    [[nodiscard]] static Vector2f GetIndicatorCenter(const Vector2f& viewSize) noexcept;

private:
    bool     m_active = false;
    float    m_animTime = 0.0f;
    float    m_alpha = 0.0f;
    float    m_holdRemaining = 0.0f;
    float    m_pulseTimer = 0.0f;
    uint64_t m_lastObservedSequence = 0;
    uint32_t m_coalescedSaves = 0;

    uint32_t m_fontId = 0;
    uint32_t m_ballTexId = 0;
    uint32_t m_paddleTexId = 0;
};
