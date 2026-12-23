/**
 * @file State.h
 * @brief Single state node owning a list of @ref Action behaviors and outgoing @ref Transition rules.
 */
#pragma once
#include <vector>
#include <memory>
#include "Action.h"
#include "Transition.h"

/**
 * @class State
 * @ingroup StateMachine
 * @brief Represents one discrete state inside a @ref StateMachine, executing its owned actions and checking outgoing transitions.
 * @tparam T Owner context type.
 */
template<typename T>
class State
{
public:
    /**
     * @brief Constructs a state bound to owner @p pOwner.
     * @param pOwner Non-owning pointer to the state machine's owner context.
     */
    State(T* pOwner) : m_owner(pOwner) {}

    /// @brief Default destructor releasing owned actions and transitions.
    ~State() = default;

    /// @brief Calls @ref Action::Start on every action attached to this state.
    void Start()
    {
        for (auto& action : m_actions)
        {
            action->Start(m_owner);
        }
    }

    /**
     * @brief Updates all actions and evaluates outgoing transitions in registration order.
     * @return Target state index of the first satisfied transition, or `-1` to remain in this state.
     */
    int Update()
    {
        for (auto& action : m_actions)
        {
            action->Update(m_owner);
        }

        for (auto& transition : m_transitions)
        {
            if (transition->Check(m_owner))
            {
                return transition->GetTargetState();
            }
        }

        return -1;
    }

    /// @brief Calls @ref Action::End on every action attached to this state.
    void End()
    {
        for (auto& action : m_actions)
        {
            action->End(m_owner);
        }
    }

    /**
     * @brief Takes ownership of an @ref Action instance and attaches it to this state.
     * @param action Heap-allocated @ref Action pointer (ownership transferred).
     */
    void AddAction(Action<T>* action)
    {
        m_actions.push_back(std::unique_ptr<Action<T>>(action));
    }

    /**
     * @brief Takes ownership of a @ref Transition instance and registers it as an outgoing edge.
     * @param transition Heap-allocated @ref Transition pointer (ownership transferred).
     */
    void AddTransition(Transition<T>* transition)
    {
        m_transitions.push_back(std::unique_ptr<Transition<T>>(transition));
    }

private:
    T* m_owner;
    std::vector<std::unique_ptr<Action<T>>> m_actions;
    std::vector<std::unique_ptr<Transition<T>>> m_transitions;
};
