#include "pch.h"

#include "CustomBots/CustomBotsBrain.h"
#include "CustomBots/CustomBotsConfig.h"

namespace CustomBots
{
    namespace
    {
        // Brain priority, highest first. Keep in sync with ChooseState.
        constexpr EGoalAction GoalPriority[] = {
            EGoalAction::Storm, EGoalAction::Regroup, EGoalAction::Hunt, EGoalAction::Search,
            EGoalAction::Loot, EGoalAction::Harvest, EGoalAction::TravelToPOI, EGoalAction::Wander,
        };
    }

    EGoalAction GoalActionForState(EBrainState State)
    {
        switch (State)
        {
        case EBrainState::Storm: return EGoalAction::Storm;
        case EBrainState::Regroup: return EGoalAction::Regroup;
        case EBrainState::Hunt: return EGoalAction::Hunt;
        case EBrainState::Search: return EGoalAction::Search;
        case EBrainState::Loot: return EGoalAction::Loot;
        case EBrainState::Harvest: return EGoalAction::Harvest;
        case EBrainState::TravelToPOI: return EGoalAction::TravelToPOI;
        case EBrainState::Wander: return EGoalAction::Wander;
        default: return EGoalAction::None;
        }
    }

    const wchar_t* GoalActionName(EGoalAction Action)
    {
        switch (Action)
        {
        case EGoalAction::Storm: return L"STORM";
        case EGoalAction::Regroup: return L"REGROUP";
        case EGoalAction::Hunt: return L"HUNT";
        case EGoalAction::Search: return L"SEARCH";
        case EGoalAction::Loot: return L"LOOT";
        case EGoalAction::Harvest: return L"HARVEST";
        case EGoalAction::TravelToPOI: return L"TRAVELTOPOI";
        case EGoalAction::Wander: return L"WANDER";
        default: return L"NONE";
        }
    }

    int32_t BuildGoalActionOrder(EBrainState State, EGoalAction* OutActions, int32_t MaxActions)
    {
        const EGoalAction First = GoalActionForState(State);
        if (First == EGoalAction::None || !OutActions || MaxActions <= 0)
        {
            return 0;
        }
        int32_t Written = 0;
        bool bStarted = false;
        for (const EGoalAction Action : GoalPriority)
        {
            if (!bStarted)
            {
                bStarted = Action == First;
                if (!bStarted)
                {
                    continue;
                }
            }
            if (Written >= MaxActions)
            {
                break;
            }
            OutActions[Written++] = Action;
        }
        return Written;
    }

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
        // Pass 4: the bot's season objective is a goal of its own once survival, regrouping and combat are handled.
        if (Snapshot.bPursueObjective && Snapshot.ObjectiveState != EBrainState::None && Snapshot.ObjectiveState != EBrainState::Count)
        {
            return Snapshot.ObjectiveState;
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
