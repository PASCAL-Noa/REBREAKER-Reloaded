/**
 * @file Event.h
 * @brief Base event marker struct and compile-time-instantiated runtime event type ID generator.
 */
#pragma once
#include <cstdint>

/**
 * @struct Event
 * @ingroup Events
 * @brief Base marker struct that all custom events published through @ref EventDispatcher must inherit from.
 */
struct Event
{
protected:
    /// @brief Protected non-virtual destructor preventing polymorphic deletion through base pointers.
    ~Event() = default;
};

/**
 * @ingroup Events
 * @brief Allocates the next monotonically increasing unique event type identifier.
 * @return Unique 32-bit event type ID.
 */
inline uint32_t GetNextEventId()
{
    static uint32_t id = 0;
    return id++;
}

/**
 * @ingroup Events
 * @brief Returns the unique stable runtime type identifier for event type @p T.
 * @tparam T Concrete subclass of @ref Event.
 * @return Stable 32-bit event type ID.
 */
template <typename T>
inline uint32_t GetEventId()
{
    static uint32_t id = GetNextEventId();
    return id;
}
