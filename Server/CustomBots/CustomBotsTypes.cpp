#include "pch.h"

#include "CustomBots/CustomBotsTypes.h"

#include "CustomBots/CustomBotsBuildFight.h"

#include <cmath>
#include <cwchar>
#include <string>

namespace CustomBots
{
    namespace
    {
        void AppendInt(FString& Out, int32_t Value)
        {
            Out += std::to_wstring(Value).c_str();
        }

        void AppendUInt(FString& Out, uint32_t Value)
        {
            Out += std::to_wstring(Value).c_str();
        }

        void AppendFixed(FString& Out, double Value, int32_t Decimals)
        {
            wchar_t Buffer[64];
            if (std::swprintf(Buffer, 64, L"%.*f", static_cast<int>(Decimals), Value) > 0)
            {
                Out += Buffer;
            }
            else
            {
                Out += L"0";
            }
        }

        void AppendHex(FString& Out, uint32_t Value)
        {
            wchar_t Buffer[16];
            if (std::swprintf(Buffer, 16, L"0x%08X", Value) > 0)
            {
                Out += Buffer;
            }
            else
            {
                Out += L"0x0";
            }
        }
    }

    const wchar_t* VersionName()
    {
        return L"3.0.0-beta.1";
    }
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

    const wchar_t* SeasonObjectiveName(ESeasonObjective Objective)
    {
        switch (Objective)
        {
        case ESeasonObjective::Eliminations: return L"eliminations";
        case ESeasonObjective::Damage: return L"damage";
        case ESeasonObjective::Pickup: return L"pickup";
        case ESeasonObjective::Chest: return L"chest";
        case ESeasonObjective::StormSurvived: return L"storm";
        case ESeasonObjective::NamedPOI: return L"poi";
        default: return L"none";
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

    FString FormatMatchCounters(const FMatchSummary& Summary)
    {
        FString Text;
        Text += L"alive ";
        Text += std::to_wstring(Summary.AliveBots).c_str();
        Text += L", kills ";
        Text += std::to_wstring(Summary.Kills).c_str();
        Text += L", builds ";
        Text += std::to_wstring(Summary.Builds).c_str();
        Text += L", storm deaths ";
        Text += std::to_wstring(Summary.StormDeaths).c_str();
        Text += L", storm ";
        Text += std::to_wstring(Summary.StormRotations).c_str();
        Text += L"/";
        Text += std::to_wstring(Summary.StormDamageTicks).c_str();
        Text += L", damage ";
        Text += std::to_wstring(Summary.DamageEvents).c_str();
        Text += L", noise ";
        Text += std::to_wstring(Summary.NoiseEvents).c_str();
        Text += L"/";
        Text += std::to_wstring(Summary.NoiseClamped).c_str();
        Text += L" clamped, accessors ";
        Text += std::to_wstring(Summary.MissingAccessorUses).c_str();
        Text += L"/";
        Text += std::to_wstring(Summary.MissingAccessorWarnings).c_str();
        Text += L" warns, surplus ";
        Text += std::to_wstring(Summary.SurplusBots).c_str();
        Text += L", bt ";
        Text += std::to_wstring(Summary.BTStartFailures).c_str();
        Text += L"/";
        Text += std::to_wstring(Summary.BTStopFailures).c_str();
        Text += L", budget ";
        Text += std::to_wstring(Summary.BudgetOverruns).c_str();
        if (Summary.ObjectivesChosen > 0)
        {
            Text += L", objectives ";
            Text += std::to_wstring(Summary.ObjectivesCompleted).c_str();
            Text += L"/";
            Text += std::to_wstring(Summary.ObjectivesChosen).c_str();
        }
        if (!Summary.WinnerName.IsEmpty())
        {
            Text += L", winner ";
            Text += Summary.WinnerName;
        }
        return Text;
    }

    FString FormatMatchObjectives(const FMatchSummary& Summary)
    {
        FString Text;
        for (int32_t Index = static_cast<int32_t>(ESeasonObjective::None) + 1; Index < static_cast<int32_t>(ESeasonObjective::Count); ++Index)
        {
            const int32_t Count = Summary.ObjectiveCompletions[Index];
            if (Count <= 0)
            {
                continue;
            }
            if (!Text.IsEmpty())
            {
                Text += L", ";
            }
            Text += SeasonObjectiveName(static_cast<ESeasonObjective>(Index));
            Text += L" ";
            Text += std::to_wstring(Count).c_str();
        }
        return Text.IsEmpty() ? FString(L"none") : Text;
    }

    FString FormatMatchSummaryLine(const FMatchSummary& Summary)
    {
        FString Text(L"v");
        Text += VersionName();
        Text += L", seed ";
        AppendHex(Text, Summary.MatchSeed);
        Text += L", duration ";
        AppendInt(Text, static_cast<int32_t>(Summary.DurationSeconds >= 0.0f ? Summary.DurationSeconds : 0.0f));
        Text += L"s, ";
        AppendInt(Text, Summary.BotsCreated);
        Text += L" bots, objectives ";
        AppendInt(Text, Summary.ObjectivesCompleted);
        Text += L"/";
        AppendInt(Text, Summary.ObjectivesChosen);
        Text += L" [";
        Text += FormatMatchObjectives(Summary);
        Text += L"], kills ";
        AppendInt(Text, Summary.Kills);
        Text += L", builds ";
        AppendInt(Text, Summary.Builds);
        Text += L", storm deaths ";
        AppendInt(Text, Summary.StormDeaths);
        Text += L", winner ";
        Text += Summary.WinnerName.IsEmpty() ? FString(L"none") : Summary.WinnerName;
        Text += L", states [";
        Text += FormatMatchStates(Summary);
        Text += L"], ";
        AppendInt(Text, Summary.BrainUpdates);
        Text += L" brain updates, avg ";
        AppendFixed(Text, MatchSummaryAverageMs(Summary), 3);
        Text += L" ms, max ";
        AppendFixed(Text, Summary.MaxMs, 3);
        Text += L" ms, ";
        AppendInt(Text, Summary.Deferred);
        Text += L" deferred reports, ";
        AppendInt(Text, Summary.BudgetOverruns);
        Text += L" overruns; counters: ";
        Text += FormatMatchCounters(Summary);
        return Text;
    }

    FString FormatMatchStatusLine(const FMatchSummary& Summary, bool bMatchActive, bool bConfigEnabled, int32_t TrackedBots)
    {
        FString Text(L"CustomBots v");
        Text += VersionName();
        if (!bMatchActive)
        {
            Text += L": no active match";
            return Text;
        }
        Text += L": active, enabled ";
        Text += bConfigEnabled ? L"yes" : L"no";
        Text += L", seed ";
        AppendHex(Text, Summary.MatchSeed);
        Text += L", duration ";
        AppendInt(Text, static_cast<int32_t>(Summary.DurationSeconds >= 0.0f ? Summary.DurationSeconds : 0.0f));
        Text += L"s, created ";
        AppendInt(Text, Summary.BotsCreated);
        Text += L", tracked ";
        AppendInt(Text, TrackedBots);
        Text += L", alive ";
        AppendInt(Text, Summary.AliveBots);
        Text += L", objectives ";
        AppendInt(Text, Summary.ObjectivesCompleted);
        Text += L"/";
        AppendInt(Text, Summary.ObjectivesChosen);
        Text += L" [";
        Text += FormatMatchObjectives(Summary);
        Text += L"], kills ";
        AppendInt(Text, Summary.Kills);
        Text += L", builds ";
        AppendInt(Text, Summary.Builds);
        Text += L", storm deaths ";
        AppendInt(Text, Summary.StormDeaths);
        Text += L", winner ";
        Text += Summary.WinnerName.IsEmpty() ? FString(L"none") : Summary.WinnerName;
        Text += L", brain avg ";
        AppendFixed(Text, MatchSummaryAverageMs(Summary), 3);
        Text += L" ms, max ";
        AppendFixed(Text, Summary.MaxMs, 3);
        Text += L" ms, ";
        AppendInt(Text, Summary.Deferred);
        Text += L" deferred, ";
        AppendInt(Text, Summary.BudgetOverruns);
        Text += L" overruns";
        return Text;
    }

    FString FormatBotStatusLine(const FBotStatus& Status)
    {
        if (!Status.bFound)
        {
            FString Text(L"CustomBots v");
            Text += VersionName();
            Text += L": no matching bot";
            return Text;
        }
        FString Text(L"bot ");
        Text += Status.Name;
        Text += L" #";
        AppendInt(Text, Status.BotIndex);
        Text += L" team ";
        AppendUInt(Text, Status.Team);
        Text += L" state ";
        Text += StateName(Status.State);
        Text += L" alive ";
        Text += Status.bAlive ? L"yes" : L"no";
        Text += L" health ";
        AppendInt(Text, static_cast<int32_t>(Status.Health));
        Text += L" shield ";
        AppendInt(Text, static_cast<int32_t>(Status.Shield));
        Text += L" materials ";
        AppendInt(Text, Status.Materials);
        Text += L" kills ";
        AppendInt(Text, Status.Kills);
        Text += L" builds ";
        AppendInt(Text, Status.Builds);
        Text += L" pickups ";
        AppendInt(Text, Status.Pickups);
        Text += L" chests ";
        AppendInt(Text, Status.Containers);
        Text += L" objective ";
        Text += SeasonObjectiveName(Status.Objective);
        Text += L" ";
        AppendInt(Text, Status.ObjectiveProgress);
        Text += L"/";
        AppendInt(Text, Status.ObjectiveTarget);
        Text += L" ";
        Text += Status.bObjectiveComplete ? L"done" : L"in progress";
        Text += L" buildstyle ";
        Text += BuildStyleRoleName(static_cast<EBuildStyleRole>(Status.BuildStyleRole));
        Text += L" engage ";
        AppendFixed(Text, Status.EngageDistanceScale, 2);
        Text += L" pieces ";
        AppendInt(Text, Status.PiecesBeforeShot);
        Text += L" heal ";
        AppendInt(Text, static_cast<int32_t>(Status.HealThreshold + 0.5f));
        Text += L" buildfight ";
        Text += BuildFightModeName(static_cast<EBuildFightMode>(Status.BuildFightMode));
        Text += L" team ";
        Text += TeamBuildSupportName(static_cast<ETeamBuildSupport>(Status.TeamSupport));
        Text += L" protections ";
        AppendInt(Text, Status.TeamProtections);
        return Text;
    }

    FVector StormMoveTarget(const FVector& Location, const FVector& CurrentCenter, float CurrentRadius,
        const FVector& NextCenter, float NextRadius, bool bHasCurrentZone, bool bHasNextZone)
    {
        const auto InwardPoint = [&Location](const FVector& Center, float Radius, float Fraction)
        {
            const float DX = Location.X - Center.X;
            const float DY = Location.Y - Center.Y;
            const float Distance = std::sqrt(DX * DX + DY * DY);
            const float Inv = Distance > 1.0f ? 1.0f / Distance : 0.0f;
            const float X = Distance > 1.0f ? DX * Inv : 1.0f;
            const float Y = Distance > 1.0f ? DY * Inv : 0.0f;
            return FVector(Center.X + X * Radius * Fraction, Center.Y + Y * Radius * Fraction, Location.Z);
        };
        if (bHasCurrentZone && CurrentRadius > 0.0f)
        {
            const float DX = Location.X - CurrentCenter.X;
            const float DY = Location.Y - CurrentCenter.Y;
            if (std::sqrt(DX * DX + DY * DY) > CurrentRadius * 0.90f)
            {
                return InwardPoint(CurrentCenter, CurrentRadius, 0.55f);
            }
        }
        if (bHasNextZone && NextRadius > 0.0f)
        {
            return InwardPoint(NextCenter, NextRadius, 0.40f);
        }
        if (bHasCurrentZone && CurrentRadius > 0.0f)
        {
            return InwardPoint(CurrentCenter, CurrentRadius, 0.55f);
        }
        return Location;
    }
}
