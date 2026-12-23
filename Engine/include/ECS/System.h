/**
 * @file System.h
 * @brief Base class for ECS logic processors orchestrated by @ref SystemManager.
 */
#pragma once

class Registry;

/**
 * @class System
 * @ingroup ECS
 * @brief Abstract base class for per-frame ECS systems operating on a @ref Registry.
 */
class System
{
public:
    /**
     * @brief Constructs a system bound to @p registry.
     * @param registry Reference to the owning scene's ECS @ref Registry.
     */
    explicit System(Registry& registry) : m_registry(registry) {}

    /// @brief Virtual destructor.
    virtual ~System() = default;

    /// @brief Called once after all systems have been registered.
    virtual void OnInit() {}
    /// @brief Called at the beginning of each update tick prior to @ref OnUpdate.
    virtual void OnBeginUpdate() {}
    /** @brief Main per-frame simulation update hook. @param dt Frame delta time in seconds. */
    virtual void OnUpdate(float dt) { (void)dt; }
    /** @brief Post-simulation update hook invoked after all @ref OnUpdate calls complete. @param dt Frame delta time in seconds. */
    virtual void OnLateUpdate(float dt) { (void)dt; }
    /// @brief End-of-tick cleanup hook invoked after @ref OnLateUpdate.
    virtual void OnEndUpdate() {}
    /// @brief Render pass hook invoked during @ref Scene::OnRender.
    virtual void OnRender() {}

protected:
    Registry& m_registry; ///< Reference to the scene's ECS registry.
};
