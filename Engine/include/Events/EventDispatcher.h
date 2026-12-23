/**
 * @file EventDispatcher.h
 * @brief Type-safe synchronous publish/subscribe event bus and RAII @ref ScopedSubscription guard.
 */
#pragma once
#include "Events/Event.h"
#include <unordered_map>
#include <vector>
#include <functional>
#include <cstdint>
#include <algorithm>

class EventDispatcher;

/**
 * @class ScopedSubscription
 * @ingroup Events
 * @brief Move-only RAII handle that automatically unsubscribes from an @ref EventDispatcher upon destruction.
 *
 * @code{.cpp}
 * ScopedSubscription sub = events.SubscribeScoped<CollisionEvent>([](const CollisionEvent& e) {
 *     // Handle collision
 * });
 * // Automatically unsubscribed when `sub` leaves scope.
 * @endcode
 */
class ScopedSubscription
{
public:
    /// @brief Constructs an empty (inactive) subscription handle.
    ScopedSubscription() = default;

    /**
     * @brief Constructs an active subscription handle owned by this guard.
     * @param dispatcher Event bus holding the subscription.
     * @param eventId Runtime event type identifier.
     * @param subId Unique subscription ID returned by @ref EventDispatcher::Subscribe.
     */
    ScopedSubscription(EventDispatcher& dispatcher, uint32_t eventId, uint64_t subId)
        : m_dispatcher(&dispatcher), m_eventId(eventId), m_subId(subId)
    {
    }

    /// @brief Automatically unsubscribes if still active.
    ~ScopedSubscription()
    {
        Reset();
    }

    /// @brief Non-copyable.
    ScopedSubscription(const ScopedSubscription&) = delete;
    /// @brief Non-copy-assignable.
    ScopedSubscription& operator=(const ScopedSubscription&) = delete;

    /** @brief Transfers subscription ownership from @p other. @param other Source guard (left inactive). */
    ScopedSubscription(ScopedSubscription&& other) noexcept
        : m_dispatcher(other.m_dispatcher), m_eventId(other.m_eventId), m_subId(other.m_subId)
    {
        other.m_dispatcher = nullptr;
        other.m_eventId = 0;
        other.m_subId = 0;
    }

    /** @brief Unsubscribes any currently held handle and transfers ownership from @p other. @param other Source guard. @return Reference to `*this`. */
    ScopedSubscription& operator=(ScopedSubscription&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            m_dispatcher = other.m_dispatcher;
            m_eventId = other.m_eventId;
            m_subId = other.m_subId;
            other.m_dispatcher = nullptr;
            other.m_eventId = 0;
            other.m_subId = 0;
        }
        return *this;
    }

    /// @brief Immediately unsubscribes from the dispatcher and marks this handle inactive.
    void Reset();

    /// @brief Detaches the subscription without unsubscribing (caller assumes manual cleanup responsibility).
    void Release()
    {
        m_dispatcher = nullptr;
        m_eventId = 0;
        m_subId = 0;
    }

    /** @brief Checks whether this guard currently manages a live subscription. @return `true` if active. */
    [[nodiscard]] bool IsActive() const
    {
        return m_dispatcher != nullptr && m_subId != 0;
    }

    /** @brief Returns the underlying subscription ID (`0` if inactive). @return Subscription ID. */
    [[nodiscard]] uint64_t GetId() const
    {
        return m_subId;
    }

    /** @brief Returns the subscribed event type ID (`0` if inactive). @return Event type ID. */
    [[nodiscard]] uint32_t GetEventId() const
    {
        return m_eventId;
    }

private:
    EventDispatcher* m_dispatcher = nullptr;
    uint32_t m_eventId = 0;
    uint64_t m_subId = 0;
};

/**
 * @class EventDispatcher
 * @ingroup Events
 * @brief Synchronous, re-entrancy-safe publish/subscribe message bus decoupling systems, scenes, and UI overlays.
 *
 * Subscriptions may be managed manually via @ref Subscribe / @ref Unsubscribe, grouped by owner pointer via
 * @ref SubscribeForOwner / @ref ClearForOwner, or automatically scoped with @ref SubscribeScoped.
 */
class EventDispatcher
{
public:
    /// @brief Type-erased observer callback signature.
    using EventCallback = std::function<void(const Event&)>;
    /// @brief Unique monotonically increasing subscription handle.
    using SubscriptionID = uint64_t;

    /**
     * @struct ObserverInfo
     * @brief Internal record storing a registered observer's ID, optional owner tag, and callback.
     */
    struct ObserverInfo
    {
        SubscriptionID Id = 0;        ///< Unique subscription handle.
        const void* Owner = nullptr;  ///< Optional owner tag for bulk removal via @ref ClearForOwner.
        EventCallback Callback;       ///< Type-erased listener callback.
    };

