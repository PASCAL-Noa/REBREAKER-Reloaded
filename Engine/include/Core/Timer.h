/**
 * @file Timer.h
 * @brief High-resolution frame delta-time tracker and optional software frame rate limiter.
 */
#pragma once
#include <chrono>

/**
 * @class Timer
 * @ingroup EngineCore
 * @brief Measures per-frame elapsed seconds (`dt`), computes rolling FPS, and optionally paces frames to @p targetFPS.
 */
class Timer
{
public:
    /**
     * @brief Constructs a frame timer with an optional FPS cap.
     * @param targetFPS Desired maximum frame rate (`0` disables software frame limiting).
     */
    explicit Timer(unsigned int targetFPS = 0);

    /// @brief Default destructor.
    ~Timer() = default;

    /// @brief Samples the high-resolution clock, updates delta time and FPS, and sleeps if ahead of @p targetFPS.
    void Update();

    /** @brief Returns the elapsed time of the most recent frame in seconds. @return Delta time (`dt`) in seconds. */
    [[nodiscard]] float     GetDeltaTime() const;

    /** @brief Returns the most recent measured frame rate in frames per second. @return Measured FPS. */
    [[nodiscard]] float     GetFPS() const;

private:
    std::chrono::high_resolution_clock::time_point m_lastTime;
    std::chrono::high_resolution_clock::time_point m_lastFpsTime;

    float m_deltaTime;
    float m_targetDeltaTime;
    float m_fps;
    int m_frameCount;
};
