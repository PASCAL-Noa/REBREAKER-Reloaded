/**
 * @file GameData.h
 * @brief Shared runtime telemetry struct exposed via @ref GameContext.
 */
#pragma once

/**
 * @struct GameData
 * @ingroup EngineCore
 * @brief Lightweight shared state carrying basic session counters and live FPS.
 */
struct GameData
{
    int     Score = 0;       ///< Current session score.
    int     BestScore = 0;   ///< Best recorded score for the active mode.
    int     Lives = 3;       ///< Remaining player lives.
    float   Progress = 0.0f; ///< Normalized stage or run progress in `[0.0f, 1.0f]`.
    int     FPS = 0;         ///< Most recent measured frames per second.
};
