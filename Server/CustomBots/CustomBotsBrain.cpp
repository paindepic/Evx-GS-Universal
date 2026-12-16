#include "pch.h"

#include "CustomBots/CustomBotsBrain.h"
#include "CustomBots/CustomBotsConfig.h"

namespace CustomBots
{
    EBrainState ChooseState(const FBotSnapshot& Snapshot, const FBrainMemory&)
    {
        if (Snapshot.bDead || Snapshot.bWarmup)
        {
            return EBrainState::None;
        }
        // 1. Storm: outside the next circle at once; inside the storm before anything else.
        if (Snapshot.bInStorm || Snapshot.bOutsideNextZone || Snapshot.bStormUrgent)
        {
            return EBrainState::Storm;
        }
        // 2. Regroup: a downed teammate or a squad split up.
        if (Snapshot.bTeammateDown || Snapshot.bSquadSeparated)
        {
            return EBrainState::Regroup;
        }
        // 3. Hunt: an enemy in sight, in the 5 s memory, or heard inside the hearing radius.
        if (Snapshot.bEnemyPresent || Snapshot.bEnemyVisible)
        {
            return EBrainState::Hunt;
        }
        // 4. Search then 5. Loot: the nearest container, then the nearest weapon or consumable on the floor.
        if (Snapshot.bContainerNearby)
        {
            return EBrainState::Search;
        }
        if (Snapshot.bLootNearby || Snapshot.bNeedsHeal)
        {
            return EBrainState::Loot;
        }
        // 6. Harvest: materials below the target and something to swing at.
        if (Snapshot.bNeedsMaterials && Snapshot.bHarvestTargetAvailable)
        {
            return EBrainState::Harvest;
        }
        // 7. TravelToPOI: a landing spot the base controller chose and has not looted yet.
        if (Snapshot.bHasPOI)
        {
            return EBrainState::TravelToPOI;
        }
        // 8. Wander: nothing left to do before the next circle.
        return EBrainState::Wander;
    }

    bool IsUrgentState(EBrainState State)
    {
        return State == EBrainState::Storm || State == EBrainState::Regroup || State == EBrainState::Hunt;
    }

    EDifficulty DifficultyForIndex(int32_t BotIndex, int32_t MediumPercent, int32_t GoodPercent, int32_t ElitePercent)
    {
        const int32_t Medium = MediumPercent > 0 ? MediumPercent : 0;
        const int32_t Good = GoodPercent > 0 ? GoodPercent : 0;
        const int32_t Elite = ElitePercent > 0 ? ElitePercent : 0;
        const int32_t Total = Medium + Good + Elite;
        if (Total <= 0)
        {
            return EDifficulty::Medium;
        }
        const int32_t Slot = BotIndex < 0 ? -BotIndex : BotIndex;
        const int32_t Roll = Slot % 100;
        const int32_t MediumCut = (Medium * 100) / Total;
        const int32_t GoodCut = MediumCut + (Good * 100) / Total;
        if (Roll < MediumCut)
        {
            return EDifficulty::Medium;
        }
        if (Roll < GoodCut)
        {
            return EDifficulty::Good;
        }
        return EDifficulty::Elite;
    }

    int32_t ResolveSkillLevel(int32_t BotIndex, int32_t DefaultLevel)
    {
        const FConfig& Config = GetConfig();
        if (!Config.bEnabled || !Config.bDifficultyMixEnabled || BotIndex < 0)
        {
            return DefaultLevel;
        }
        switch (DifficultyForIndex(BotIndex, Config.MediumPercent, Config.GoodPercent, Config.ElitePercent))
        {
        case EDifficulty::Medium: return Config.MediumSkillLevel;
        case EDifficulty::Good: return Config.GoodSkillLevel;
        case EDifficulty::Elite: return Config.EliteSkillLevel;
        default: return DefaultLevel;
        }
    }
}
