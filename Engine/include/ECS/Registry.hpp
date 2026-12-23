/**
 * @file Registry.hpp
 * @brief Core ECS registry managing generational entity lifecycles, paged sparse-set component pools, and multi-component views.
 */
#pragma once
#include "Entity.h"
#include "ISparseSet.h"
#include "SparseSet.hpp"

#include "CommandBuffer.h"
#include <vector>
#include <queue>
#include <tuple>

/**
 * @class ComponentCounter
 * @ingroup ECS
 * @brief Generates a unique dense sequential type ID per component type @p T at runtime.
 */
class ComponentCounter
{
public:
    /**
     * @brief Returns the unique zero-based pool index assigned to component type @p T.
     * @tparam T Component type.
     * @return Stable integer type ID for @p T.
     */
    template <typename T>
    static size_t GetId()
    {
        static size_t id = s_counter++;
        return id;
    }
private:
    static inline size_t s_counter = 0;
};

/**
 * @class Registry
 * @ingroup ECS
 * @brief Central Entity-Component-System container owning all entities, component pools, and a deferred @ref CommandBuffer.
 *
 * Entities use generational versioning so stale handles are safely detected by @ref IsAlive.
 * Multi-component iteration via @ref View automatically selects the smallest component pool for cache-friendly traversal.
 *
 * @code{.cpp}
 * Registry registry;
 * Entity e = registry.CreateEntity();
 * registry.AddComponent<Transform2D>(e, Transform2D{{100.0f, 200.0f}});
 * registry.View<Transform2D>([](Entity id, Transform2D& t) {
 *     t.Position.X += 1.0f;
 * });
 * @endcode
 */
class Registry
{
public:
    /// @brief Constructs an empty ECS registry.
    Registry() = default;

    /// @brief Destroys all allocated component pools.
    ~Registry()
    {
        for (ISparseSet* pool : m_pools)
        {
            delete pool;
        }
    }

    /// @brief Non-copyable.
    Registry(const Registry&) = delete;
    /// @brief Non-copy-assignable.
    Registry& operator=(const Registry&) = delete;
    /// @brief Move constructor.
    Registry(Registry&&) noexcept = default;
    /** @brief Move assignment operator. @return Reference to this registry. */
    Registry& operator=(Registry&&) noexcept = default;

    /**
     * @brief Allocates a new entity handle, recycling freed slots with incremented generation versions.
     * @return Newly created @ref Entity handle.
     */
    Entity CreateEntity()
    {
        if (!m_freeEntities.empty())
        {
            uint32_t index = m_freeEntities.front();
            m_freeEntities.pop();
            return MakeEntity(index, m_entityVersions[index]);
        }
        uint32_t index = m_entityCount++;
        m_entityVersions.push_back(1);
        return MakeEntity(index, m_entityVersions[index]);
    }

    /**
     * @brief Immediately removes all components of @p entity, bumps its version, and returns its slot to the free list.
     * @param entity Entity handle to destroy (no-op if stale or already destroyed).
     */
    void DestroyEntity(Entity entity)
    {
        uint32_t index = GetEntityIndex(entity);
        if (index >= m_entityVersions.size() || GetEntityVersion(entity) != m_entityVersions[index]) return;

        if (index < m_pendingDestroy.size())
        {
            m_pendingDestroy[index] = false;
        }

        for (ISparseSet* pool : m_pools)
        {
            if (pool) pool->Remove(entity);
        }
        
        m_entityVersions[index] = (m_entityVersions[index] >= MAX_ENTITY_VERSION) ? 1 : (m_entityVersions[index] + 1);
        m_freeEntities.push(index);
    }

    /**
     * @brief Marks @p entity as pending destruction and queues removal in the internal @ref CommandBuffer.
     * @param entity Entity handle to destroy at the next @ref ProcessDeferredCommands call.
     * @note Safe to call inside @ref View callbacks; @ref IsAlive returns `false` immediately.
     */
    void DestroyEntityDeferred(Entity entity)
    {
        uint32_t index = GetEntityIndex(entity);
        if (index >= m_entityVersions.size() || GetEntityVersion(entity) != m_entityVersions[index]) return;

        if (index >= m_pendingDestroy.size())
        {
            m_pendingDestroy.resize(index + 1, false);
        }

        if (m_pendingDestroy[index]) return;

        m_pendingDestroy[index] = true;
        m_deferredDestroyList.push_back(entity);
        m_commandBuffer.DestroyEntity(entity);
    }

