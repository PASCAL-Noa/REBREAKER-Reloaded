/**
 * @file ParticleSystem.h
 * @brief Pooled, zero-allocation batched 2D particle emitter and renderer system.
 */
#pragma once
#include "ECS/System.h"
#include "Graphics/Renderer.h"
#include "Math/Vector2.h"
#include "Data/Color.h"
#include <vector>

/**
 * @class ParticleSystem
 * @ingroup ECSSystems
 * @brief High-throughput ring-buffered 2D particle pool rendered in a single batched draw call via @ref Renderer::DrawVertices.
 */
class ParticleSystem : public System
{
public:
    /**
     * @struct Particle
     * @brief Single pooled particle state record.
     */
    struct Particle
    {
        Vector2f Position{0.0f, 0.0f}; ///< Current world-space position.
        Vector2f Velocity{0.0f, 0.0f}; ///< Linear velocity in world units per second.
        float    Life = 0.0f;          ///< Remaining lifetime in seconds (`<= 0` means inactive).
        float    MaxLife = 1.0f;       ///< Initial lifetime used to compute normalized fade.
        float    Size = 10.0f;         ///< Quad side length in world units.
        Color    Tint = Colors::White; ///< Base RGBA color.
    };

    /**
     * @brief Constructs a pooled particle system with fixed capacity @p maxParticles.
     * @param registry Scene ECS registry.
     * @param renderer Active 2D renderer.
     * @param maxParticles Pre-allocated maximum simultaneous particle count.
     */
    ParticleSystem(Registry& registry, Renderer& renderer, int maxParticles);

    /**
     * @brief Emits a single particle into the pool (recycling the oldest slot if full).
     * @param position Initial world position.
     * @param velocity Initial linear velocity.
     * @param life Lifetime duration in seconds.
     * @param size Particle quad size in world units.
     * @param tint Base RGBA color.
     */
    void Spawn(const Vector2f& position, const Vector2f& velocity, float life, float size, const Color& tint);

    /// @brief Immediately deactivates all live particles in the pool.
    void Clear();

    /** @brief Integrates particle positions and expires finished particles. @param dt Frame delta time in seconds. */
    void OnUpdate(float dt) override;

    /// @brief Batches all active particles into a quad vertex buffer and submits them to @ref Renderer.
    void OnRender() override;

private:
    Renderer&               m_renderer;
    std::vector<Particle>   m_pool;
    size_t                  m_poolCapacity = 0;
    size_t                  m_activeCount = 0;
    size_t                  m_nextPoolIndex = 0;
    std::vector<Vertex>     m_vertices;
};