    /**
     * @brief Subscribes a listener callback to events of type @p T.
     * @tparam T Event type deriving from @ref Event.
     * @tparam F Callable invocable with `const T&`.
     * @param callback Listener callback.
     * @return Unique @ref SubscriptionID usable with @ref Unsubscribe.
     */
    template <typename T, typename F>
    SubscriptionID Subscribe(F&& callback)
    {
        return SubscribeForOwner<T>(nullptr, std::forward<F>(callback));
    }

    /**
     * @brief Subscribes a listener tagged with @p owner for bulk unsubscription via @ref ClearForOwner.
     * @tparam T Event type deriving from @ref Event.
     * @tparam F Callable invocable with `const T&`.
     * @param owner Arbitrary non-owning pointer identifying the subscribing object.
     * @param callback Listener callback.
     * @return Unique @ref SubscriptionID.
     */
    template <typename T, typename F>
    SubscriptionID SubscribeForOwner(const void* owner, F&& callback)
    {
        uint32_t eventId = GetEventId<T>();
        SubscriptionID subId = ++m_nextSubscriptionId;
        
        m_observers[eventId].push_back(ObserverInfo{
            subId,
            owner,
            [callback](const Event& e)
            {
                callback(static_cast<const T&>(e));
            }
        });
        
        return subId;
    }

    /**
     * @brief Subscribes to event type @p T and returns an RAII @ref ScopedSubscription guard.
     * @tparam T Event type deriving from @ref Event.
     * @tparam F Callable invocable with `const T&`.
     * @param callback Listener callback.
     * @return Active @ref ScopedSubscription guard.
     */
    template <typename T, typename F>
    [[nodiscard]] ScopedSubscription SubscribeScoped(F&& callback)
    {
        uint32_t eventId = GetEventId<T>();
        SubscriptionID subId = Subscribe<T>(std::forward<F>(callback));
        return ScopedSubscription(*this, eventId, subId);
    }

    /**
     * @brief Removes a specific observer subscription.
     * @param eventId Event type ID from @ref GetEventId.
     * @param subId Subscription ID returned by @ref Subscribe or @ref SubscribeForOwner.
     */
    void Unsubscribe(uint32_t eventId, SubscriptionID subId)
    {
        auto it = m_observers.find(eventId);
        if (it != m_observers.end())
        {
            auto& callbacks = it->second;
            for (auto cbIt = callbacks.begin(); cbIt != callbacks.end(); ++cbIt)
            {
                if (cbIt->Id == subId)
                {
                    callbacks.erase(cbIt);
                    break;
                }
            }
            if (callbacks.empty())
            {
                m_observers.erase(it);
            }
        }
    }

    /**
     * @brief Removes every subscription across all event types registered with @p owner.
     * @param owner Owner pointer previously passed to @ref SubscribeForOwner.
     */
    void ClearForOwner(const void* owner)
    {
        if (!owner) return;
        for (auto it = m_observers.begin(); it != m_observers.end();)
        {
            auto& callbacks = it->second;
            std::erase_if(callbacks, [owner](const ObserverInfo& obs) {
                return obs.Owner == owner;
            });
            if (callbacks.empty())
            {
                it = m_observers.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    /**
     * @brief Synchronously dispatches @p event to a snapshot of all listeners subscribed to type @p T.
     * @tparam T Concrete event type deriving from @ref Event.
     * @param event Event payload passed by const reference to every observer.
     * @note Iterates over a copy of the observer list so callbacks may safely subscribe or unsubscribe re-entrantly.
     */
    template <typename T>
    void Publish(const T& event)
    {
        uint32_t eventId = GetEventId<T>();
        auto it = m_observers.find(eventId);
        
        if (it != m_observers.end())
        {
            auto callbacksCopy = it->second;
            for (const auto& observer : callbacksCopy)
            {
                observer.Callback(event);
            }
        }
    }

    /// @brief Unsubscribes all listeners for every event type.
    void Clear()
    {
        m_observers.clear();
    }

    /** @brief Returns the total number of registered observers across all event types. @return Total observer count. */
    [[nodiscard]] size_t GetObserverCount() const
    {
        size_t count = 0;
        for (const auto& [id, list] : m_observers)
        {
            count += list.size();
        }
        return count;
    }

    /**
     * @brief Returns the number of observers subscribed specifically to event type @p T.
     * @tparam T Event type deriving from @ref Event.
     * @return Observer count for @p T.
     */
    template <typename T>
    [[nodiscard]] size_t GetObserverCount() const
    {
        uint32_t eventId = GetEventId<T>();
        auto it = m_observers.find(eventId);
        return (it != m_observers.end()) ? it->second.size() : 0;
    }

private:
    SubscriptionID m_nextSubscriptionId = 0;
    std::unordered_map<uint32_t, std::vector<ObserverInfo>> m_observers;
};

inline void ScopedSubscription::Reset()
{
    if (m_dispatcher && m_subId != 0)
    {
        m_dispatcher->Unsubscribe(m_eventId, m_subId);
        m_dispatcher = nullptr;
        m_eventId = 0;
        m_subId = 0;
    }
}