    /**
     * @brief Checks whether @p entity is queued for deferred destruction.
     * @param entity Entity handle.
     * @return `true` if @ref DestroyEntityDeferred was called and not yet flushed.
     */
    [[nodiscard]] bool IsPendingDestroy(Entity entity) const
    {
        uint32_t index = GetEntityIndex(entity);
        if (index >= m_pendingDestroy.size()) return false;
        return m_pendingDestroy[index];
    }

    /**
     * @brief Checks whether @p entity is valid, matches its current generation version, and is not pending destruction.
     * @param entity Entity handle.
     * @return `true` if alive and active.
     */
    [[nodiscard]] bool IsAlive(Entity entity) const
    {
        uint32_t index = GetEntityIndex(entity);
        return index < m_entityVersions.size() && GetEntityVersion(entity) == m_entityVersions[index] && !IsPendingDestroy(entity);
    }

    /**
     * @brief Queues deferred attachment of component @p T on @p entity.
     * @tparam T Component type.
     * @tparam Args Constructor argument types.
     * @param entity Target entity handle.
     * @param args Constructor arguments forwarded on flush.
     */
    template <typename T, typename... Args>
    void AddComponentDeferred(Entity entity, Args&&... args)
    {
        m_commandBuffer.AddComponent<T>(entity, std::forward<Args>(args)...);
    }

    /**
     * @brief Queues deferred removal of component @p T from @p entity.
     * @tparam T Component type.
     * @param entity Target entity handle.
     */
    template <typename T>
    void RemoveComponentDeferred(Entity entity)
    {
        m_commandBuffer.RemoveComponent<T>(entity);
    }

    /** @brief Returns a mutable reference to the registry's internal @ref CommandBuffer. @return CommandBuffer reference. */
    CommandBuffer& GetCommandBuffer()
    {
        return m_commandBuffer;
    }

    /// @brief Flushes all deferred destroys and component mutations recorded since the last flush.
    void ProcessDeferredCommands()
    {
        for (Entity e : m_deferredDestroyList)
        {
            uint32_t index = GetEntityIndex(e);
            if (index < m_pendingDestroy.size())
            {
                m_pendingDestroy[index] = false;
            }
        }
        m_deferredDestroyList.clear();

        m_commandBuffer.Execute(*this);
    }

    /** @brief Returns the number of currently allocated (non-freed) entities. @return Active entity count. */
    size_t GetActiveEntityCount() const
    {
        return m_entityCount - m_freeEntities.size();
    }

    /**
     * @brief Attaches a new component of type @p T to @p entity (or returns the existing instance if already attached).
     * @tparam T Component type.
     * @tparam Args Constructor argument types forwarded to @p T.
     * @param entity Alive entity handle.
     * @param args Arguments used to construct @p T.
     * @return Mutable reference to the attached component.
     */
    template <typename T, typename... Args>
    T& AddComponent(Entity entity, Args&&... args)
    {
        uint32_t index = GetEntityIndex(entity);
        (void)index;
        assert(index < m_entityVersions.size() && GetEntityVersion(entity) == m_entityVersions[index] && "Entity is invalid!");

        SparseSet<T>* pool = GetOrCreatePool<T>();
        if (!pool->Contains(entity))
        {
            pool->Insert(entity, T(std::forward<Args>(args)...));
        }
        return pool->Get(entity);
    }

    /**
     * @brief Removes component @p T from @p entity if present.
     * @tparam T Component type.
     * @param entity Alive entity handle.
     */
    template <typename T>
    void RemoveComponent(Entity entity)
    {
        uint32_t index = GetEntityIndex(entity);
        (void)index;
        assert(index < m_entityVersions.size() && GetEntityVersion(entity) == m_entityVersions[index] && "Entity is invalid!");

        if (SparseSet<T>* pool = GetPool<T>())
        {
            pool->Remove(entity);
        }
    }

    /**
     * @brief Checks whether @p entity currently owns component @p T.
     * @tparam T Component type.
     * @param entity Entity handle.
     * @return `true` if component @p T is attached.
     */
    template <typename T>
    bool HasComponent(Entity entity) const
    {
        SparseSet<T>* pool = GetPool<T>();
        return pool && pool->Contains(entity);
    }

