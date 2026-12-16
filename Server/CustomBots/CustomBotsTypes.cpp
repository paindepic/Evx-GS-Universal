#include "pch.h"

#include "CustomBots/CustomBotsTypes.h"

#include <string>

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

    void RecordMatchState(FMatchSummary& Summary, EBrainState State)
    {
        const int32_t Index = static_cast<int32_t>(State);
        if (Index <= static_cast<int32_t>(EBrainState::None) || Index >= static_cast<int32_t>(EBrainState::Count))
        {
            return;
        }
        ++Summary.StateEntries[Index];
    }

    double MatchSummaryAverageMs(const FMatchSummary& Summary)
    {
        return Summary.BrainUpdates > 0 ? Summary.TotalMs / static_cast<double>(Summary.BrainUpdates) : 0.0;
    }

    FString FormatMatchStates(const FMatchSummary& Summary)
    {
        FString Text;
        for (int32_t Index = static_cast<int32_t>(EBrainState::None) + 1; Index < static_cast<int32_t>(EBrainState::Count); ++Index)
        {
            if (Summary.StateEntries[Index] <= 0)
            {
                continue;
            }
            if (!Text.IsEmpty())
            {
                Text += L", ";
            }
            Text += StateName(static_cast<EBrainState>(Index));
            Text += L" ";
            Text += std::to_wstring(Summary.StateEntries[Index]).c_str();
        }
        return Text.IsEmpty() ? FString(L"none") : Text;
    }
}
