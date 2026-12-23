/**
 * @file CommandBuffer.h
 * @brief Deferred ECS structural command queue for safe entity/component mutations during iteration.
 */

/**
 * @defgroup ECS ECS Architecture
 * @brief Generational entity handles, paged sparse sets, component registry, command buffers, and systems.
 */
#pragma once

#include <vector>
#include <functional>
#include <tuple>
#include <utility>
#include "Entity.h"

class Registry;

/**
 * @class CommandBuffer
 * @ingroup ECS
 * @brief Records entity destruction and component addition/removal operations for deferred playback via @ref Execute.
 *
 * Recording mutations into a command buffer avoids invalidating active @ref Registry::View iterations.
 */
class CommandBuffer
{
public:
    /// @brief Default constructor.
    CommandBuffer() = default;
    /// @brief Default destructor.
    ~CommandBuffer() = default;

    /// @brief Non-copyable.
    CommandBuffer(const CommandBuffer&) = delete;
    /// @brief Non-copy-assignable.
    CommandBuffer& operator=(const CommandBuffer&) = delete;
    /// @brief Move constructor.
    CommandBuffer(CommandBuffer&&) noexcept = default;
    /** @brief Move assignment operator. @return Reference to this command buffer. */
    CommandBuffer& operator=(CommandBuffer&&) noexcept = default;

    /**
     * @brief Enqueues an arbitrary deferred operation taking a mutable @ref Registry reference.
     * @param command Callable invoked during @ref Execute.
     */
    void Push(std::function<void(Registry&)> command)
    {
        m_commands.push_back(std::move(command));
    }

    /**
     * @brief Enqueues deferred destruction of @p entity.
     * @param entity Entity handle to destroy.
     */
    void DestroyEntity(Entity entity);

    /**
     * @brief Enqueues deferred attachment of component @p T to @p entity.
     * @tparam T Component type.
     * @tparam Args Constructor argument types forwarded to @p T.
     * @param entity Target entity handle.
     * @param args Constructor arguments captured by value for deferred execution.
     */
    template <typename T, typename... Args>
    void AddComponent(Entity entity, Args&&... args);

    /**
     * @brief Enqueues deferred removal of component @p T from @p entity.
     * @tparam T Component type.
     * @param entity Target entity handle.
     */
    template <typename T>
    void RemoveComponent(Entity entity);

    /**
     * @brief Executes all queued commands in FIFO order against @p registry and clears the buffer.
     * @param registry Target ECS registry.
     */
    void Execute(Registry& registry);

    /// @brief Discards all queued commands without executing them.
    void Clear()
    {
        m_commands.clear();
    }

    /** @brief Returns whether the command queue is empty. @return `true` if no commands are pending. */
    [[nodiscard]] bool IsEmpty() const
    {
        return m_commands.empty();
    }

    /** @brief Returns the number of queued commands awaiting execution. @return Pending command count. */
    [[nodiscard]] size_t Size() const
    {
        return m_commands.size();
    }

private:
    std::vector<std::function<void(Registry&)>> m_commands;
};
