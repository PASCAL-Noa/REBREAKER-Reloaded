#include <doctest/doctest.h>
#include "UI/PostMatchSummaryState.h"

TEST_SUITE("PostMatchSummaryState")
{
    TEST_CASE("Score and credits count up smoothly with sequential row reveals and rank/high-score triggers")
    {
        PostMatchSummaryData data{};
        data.Mode = PostMatchMode::StageClear;
        data.Title = "STAGE 2 CLEARED";
        data.FinalScore = 16500;
        data.PreviousBestScore = 10000;
        data.BricksDestroyed = 85;
        data.MaxCombo = 16;
        data.ElapsedSeconds = 62.0f;
        data.StageOrWave = 2;
        data.LivesRemaining = 3;
        data.TimeOrWaveBonus = 580;
        data.LivesBonus = 1500;
        data.EarnedCredits = 165;
        data.RankGrade = PostMatchSummaryState::ComputeRankGrade(data);

        CHECK(data.RankGrade == 'S');

        PostMatchSummaryState state;
        state.Begin(data);

        CHECK(state.IsActive());
        CHECK_FALSE(state.IsFinished());
        CHECK_FALSE(state.AreButtonsVisible());
        CHECK(state.GetData().IsNewHighScore);
        CHECK(state.GetDisplayedScore() == 0);
        CHECK(state.GetDisplayedCredits() == 0);
        CHECK(state.GetRows().size() == 5);

        int scoreTicks = 0;
        int creditTicks = 0;
        int rowsRevealedEvents = 0;
        bool sawSlam = false;
        bool sawScoreFinalized = false;
        bool sawRankRevealed = false;
        bool sawHighScoreRevealed = false;
        bool sawButtonsRevealed = false;

        for (int frame = 0; frame < 180; ++frame)
        {
            const PostMatchUpdateEvents ev = state.Update(1.0f / 60.0f);
            if (ev.SlamImpact) sawSlam = true;
            if (ev.ScoreTick) scoreTicks++;
            if (ev.CreditTick) creditTicks++;
            if (ev.NewlyRevealedRow >= 0) rowsRevealedEvents++;
            if (ev.ScoreFinalized) sawScoreFinalized = true;
            if (ev.RankRevealed)
            {
                sawRankRevealed = true;
                state.SpawnBurst({600.0f, 200.0f}, Colors::Gold, Colors::White, 20);
            }
            if (ev.HighScoreRevealed)
            {
                sawHighScoreRevealed = true;
                state.SpawnBurst({200.0f, 200.0f}, Colors::Gold, Colors::White, 25);
            }
            if (ev.ButtonsRevealed) sawButtonsRevealed = true;
        }

        CHECK(sawSlam);
        CHECK(scoreTicks > 5);
        CHECK(creditTicks > 0);
        CHECK(sawScoreFinalized);
        CHECK(rowsRevealedEvents == 5);
        CHECK(sawRankRevealed);
        CHECK(sawHighScoreRevealed);
        CHECK(sawButtonsRevealed);
        CHECK(state.IsFinished());
        CHECK(state.AreButtonsVisible());
        CHECK(state.GetDisplayedScore() == 16500);
        CHECK(state.GetDisplayedCredits() == 165);
        CHECK(state.GetRevealedRowCount() == 5);
    }

    TEST_CASE("SkipToEnd immediately fast-forwards all counters, rows, badges, and buttons")
    {
        PostMatchSummaryData data{};
        data.Mode = PostMatchMode::EndlessGameOver;
        data.Title = "GAME OVER";
        data.FinalScore = 9200;
        data.PreviousBestScore = 5000;
        data.BricksDestroyed = 52;
        data.MaxCombo = 9;
        data.ElapsedSeconds = 185.0f;
        data.StageOrWave = 6;
        data.TimeOrWaveBonus = 1500;
        data.EarnedCredits = 92;
        data.RankGrade = PostMatchSummaryState::ComputeRankGrade(data);

        PostMatchSummaryState state;
        state.Begin(data);
        state.Update(0.10f);

        CHECK_FALSE(state.IsFinished());
        CHECK_FALSE(state.AreButtonsVisible());

        state.SkipToEnd();

        CHECK(state.IsFinished());
        CHECK(state.AreButtonsVisible());
        CHECK(state.GetDisplayedScore() == 9200);
        CHECK(state.GetDisplayedCredits() == 92);
        CHECK(state.GetRevealedRowCount() == static_cast<int>(state.GetRows().size()));
        CHECK(state.IsScoreFinalized());
        CHECK(state.IsRankRevealed());
        CHECK(state.IsHighScoreRevealed());
    }

    TEST_CASE("ComputeRankGrade scales cleanly across C, B, A, and S tiers")
    {
        PostMatchSummaryData low{};
        low.Mode = PostMatchMode::GameOver;
        low.FinalScore = 400;
        low.StageOrWave = 1;
        low.MaxCombo = 2;
        low.BricksDestroyed = 8;
        CHECK(PostMatchSummaryState::ComputeRankGrade(low) == 'C');

        PostMatchSummaryData mid{};
        mid.Mode = PostMatchMode::GameOver;
        mid.FinalScore = 4500;
        mid.StageOrWave = 3;
        mid.MaxCombo = 6;
        mid.BricksDestroyed = 40;
        CHECK(PostMatchSummaryState::ComputeRankGrade(mid) == 'B');

        PostMatchSummaryData high{};
        high.Mode = PostMatchMode::StageClear;
        high.FinalScore = 6000;
        high.StageOrWave = 4;
        high.LivesRemaining = 2;
        high.MaxCombo = 8;
        high.BricksDestroyed = 35;
        CHECK(PostMatchSummaryState::ComputeRankGrade(high) == 'A');

        PostMatchSummaryData top{};
        top.Mode = PostMatchMode::Victory;
        top.FinalScore = 22000;
        top.StageOrWave = 7;
        top.LivesRemaining = 3;
        top.MaxCombo = 18;
        top.BricksDestroyed = 120;
        top.IsNewHighScore = true;
        CHECK(PostMatchSummaryState::ComputeRankGrade(top) == 'S');
    }
}
