/**
 * @file Condition.h
 * @brief Abstract predicate interface evaluated by @ref Transition guards inside a @ref StateMachine.
 */
#pragma once

/**
 * @class Condition
 * @ingroup StateMachine
 * @brief Evaluates a boolean guard condition against owner context @p T with optional polarity inversion via @ref Expected.
 * @tparam T Owner context type inspected by the condition.
 */
template<typename T>
class Condition
{
public:
    /// @brief Virtual destructor.
    virtual ~Condition() = default;

    /**
     * @brief Implements the raw predicate check against @p pOwner.
     * @param pOwner Pointer to the state machine's owner object.
     * @return Raw boolean predicate outcome.
     */
    virtual bool OnTest(T* pOwner) = 0;

    bool Expected = true; ///< Expected outcome of @ref OnTest for @ref Test to succeed (`false` negates the condition).

    /**
     * @brief Evaluates @ref OnTest and compares it against @ref Expected.
     * @param pOwner Pointer to the state machine's owner object.
     * @return `true` if the transition condition is satisfied.
     */
    bool Test(T* pOwner)
    {
        return Expected == OnTest(pOwner);
    }
};
