/**
 * @file StateMachine.h
 * @brief Generic templated finite state machine driving indexed @ref State nodes with re-entrancy protection.
 */
#pragma once
#include <vector>
#include <memory>
#include "State.h"

/**
 * @class StateMachine
 * @ingroup StateMachine
 * @brief Manages an indexed array of @ref State nodes and orchestrates `End()` -> `Start()` state transitions.
 * @tparam T Owner context type passed to state actions and transition conditions.
 */
template<typename T>
class StateMachine
{
public:
    /**
     * @brief Constructs a state machine with pre-sized capacity for @p stateCount states.
     * @param pOwner Non-owning pointer to the owner context.
     * @param stateCount Initial number of state slots.
     */
    StateMachine(T* pOwner, int stateCount) : m_owner(pOwner), m_currentState(-1)
    {
        m_states.resize(stateCount);
    }

    /// @brief Default destructor.
    ~StateMachine() = default;

    /**
     * @brief Allocates and registers a new @ref State at index @p stateIndex.
     * @param stateIndex Non-negative integer state identifier (e.g. cast from an enum).
     * @return Non-owning pointer to the created @ref State, or `nullptr` if @p stateIndex is negative.
     */
    State<T>* CreateState(int stateIndex)
    {
        if (stateIndex < 0) return nullptr;
        if (stateIndex >= static_cast<int>(m_states.size()))
        {
            m_states.resize(stateIndex + 1);
        }
        m_states[stateIndex] = std::make_unique<State<T>>(m_owner);
        return m_states[stateIndex].get();
    }

    /**
     * @brief Transitions to @p stateIndex, invoking `End()` on the previous state and `Start()` on the new state.
     * @param stateIndex Target state index (re-entrant calls during an active transition are safely ignored).
     */
    void SetState(int stateIndex)
    {
        if (stateIndex == m_currentState || m_isChangingState) return;

        m_isChangingState = true;
        int previousState = m_currentState;
        m_currentState = stateIndex;

        if (previousState >= 0 && previousState < static_cast<int>(m_states.size()))
        {
            if (m_states[previousState])
            {
                m_states[previousState]->End();
            }
        }

        if (m_currentState >= 0 && m_currentState < static_cast<int>(m_states.size()))
        {
            if (m_states[m_currentState])
            {
                m_states[m_currentState]->Start();
            }
        }

        m_isChangingState = false;
    }

    /// @brief Updates the active state and automatically transitions if an outgoing @ref Transition succeeds.
    void Update()
    {
        if (m_currentState < 0 || m_currentState >= static_cast<int>(m_states.size())) return;
        if (!m_states[m_currentState]) return;

        int nextState = m_states[m_currentState]->Update();

        if (nextState != -1 && nextState != m_currentState)
        {
            SetState(nextState);
        }
    }

    /** @brief Returns the integer index of the currently active state (`-1` if none). @return Active state index. */
    int GetCurrentState() const
    {
        return m_currentState;
    }

private:
    T* m_owner;
    std::vector<std::unique_ptr<State<T>>> m_states;
    int m_currentState;
    bool m_isChangingState = false;
};
