#pragma once

#include <cstdint>

#include "Containers/UnrealString.h"
#include "Math/Vector.h"

// Shared value types of the CustomBots layer (Server/CustomBots).
// The layer is Core-only glue: it never reflects UObjects and never stores
// engine pointers in the headers that define plain decisions.
// Specification: docs/custom-bots/.
namespace CustomBots
{
    // The 9 brain states of docs/custom-bots/01_BRAIN_AND_STATES.md.
    enum class EBrainState : uint8_t
    {
        None = 0,
        TravelToPOI,
        Loot,
        Harvest,
        Search,
        Hunt,
        Storm,
        Regroup,
        Wander,
        Count
    };

    const wchar_t* StateName(EBrainState State);

    // The difficulty mix of docs/custom-bots/01_BRAIN_AND_STATES.md: 40 % Medium, 40 % Good, 20 % Elite.
    enum class EDifficulty : uint8_t
    {
        Medium = 0,
        Good = 1,
        Elite = 2,
        Count
    };

    const wchar_t* DifficultyName(EDifficulty Difficulty);

    // End-of-match counters (one log line from CustomBotsRuntime::OnMatchEnded): bots tracked, entries into each
    // state, brain updates, time spent in the brain and reports deferred by the frame budget.
    struct FMatchSummary
    {
        int32_t BotsCreated = 0;
        int32_t StateEntries[static_cast<int32_t>(EBrainState::Count)] = {};
        int32_t BrainUpdates = 0;
        int32_t Deferred = 0;
        double TotalMs = 0.0;
        double MaxMs = 0.0;
    };

    // Counts one entry into State (None and out-of-range states are ignored).
    void RecordMatchState(FMatchSummary& Summary, EBrainState State);

    // Mean brain time per update in milliseconds (0 when there was no update).
    double MatchSummaryAverageMs(const FMatchSummary& Summary);

    // "HUNT 4, LOOT 2": the states reached with their entry counts, or "none".
    FString FormatMatchStates(const FMatchSummary& Summary);

    // What the brain reads about one bot. Built by CustomBotsRuntime from the
    // live manager and controller; never from hard-coded transitions or offsets.
    struct FBotSnapshot
    {
        float Now = 0.0f;
        FVector Location;

        float Health = 100.0f;
        float Shield = 0.0f;
        int32_t Materials = 0;

        bool bWarmup = false;
        bool bDead = false;

        bool bInStorm = false;
        bool bOutsideNextZone = false;
        bool bStormUrgent = false;

        bool bNeedsHeal = false;
        bool bNeedsMaterials = false;

        bool bTeammateDown = false;
        bool bSquadSeparated = false;
        bool bHasRegroupTarget = false;
        FVector RegroupLocation;

        bool bEnemyPresent = false;
        bool bEnemyVisible = false;
        FVector EnemyLocation;
        float EnemyDistance = 0.0f;

        bool bLootNearby = false;
        FVector LootLocation;

        bool bContainerNearby = false;
        FVector ContainerLocation;

        bool bHarvestTargetAvailable = false;
        FVector HarvestLocation;

        bool bHasPOI = false;
        FVector POILocation;
    };
}
