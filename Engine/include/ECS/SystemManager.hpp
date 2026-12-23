/**
 * @file SystemManager.hpp
 * @brief Ordered container owning and dispatching lifecycle hooks to registered @ref System instances.
 */
#pragma once
#include "System.h"
#include <vector>

/**
 * @class SystemManager
 * @ingroup ECS
 * @brief Owns scene-scoped @ref System instances and invokes their lifecycle phases in deterministic registration order.
 */
class SystemManager
{
public:
    /// @brief Constructs an empty system manager.
    SystemManager() = default;

    /// @brief Destroys all owned systems.
    ~SystemManager()
    {
        for (System* system : m_systems)
        {
            delete system;
        }
        m_systems.clear();
    }

    /**
     * @brief Constructs, registers, and takes ownership of a new system of type @p T.
     * @tparam T Concrete subclass of @ref System.
     * @tparam Args Constructor argument types forwarded to @p T.
     * @param args Constructor arguments.
     * @return Non-owning raw pointer to the newly registered system.
     */
    template <typename T, typename... Args>
    T* AddSystem(Args&&... args)
    {
        T* system = new T(std::forward<Args>(args)...);
        m_systems.push_back(system);
        return system;
    }

    /// @brief Invokes @ref System::OnInit on all registered systems in order.
    void OnInit() const
    {
        for (System* system : m_systems) system->OnInit();
    }

    /// @brief Invokes @ref System::OnBeginUpdate on all registered systems in order.
    void OnBeginUpdate() const
    {
        for (System* system : m_systems) system->OnBeginUpdate();
    }

    /** @brief Invokes @ref System::OnUpdate on all registered systems in order. @param dt Frame delta time in seconds. */
    void OnUpdate(float dt) const
    {
        for (System* system : m_systems) system->OnUpdate(dt);
    }

    /** @brief Invokes @ref System::OnLateUpdate on all registered systems in order. @param dt Frame delta time in seconds. */
    void OnLateUpdate(float dt) const
    {
        for (System* system : m_systems) system->OnLateUpdate(dt);
    }

    /// @brief Invokes @ref System::OnEndUpdate on all registered systems in order.
    void OnEndUpdate() const
    {
        for (System* system : m_systems) system->OnEndUpdate();
    }

    /// @brief Invokes @ref System::OnRender on all registered systems in order.
    void OnRender() const
    {
        for (System* system : m_systems) system->OnRender();
    }

private:
    std::vector<System*> m_systems;
};
