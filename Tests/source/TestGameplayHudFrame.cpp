#include <doctest/doctest.h>
#include "UI/GameplayHudFrame.h"
#include <array>

namespace
{
bool BoxesOverlap(const GameplayHudFrame::RectBox& a, const GameplayHudFrame::RectBox& b) noexcept
{
    const float aLeft = a.X - a.W * 0.5f;
    const float aRight = a.X + a.W * 0.5f;
    const float aTop = a.Y - a.H * 0.5f;
    const float aBottom = a.Y + a.H * 0.5f;

    const float bLeft = b.X - b.W * 0.5f;
    const float bRight = b.X + b.W * 0.5f;
    const float bTop = b.Y - b.H * 0.5f;
    const float bBottom = b.Y + b.H * 0.5f;

    return (aLeft < bRight - 0.5f) && (aRight > bLeft + 0.5f) &&
           (aTop < bBottom - 0.5f) && (aBottom > bTop + 0.5f);
}

void VerifyLayoutClean(const Vector2f& viewSize)
{
    const auto l = GameplayHudFrame::ComputeLayout(viewSize, 0.75f);

    CHECK(l.TvLeft >= 0.0f);
    CHECK(l.TvRight <= viewSize.X);
    CHECK(l.TvTop > 0.0f);
    CHECK(l.TvBottom < viewSize.Y);
    CHECK(l.TvRight > l.TvLeft);
    CHECK(l.TvBottom > l.TvTop);

    const std::array<GameplayHudFrame::RectBox, 6> topBoxes = {
        l.StageBadge, l.ScoreComboBox, l.ProgressBarBox, l.BestScoreBox, l.HeartsBox, l.PauseBtn
    };

    for (size_t i = 0; i < topBoxes.size(); ++i)
    {
        const auto& b = topBoxes[i];
        CHECK(b.W > 0.0f);
        CHECK(b.H > 0.0f);
        // Strictly above playfield top boundary
        CHECK(b.Y + b.H * 0.5f <= l.TvTop + 0.5f);
        CHECK(b.Y - b.H * 0.5f >= -0.5f);
        CHECK(b.X - b.W * 0.5f >= -0.5f);
        CHECK(b.X + b.W * 0.5f <= viewSize.X + 0.5f);

        for (size_t j = i + 1; j < topBoxes.size(); ++j)
        {
            CHECK_FALSE(BoxesOverlap(b, topBoxes[j]));
        }
    }

    const std::array<GameplayHudFrame::RectBox, 4> bottomBoxes = {
        l.UltimateBox, l.EventBoxes[0], l.EventBoxes[1], l.EventBoxes[2]
    };

    for (size_t i = 0; i < bottomBoxes.size(); ++i)
    {
        const auto& b = bottomBoxes[i];
        CHECK(b.W > 0.0f);
        CHECK(b.H > 0.0f);
        // Strictly below playfield bottom boundary
        CHECK(b.Y - b.H * 0.5f >= l.TvBottom - 0.5f);
        CHECK(b.Y + b.H * 0.5f <= viewSize.Y + 0.5f);

        for (size_t j = i + 1; j < bottomBoxes.size(); ++j)
        {
            CHECK_FALSE(BoxesOverlap(b, bottomBoxes[j]));
        }
    }
}
} // namespace

TEST_SUITE("GameplayHudFrame")
{
    TEST_CASE("Layout stays outside playfield and non-overlapping across 720p, 1080p, ultrawide, and canonical 1600p")
    {
        VerifyLayoutClean(Vector2f{1280.0f, 720.0f});    // 720p
        VerifyLayoutClean(Vector2f{1920.0f, 1080.0f});   // 1080p
        VerifyLayoutClean(Vector2f{2560.0f, 1080.0f});   // 21:9 Ultrawide
        VerifyLayoutClean(Vector2f{2844.44f, 1600.0f});  // Canonical logical view
    }
}