    /**
     * @brief Retrieves a mutable reference to component @p T owned by @p entity.
     * @tparam T Component type.
     * @param entity Entity handle (must own @p T).
     * @return Mutable component reference.
     */
    template <typename T>
    T& GetComponent(Entity entity)
    {
        return GetPool<T>()->Get(entity);
    }

    /**
     * @brief Retrieves a const reference to component @p T owned by @p entity.
     * @tparam T Component type.
     * @param entity Entity handle (must own @p T).
     * @return Const component reference.
     */
    template <typename T>
    const T& GetComponent(Entity entity) const
    {
        return GetPool<T>()->Get(entity);
    }

    /**
     * @brief Iterates over all live entities possessing every component in `(T1, Tn...)`.
     * @tparam T1 Primary required component type.
     * @tparam Tn Additional required component types.
     * @tparam Func Callback type invocable as `void(Entity, T1&, Tn&...)`.
     * @param func Visitor invoked for each matching live entity in reverse dense order.
     */
    template <typename T1, typename... Tn, typename Func>
    void View(Func&& func)
    {
        SparseSet<T1>* pool1 = GetPool<T1>();
        if (!pool1) return;

        ISparseSet* minPool = pool1;

        if constexpr (sizeof...(Tn) == 0)
        {
            const auto& entities = minPool->GetEntities();
            for (int i = static_cast<int>(entities.size()) - 1; i >= 0; --i)
            {
                if (i >= static_cast<int>(entities.size())) 
                {
                    i = static_cast<int>(entities.size()) - 1;
                    if (i < 0) break;
                }

                Entity entity = entities[i];
                if (IsPendingDestroy(entity)) continue;

                if (pool1->Contains(entity))
                {
                    func(entity, pool1->Get(entity));
                }
            }
        }
        else
        {
            std::tuple<SparseSet<Tn>*...> otherPools = { GetPool<Tn>()... };
            bool anyNull = false;
            std::apply([&anyNull, &minPool](auto*... pools) {
                auto check = [&anyNull, &minPool](auto* pool) {
                    if (!pool) { anyNull = true; return; }
                    if (pool->Size() < minPool->Size()) {
                        minPool = pool;
                    }
                };
                (check(pools), ...);
            }, otherPools);

            if (anyNull) return;

            const auto& entities = minPool->GetEntities();
            for (int i = static_cast<int>(entities.size()) - 1; i >= 0; --i)
            {
                if (i >= static_cast<int>(entities.size())) 
                {
                    i = static_cast<int>(entities.size()) - 1;
                    if (i < 0) break;
                }

                Entity entity = entities[i];
                if (IsPendingDestroy(entity)) continue;

                bool hasAll = pool1->Contains(entity);
                if (hasAll)
                {
                    std::apply([entity, &hasAll](auto*... pools) {
                        hasAll = (hasAll && (pools->Contains(entity) && ...));
                    }, otherPools);
                }

                if (hasAll)
                {
                    std::apply([entity, &func, pool1](auto*... pools) {
                        func(entity, pool1->Get(entity), pools->Get(entity)...);
                    }, otherPools);
                }
            }
        }
    }

private:
    template <typename T>
    SparseSet<T>* GetPool() const
    {
        size_t id = ComponentCounter::GetId<T>();
        if (id >= m_pools.size() || !m_pools[id]) return nullptr;
        return static_cast<SparseSet<T>*>(m_pools[id]);
    }

    template <typename T>
    SparseSet<T>* GetOrCreatePool()
    {
        size_t id = ComponentCounter::GetId<T>();
        if (id >= m_pools.size()) m_pools.resize(id + 1, nullptr);

        if (!m_pools[id]) m_pools[id] = new SparseSet<T>();

        return static_cast<SparseSet<T>*>(m_pools[id]);
    }

    std::vector<ISparseSet*> m_pools;
    uint32_t m_entityCount = 0;
    std::vector<uint32_t> m_entityVersions;
    std::queue<uint32_t> m_freeEntities;

    CommandBuffer m_commandBuffer;
    std::vector<bool> m_pendingDestroy;
    std::vector<Entity> m_deferredDestroyList;
};

#include "CommandBuffer.inl"
