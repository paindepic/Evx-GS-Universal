#include "pch.h"

#include "CustomBots/CustomBotsTypes.h"

namespace CustomBots
{
    const wchar_t* StateName(EBrainState State)
    {
        switch (State)
        {
        case EBrainState::None: return L"None";
        case EBrainState::TravelToPOI: return L"TravelToPOI";
        case EBrainState::Loot: return L"Loot";
        case EBrainState::Harvest: return L"Harvest";
        case EBrainState::Search: return L"Search";
        case EBrainState::Hunt: return L"Hunt";
        case EBrainState::Storm: return L"Storm";
        case EBrainState::Regroup: return L"Regroup";
        case EBrainState::Wander: return L"Wander";
        default: return L"Unknown";
        }
    }

    const wchar_t* DifficultyName(EDifficulty Difficulty)
    {
        switch (Difficulty)
        {
        case EDifficulty::Medium: return L"Medium";
        case EDifficulty::Good: return L"Good";
        case EDifficulty::Elite: return L"Elite";
        default: return L"Unknown";
        }
    }
}
