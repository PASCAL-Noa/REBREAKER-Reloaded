#pragma once
#include "Story/Boss/BossStateMachine.h"

class BossArchetypeFactory
{
public:
    // Configures a BossStateMachine with all states, parameters, and visual/audio identity
    // for the specified BossArchetype.
    static void BuildBoss(BossStateMachine& fsm,
                          BossArchetype archetype,
                          const Vector2f& basePosition,
                          float maxHealth,
                          BossCombatContext& initCtx);
};
