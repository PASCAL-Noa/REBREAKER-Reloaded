/**
 * @file Action.h
 * @brief Abstract state behavior interface executed while a @ref State is active inside a @ref StateMachine.
 */

/**
 * @defgroup StateMachine Finite State Machine
 * @brief Generic templated finite state machine composed of states, actions, conditions, and transitions.
 */
#pragma once

/**
 * @class Action
 * @ingroup StateMachine
 * @brief Base behavior executed on state entry, per-frame update, and state exit.
 * @tparam T Owner context type passed to lifecycle hooks.
 */
template<typename T>
class Action
{
public:
    /// @brief Virtual destructor.
    virtual ~Action() = default;

    /** @brief Invoked once when the owning state becomes active. @param pOwner Pointer to the state machine's owner object. */
    virtual void Start(T* pOwner) = 0;
    /** @brief Invoked every tick while the owning state remains active. @param pOwner Pointer to the state machine's owner object. */
    virtual void Update(T* pOwner) = 0;
    /** @brief Invoked once when transitioning out of the owning state. @param pOwner Pointer to the state machine's owner object. */
    virtual void End(T* pOwner) = 0;
};
