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
        float StateEnteredAt = 0.0f;
        float LastThinkAt = -1000.0f;
        float NextThinkAt = 0.0f;
        int32_t Difficulty = 0;
    };

    // The next state from the snapshot. Priority, highest first:
    // Storm > Regroup > Hunt > Search > Loot > Harvest > TravelToPOI > Wander > None.
    // None also covers the warmup island, a dead bot and an invalid snapshot.
    EBrainState ChooseState(const FBotSnapshot& Snapshot, const FBrainMemory& Memory);

    // Whether a state is a combat or survival emergency that may interrupt a lower state at once.
    bool IsUrgentState(EBrainState State);

    // The difficulty of BotIndex under a percentage mix (Medium/Good/Elite weights).
    // Deterministic and evenly spread: BotIndex % 100 through the cumulative weights.
    EDifficulty DifficultyForIndex(int32_t BotIndex, int32_t MediumPercent, int32_t GoodPercent, int32_t ElitePercent);

    // The AI skill level to hand to InitializeSkills for BotIndex: the difficulty's configured
    // level, or DefaultLevel when the mix is off. 40/40/20 out of the box.
    int32_t ResolveSkillLevel(int32_t BotIndex, int32_t DefaultLevel);
}
