#include "pch.h"

#include "CustomBots/CustomBotsTypes.h"

namespace CustomBots
{
    const wchar_t* StateName(EBrainState State)
    {
        switch (State)
        {
        case EBrainState::None: return L"NONE";
        case EBrainState::TravelToPOI: return L"TRAVELTOPOI";
        case EBrainState::Loot: return L"LOOT";
        case EBrainState::Harvest: return L"HARVEST";
        case EBrainState::Search: return L"SEARCH";
        case EBrainState::Hunt: return L"HUNT";
        case EBrainState::Storm: return L"STORM";
        case EBrainState::Regroup: return L"REGROUP";
        case EBrainState::Wander: return L"WANDER";
        default: return L"UNKNOWN";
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
