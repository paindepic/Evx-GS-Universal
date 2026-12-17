#pragma once

#include <cstdint>

#include "CustomBots/CustomBotsTypes.h"

// The 9-state brain and its difficulty mix (docs/custom-bots/01_BRAIN_AND_STATES.md).
// Pure decisions over FBotSnapshot: no engine calls, no offsets, no allocation on the hot path.
namespace CustomBots
{
    struct FBrainMemory
    {
        EBrainState State = EBrainState::None;
        float NextThinkAt = 0.0f;
    };

    // The next state from the snapshot. Priority, highest first:
    // Storm > Regroup > Hunt > Search > Loot > Harvest > TravelToPOI > Wander > None.
    // None also covers the warmup island, a dead bot and an invalid snapshot.
    EBrainState ChooseState(const FBotSnapshot& Snapshot, const FBrainMemory& Memory);

    // 1:1 replacement of the base controller's goal order when CustomBots is enabled
    // (docs/custom-bots/01_BRAIN_AND_STATES.md §3.4): each brain state maps to the controller's
    // executor for that state, in the brain's priority order.
    enum class EGoalAction : uint8_t
    {
        None = 0,
        Storm,
        Regroup,
        Hunt,
        Search,
        Loot,
        Harvest,
        TravelToPOI,
        Wander,
        Count
    };

    // The executor of State (None for None or an invalid state).
    EGoalAction GoalActionForState(EBrainState State);
    const wchar_t* GoalActionName(EGoalAction Action);

    // Fills OutActions with the executor of State first, then the lower-priority executors in
    // brain order, ending with Wander (always possible). Returns the count written (0 for None
    // or an invalid state: the base controller keeps warmup and death). Never writes past MaxActions.
    int32_t BuildGoalActionOrder(EBrainState State, EGoalAction* OutActions, int32_t MaxActions);

    // The difficulty of BotIndex under a percentage mix (Medium/Good/Elite weights).
    // Deterministic and evenly spread: BotIndex % 100 through the cumulative weights.
    EDifficulty DifficultyForIndex(int32_t BotIndex, int32_t MediumPercent, int32_t GoodPercent, int32_t ElitePercent);

    // The AI skill level to hand to InitializeSkills for BotIndex: the difficulty's configured
    // level, or DefaultLevel when the mix is off. 40/40/20 out of the box.
    int32_t ResolveSkillLevel(int32_t BotIndex, int32_t DefaultLevel);
}
