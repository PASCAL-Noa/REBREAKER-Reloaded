/**
 * @file ISparseSet.h
 * @brief Type-erased base interface for component storage pools managed by @ref Registry.
 */
#pragma once
#include "Entity.h"
#include <vector>

/**
 * @class ISparseSet
 * @ingroup ECS
 * @brief Polymorphic type-erased interface allowing @ref Registry to manage heterogeneous @ref SparseSet pools.
 */
class ISparseSet
{
public:
    /// @brief Virtual destructor.
    virtual ~ISparseSet() = default;

    /**
     * @brief Removes @p entity's component from this pool if present.
     * @param entity Entity handle whose component should be removed.
     */
    virtual void Remove(Entity entity) = 0;

    /**
     * @brief Returns the number of active components stored in this pool.
     * @return Active component count.
     */
    virtual size_t Size() const = 0;

    /**
     * @brief Returns the densely packed list of entities currently owning a component in this pool.
     * @return Const reference to the dense entity vector.
     */
    virtual const std::vector<Entity>& GetEntities() const = 0;
};
