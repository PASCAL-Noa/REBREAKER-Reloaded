/**
 * @file Transition.h
 * @brief Directed guarded edge connecting a @ref State to a target state index inside a @ref StateMachine.
 */
#pragma once
#include "Condition.h"

/**
 * @class Transition
 * @ingroup StateMachine
 * @brief Pairs a heap-owned @ref Condition guard with a destination state index.
 * @tparam T Owner context type.
 */
template<typename T>
class Transition
{
public:
    /**
     * @brief Constructs a transition taking ownership of @p condition.
     * @param condition Heap-allocated @ref Condition pointer evaluated each tick.
     * @param targetState Destination state index when @p condition evaluates to `true`.
     */
    Transition(Condition<T>* condition, int targetState) : m_condition(condition), m_targetState(targetState) {}

    /// @brief Destroys the owned @ref Condition guard.
    ~Transition()
    {
        delete m_condition;
    }

    /**
     * @brief Evaluates whether this transition should fire for @p pOwner.
     * @param pOwner Owner context pointer.
     * @return `true` if @ref Condition::Test succeeds.
     */
    bool Check(T* pOwner)
    {
        if (!m_condition) return false;
        return m_condition->Test(pOwner);
    }

    /** @brief Returns the destination state index of this transition. @return Target state index. */
    [[nodiscard]] int GetTargetState() const
    {
        return m_targetState;
    }

private:
    Condition<T>* m_condition;
    int m_targetState;
};
