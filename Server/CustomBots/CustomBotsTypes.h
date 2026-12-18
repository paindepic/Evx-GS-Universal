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

    // Release version shown in the match init/summary logs and in the botsstatus diagnostic command.
    const wchar_t* VersionName();

    // Season objective a bot picks for the match: one goal per bot, followed by the brain and marked done in
    // the match summary. Elimination, damage, pickup, chest, storm-survived and named-POI goals exist on every build;
    // the season only weights which goals bots prefer.
    enum class ESeasonObjective : uint8_t
    {
        None = 0,
        Eliminations,
        Damage,
        Pickup,
        Chest,
        StormSurvived,
        NamedPOI,
        Count
    };

    const wchar_t* SeasonObjectiveName(ESeasonObjective Objective);

    // The difficulty mix of docs/custom-bots/01_BRAIN_AND_STATES.md: 40 % Medium, 40 % Good, 20 % Elite.
    enum class EDifficulty : uint8_t
    {
        Medium = 0,
        Good = 1,
        Elite = 2,
        Count
    };

    // End-of-match counters (one log line from CustomBotsRuntime::OnMatchEnded): bots tracked, entries into each
    // state, brain updates, time spent in the brain and reports deferred by the frame budget. The capped-event counters
    // count what the bridge limited or repaired during the match (no per-event log line): storm rotations/damage ticks,
    // damage callbacks, noise sources/clamped entries, missing accessors (uses/warnings), surplus native bots, native
    // behavior-tree failures (start/stop) and brain budget overruns.
    struct FMatchSummary
    {
        int32_t BotsCreated = 0;
        int32_t StateEntries[static_cast<int32_t>(EBrainState::Count)] = {};
        int32_t BrainUpdates = 0;
        int32_t Deferred = 0;
        double TotalMs = 0.0;
        double MaxMs = 0.0;
        int32_t StormRotations = 0;
        int32_t StormDamageTicks = 0;
        int32_t DamageEvents = 0;
        int32_t NoiseEvents = 0;
        int32_t NoiseClamped = 0;
        int32_t MissingAccessorUses = 0;
        int32_t MissingAccessorWarnings = 0;
        int32_t SurplusBots = 0;
        int32_t BTStartFailures = 0;
        int32_t BTStopFailures = 0;
        int32_t BudgetOverruns = 0;
        // Match outcome, filled from the live bots when the match ends: bots still in the match, eliminations made by
        // the bots, building pieces placed and eliminations caused by the storm.
        int32_t AliveBots = 0;
        int32_t Kills = 0;
        int32_t Builds = 0;
        int32_t StormDeaths = 0;
        // Winner of the match when a bot or a player's team with bots wins (first winning name, for the summary).
        FString WinnerName;
        // Season objectives chosen by the bots and completed ones, with one counter per objective kind.
        int32_t ObjectivesChosen = 0;
        int32_t ObjectivesCompleted = 0;
        int32_t ObjectiveCompletions[static_cast<int32_t>(ESeasonObjective::Count)] = {};
        // Match seed and wall-clock duration, filled at match init/end for the readable summary and status.
        uint32_t MatchSeed = 0;
        float DurationSeconds = 0.0f;
    };

    // Counts one entry into State (None and out-of-range states are ignored).
    void RecordMatchState(FMatchSummary& Summary, EBrainState State);

    // Mean brain time per update in milliseconds (0 when there was no update).
    double MatchSummaryAverageMs(const FMatchSummary& Summary);

    // "HUNT 4, LOOT 2": the states reached with their entry counts, or "none".
    FString FormatMatchStates(const FMatchSummary& Summary);

    // "storm 0, damage 0, noise 0/0, accessors 0/0, surplus 0, bt 0/0, budget 0": the capped-event counters, for the
    // end-of-match summary (no per-event log line during the match). Appends ", objectives completed/chosen" once a bot
    // has picked one.
    FString FormatMatchCounters(const FMatchSummary& Summary);

    // "eliminations 2, chest 1": the completed objective kinds, or "none".
    FString FormatMatchObjectives(const FMatchSummary& Summary);

    // One readable end-of-match line: version, seed, duration, bots, objectives, kills, builds, storm deaths, winner,
    // states, brain timing and counters. Used by the match summary log and by the botsstatus command.
    FString FormatMatchSummaryLine(const FMatchSummary& Summary);

    // Live match state for "cheat botsstatus" (no argument): active or not, config switch, tracked bots and counters.
    FString FormatMatchStatusLine(const FMatchSummary& Summary, bool bMatchActive, bool bConfigEnabled, int32_t TrackedBots);

    // One bot's diagnostic state for "cheat botsstatus <index | name>".
    struct FBotStatus
    {
        bool bFound = false;
        FString Name;
        int32_t BotIndex = 0;
        uint8_t Team = 0;
        EBrainState State = EBrainState::None;
        bool bAlive = false;
        float Health = 0.0f;
        float Shield = 0.0f;
        int32_t Materials = 0;
        int32_t Kills = 0;
        int32_t Builds = 0;
        int32_t Pickups = 0;
        int32_t Containers = 0;
        ESeasonObjective Objective = ESeasonObjective::None;
        int32_t ObjectiveProgress = 0;
        int32_t ObjectiveTarget = 0;
        bool bObjectiveComplete = false;
        // Buildfight style, per-bot profile, team support and extended/counter patterns (v2.12.0).
        uint8_t BuildStyleRole = 0;
        float EngageDistanceScale = 1.0f;
        int32_t PiecesBeforeShot = 0;
        float HealThreshold = 0.0f;
        uint8_t BuildFightMode = 0;
        uint8_t TeamSupport = 0;
        int32_t TeamProtections = 0;
    };
    FString FormatBotStatusLine(const FBotStatus& Status);

    // Moving-circle aware storm target: recomputed on every tick from the live zone and the bot's position, so a bot
    // follows a moving/shrinking circle instead of running to a cached point. Outside the current circle it heads
    // inward to the current circle first; inside it, it heads to an inner point of the next circle (40% of its radius
    // on the bot's side). When the circles move, the returned point moves with them.
    FVector StormMoveTarget(const FVector& Location, const FVector& CurrentCenter, float CurrentRadius,
        const FVector& NextCenter, float NextRadius, bool bHasCurrentZone, bool bHasNextZone);

    // What the brain reads about one bot. Built by CustomBotsRuntime from the
    // live manager and controller; never from hard-coded transitions or offsets.
    struct FBotSnapshot
    {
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

        bool bLootNearby = false;
        FVector LootLocation;

        bool bContainerNearby = false;
        FVector ContainerLocation;

        bool bHarvestTargetAvailable = false;

        bool bHasPOI = false;
        FVector POILocation;

        // The bot's season objective is a goal of its own, placed after Storm/Regroup/Hunt and before
        // Search/Loot when it can be pursued now (a named POI to travel to, a nearby chest or pickup, etc.).
        bool bPursueObjective = false;
        EBrainState ObjectiveState = EBrainState::None;
    };
}
