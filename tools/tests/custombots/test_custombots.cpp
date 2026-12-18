#include "pch.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>

#include "Athena/FortPlayerPawnAthena.h"
#include "CompatRules.h"
#include "CustomBots/CustomBotsBrain.h"
#include "CustomBots/CustomBotsBuildFight.h"
#include "CustomBots/CustomBotsCombat.h"
#include "CustomBots/CustomBotsConfig.h"
#include "CustomBots/CustomBotsNavigation.h"
#include "CustomBots/CustomBotsSurvival.h"
#include "CustomBots/CustomBotsTeam.h"
#include "CustomBots/CustomBotsTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Pawns/FortPawn.h"

// The engine's FMemory is not part of the portable test build; FString and
// FConfig use it for allocation.
void* FMemory::Malloc(size_t Count, uint32_t)
{
    return std::malloc(Count ? Count : 1);
}

void* FMemory::Realloc(void* Original, size_t Count, uint32_t)
{
    return std::realloc(Original, Count ? Count : 1);
}

void FMemory::Free(void* Original)
{
    std::free(Original);
}

// CustomBotsBrain.cpp reads the active config through GetConfig. The JSON reader
// uses Windows file APIs and is not part of this portable test; the tests use the
// compiled-in defaults of FConfig.
namespace CustomBots
{
    FConfig GTestConfig;
    const FConfig& GetConfig()
    {
        return GTestConfig;
    }
}

namespace
{
    int Failures = 0;

    void Check(bool Condition, const char* Expression, int Line)
    {
        if (!Condition)
        {
            std::printf("FAIL line %d: %s\n", Line, Expression);
            ++Failures;
        }
    }

    bool Near(float Left, float Right, float Epsilon = 0.01f)
    {
        return std::fabs(Left - Right) <= Epsilon;
    }

    uint64_t TestPatternSignature(const CustomBots::FBuildPattern& Pattern)
    {
        uint64_t Hash = 1469598103934665603ull;
        const auto Mix = [&Hash](uint64_t Value)
        {
            Hash ^= Value;
            Hash *= 1099511628211ull;
        };
        Mix(static_cast<uint64_t>(Pattern.Id));
        Mix(static_cast<uint64_t>(Pattern.Kind));
        Mix(static_cast<uint64_t>(Pattern.Rarity));
        Mix(static_cast<uint64_t>(Pattern.Action));
        Mix(static_cast<uint64_t>(Pattern.Variant));
        Mix(static_cast<uint64_t>(Pattern.MinPhase));
        Mix(static_cast<uint64_t>(Pattern.TargetHeight));
        Mix(static_cast<uint64_t>(Pattern.Orientation));
        Mix(static_cast<uint64_t>(Pattern.Order));
        Mix(static_cast<uint64_t>(Pattern.TimingIndex));
        Mix(static_cast<uint64_t>(Pattern.Timing * 10000.0f));
        Mix(static_cast<uint64_t>(Pattern.NumSteps));
        for (int32_t StepIndex = 0; StepIndex < Pattern.NumSteps && StepIndex < CustomBots::BuildPatternMaxSteps; ++StepIndex)
        {
            const CustomBots::FBuildStep& Step = Pattern.Steps[StepIndex];
            Mix(static_cast<uint64_t>(Step.Move));
            Mix(static_cast<uint64_t>(Step.MoveSeconds * 1000.0f));
            Mix(static_cast<uint64_t>(Step.PieceDelay * 10000.0f));
            Mix(static_cast<uint64_t>(Step.NumPieces));
            for (int32_t PieceIndex = 0; PieceIndex < Step.NumPieces && PieceIndex < CustomBots::BuildPatternMaxPieces; ++PieceIndex)
            {
                const CustomBots::FBuildPieceSpec& Piece = Step.Pieces[PieceIndex];
                Mix(static_cast<uint64_t>(Piece.Kind));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(Piece.Forward) + 16));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(Piece.Right) + 16));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(Piece.Level) + 16));
                Mix(static_cast<uint64_t>(Piece.Orientation));
            }
        }
        return Hash;
    }

    bool ContainsPieceKind(const CustomBots::FBuildStep& Step, CustomBots::EBuildPieceKind Kind)
    {
        for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
        {
            if (Step.Pieces[Index].Kind == Kind)
            {
                return true;
            }
        }
        return false;
    }

    void TestTypesAndBrain()
    {
        using namespace CustomBots;
        Check(StateName(EBrainState::None) == std::wstring(L"NONE"), "StateName(None)", __LINE__);
        Check(StateName(EBrainState::TravelToPOI) == std::wstring(L"TRAVELTOPOI"), "StateName(TravelToPOI)", __LINE__);
        Check(StateName(EBrainState::Loot) == std::wstring(L"LOOT"), "StateName(Loot)", __LINE__);
        Check(StateName(EBrainState::Harvest) == std::wstring(L"HARVEST"), "StateName(Harvest)", __LINE__);
        Check(StateName(EBrainState::Search) == std::wstring(L"SEARCH"), "StateName(Search)", __LINE__);
        Check(StateName(EBrainState::Hunt) == std::wstring(L"HUNT"), "StateName(Hunt)", __LINE__);
        Check(StateName(EBrainState::Storm) == std::wstring(L"STORM"), "StateName(Storm)", __LINE__);
        Check(StateName(EBrainState::Regroup) == std::wstring(L"REGROUP"), "StateName(Regroup)", __LINE__);
        Check(StateName(EBrainState::Wander) == std::wstring(L"WANDER"), "StateName(Wander)", __LINE__);
        Check(StateName(static_cast<EBrainState>(200)) == std::wstring(L"UNKNOWN"), "StateName(unknown)", __LINE__);
        FBrainMemory Memory;
        FBotSnapshot Snapshot;
        Snapshot.bWarmup = true;
        Check(ChooseState(Snapshot, Memory) == EBrainState::None, "warmup -> None", __LINE__);
        Snapshot = FBotSnapshot();
        Snapshot.bDead = true;
        Check(ChooseState(Snapshot, Memory) == EBrainState::None, "dead -> None", __LINE__);

        Snapshot = FBotSnapshot();
        Snapshot.bInStorm = true;
        Snapshot.bTeammateDown = true;
        Snapshot.bEnemyVisible = true;
        Snapshot.bContainerNearby = true;
        Snapshot.bLootNearby = true;
        Snapshot.bNeedsMaterials = true;
        Snapshot.bHarvestTargetAvailable = true;
        Snapshot.bHasPOI = true;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Storm, "priority Storm", __LINE__);
        Snapshot.bInStorm = false;
        Snapshot.bOutsideNextZone = true;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Storm, "outside next zone -> Storm", __LINE__);
        Snapshot.bOutsideNextZone = false;
        Snapshot.bStormUrgent = true;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Storm, "storm urgent -> Storm", __LINE__);
        Snapshot.bStormUrgent = false;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Regroup, "priority Regroup", __LINE__);
        Snapshot.bTeammateDown = false;
        Snapshot.bSquadSeparated = true;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Regroup, "squad separated -> Regroup", __LINE__);
        Snapshot.bSquadSeparated = false;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Hunt, "priority Hunt", __LINE__);
        Snapshot.bEnemyVisible = false;
        Snapshot.bEnemyPresent = true;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Hunt, "enemy present -> Hunt", __LINE__);
        Snapshot.bEnemyPresent = false;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Search, "priority Search", __LINE__);
        Snapshot.bContainerNearby = false;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Loot, "priority Loot", __LINE__);
        Snapshot.bLootNearby = false;
        Snapshot.bNeedsHeal = true;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Loot, "needs heal -> Loot", __LINE__);
        Snapshot.bNeedsHeal = false;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Harvest, "priority Harvest", __LINE__);
        Snapshot.bHarvestTargetAvailable = false;
        Check(ChooseState(Snapshot, Memory) == EBrainState::TravelToPOI, "needs materials without target -> TravelToPOI", __LINE__);
        Snapshot.bNeedsMaterials = false;
        Snapshot.bHarvestTargetAvailable = true;
        Check(ChooseState(Snapshot, Memory) == EBrainState::TravelToPOI, "only target -> TravelToPOI", __LINE__);
        Snapshot.bHasPOI = false;
        Check(ChooseState(Snapshot, Memory) == EBrainState::Wander, "default Wander", __LINE__);

        int32_t Medium = 0;
        int32_t Good = 0;
        int32_t Elite = 0;
        for (int32_t Index = 0; Index < 100; ++Index)
        {
            const EDifficulty Difficulty = DifficultyForIndex(Index, 40, 40, 20);
            Medium += Difficulty == EDifficulty::Medium ? 1 : 0;
            Good += Difficulty == EDifficulty::Good ? 1 : 0;
            Elite += Difficulty == EDifficulty::Elite ? 1 : 0;
        }
        Check(Medium == 40 && Good == 40 && Elite == 20, "40/40/20 difficulty mix", __LINE__);
        Check(DifficultyForIndex(-1, 40, 40, 20) == EDifficulty::Medium, "negative index uses absolute slot", __LINE__);
        Check(DifficultyForIndex(0, 0, 0, 0) == EDifficulty::Medium, "zero weights default Medium", __LINE__);
        Check(DifficultyForIndex(33, 1, 1, 1) == EDifficulty::Good, "equal weights boundary", __LINE__);

        Check(ResolveSkillLevel(0, 5) == 4, "skill medium", __LINE__);
        Check(ResolveSkillLevel(40, 5) == 7, "skill good", __LINE__);
        Check(ResolveSkillLevel(80, 5) == 9, "skill elite", __LINE__);
        Check(ResolveSkillLevel(-1, 5) == 5, "skill negative index default", __LINE__);
        GTestConfig.bEnabled = false;
        Check(ResolveSkillLevel(0, 5) == 5, "skill disabled config default", __LINE__);
        GTestConfig.bEnabled = true;
        GTestConfig.bDifficultyMixEnabled = false;
        Check(ResolveSkillLevel(0, 5) == 5, "skill mix disabled default", __LINE__);
        GTestConfig.bDifficultyMixEnabled = true;
    }

    void TestGoalRouting()
    {
        using namespace CustomBots;
        Check(GoalActionForState(EBrainState::None) == EGoalAction::None, "goal action None", __LINE__);
        Check(GoalActionForState(EBrainState::Storm) == EGoalAction::Storm, "goal action Storm", __LINE__);
        Check(GoalActionForState(EBrainState::Regroup) == EGoalAction::Regroup, "goal action Regroup", __LINE__);
        Check(GoalActionForState(EBrainState::Hunt) == EGoalAction::Hunt, "goal action Hunt", __LINE__);
        Check(GoalActionForState(EBrainState::Search) == EGoalAction::Search, "goal action Search", __LINE__);
        Check(GoalActionForState(EBrainState::Loot) == EGoalAction::Loot, "goal action Loot", __LINE__);
        Check(GoalActionForState(EBrainState::Harvest) == EGoalAction::Harvest, "goal action Harvest", __LINE__);
        Check(GoalActionForState(EBrainState::TravelToPOI) == EGoalAction::TravelToPOI, "goal action TravelToPOI", __LINE__);
        Check(GoalActionForState(EBrainState::Wander) == EGoalAction::Wander, "goal action Wander", __LINE__);
        Check(GoalActionForState(static_cast<EBrainState>(200)) == EGoalAction::None, "goal action invalid state", __LINE__);
        Check(GoalActionForState(EBrainState::Count) == EGoalAction::None, "goal action Count", __LINE__);

        Check(GoalActionName(EGoalAction::Storm) == std::wstring(L"STORM"), "goal action name Storm", __LINE__);
        Check(GoalActionName(EGoalAction::Regroup) == std::wstring(L"REGROUP"), "goal action name Regroup", __LINE__);
        Check(GoalActionName(EGoalAction::Hunt) == std::wstring(L"HUNT"), "goal action name Hunt", __LINE__);
        Check(GoalActionName(EGoalAction::Search) == std::wstring(L"SEARCH"), "goal action name Search", __LINE__);
        Check(GoalActionName(EGoalAction::Loot) == std::wstring(L"LOOT"), "goal action name Loot", __LINE__);
        Check(GoalActionName(EGoalAction::Harvest) == std::wstring(L"HARVEST"), "goal action name Harvest", __LINE__);
        Check(GoalActionName(EGoalAction::TravelToPOI) == std::wstring(L"TRAVELTOPOI"), "goal action name TravelToPOI", __LINE__);
        Check(GoalActionName(EGoalAction::Wander) == std::wstring(L"WANDER"), "goal action name Wander", __LINE__);
        Check(GoalActionName(EGoalAction::None) == std::wstring(L"NONE"), "goal action name None", __LINE__);
        Check(GoalActionName(EGoalAction::Count) == std::wstring(L"NONE"), "goal action name Count", __LINE__);

        // The 1:1 order: the state's executor first, then the lower-priority executors in brain order, ending with Wander.
        const EGoalAction Priority[] = {
            EGoalAction::Storm, EGoalAction::Regroup, EGoalAction::Hunt, EGoalAction::Search,
            EGoalAction::Loot, EGoalAction::Harvest, EGoalAction::TravelToPOI, EGoalAction::Wander,
        };
        const EBrainState States[] = {
            EBrainState::Storm, EBrainState::Regroup, EBrainState::Hunt, EBrainState::Search,
            EBrainState::Loot, EBrainState::Harvest, EBrainState::TravelToPOI, EBrainState::Wander,
        };
        for (int32_t StateIndex = 0; StateIndex < 8; ++StateIndex)
        {
            EGoalAction Order[static_cast<int32_t>(EGoalAction::Count)] = {};
            const int32_t Count = BuildGoalActionOrder(States[StateIndex], Order, static_cast<int32_t>(EGoalAction::Count));
            Check(Count == 8 - StateIndex, "goal order length", __LINE__);
            Check(Count > 0 && Order[0] == GoalActionForState(States[StateIndex]), "goal order starts with the state's executor", __LINE__);
            Check(Count > 0 && Order[Count - 1] == EGoalAction::Wander, "goal order ends with Wander", __LINE__);
            for (int32_t Index = 0; Index < Count; ++Index)
            {
                Check(Order[Index] == Priority[StateIndex + Index], "goal order follows brain priority", __LINE__);
            }
            for (int32_t Left = 0; Left < Count; ++Left)
            {
                for (int32_t Right = Left + 1; Right < Count; ++Right)
                {
                    Check(Order[Left] != Order[Right], "goal order has no duplicate", __LINE__);
                }
            }
        }
        EGoalAction NoneOrder[static_cast<int32_t>(EGoalAction::Count)] = {};
        Check(BuildGoalActionOrder(EBrainState::None, NoneOrder, static_cast<int32_t>(EGoalAction::Count)) == 0, "goal order None empty", __LINE__);
        Check(BuildGoalActionOrder(static_cast<EBrainState>(200), NoneOrder, static_cast<int32_t>(EGoalAction::Count)) == 0, "goal order invalid empty", __LINE__);
        Check(BuildGoalActionOrder(EBrainState::Storm, nullptr, 8) == 0, "goal order null buffer", __LINE__);
        Check(BuildGoalActionOrder(EBrainState::Storm, NoneOrder, 0) == 0, "goal order zero capacity", __LINE__);
        EGoalAction Truncated[2] = {};
        const int32_t TruncatedCount = BuildGoalActionOrder(EBrainState::Loot, Truncated, 2);
        Check(TruncatedCount == 2 && Truncated[0] == EGoalAction::Loot && Truncated[1] == EGoalAction::Harvest, "goal order truncates to capacity", __LINE__);
    }

    void TestNavigation()
    {
        using namespace CustomBots;
        const FVector Zero = Normalize(FVector(0.0f, 0.0f, 0.0f));
        Check(Near(Zero.X, 0.0f) && Near(Zero.Y, 0.0f) && Near(Zero.Z, 0.0f), "Normalize zero", __LINE__);
        const FVector Unit = Normalize(FVector(3.0f, 4.0f, 0.0f));
        Check(Near(Unit.X, 0.6f) && Near(Unit.Y, 0.8f) && Near(Unit.Z, 0.0f), "Normalize 3-4-0", __LINE__);
        Check(Near(HorizontalReach(0.0f, 4.5f, 1600.0f), 0.0f), "HorizontalReach no height", __LINE__);
        Check(Near(HorizontalReach(1000.0f, 4.5f, 1600.0f), 7200.0f), "HorizontalReach nominal", __LINE__);
        Check(Near(HorizontalReach(1000.0f, 0.0f, 1600.0f), 160.0f), "HorizontalReach min fall time", __LINE__);
        Check(Near(HorizontalReach(1000.0f, 100.0f, 1600.0f), 16000.0f), "HorizontalReach max fall time", __LINE__);
        Check(Near(HorizontalReach(1000.0f, 4.5f, -5.0f), 0.0f), "HorizontalReach negative speed", __LINE__);

        float SecondsToJump = -1.0f;
        Check(ComputeBusJump(FVector(0.0f, 0.0f, 0.0f), FVector(1.0f, 0.0f, 0.0f), 1000.0f, FVector(10000.0f, 0.0f, 0.0f), 1000.0f, 4.5f, 1600.0f,
                  SecondsToJump), "ComputeBusJump in reach", __LINE__);
        Check(Near(SecondsToJump, 2.8f), "ComputeBusJump jump time", __LINE__);
        Check(!ComputeBusJump(FVector(0.0f, 0.0f, 0.0f), FVector(1.0f, 0.0f, 0.0f), 1000.0f, FVector(10000.0f, 8000.0f, 0.0f), 1000.0f, 4.5f, 1600.0f,
                  SecondsToJump), "ComputeBusJump out of reach", __LINE__);
        Check(!ComputeBusJump(FVector(0.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 1000.0f, FVector(10000.0f, 0.0f, 0.0f), 1000.0f, 4.5f, 1600.0f,
                  SecondsToJump), "ComputeBusJump zero direction", __LINE__);
        Check(!ComputeBusJump(FVector(0.0f, 0.0f, 0.0f), FVector(1.0f, 0.0f, 0.0f), 0.0f, FVector(10000.0f, 0.0f, 0.0f), 1000.0f, 4.5f, 1600.0f,
                  SecondsToJump), "ComputeBusJump zero speed", __LINE__);

        bool bOutDive = false;
        const FVector FarSteer = DiveSteering(FVector(0.0f, 0.0f, 0.0f), FVector(1000.0f, 0.0f, 0.0f), 300.0f, bOutDive);
        Check(bOutDive && Near(FarSteer.Z, -0.6f) && Near(FarSteer.Size(), 1.0f), "DiveSteering far", __LINE__);
        const FVector NearSteer = DiveSteering(FVector(0.0f, 0.0f, 0.0f), FVector(100.0f, 0.0f, 0.0f), 300.0f, bOutDive);
        Check(!bOutDive && Near(NearSteer.Z, -0.87f) && Near(NearSteer.Size(), 1.0f), "DiveSteering near", __LINE__);

        Check(Near(LookAroundYaw(0.0f, 25.0f, 3.5f), 0.0f), "LookAroundYaw start", __LINE__);
        Check(Near(LookAroundYaw(0.875f, 25.0f, 3.5f), 25.0f), "LookAroundYaw quarter", __LINE__);
        Check(Near(LookAroundYaw(1.75f, 25.0f, 3.5f), 0.0f), "LookAroundYaw half", __LINE__);
        Check(Near(LookAroundYaw(0.25f, -25.0f, 3.5f), 0.0f), "LookAroundYaw negative amplitude", __LINE__);

        float NextJump = 0.0f;
        Check(ShouldSprintJump(0.0f, NextJump, 1.15f) && Near(NextJump, 1.15f), "ShouldSprintJump first", __LINE__);
        Check(!ShouldSprintJump(1.0f, NextJump, 1.15f), "ShouldSprintJump too early", __LINE__);
        Check(ShouldSprintJump(1.15f, NextJump, 1.15f) && Near(NextJump, 2.3f), "ShouldSprintJump due", __LINE__);
        Check(ShouldSprintJump(3.0f, NextJump, 0.0f) && Near(NextJump, 3.1f), "ShouldSprintJump min interval", __LINE__);

        Check(ShouldHarvestInMotion(100, 250, false, false), "Harvest in motion", __LINE__);
        Check(!ShouldHarvestInMotion(250, 250, false, false), "Harvest target reached", __LINE__);
        Check(!ShouldHarvestInMotion(100, 250, true, false), "Harvest in combat", __LINE__);
        Check(!ShouldHarvestInMotion(100, 250, false, true), "Harvest rotating", __LINE__);

        const FVector Right = UnstickDirection(FVector(1.0f, 0.0f, 0.0f), 1.0f);
        Check(Near(Right.X, 0.0f) && Near(Right.Y, 1.0f), "UnstickDirection right", __LINE__);
        const FVector Left = UnstickDirection(FVector(1.0f, 0.0f, 0.0f), -1.0f);
        Check(Near(Left.X, 0.0f) && Near(Left.Y, -1.0f), "UnstickDirection left", __LINE__);

        // v1.11.0: slopes and mountains, POI arrival and vehicle exit spots.
        Check(ClassifySlope(0.0f, 20.0f, 40.0f) == ESlopeKind::Walkable, "slope gentle walkable", __LINE__);
        Check(ClassifySlope(0.0f, 80.0f, 100.0f) == ESlopeKind::Steep, "slope near rise steep", __LINE__);
        Check(ClassifySlope(0.0f, 20.0f, 150.0f) == ESlopeKind::Steep, "slope far rise steep", __LINE__);
        Check(ClassifySlope(0.0f, 100.0f, 250.0f) == ESlopeKind::Mountain, "slope two rises mountain", __LINE__);
        Check(ClassifySlope(0.0f, -30.0f, -40.0f) == ESlopeKind::Walkable, "slope downhill walkable", __LINE__);
        Check(Near(POIArrivalRadius(1000.0f), 1500.0f), "POI arrival minimum 15 m", __LINE__);
        Check(Near(POIArrivalRadius(6000.0f), 1980.0f), "POI arrival third of radius", __LINE__);
        Check(Near(POIArrivalRadius(-100.0f), 1500.0f), "POI arrival negative radius", __LINE__);
        Check(VehicleExitCandidateCount() == 6, "six vehicle exit spots", __LINE__);
        const FVector ExitRight = VehicleExitPoint(FVector(100.0f, 200.0f, 300.0f), 0.0f, 0);
        Check(Near(ExitRight.X, 100.0f) && Near(ExitRight.Y, 380.0f) && Near(ExitRight.Z, 300.0f), "vehicle exit right 1.8 m", __LINE__);
        const FVector ExitLeft = VehicleExitPoint(FVector(100.0f, 200.0f, 300.0f), 0.0f, 1);
        Check(Near(ExitLeft.X, 100.0f) && Near(ExitLeft.Y, 20.0f), "vehicle exit left 1.8 m", __LINE__);
        const FVector ExitBehind = VehicleExitPoint(FVector(100.0f, 200.0f, 300.0f), 0.0f, 4);
        Check(Near(ExitBehind.X, -160.0f) && Near(ExitBehind.Y, 200.0f), "vehicle exit behind 2.6 m", __LINE__);
        const FVector ExitFront = VehicleExitPoint(FVector(100.0f, 200.0f, 300.0f), 0.0f, 5);
        Check(Near(ExitFront.X, 360.0f) && Near(ExitFront.Y, 200.0f), "vehicle exit front 2.6 m", __LINE__);
        const FVector ExitYawed = VehicleExitPoint(FVector(100.0f, 200.0f, 300.0f), 90.0f, 0);
        Check(Near(ExitYawed.X, -80.0f) && Near(ExitYawed.Y, 200.0f), "vehicle exit rotates with yaw", __LINE__);
        const FVector ExitClamped = VehicleExitPoint(FVector(100.0f, 200.0f, 300.0f), 0.0f, -5);
        Check(Near(ExitClamped.X, 100.0f) && Near(ExitClamped.Y, 380.0f), "vehicle exit slot clamped", __LINE__);

        // v1.12.5: stuck recovery stages, ally separation and priority, lateral bypass, unreachable target.
        Check(Near(StuckRecoveryDelay(true, false, false), 1.5f), "stuck delay combat", __LINE__);
        Check(Near(StuckRecoveryDelay(false, true, false), 1.5f), "stuck delay storm", __LINE__);
        Check(Near(StuckRecoveryDelay(false, false, true), 2.5f), "stuck delay long travel", __LINE__);
        Check(Near(StuckRecoveryDelay(false, false, false), 2.0f), "stuck delay default", __LINE__);

        FVector Anchor(0.0f, 0.0f, 0.0f);
        float Since = -1.0f;
        float StageSince = 0.0f;
        uint8_t Stage = 0;
        Check(AdvanceStuckRecovery(Anchor, Since, StageSince, Stage, true, false, FVector(0.0f, 0.0f, 0.0f), 10.0f, 2.0f) == EStuckAction::None,
            "stuck tracker starts", __LINE__);
        Check(AdvanceStuckRecovery(Anchor, Since, StageSince, Stage, true, false, FVector(100.0f, 0.0f, 0.0f), 11.0f, 2.0f) == EStuckAction::None,
            "stuck under delay", __LINE__);
        Check(AdvanceStuckRecovery(Anchor, Since, StageSince, Stage, true, false, FVector(100.0f, 0.0f, 0.0f), 12.0f, 2.0f) == EStuckAction::JumpSide,
            "stuck first stage jumps", __LINE__);
        Check(AdvanceStuckRecovery(Anchor, Since, StageSince, Stage, true, false, FVector(100.0f, 0.0f, 0.0f), 12.7f, 2.0f) == EStuckAction::None,
            "stuck waits between stages", __LINE__);
        Check(AdvanceStuckRecovery(Anchor, Since, StageSince, Stage, true, false, FVector(100.0f, 0.0f, 0.0f), 12.9f, 2.0f) == EStuckAction::LateralBypass,
            "stuck second stage bypasses", __LINE__);
        Check(AdvanceStuckRecovery(Anchor, Since, StageSince, Stage, true, false, FVector(100.0f, 0.0f, 0.0f), 14.2f, 2.0f) == EStuckAction::Abandon,
            "stuck third stage abandons", __LINE__);
        Check(AdvanceStuckRecovery(Anchor, Since, StageSince, Stage, true, false, FVector(100.0f, 0.0f, 0.0f), 14.5f, 2.0f) == EStuckAction::None,
            "stuck abandoned waits for reset", __LINE__);

        FVector ResetAnchor(0.0f, 0.0f, 0.0f);
        float ResetSince = -1.0f;
        float ResetStageSince = 0.0f;
        uint8_t ResetStage = 0;
        AdvanceStuckRecovery(ResetAnchor, ResetSince, ResetStageSince, ResetStage, true, false, FVector(0.0f, 0.0f, 0.0f), 20.0f, 1.5f);
        Check(AdvanceStuckRecovery(ResetAnchor, ResetSince, ResetStageSince, ResetStage, true, false, FVector(200.0f, 0.0f, 0.0f), 21.0f, 1.5f) == EStuckAction::None
            && ResetStage == 0 && Near(ResetSince, 21.0f), "stuck progress resets tracker", __LINE__);
        Check(AdvanceStuckRecovery(ResetAnchor, ResetSince, ResetStageSince, ResetStage, true, false, FVector(200.0f, 0.0f, 0.0f), 22.6f, 1.5f) == EStuckAction::JumpSide,
            "stuck restarts after progress", __LINE__);
        Check(AdvanceStuckRecovery(ResetAnchor, ResetSince, ResetStageSince, ResetStage, true, true, FVector(200.0f, 0.0f, 0.0f), 23.0f, 1.5f) == EStuckAction::None
            && ResetStage == 0, "stuck voluntary still resets", __LINE__);

        float Weight = 0.0f;
        const FVector Push = AllySeparation(FVector(0.0f, 0.0f, 0.0f), FVector(100.0f, 0.0f, 0.0f), 200.0f, Weight);
        Check(Near(Push.X, -1.0f) && Near(Push.Y, 0.0f) && Near(Weight, 0.5f), "ally separation push and weight", __LINE__);
        AllySeparation(FVector(0.0f, 0.0f, 0.0f), FVector(300.0f, 0.0f, 0.0f), 200.0f, Weight);
        Check(Near(Weight, 0.0f), "ally separation out of range", __LINE__);
        AllySeparation(FVector(0.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 200.0f, Weight);
        Check(Near(Weight, 0.0f), "ally separation same spot safe", __LINE__);

        const FVector BypassRight = LateralBypassPoint(FVector(0.0f, 0.0f, 100.0f), FVector(1000.0f, 0.0f, 100.0f), 1.0f, 320.0f);
        Check(Near(BypassRight.X, 0.0f) && Near(BypassRight.Y, 320.0f) && Near(BypassRight.Z, 100.0f), "lateral bypass right", __LINE__);
        const FVector BypassLeft = LateralBypassPoint(FVector(0.0f, 0.0f, 100.0f), FVector(1000.0f, 0.0f, 100.0f), -1.0f, 320.0f);
        Check(Near(BypassLeft.X, 0.0f) && Near(BypassLeft.Y, -320.0f), "lateral bypass left", __LINE__);

        Check(!ShouldAbandonTarget(false, 3.4f, 2.4f), "target abandon under delay", __LINE__);
        Check(ShouldAbandonTarget(false, 3.5f, 2.5f), "target abandon no LOS and no progress", __LINE__);
        Check(!ShouldAbandonTarget(false, 3.5f, 2.4f), "target abandon needs both", __LINE__);
        Check(ShouldAbandonTarget(false, 5.0f, 0.0f), "target abandon long no LOS", __LINE__);
        Check(!ShouldAbandonTarget(true, 9.0f, 9.0f), "target with LOS kept", __LINE__);

        Check(ShouldYieldToAlly(5, 2, true), "higher bot index yields", __LINE__);
        Check(!ShouldYieldToAlly(2, 5, true), "lower bot index keeps priority", __LINE__);
        Check(!ShouldYieldToAlly(5, 2, false), "no yield when ally behind", __LINE__);
        Check(ShouldYieldToAlly(5, -1, true), "bot yields to player", __LINE__);
        Check(!ShouldYieldToAlly(-1, 5, true), "player never yields", __LINE__);
    }

    void TestCombat()
    {
        using namespace CustomBots;
        Check(IsInVisionCone(FVector(0.0f, 0.0f, 0.0f), 0.0f, FVector(100.0f, 100.0f, 0.0f), 100.0f), "cone 45 deg inside 100", __LINE__);
        const float Deg51 = 51.0f * 3.1415926535897932f / 180.0f;
        Check(!IsInVisionCone(FVector(0.0f, 0.0f, 0.0f), 0.0f, FVector(std::cos(Deg51) * 100.0f, std::sin(Deg51) * 100.0f, 0.0f), 100.0f),
            "cone 51 deg outside 100", __LINE__);
        Check(!IsInVisionCone(FVector(0.0f, 0.0f, 0.0f), 0.0f, FVector(-100.0f, 0.0f, 0.0f), 100.0f), "cone behind", __LINE__);
        Check(IsInVisionCone(FVector(5.0f, 5.0f, 0.0f), 0.0f, FVector(5.0f, 5.0f, 0.0f), 10.0f), "cone same position", __LINE__);
        const float Deg10 = 10.0f * 3.1415926535897932f / 180.0f;
        Check(IsInVisionCone(FVector(0.0f, 0.0f, 0.0f), 350.0f, FVector(std::cos(Deg10) * 100.0f, std::sin(Deg10) * 100.0f, 0.0f), 100.0f),
            "cone wraps around 360", __LINE__);
        Check(IsInVisionCone(FVector(0.0f, 0.0f, 0.0f), 0.0f, FVector(-100.0f, 0.0f, 0.0f), 360.0f), "cone 360", __LINE__);

        AFortPlayerPawnAthena Viewer;
        AFortPawn Target;
        AFortPawn Wall;
        UKismetSystemLibrary::bTraceHit = false;
        UKismetSystemLibrary::TraceActor = nullptr;
        Check(!HasStrictLineOfSight(nullptr, FVector(), FVector(), &Target), "LOS null viewer", __LINE__);
        Check(!HasStrictLineOfSight(&Viewer, FVector(), FVector(), nullptr), "LOS null target", __LINE__);
        Check(HasStrictLineOfSight(&Viewer, FVector(), FVector(), &Target), "LOS clear", __LINE__);
        UKismetSystemLibrary::bTraceHit = true;
        UKismetSystemLibrary::TraceActor = &Target;
        Check(HasStrictLineOfSight(&Viewer, FVector(), FVector(), &Target), "LOS hits target", __LINE__);
        UKismetSystemLibrary::TraceActor = &Wall;
        Check(!HasStrictLineOfSight(&Viewer, FVector(), FVector(), &Target), "LOS blocked by wall", __LINE__);
        UKismetSystemLibrary::bTraceHit = false;
        UKismetSystemLibrary::TraceActor = nullptr;

        FCombatMemory Memory;
        Check(!HasLiveMemory(Memory, 10.0f, 5.0f), "memory no target", __LINE__);
        NoteTargetSeen(Memory, &Target, FVector(100.0f, 200.0f, 300.0f), 10.0f);
        Check(HasLiveMemory(Memory, 15.0f, 5.0f), "memory live at limit", __LINE__);
        Check(!HasLiveMemory(Memory, 15.001f, 5.0f), "memory expired", __LINE__);
        Target.bIsDying = true;
        Check(!HasLiveMemory(Memory, 12.0f, 5.0f), "memory dying target", __LINE__);
        Target.bIsDying = false;
        Target.bDead = true;
        Check(!HasLiveMemory(Memory, 12.0f, 5.0f), "memory dead target", __LINE__);
        Target.bDead = false;
        NoteTargetSeen(Memory, nullptr, FVector(), 20.0f);
        Check(Near(Memory.LastSeenAt, 10.0f), "NoteTargetSeen null ignored", __LINE__);

        FCombatMemory Noise;
        Check(NoteAudioNoise(Noise, FVector(0.0f, 0.0f, 0.0f), FVector(7900.0f, 0.0f, 0.0f), 5.0f, 8000.0f), "noise inside 80 m", __LINE__);
        Check(Near(Noise.LastHeardAt, 5.0f) && Near(Noise.LastHeardLocation.X, 7900.0f), "noise stored", __LINE__);
        Check(!NoteAudioNoise(Noise, FVector(0.0f, 0.0f, 0.0f), FVector(8001.0f, 0.0f, 0.0f), 6.0f, 8000.0f), "noise outside 80 m", __LINE__);
        Check(Near(Noise.LastHeardAt, 5.0f), "outside noise ignored", __LINE__);
        Check(NoteAudioNoise(Noise, FVector(0.0f, 0.0f, 0.0f), FVector(8000.0f, 0.0f, 0.0f), 6.0f, 8000.0f), "noise at radius", __LINE__);

        FCombatMemory Turbo;
        Check(!ShouldTurboBuild(Turbo, 10.0f, 1.5f, 0.35f, 10, true), "turbo never damaged", __LINE__);
        NoteDamaged(Turbo, 9.0f);
        Check(Near(Turbo.LastDamagedAt, 9.0f), "NoteDamaged stores time", __LINE__);
        Check(ShouldTurboBuild(Turbo, 10.0f, 1.5f, 0.35f, 10, true), "turbo active", __LINE__);
        Check(!ShouldTurboBuild(Turbo, 10.0f, 1.5f, 0.35f, 0, true), "turbo no materials", __LINE__);
        Check(!ShouldTurboBuild(Turbo, 10.0f, 1.5f, 0.35f, 10, false), "turbo config off", __LINE__);
        Turbo.NextTurboBuildAt = 11.0f;
        Check(!ShouldTurboBuild(Turbo, 10.0f, 1.5f, 0.35f, 10, true), "turbo cooldown", __LINE__);
        Check(!ShouldTurboBuild(Turbo, 12.0f, 1.5f, 0.35f, 10, true), "turbo window expired", __LINE__);
        NoteDamaged(Turbo, 12.5f);
        Check(Near(Turbo.LastDamagedAt, 12.5f), "NoteDamaged updates time", __LINE__);

        Memory.RampFloors = 2;
        Check(CanAddRampFloor(Memory, 3), "ramp 2/3 allowed", __LINE__);
        Memory.RampFloors = 3;
        Check(!CanAddRampFloor(Memory, 3), "ramp 3/3 refused", __LINE__);
        Memory.RampFloors = 0;
        Check(CanAddRampFloor(Memory, 0), "ramp clamp min allows 0", __LINE__);
        Memory.RampFloors = 1;
        Check(!CanAddRampFloor(Memory, 0), "ramp clamp min refuses 1", __LINE__);
        Memory.RampFloors = 2;
        Check(CanAddRampFloor(Memory, 10), "ramp clamp max 3 allows 2", __LINE__);

        Check(!ShouldAllowBuild(99, 50, 20), "no build above light alive", __LINE__);
        Check(ShouldAllowBuild(50, 50, 20), "light build at light alive", __LINE__);
        Check(ShouldAllowBuild(21, 50, 20), "light build above full alive", __LINE__);
        Check(ShouldAllowBuild(20, 50, 20), "full build at full alive", __LINE__);
        Check(!ShouldAllowBuild(0, 50, 20), "no build with zero alive", __LINE__);
        Check(!ShouldStartBuildFight(51, 50, 20), "build fight before light alive", __LINE__);
        Check(ShouldStartBuildFight(50, 50, 20), "build fight at light alive", __LINE__);
        Check(ShouldStartBuildFight(20, 50, 20), "build fight at full alive", __LINE__);
        Check(!ShouldStartBuildFight(0, 50, 20), "build fight with zero alive", __LINE__);

        FCombatMemory Swap;
        Check(!ShouldSwapToSmg(Swap, 1000.0f, 1500.0f, true, false, 10.0f), "swap no SMG", __LINE__);
        Check(ShouldSwapToSmg(Swap, 1000.0f, 1500.0f, false, true, 10.0f), "swap SMG alone", __LINE__);
        Check(!ShouldSwapToSmg(Swap, 1600.0f, 1500.0f, true, true, 10.0f), "swap out of range", __LINE__);
        Check(!ShouldSwapToSmg(Swap, 1000.0f, 1500.0f, true, true, 10.0f), "swap no pump shot yet", __LINE__);
        Swap.LastDamagedAt = 9.0f;
        Swap.NextComboSwapAt = 9.5f;
        Check(ShouldSwapToSmg(Swap, 1000.0f, 1500.0f, true, true, 10.0f), "swap pump then SMG", __LINE__);
        Check(!ShouldSwapToSmg(Swap, 1000.0f, 1500.0f, true, true, 9.0f), "swap before combo time", __LINE__);
        Swap.bUsingSmg = true;
        Check(ShouldSwapToSmg(Swap, 1000.0f, 1500.0f, true, true, 9.0f), "swap keeps SMG once out", __LINE__);
        Check(ShouldSwapToSmg(Swap, 1500.0f, 1500.0f, true, true, 9.0f), "swap at range limit", __LINE__);

        Check(ShouldTakeEnemyBox(FVector(0.0f, 0.0f, 0.0f), FVector(600.0f, 0.0f, 0.0f), 600.0f, true), "box take at limit", __LINE__);
        Check(!ShouldTakeEnemyBox(FVector(0.0f, 0.0f, 0.0f), FVector(601.0f, 0.0f, 0.0f), 600.0f, true), "box take too far", __LINE__);
        Check(!ShouldTakeEnemyBox(FVector(0.0f, 0.0f, 0.0f), FVector(100.0f, 0.0f, 0.0f), 600.0f, false), "box take config off", __LINE__);
        Check(!ShouldTakeEnemyBox(FVector(0.0f, 0.0f, 0.0f), FVector(500.0f, 0.0f, 400.0f), 600.0f, true), "box take uses 3D distance", __LINE__);
        const FVector Edit = BoxEditPoint(FVector(100.0f, 200.0f, 30.0f), FVector(0.0f, 0.0f, 0.0f));
        Check(Near(Edit.X, 100.0f) && Near(Edit.Y, 200.0f) && Near(Edit.Z, 75.0f), "BoxEditPoint height", __LINE__);
    }

    void TestWeaponClassesAndSpread()
    {
        using namespace CustomBots;
        const FWeaponRangeBand ShotgunBand = WeaponRangeBand(EWeaponClass::Shotgun);
        const FWeaponRangeBand SniperBand = WeaponRangeBand(EWeaponClass::Sniper);
        const FWeaponRangeBand ARBand = WeaponRangeBand(EWeaponClass::AssaultRifle);
        const FWeaponRangeBand PistolBand = WeaponRangeBand(EWeaponClass::Pistol);
        const FWeaponRangeBand SMGBand = WeaponRangeBand(EWeaponClass::SMG);
        const FWeaponRangeBand LauncherBand = WeaponRangeBand(EWeaponClass::Launcher);
        Check(ShotgunBand.Ideal < 900.0f && ShotgunBand.Max <= 1400.0f, "shotgun band close", __LINE__);
        Check(SniperBand.Ideal >= 5000.0f && SniperBand.Max >= 20000.0f && SniperBand.KeepAway >= 1800.0f, "sniper band long", __LINE__);
        Check(ARBand.Ideal > ShotgunBand.Max && ARBand.Max > SMGBand.Max && PistolBand.Max < ARBand.Max, "rifle and SMG bands", __LINE__);
        Check(LauncherBand.Max < ARBand.Max && LauncherBand.KeepAway >= 600.0f, "launcher band keeps back", __LINE__);
        Check(ShotgunBand.KeepAway == 0.0f, "shotgun closes in", __LINE__);

        const FWeaponRangeBand ClampedShotgun = ClampWeaponRangeBand(EWeaponClass::Shotgun, 800.0f, 1250.0f, 2250.0f);
        Check(Near(ClampedShotgun.Ideal, 700.0f) && Near(ClampedShotgun.TargetingIdeal, 800.0f) && Near(ClampedShotgun.Max, 1400.0f), "shotgun game ranges clamped", __LINE__);
        const FWeaponRangeBand ClampedSniper = ClampWeaponRangeBand(EWeaponClass::Sniper, 10000.0f, 10000.0f, 22500.0f);
        Check(Near(ClampedSniper.Ideal, 5500.0f) && Near(ClampedSniper.TargetingIdeal, 6000.0f) && Near(ClampedSniper.Max, 22000.0f), "sniper game ranges clamped", __LINE__);
        const FWeaponRangeBand ClampedAR = ClampWeaponRangeBand(EWeaponClass::AssaultRifle, 2500.0f, 5000.0f, 15000.0f);
        Check(Near(ClampedAR.Ideal, 2500.0f) && Near(ClampedAR.TargetingIdeal, 4500.0f) && Near(ClampedAR.Max, 8000.0f), "AR game ranges clamped", __LINE__);
        const FWeaponRangeBand ClampedPistol = ClampWeaponRangeBand(EWeaponClass::Pistol, 800.0f, 2400.0f, 4320.0f);
        Check(Near(ClampedPistol.Ideal, 800.0f) && Near(ClampedPistol.TargetingIdeal, 2200.0f) && Near(ClampedPistol.Max, 4000.0f), "pistol game ranges clamped", __LINE__);
        const FWeaponRangeBand ClampedSMG = ClampWeaponRangeBand(EWeaponClass::SMG, 1000.0f, 2000.0f, 3200.0f);
        Check(Near(ClampedSMG.Ideal, 1000.0f) && Near(ClampedSMG.TargetingIdeal, 1800.0f) && Near(ClampedSMG.Max, 3200.0f), "SMG game ranges clamped", __LINE__);
        const FWeaponRangeBand ClampedLauncher = ClampWeaponRangeBand(EWeaponClass::Launcher, 3000.0f, 5000.0f, 7500.0f);
        Check(Near(ClampedLauncher.Ideal, 2500.0f) && Near(ClampedLauncher.TargetingIdeal, 4500.0f) && Near(ClampedLauncher.Max, 7000.0f), "launcher game ranges clamped", __LINE__);
        const FWeaponRangeBand ZeroRanges = ClampWeaponRangeBand(EWeaponClass::Other, 0.0f, -10.0f, 0.0f);
        Check(Near(ZeroRanges.Ideal, 2500.0f) && Near(ZeroRanges.Max, 7000.0f), "zero game ranges fallback", __LINE__);

        // Dispersion fallback: neither a laser nor random fire.
        const float ShotgunHip = FallbackSpreadHalfAngle(EWeaponClass::Shotgun, false, false, false);
        const float ARHip = FallbackSpreadHalfAngle(EWeaponClass::AssaultRifle, false, false, false);
        const float SniperHip = FallbackSpreadHalfAngle(EWeaponClass::Sniper, false, false, false);
        Check(ShotgunHip > ARHip && ARHip > SniperHip, "class dispersion ordering", __LINE__);
        Check(FallbackSpreadHalfAngle(EWeaponClass::AssaultRifle, true, false, false) < ARHip, "ADS narrows spread", __LINE__);
        Check(FallbackSpreadHalfAngle(EWeaponClass::AssaultRifle, false, true, false) < ARHip, "standing still narrows spread", __LINE__);
        Check(FallbackSpreadHalfAngle(EWeaponClass::AssaultRifle, false, false, true) > ARHip, "air widens spread", __LINE__);
        Check(FallbackSpreadHalfAngle(EWeaponClass::Sniper, true, true, false) >= 0.02f, "sniper ADS is not a laser", __LINE__);
        Check(ShotgunHip <= 12.0f, "shotgun dispersion bounded", __LINE__);
        Check(Near(ClampSpreadHalfAngle(0.0f), 0.02f) && Near(ClampSpreadHalfAngle(90.0f), 12.0f), "spread clamp bounds", __LINE__);

        const FTargetAimError StillTarget = TargetMotionAimError(EWeaponClass::AssaultRifle, 0.0f, 0.0f, false, 2000.0f, false);
        Check(Near(StillTarget.Side, 0.0f) && Near(StillTarget.Vertical, 0.0f), "still grounded target exact", __LINE__);
        const FTargetAimError MovingTarget = TargetMotionAimError(EWeaponClass::AssaultRifle, 450.0f, 0.0f, false, 2500.0f, false);
        Check(MovingTarget.Side > 30.0f && Near(MovingTarget.Vertical, 0.0f), "moving target side miss", __LINE__);
        const FTargetAimError JumpingTarget = TargetMotionAimError(EWeaponClass::AssaultRifle, 0.0f, 320.0f, true, 1500.0f, false);
        Check(JumpingTarget.Vertical > 60.0f && JumpingTarget.Side > 20.0f, "jumping target vertical miss", __LINE__);
        const FTargetAimError AdsTarget = TargetMotionAimError(EWeaponClass::AssaultRifle, 450.0f, 0.0f, false, 2500.0f, true);
        Check(AdsTarget.Side < MovingTarget.Side, "ADS reduces moving target error", __LINE__);
        const FTargetAimError SniperTarget = TargetMotionAimError(EWeaponClass::Sniper, 450.0f, 0.0f, false, 2500.0f, false);
        Check(SniperTarget.Side < MovingTarget.Side && SniperTarget.Side > 0.0f, "sniper class error factor", __LINE__);
        const FTargetAimError StationaryInvalid = TargetMotionAimError(EWeaponClass::Other, 0.0f, 0.0f, false, -100.0f, false);
        Check(Near(StationaryInvalid.Side, 0.0f) && Near(StationaryInvalid.Vertical, 0.0f), "invalid distance still safe", __LINE__);

        Check(KeepAwayDistance(EWeaponClass::Sniper, true) >= 1800.0f, "sniper keeps away when visible", __LINE__);
        Check(Near(KeepAwayDistance(EWeaponClass::Sniper, false), 0.0f), "sniper no keep away without sight", __LINE__);
        Check(Near(KeepAwayDistance(EWeaponClass::Shotgun, true), 0.0f), "shotgun no keep away", __LINE__);
        Check(KeepAwayDistance(EWeaponClass::Launcher, true) >= 600.0f, "launcher keeps safe distance", __LINE__);
    }

    void TestSurvival()
    {
        using namespace CustomBots;
        Check(ChooseHealItem(20.0f, 0.0f, 3, 1, 0, 0, 0, 50.0f, 35.0f, 40.0f) == EHealItem::Medkit, "heal medkit first", __LINE__);
        Check(ChooseHealItem(40.0f, 0.0f, 3, 1, 0, 0, 0, 50.0f, 35.0f, 40.0f) == EHealItem::Bandage, "heal bandage below threshold", __LINE__);
        Check(ChooseHealItem(40.0f, 20.0f, 0, 0, 1, 0, 0, 50.0f, 35.0f, 40.0f) == EHealItem::SmallShield, "heal small shield", __LINE__);
        Check(ChooseHealItem(100.0f, 20.0f, 0, 0, 0, 1, 0, 50.0f, 35.0f, 40.0f) == EHealItem::ShieldPotion, "heal shield potion", __LINE__);
        Check(ChooseHealItem(40.0f, 20.0f, 0, 0, 0, 0, 1, 50.0f, 35.0f, 40.0f) == EHealItem::ChugJug, "heal chug jug", __LINE__);
        Check(ChooseHealItem(100.0f, 20.0f, 0, 0, 0, 0, 1, 50.0f, 35.0f, 40.0f) == EHealItem::None, "chug jug needs health and shield low", __LINE__);
        Check(ChooseHealItem(0.0f, 0.0f, 3, 3, 3, 3, 3, 50.0f, 35.0f, 40.0f) == EHealItem::None, "heal dead none", __LINE__);
        Check(ChooseHealItem(100.0f, 100.0f, 3, 3, 3, 3, 3, 50.0f, 35.0f, 40.0f) == EHealItem::None, "heal full none", __LINE__);
        Check(ChooseHealItem(35.0f, 100.0f, 3, 3, 0, 0, 0, 50.0f, 35.0f, 40.0f) == EHealItem::Bandage, "heal medkit threshold is strict", __LINE__);

        Check(Near(HealUseTimeFor(EHealItem::Bandage), 4.0f), "heal use time bandage 4 s", __LINE__);
        Check(Near(HealUseTimeFor(EHealItem::Medkit), 10.0f), "heal use time medkit 10 s", __LINE__);
        Check(Near(HealUseTimeFor(EHealItem::SmallShield), 2.0f), "heal use time mini 2 s", __LINE__);
        Check(Near(HealUseTimeFor(EHealItem::ShieldPotion), 5.0f), "heal use time shield potion 5 s", __LINE__);
        Check(Near(HealUseTimeFor(EHealItem::ChugJug), 15.0f), "heal use time chug jug 15 s", __LINE__);
        Check(Near(HealUseTimeFor(EHealItem::None), 0.0f), "heal use time none 0 s", __LINE__);

        Check(ShouldRetreatForHeal(40.0f, 0.0f, true, 40.0f, 0.0f), "retreat at 40 hp", __LINE__);
        Check(ShouldRetreatForHeal(100.0f, 0.0f, true, 40.0f, 0.0f), "retreat without shield", __LINE__);
        Check(!ShouldRetreatForHeal(100.0f, 50.0f, true, 40.0f, 0.0f), "no retreat healthy with shield", __LINE__);
        Check(!ShouldRetreatForHeal(20.0f, 0.0f, false, 40.0f, 0.0f), "no retreat without heal item", __LINE__);
        Check(!ShouldRetreatForHeal(0.0f, 0.0f, true, 40.0f, 0.0f), "no retreat dead", __LINE__);

        Check(ShouldEngageUnarmedDuel(false, false, 500.0f, 600.0f), "unarmed duel in range", __LINE__);
        Check(!ShouldEngageUnarmedDuel(true, false, 500.0f, 600.0f), "unarmed duel self armed", __LINE__);
        Check(!ShouldEngageUnarmedDuel(false, true, 500.0f, 600.0f), "unarmed duel other armed", __LINE__);
        Check(!ShouldEngageUnarmedDuel(false, false, 700.0f, 600.0f), "unarmed duel out of range", __LINE__);

        Check(IsReviveSafeFromEnemies(-1.0f, 5000.0f), "revive safe no enemy", __LINE__);
        Check(IsReviveSafeFromEnemies(5000.0f, 5000.0f), "revive safe at 50 m", __LINE__);
        Check(!IsReviveSafeFromEnemies(4999.0f, 5000.0f), "revive unsafe under 50 m", __LINE__);

        Check(ShouldDeferDowned(5.0f, 1000.0f, 1500.0f, 8000.0f, 8.0f, 20.0f), "downed grace with reviver", __LINE__);
        Check(ShouldDeferDowned(15.0f, 1000.0f, 1500.0f, 8000.0f, 8.0f, 20.0f), "downed revive grace", __LINE__);
        Check(!ShouldDeferDowned(20.0f, 1000.0f, 1500.0f, 8000.0f, 8.0f, 20.0f), "downed revive grace ends", __LINE__);
        Check(ShouldDeferDowned(7.0f, 3000.0f, 1500.0f, 8000.0f, 8.0f, 20.0f), "downed short grace", __LINE__);
        Check(!ShouldDeferDowned(8.0f, 3000.0f, 1500.0f, 8000.0f, 8.0f, 20.0f), "downed short grace ends", __LINE__);
        Check(!ShouldDeferDowned(1.0f, 8000.0f, 1500.0f, 8000.0f, 8.0f, 20.0f), "downed no reviver", __LINE__);

        Check(ShouldBuildEndgameTarp(2, 50.0f, false, false, true, 2), "tarp low health", __LINE__);
        Check(ShouldBuildEndgameTarp(3, 100.0f, true, false, true, 2), "tarp being shot", __LINE__);
        Check(!ShouldBuildEndgameTarp(1, 50.0f, false, false, true, 2), "tarp phase too early", __LINE__);
        Check(!ShouldBuildEndgameTarp(2, 100.0f, false, false, true, 2), "tarp healthy", __LINE__);
        Check(!ShouldBuildEndgameTarp(2, 50.0f, false, true, true, 2), "tarp during rotation", __LINE__);
        Check(!ShouldBuildEndgameTarp(2, 50.0f, false, false, false, 2), "tarp config off", __LINE__);

        Check(ChooseVehicleKind(1000.0f, false, true, true, true, true, true, 20000.0f) == EVehicleKind::None, "vehicle too close", __LINE__);
        Check(ChooseVehicleKind(30000.0f, false, true, true, true, true, true, 20000.0f) == EVehicleKind::Quadcrasher, "vehicle prefers quad", __LINE__);
        Check(ChooseVehicleKind(30000.0f, false, false, true, true, true, true, 20000.0f) == EVehicleKind::Car, "vehicle prefers car", __LINE__);
        Check(ChooseVehicleKind(30000.0f, false, false, true, true, true, false, 20000.0f) == EVehicleKind::Hoverboard, "vehicle hoverboard", __LINE__);
        Check(ChooseVehicleKind(30000.0f, false, false, false, true, true, false, 20000.0f) == EVehicleKind::MobileBubble, "vehicle baller", __LINE__);
        Check(ChooseVehicleKind(30000.0f, false, false, false, false, true, false, 20000.0f) == EVehicleKind::None, "vehicle none on land", __LINE__);
        Check(ChooseVehicleKind(30000.0f, true, true, true, true, true, true, 20000.0f) == EVehicleKind::Motorboat, "vehicle boat on water", __LINE__);
        Check(ChooseVehicleKind(30000.0f, true, true, true, true, false, true, 20000.0f) == EVehicleKind::None, "vehicle no boat on water", __LINE__);

        Check(ChooseUtility(true, false, false, false, false, true, true, true, true, true) == EUtilityKind::RiftToGo, "utility rift rotation", __LINE__);
        Check(ChooseUtility(false, false, false, false, true, true, true, true, true, true) == EUtilityKind::ShieldBubble, "utility bubble team fight", __LINE__);
        Check(ChooseUtility(false, false, true, true, false, true, false, true, true, true) == EUtilityKind::BoogieBomb, "utility boogie player", __LINE__);
        Check(ChooseUtility(false, true, false, false, false, true, false, false, true, true) == EUtilityKind::LaunchPad, "utility launch pad escape", __LINE__);
        Check(ChooseUtility(false, false, true, false, false, false, false, true, false, false) == EUtilityKind::Grappler, "utility grappler", __LINE__);
        Check(ChooseUtility(false, false, true, false, false, false, false, true, false, true) == EUtilityKind::Grappler, "utility grappler beats boogie on bots", __LINE__);
        Check(ChooseUtility(false, false, true, false, false, false, false, false, false, true) == EUtilityKind::None, "utility none", __LINE__);

        Check(ChooseTrapDecision(500.0f, true, true, 100.0f, false, 900.0f, 40.0f, true) == ETrapDecision::Rush, "trap in range", __LINE__);
        Check(ChooseTrapDecision(1200.0f, true, false, 100.0f, false, 900.0f, 40.0f, true) == ETrapDecision::None, "trap out of range", __LINE__);
        Check(ChooseTrapDecision(500.0f, false, true, 100.0f, false, 900.0f, 40.0f, true) == ETrapDecision::None, "trap no item", __LINE__);
        Check(ChooseTrapDecision(500.0f, true, true, 100.0f, false, 900.0f, 40.0f, false) == ETrapDecision::None, "trap config off", __LINE__);
        Check(ChooseTrapDecision(100.0f, true, true, 100.0f, false, 20.0f, 40.0f, true) == ETrapDecision::Rush, "trap min range", __LINE__);
        Check(ChooseTrapDecision(101.0f, true, true, 100.0f, false, 20.0f, 40.0f, true) == ETrapDecision::None, "trap outside min range", __LINE__);
        Check(TrapKindOf(L"Trap_Floor_Damage_C") == ETrapKind::Floor, "trap floor kind", __LINE__);
        Check(TrapKindOf(L"Trap_Wall_Defender_Master_C") == ETrapKind::Wall, "trap wall kind", __LINE__);
        Check(TrapKindOf(L"trap_ceiling_fire_c") == ETrapKind::Ceiling, "trap ceiling kind", __LINE__);
        Check(TrapKindOf(L"Trap_Unknown_C") == ETrapKind::None, "trap unknown kind", __LINE__);
        Check(TrapKindOf(nullptr) == ETrapKind::None, "trap null kind", __LINE__);
    }

    void TestTeam()
    {
        using namespace CustomBots;
        Check(IsReviveCandidateInRange(FVector(0.0f, 0.0f, 0.0f), FVector(3000.0f, 4000.0f, 0.0f), 5000.0f), "revive at 50 m", __LINE__);
        Check(IsReviveCandidateInRange(FVector(0.0f, 0.0f, 0.0f), FVector(5000.0f, 0.0f, 0.0f), 5000.0f), "revive exact radius", __LINE__);
        Check(!IsReviveCandidateInRange(FVector(0.0f, 0.0f, 0.0f), FVector(5000.0f, 0.0f, 100.0f), 5000.0f), "revive radius uses Z", __LINE__);
        Check(IsInsideRegroupRadius(FVector(0.0f, 0.0f, 0.0f), FVector(2500.0f, 0.0f, 5000.0f), 2500.0f), "regroup uses 2D distance", __LINE__);
        Check(!IsInsideRegroupRadius(FVector(0.0f, 0.0f, 0.0f), FVector(2501.0f, 0.0f, 0.0f), 2500.0f), "regroup outside", __LINE__);

        Check(!CanEmoteAfterElimination(10.0f, 8.0f, 10000.0f, 1000.0f, true, 4500.0f, 4.0f), "emote combat quiet time", __LINE__);
        Check(CanEmoteAfterElimination(10.0f, 5.0f, 10000.0f, 1000.0f, true, 4500.0f, 4.0f), "emote safe", __LINE__);
        Check(!CanEmoteAfterElimination(10.0f, 5.0f, 4499.0f, 1000.0f, true, 4500.0f, 4.0f), "emote enemy too close", __LINE__);
        Check(CanEmoteAfterElimination(10.0f, 5.0f, 4500.0f, 1000.0f, true, 4500.0f, 4.0f), "emote enemy at safe distance", __LINE__);
        Check(CanEmoteAfterElimination(10.0f, 5.0f, -1.0f, 1000.0f, true, 4500.0f, 4.0f), "emote no enemy nearby", __LINE__);
        Check(!CanEmoteAfterElimination(10.0f, 5.0f, -1.0f, -1.0f, true, 4500.0f, 4.0f), "emote outside safe zone", __LINE__);
        Check(CanEmoteAfterElimination(10.0f, 5.0f, -1.0f, -1000.0f, false, 4500.0f, 4.0f), "emote without safe zone flag", __LINE__);

        Check(IsReadableBotName(L"Lucas"), "readable name simple", __LINE__);
        Check(IsReadableBotName(L"Emma Stone"), "readable name with space", __LINE__);
        Check(!IsReadableBotName(L"Bot_1"), "readable name rejects underscore and digit", __LINE__);
        Check(!IsReadableBotName(L"[HUNT] Lucas"), "readable name rejects brackets", __LINE__);
        Check(!IsReadableBotName(L"Lucas1"), "readable name rejects digit", __LINE__);
        Check(!IsReadableBotName(L" Lucas"), "readable name rejects leading space", __LINE__);
        Check(!IsReadableBotName(L"Lucas "), "readable name rejects trailing space", __LINE__);
        Check(!IsReadableBotName(L"Lucas  Stone"), "readable name rejects double space", __LINE__);
        Check(!IsReadableBotName(L"A"), "readable name rejects one letter", __LINE__);
        Check(!IsReadableBotName(nullptr), "readable name rejects null", __LINE__);
    }

    void TestBuildFight()
    {
        using namespace CustomBots;
        Check(BuildPatternMaxSteps == 4 && BuildPatternMaxPieces == 8, "pattern limits", __LINE__);
        Check(BuildPatternComboCount == 15540 && BuildPatternKindCount == 28, "library counts", __LINE__);

        // Phases by living players (players + bots), never a timer.
        Check(BuildPhaseForAlive(99, 50, 20) == EBuildPhase::None, "phase none above light", __LINE__);
        Check(BuildPhaseForAlive(51, 50, 20) == EBuildPhase::None, "phase none at 51", __LINE__);
        Check(BuildPhaseForAlive(50, 50, 20) == EBuildPhase::Light, "phase light at 50", __LINE__);
        Check(BuildPhaseForAlive(21, 50, 20) == EBuildPhase::Light, "phase light at 21", __LINE__);
        Check(BuildPhaseForAlive(20, 50, 20) == EBuildPhase::Full, "phase full at 20", __LINE__);
        Check(BuildPhaseForAlive(1, 50, 20) == EBuildPhase::Full, "phase full at 1", __LINE__);
        Check(BuildPhaseForAlive(0, 50, 20) == EBuildPhase::None, "phase none at 0", __LINE__);
        Check(BuildPhaseForAlive(51, 20, 50) == EBuildPhase::Light && BuildPhaseForAlive(50, 20, 50) == EBuildPhase::Full, "phase clamps light above full", __LINE__);

        const uint32_t SeedA = BuildSeedForBot(7, 0x12345600u);
        Check((SeedA & 0xFFu) == 7u && (SeedA & 0xFFFFFF00u) == 0x12345600u, "seed keeps lane and match seed", __LINE__);
        Check(BuildSeedForBot(7, 0x12345600u) == SeedA, "seed deterministic", __LINE__);
        Check(BuildSeedForBot(8, 0x12345600u) != SeedA, "different bots different seeds", __LINE__);

        // Pure pattern builders: each listed pattern has its exact pieces, face, level and action.
        const FBuildPattern Simple = BuildSimpleWallPattern(SeedA, 2);
        Check(Simple.Kind == EBuildPatternKind::SimpleWall && Simple.NumSteps == 1 && Simple.Steps[0].NumPieces == 1
            && Simple.Steps[0].Pieces[0].Kind == EBuildPieceKind::Wall && Simple.Steps[0].Pieces[0].Orientation == 0,
            "simple wall on the forward face", __LINE__);
        const FBuildPattern Double = BuildWallRampPattern(SeedA, 2);
        Check(Double.Kind == EBuildPatternKind::WallRamp && Double.Steps[0].NumPieces == 2
            && ContainsPieceKind(Double.Steps[0], EBuildPieceKind::Wall) && ContainsPieceKind(Double.Steps[0], EBuildPieceKind::Ramp),
            "double wall-ramp", __LINE__);
        const FBuildPattern ToEnemy = BuildRampToEnemyPattern(SeedA, 2);
        Check(ToEnemy.Kind == EBuildPatternKind::RampToEnemy && ToEnemy.Steps[0].NumPieces == 1
            && ToEnemy.Steps[0].Pieces[0].Kind == EBuildPieceKind::Ramp && ToEnemy.Steps[0].Pieces[0].Orientation == 0,
            "ramp toward the enemy", __LINE__);
        const FBuildPattern Up = BuildRampUpPattern(SeedA, 2);
        bool bUpOk = Up.NumSteps >= 1 && Up.NumSteps <= 3 && Up.TargetHeight == Up.NumSteps;
        for (int32_t Index = 0; Index < Up.NumSteps; ++Index)
        {
            bUpOk = bUpOk && Up.Steps[Index].NumPieces == 1 && Up.Steps[Index].Pieces[0].Kind == EBuildPieceKind::Ramp
                && Up.Steps[Index].Pieces[0].Level == Index && Up.Steps[Index].Pieces[0].Level <= 2;
        }
        Check(bUpOk, "ramp up stays within three levels", __LINE__);
        const FBuildPattern Return = BuildRampReturnPattern(SeedA, 2);
        Check(Return.Kind == EBuildPatternKind::RampReturn && Return.Steps[0].NumPieces == 1
            && Return.Steps[0].Pieces[0].Kind == EBuildPieceKind::Ramp && Return.Steps[0].Pieces[0].Orientation == 2,
            "ramp return faces backward", __LINE__);
        const FBuildPattern Ceiling = BuildCeilingBlockPattern(SeedA, 2);
        Check(Ceiling.Steps[0].NumPieces == 1 && Ceiling.Steps[0].Pieces[0].Kind == EBuildPieceKind::Roof
            && Ceiling.Steps[0].Pieces[0].Level == 1, "ceiling blocks from above", __LINE__);
        const FBuildPattern Floor = BuildFloorUnderPattern(SeedA, 2);
        Check(Floor.Steps[0].NumPieces == 1 && Floor.Steps[0].Pieces[0].Kind == EBuildPieceKind::Floor
            && Floor.Steps[0].Pieces[0].Level == 0, "floor under the bot", __LINE__);
        const FBuildPattern ConeSelf = BuildConeOnSelfPattern(SeedA, 2);
        Check(ConeSelf.Steps[0].NumPieces == 1 && ConeSelf.Steps[0].Pieces[0].Kind == EBuildPieceKind::Cone
            && ConeSelf.Steps[0].Pieces[0].Level == 1 && ConeSelf.Steps[0].Pieces[0].Forward == 0, "cone on self", __LINE__);
        const FBuildPattern ConeEnemy = BuildConeOnEnemyPattern(SeedA, 2);
        Check(ConeEnemy.Steps[0].NumPieces == 1 && ConeEnemy.Steps[0].Pieces[0].Kind == EBuildPieceKind::Cone
            && ConeEnemy.Steps[0].Pieces[0].Forward == 1 && ConeEnemy.Steps[0].Pieces[0].Level == 0, "cone on enemy contact", __LINE__);
        const FBuildPattern Box = BuildRetreatBoxPattern(SeedA, 2);
        int32_t BoxWalls = 0;
        bool bBoxTop = false;
        for (int32_t StepIndex = 0; StepIndex < Box.NumSteps; ++StepIndex)
        {
            for (int32_t Index = 0; Index < Box.Steps[StepIndex].NumPieces; ++Index)
            {
                const FBuildPieceSpec& Piece = Box.Steps[StepIndex].Pieces[Index];
                BoxWalls += Piece.Kind == EBuildPieceKind::Wall ? 1 : 0;
                bBoxTop = bBoxTop || ((Piece.Kind == EBuildPieceKind::Cone || Piece.Kind == EBuildPieceKind::Roof) && Piece.Level == 1);
                Check(Piece.Kind != EBuildPieceKind::Ramp && Piece.Kind != EBuildPieceKind::Floor, "complete box roof replaces ramp and floor", __LINE__);
            }
        }
        Check(BoxWalls == 4 && bBoxTop, "retreat box four walls and a roof", __LINE__);
        const FBuildPattern Tower = BuildDefensiveTowerPattern(SeedA, 2);
        Check(Tower.NumSteps == 2 && Tower.Steps[0].NumPieces == 2 && ContainsPieceKind(Tower.Steps[0], EBuildPieceKind::Wall)
            && ContainsPieceKind(Tower.Steps[0], EBuildPieceKind::Ramp) && ContainsPieceKind(Tower.Steps[1], EBuildPieceKind::Floor)
            && ContainsPieceKind(Tower.Steps[1], EBuildPieceKind::Wall) && Tower.TargetHeight == 2, "defensive tower wall ramp floor wall", __LINE__);
        const FBuildPattern Rush = BuildRushRampWallRampPattern(SeedA, 2, 3);
        Check(Rush.Kind == EBuildPatternKind::RushRampWallRamp && Rush.NumSteps >= 2 && Rush.NumSteps <= 3 && Rush.TargetHeight == Rush.NumSteps,
            "rush ramp-wall-ramp two to three levels", __LINE__);
        for (int32_t Index = 0; Index < Rush.NumSteps; ++Index)
        {
            Check(ContainsPieceKind(Rush.Steps[Index], EBuildPieceKind::Ramp) && ContainsPieceKind(Rush.Steps[Index], EBuildPieceKind::Wall)
                && Rush.Steps[Index].Pieces[0].Level <= 2, "rush step at its level under the cap", __LINE__);
        }
        const FBuildPattern RushTwo = BuildRushRampWallRampPattern(SeedA, 2, 2);
        Check(RushTwo.NumSteps == 2, "rush honours a lower build cap", __LINE__);
        const FBuildPattern Slow = BuildSlowEnemyPattern(SeedA, 2);
        Check(Slow.NumSteps == 2 && Slow.Steps[0].NumPieces == 1 && Slow.Steps[0].Pieces[0].Kind == EBuildPieceKind::Wall
            && Slow.Steps[0].Pieces[0].Orientation == 0 && Slow.Steps[1].NumPieces == 1
            && Slow.Steps[1].Pieces[0].Kind == EBuildPieceKind::Ramp && (Slow.Steps[1].Pieces[0].Orientation == 1 || Slow.Steps[1].Pieces[0].Orientation == 3)
            && Slow.Steps[1].Pieces[0].Right != 0, "slow enemy wall then lateral ramp", __LINE__);
        // Edit, restore and repair patterns carry their action and no new piece.
        const FBuildPattern EditWall = BuildWallWindowEditPattern(SeedA, 2);
        Check(EditWall.Action == EBuildAction::EditWallWindow && EditWall.NumSteps == 0 && EditWall.TargetHeight == 1, "wall window edit action", __LINE__);
        const FBuildPattern EditCone = BuildEnemyConeEditPattern(SeedA, 2);
        Check(EditCone.Action == EBuildAction::EditEnemyCone && EditCone.NumSteps == 0, "enemy cone edit action", __LINE__);
        const FBuildPattern EditRamp = BuildEnemyRampEditPattern(SeedA, 2);
        Check(EditRamp.Action == EBuildAction::EditEnemyRamp && EditRamp.NumSteps == 0, "enemy ramp edit action", __LINE__);
        const FBuildPattern Restore = BuildRestoreEditedWallPattern(SeedA, 2);
        Check(Restore.Action == EBuildAction::RestoreEditedWall && Restore.NumSteps == 0, "restore edited wall action", __LINE__);
        const FBuildPattern Repair = BuildRepairDamagedPattern(SeedA, 2);
        Check(Repair.Action == EBuildAction::RepairDamaged && Repair.NumSteps == 0, "repair damaged piece action", __LINE__);
        // Extended constructions and counter-constructions (v2.12.0): exact pieces, cap and action.
        const FBuildPattern DoubleRamp = BuildDoubleRampPattern(SeedA, 2);
        Check(DoubleRamp.Kind == EBuildPatternKind::DoubleRamp && DoubleRamp.NumSteps == 2 && DoubleRamp.TargetHeight == 2
            && DoubleRamp.Steps[0].NumPieces == 2 && DoubleRamp.Steps[1].NumPieces == 2
            && ContainsPieceKind(DoubleRamp.Steps[0], EBuildPieceKind::Ramp) && ContainsPieceKind(DoubleRamp.Steps[1], EBuildPieceKind::Ramp),
            "double ramp climbs two levels with two ramps per step", __LINE__);
        const FBuildPattern RampSideWall = BuildRampSideWallPattern(SeedA, 2);
        Check(RampSideWall.Kind == EBuildPatternKind::RampSideWall && RampSideWall.NumSteps == 2 && RampSideWall.TargetHeight == 2
            && ContainsPieceKind(RampSideWall.Steps[0], EBuildPieceKind::Wall) && ContainsPieceKind(RampSideWall.Steps[0], EBuildPieceKind::Ramp)
            && ContainsPieceKind(RampSideWall.Steps[1], EBuildPieceKind::Wall) && ContainsPieceKind(RampSideWall.Steps[1], EBuildPieceKind::Ramp),
            "ramp and side wall rise together", __LINE__);
        const FBuildPattern ConeJump = BuildConeJumpPattern(SeedA, 2);
        Check(ConeJump.Kind == EBuildPatternKind::ConeJump && ConeJump.NumSteps == 2 && ConeJump.TargetHeight == 1
            && ConeJump.Steps[0].NumPieces == 1 && ConeJump.Steps[0].Pieces[0].Kind == EBuildPieceKind::Cone
            && ConeJump.Steps[1].NumPieces == 1 && ConeJump.Steps[1].Pieces[0].Kind == EBuildPieceKind::Ramp,
            "cone jump is a cone then a ramp", __LINE__);
        const FBuildPattern BoxCorner = BuildBoxCornerPattern(SeedA, 2);
        Check(BoxCorner.Kind == EBuildPatternKind::BoxCorner && BoxCorner.NumSteps == 2 && BoxCorner.TargetHeight == 1
            && BoxCorner.Steps[0].NumPieces == 2 && BoxCorner.Steps[0].Pieces[0].Kind == EBuildPieceKind::Wall
            && BoxCorner.Steps[0].Pieces[1].Kind == EBuildPieceKind::Wall
            && BoxCorner.Steps[0].Pieces[0].Orientation != BoxCorner.Steps[0].Pieces[1].Orientation
            && BoxCorner.Steps[1].NumPieces == 1 && BoxCorner.Steps[1].Pieces[0].Kind == EBuildPieceKind::Roof
            && BoxCorner.Steps[1].Pieces[0].Level == 1, "box corner is two perpendicular walls then a roof", __LINE__);
        const FBuildPattern ExitCover = BuildExitCoverPattern(SeedA, 2);
        Check(ExitCover.Kind == EBuildPatternKind::ExitCover && ExitCover.NumSteps == 2 && ExitCover.TargetHeight == 1
            && ExitCover.Steps[0].Pieces[0].Kind == EBuildPieceKind::Wall && ExitCover.Steps[0].Pieces[0].Orientation == 0
            && ExitCover.Steps[1].Pieces[0].Kind == EBuildPieceKind::Wall && ExitCover.Steps[1].Pieces[0].Orientation != 0
            && ExitCover.Steps[1].Move == EBuildMove::Push, "exit cover is a front wall then a lateral wall with a push", __LINE__);
        const FBuildPattern HeightSurplus = BuildHeightSurplusPattern(SeedA, 2);
        bool bHeightSurplusOk = HeightSurplus.Kind == EBuildPatternKind::HeightSurplus && HeightSurplus.NumSteps == 2 && HeightSurplus.TargetHeight == 2;
        for (int32_t StepIndex = 0; StepIndex < HeightSurplus.NumSteps; ++StepIndex)
        {
            const FBuildStep& Step = HeightSurplus.Steps[StepIndex];
            bHeightSurplusOk = bHeightSurplusOk && Step.NumPieces == 2 && ContainsPieceKind(Step, EBuildPieceKind::Ramp)
                && Step.Pieces[Step.NumPieces - 1].Kind == EBuildPieceKind::Cone
                && Step.Pieces[Step.NumPieces - 1].Level == StepIndex + 1;
        }
        Check(bHeightSurplusOk, "height surplus puts a cone above the ramp at each level", __LINE__);
        const FBuildPattern AntiBox = BuildAntiBoxPattern(SeedA, 2);
        Check(AntiBox.Kind == EBuildPatternKind::AntiBox && AntiBox.Action == EBuildAction::BreakEnemyPiece && AntiBox.NumSteps == 0,
            "anti-box breaks the blocking piece with the pickaxe", __LINE__);
        const FBuildPattern AntiTunnel = BuildAntiTunnelPattern(SeedA, 2);
        Check(AntiTunnel.Kind == EBuildPatternKind::AntiTunnel && AntiTunnel.Action == EBuildAction::None && AntiTunnel.NumSteps == 2
            && ContainsPieceKind(AntiTunnel.Steps[0], EBuildPieceKind::Wall) && ContainsPieceKind(AntiTunnel.Steps[1], EBuildPieceKind::Ramp),
            "anti-tunnel cuts the tunnel with walls and a ramp", __LINE__);
        const FBuildPattern CounterRamp = BuildCounterRampPattern(SeedA, 2);
        Check(CounterRamp.Kind == EBuildPatternKind::CounterRamp && CounterRamp.Action == EBuildAction::None && CounterRamp.NumSteps == 2
            && CounterRamp.TargetHeight == 2 && ContainsPieceKind(CounterRamp.Steps[0], EBuildPieceKind::Cone)
            && ContainsPieceKind(CounterRamp.Steps[1], EBuildPieceKind::Ramp), "counter-ramp puts a cone then a ramp above", __LINE__);
        const FBuildPattern AntiCone = BuildAntiConePattern(SeedA, 2);
        Check(AntiCone.Kind == EBuildPatternKind::AntiCone && AntiCone.Action == EBuildAction::EditEnemyCone && AntiCone.NumSteps == 0,
            "anti-cone edits or breaks the enemy cone before firing", __LINE__);
        Check(IsPiecePatternKind(EBuildPatternKind::DoubleRamp) && IsPiecePatternKind(EBuildPatternKind::RampSideWall)
            && IsPiecePatternKind(EBuildPatternKind::ConeJump) && IsPiecePatternKind(EBuildPatternKind::BoxCorner)
            && IsPiecePatternKind(EBuildPatternKind::ExitCover) && IsPiecePatternKind(EBuildPatternKind::HeightSurplus)
            && IsPiecePatternKind(EBuildPatternKind::AntiTunnel) && IsPiecePatternKind(EBuildPatternKind::CounterRamp)
            && !IsPiecePatternKind(EBuildPatternKind::AntiBox) && !IsPiecePatternKind(EBuildPatternKind::AntiCone),
            "piece patterns and action counters are separated", __LINE__);
        Check(IsCounterPatternKind(EBuildPatternKind::AntiBox) && IsCounterPatternKind(EBuildPatternKind::AntiTunnel)
            && IsCounterPatternKind(EBuildPatternKind::CounterRamp) && IsCounterPatternKind(EBuildPatternKind::AntiCone)
            && !IsCounterPatternKind(EBuildPatternKind::RushRampWallRamp), "four counter-construction kinds", __LINE__);

        // Materials: wood first in fast exchanges, stone or metal under sustained or heavy pressure, within the stocks.
        Check(ChooseBuildMaterial(100, 100, 100, 10, EBuildMaterialPressure::FastExchange, false, false) == 0, "wood first", __LINE__);
        Check(ChooseBuildMaterial(100, 100, 100, 10, EBuildMaterialPressure::Sustained, false, true) == 0, "wood kept when plentiful against a heavy enemy", __LINE__);
        Check(ChooseBuildMaterial(40, 100, 100, 10, EBuildMaterialPressure::Sustained, false, true) == 1, "stone replaces short wood against a heavy enemy", __LINE__);
        Check(ChooseBuildMaterial(20, 80, 80, 10, EBuildMaterialPressure::FastExchange, false, false) == 1, "stone replaces wood under 30", __LINE__);
        Check(ChooseBuildMaterial(20, 20, 80, 10, EBuildMaterialPressure::FastExchange, false, false) == 2, "metal replaces wood and stone under 30", __LINE__);
        Check(ChooseBuildMaterial(20, 20, 20, 10, EBuildMaterialPressure::FastExchange, false, false) == 0, "builds with under 30 when payable", __LINE__);
        Check(ChooseBuildMaterial(5, 5, 5, 10, EBuildMaterialPressure::FastExchange, false, false) == -1, "no material when nothing can pay", __LINE__);
        Check(ChooseBuildMaterial(100, 100, 100, 10, EBuildMaterialPressure::Heavy, false, false) == 2, "heavy damage takes metal", __LINE__);
        Check(ChooseBuildMaterial(100, 100, 0, 10, EBuildMaterialPressure::Heavy, false, false) == 1, "heavy damage without metal takes stone", __LINE__);
        Check(ChooseBuildMaterial(100, 0, 0, 10, EBuildMaterialPressure::Heavy, false, false) == 0, "heavy damage still builds with the only payable wood", __LINE__);
        Check(ChooseBuildMaterial(5, 5, 5, 10, EBuildMaterialPressure::Heavy, false, false) == -1, "heavy damage never spends a missing stock", __LINE__);

        // Rush height helpers stay capped.
        Check(MaxRushRampLevelsForBuild(0) == 1 && MaxRushRampLevelsForBuild(3) == 3 && MaxRushRampLevelsForBuild(10) == 3, "rush ramp levels capped by build height", __LINE__);
        Check(CanRaiseRushRamp(0, 3) && CanRaiseRushRamp(2, 3) && !CanRaiseRushRamp(3, 3), "rush ramp climbs under the cap", __LINE__);
        Check(ShouldStopRushRamp(true, 1, 3) && ShouldStopRushRamp(false, 3, 3) && !ShouldStopRushRamp(false, 1, 3), "rush ramp stop rules", __LINE__);
        Check(Near(RushRampHeightUnits(3), 1152.0f), "three levels = 1152 uu", __LINE__);
        Check(RushRampLevelsToTarget(0.0f, 3) == 0 && RushRampLevelsToTarget(100.0f, 3) == 1 && RushRampLevelsToTarget(5000.0f, 2) == 2, "ramp demand capped", __LINE__);
        const FBuildStep Chain = BuildRushRampStep(0, 3, false, 0);
        Check(Chain.NumPieces == 3 && ContainsPieceKind(Chain, EBuildPieceKind::Ramp) && ContainsPieceKind(Chain, EBuildPieceKind::Wall)
            && ContainsPieceKind(Chain, EBuildPieceKind::Floor), "rush chain is ramp + wall + floor", __LINE__);
        Check(BuildRushRampStep(3, 3, false, 0).NumPieces == 0, "no rush piece above the max height", __LINE__);
    }

    void TestBuildPatternLibrary()
    {
        using namespace CustomBots;
        const uint32_t MatchSeed = 0xABCDEF00u;
        const uint32_t SeedA = BuildSeedForBot(7, MatchSeed);

        // 15 540 combinations: all kinds, common/rare/epic split, valid pieces, deterministic per seed.
        int32_t RarityCounts[3] = {};
        int32_t KindCounts[BuildPatternKindCount] = {};
        std::set<int32_t> ComboIds;
        int32_t BadCombos = 0;
        for (int32_t Combo = 0; Combo < BuildPatternComboCount; ++Combo)
        {
            const EBuildPatternKind ExpectedKind = PatternKindOfCombo(Combo);
            const EPatternRarity ExpectedRarity = PatternRarityOfCombo(Combo);
            const FBuildPattern Pattern = BuildPatternForCombo(SeedA, Combo);
            const FBuildPattern Again = BuildPatternForCombo(SeedA, Combo);
            ComboIds.insert(Pattern.Id);
            ++RarityCounts[static_cast<int32_t>(ExpectedRarity)];
            ++KindCounts[static_cast<int32_t>(ExpectedKind)];
            if (Pattern.Id != Combo || Pattern.Kind != ExpectedKind || Pattern.Rarity != ExpectedRarity
                || TestPatternSignature(Pattern) != TestPatternSignature(Again))
            {
                ++BadCombos;
            }
            if (Pattern.Action != EBuildAction::None)
            {
                if (Pattern.NumSteps != 0 || Pattern.TargetHeight != 1)
                {
                    ++BadCombos;
                }
                continue;
            }
            if (Pattern.NumSteps < 1 || Pattern.NumSteps > BuildPatternMaxSteps || Pattern.TargetHeight < 1 || Pattern.TargetHeight > 3)
            {
                ++BadCombos;
            }
            for (int32_t StepIndex = 0; StepIndex < Pattern.NumSteps; ++StepIndex)
            {
                const FBuildStep& Step = Pattern.Steps[StepIndex];
                if (Step.NumPieces < 1 || Step.NumPieces > BuildPatternMaxPieces || Step.PieceDelay < 0.04f || Step.PieceDelay > 0.14f)
                {
                    ++BadCombos;
                }
                for (int32_t PieceIndex = 0; PieceIndex < Step.NumPieces; ++PieceIndex)
                {
                    const FBuildPieceSpec& Piece = Step.Pieces[PieceIndex];
                    if (Piece.Forward < -1 || Piece.Forward > 3 || Piece.Right < -2 || Piece.Right > 2 || Piece.Level < 0 || Piece.Level > 4
                        || Piece.Orientation > 3)
                    {
                        ++BadCombos;
                    }
                    if (Piece.Kind == EBuildPieceKind::Cone && PieceIndex != Step.NumPieces - 1)
                    {
                        ++BadCombos;
                    }
                    for (int32_t Other = 0; Other < PieceIndex; ++Other)
                    {
                        const FBuildPieceSpec& Previous = Step.Pieces[Other];
                        if (Previous.Kind == Piece.Kind && Previous.Forward == Piece.Forward && Previous.Right == Piece.Right
                            && Previous.Level == Piece.Level && Previous.Orientation == Piece.Orientation)
                        {
                            ++BadCombos;
                        }
                    }
                }
            }
        }
        Check(BadCombos == 0, "15540 build combinations valid", __LINE__);
        Check(ComboIds.size() == static_cast<size_t>(BuildPatternComboCount), "15540 unique combinations", __LINE__);
        Check(RarityCounts[0] > 6000 && RarityCounts[1] > 1500 && RarityCounts[2] > 500, "common rare epic distribution", __LINE__);
        for (int32_t Kind = 0; Kind < BuildPatternKindCount; ++Kind)
        {
            Check(KindCounts[Kind] > 0, "every pattern kind exists in the library", __LINE__);
        }

        // Styles per bot: at least one box, one rush and one cone; action patterns kept; subsets and orders differ.
        std::set<uint64_t> StyleSignatures;
        int32_t DifferentDecisions = 0;
        EBuildPatternKind FirstDecision = EBuildPatternKind::SimpleWall;
        bool bHasFirstDecision = false;
        for (int32_t Bot = 0; Bot < 24; ++Bot)
        {
            const uint32_t Seed = BuildSeedForBot(Bot, MatchSeed);
            const FBuildStyle Style = BuildStyleForBot(Seed);
            Check(Style.PatternCount >= 8 && Style.PatternCount <= BuildStyleMaxPatterns, "style subset size", __LINE__);
            Check(StyleHasPattern(Style, EBuildPatternKind::RetreatBox) && StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp)
                && StyleHasPattern(Style, EBuildPatternKind::ConeOnSelf), "style keeps box rush and cone", __LINE__);
            Check(StyleHasPattern(Style, EBuildPatternKind::WallWindowEdit) && StyleHasPattern(Style, EBuildPatternKind::EnemyConeEdit)
                && StyleHasPattern(Style, EBuildPatternKind::EnemyRampEdit) && StyleHasPattern(Style, EBuildPatternKind::RestoreEditedWall)
                && StyleHasPattern(Style, EBuildPatternKind::RepairDamaged), "style keeps edit restore and repair", __LINE__);
            uint64_t StyleHash = 1469598103934665603ull;
            for (int32_t Slot = 0; Slot < Style.PatternCount; ++Slot)
            {
                Check(PatternKindOfCombo(Style.Combos[Slot]) == Style.Order[Slot], "style combo matches its kind", __LINE__);
                Check(PatternRarityOfCombo(Style.Combos[Slot]) == Style.Rarities[Slot], "style rarity matches its combo", __LINE__);
                StyleHash ^= static_cast<uint64_t>(Style.Combos[Slot]) + 0x9E3779B97F4A7C15ull + (StyleHash << 6) + (StyleHash >> 2);
            }
            StyleSignatures.insert(StyleHash);
            const FBuildPattern Pattern = BuildPatternForSeed(Seed, 0);
            Check(Pattern.Id == Style.Combos[0] && Pattern.Kind == Style.Order[0], "bot pattern comes from its style and seed", __LINE__);
            const FBuildPattern PatternAgain = BuildPatternForSeed(Seed, 0);
            Check(TestPatternSignature(Pattern) == TestPatternSignature(PatternAgain), "style pattern deterministic", __LINE__);

            FBuildFightSituation Situation;
            Situation.EnemyDistance = 1000.0f;
            Situation.bEnemyVisible = true;
            Situation.bHasWeapon = true;
            Situation.Health = 100.0f;
            Situation.Shield = 50.0f;
            Situation.Wood = 150;
            Situation.Materials = 150;
            const FBuildFightDecision Decision = ChooseBuildPattern(Situation, Style, Bot, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.55f);
            Check(Decision.bEngage && Decision.PatternIndex >= 0 && Decision.PatternIndex < Style.PatternCount && Decision.ComboIndex == Style.Combos[Decision.PatternIndex],
                "decision picks a style pattern", __LINE__);
            Check(StyleHasPattern(Style, Decision.Kind), "decision kind belongs to the bot style", __LINE__);
            if (!bHasFirstDecision)
            {
                FirstDecision = Decision.Kind;
                bHasFirstDecision = true;
            }
            else if (Decision.Kind != FirstDecision)
            {
                ++DifferentDecisions;
            }
        }
        Check(StyleSignatures.size() >= 20, "bots have different subsets and orders", __LINE__);
        Check(DifferentDecisions > 0, "bots choose different patterns in the same situation", __LINE__);

        // Choice by situation: action and critical rules pick the expected pattern.
        const FBuildStyle Style = BuildStyleForBot(SeedA);
        FBuildFightSituation Situation;
        Situation.EnemyDistance = 600.0f;
        Situation.bEnemyVisible = true;
        Situation.bHasWeapon = true;
        Situation.Shield = 50.0f;
        Situation.Wood = 150;
        Situation.Materials = 150;
        Check(!ChooseBuildPattern(Situation, Style, 0, EBuildPhase::None, 8, 4500.0f, 30, 25.0f, 0.12f, 0.55f).bEngage,
            "no build in none phase", __LINE__);
        FBuildFightSituation ActionSituation = Situation;
        ActionSituation.bEditedWallOpen = true;
        ActionSituation.bBeingShot = true;
        Check(ChooseBuildPattern(ActionSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.55f).Kind == EBuildPatternKind::RestoreEditedWall,
            "edited wall restored at once in defense", __LINE__);
        ActionSituation = Situation;
        ActionSituation.bEnemyConeBlocks = true;
        const EBuildPatternKind ExpectedConeCounter = StyleHasPattern(Style, EBuildPatternKind::AntiCone) ? EBuildPatternKind::AntiCone : EBuildPatternKind::EnemyConeEdit;
        Check(ChooseBuildPattern(ActionSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.55f).Kind == ExpectedConeCounter,
            "enemy cone counter chosen against a cone", __LINE__);
        ActionSituation = Situation;
        ActionSituation.bEnemyRampBlocks = true;
        const EBuildPatternKind ExpectedRampCounter = StyleHasPattern(Style, EBuildPatternKind::CounterRamp) ? EBuildPatternKind::CounterRamp : EBuildPatternKind::EnemyRampEdit;
        Check(ChooseBuildPattern(ActionSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.55f).Kind == ExpectedRampCounter,
            "enemy ramp counter chosen against a ramp", __LINE__);
        ActionSituation = Situation;
        ActionSituation.bEnemyWallBlocks = true;
        const EBuildPatternKind ExpectedBoxCounter = StyleHasPattern(Style, EBuildPatternKind::AntiBox) ? EBuildPatternKind::AntiBox : EBuildPatternKind::WallWindowEdit;
        Check(ChooseBuildPattern(ActionSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.55f).Kind == ExpectedBoxCounter,
            "enemy wall counter chosen against a closed box", __LINE__);
        ActionSituation.bEnemyRushing = true;
        ActionSituation.EnemyDistance = 900.0f;
        const EBuildPatternKind ExpectedTunnelCounter = StyleHasPattern(Style, EBuildPatternKind::AntiTunnel) ? EBuildPatternKind::AntiTunnel : EBuildPatternKind::WallWindowEdit;
        Check(ChooseBuildPattern(ActionSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.55f).Kind == ExpectedTunnelCounter,
            "enemy tunneling counter chosen against a rushing wall", __LINE__);
        ActionSituation = Situation;
        ActionSituation.bDamagedPieceNearby = true;
        ActionSituation.bBeingShot = true;
        Check(ChooseBuildPattern(ActionSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.55f).Kind == EBuildPatternKind::RepairDamaged,
            "repair chosen under fire", __LINE__);
        FBuildFightSituation BoxSituation = Situation;
        BoxSituation.Health = 35.0f;
        BoxSituation.Shield = 0.0f;
        BoxSituation.bBeingShot = true;
        const FBuildFightDecision BoxDecision = ChooseBuildPattern(BoxSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 40.0f, 0.12f, 0.0f);
        Check(BoxDecision.bEngage && BoxDecision.Kind == EBuildPatternKind::RetreatBox, "box at 40 health or no shield", __LINE__);
        Check(BoxDecision.MaterialKind >= 0 && BoxDecision.MaterialKind <= 2, "box picks a payable material", __LINE__);
        FBuildFightSituation NoShieldSituation = Situation;
        NoShieldSituation.Health = 90.0f;
        NoShieldSituation.Shield = 0.0f;
        NoShieldSituation.bBeingShot = true;
        Check(ChooseBuildPattern(NoShieldSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.0f).Kind == EBuildPatternKind::RetreatBox,
            "box without shield", __LINE__);
        FBuildFightSituation RushSituation = Situation;
        RushSituation.EnemyDistance = 900.0f;
        RushSituation.bShotgunRush = true;
        RushSituation.HeldWeapon = EHeldWeapon::Shotgun;
        RushSituation.Materials = 60;
        RushSituation.Wood = 60;
        const FBuildFightDecision RushDecision = ChooseBuildPattern(RushSituation, Style, 0, EBuildPhase::None, 8, 4500.0f, 30, 25.0f, 0.12f, 0.2f);
        Check(RushDecision.bEngage && RushDecision.Kind == EBuildPatternKind::RushRampWallRamp, "shotgun rush builds ramps even outside the phase", __LINE__);
        RushSituation.bShotgunRush = false;
        RushSituation.HeldWeapon = EHeldWeapon::Rifle;
        Check(!ChooseBuildPattern(RushSituation, Style, 0, EBuildPhase::None, 8, 4500.0f, 30, 25.0f, 0.12f, 0.2f).bEngage,
            "no build fight outside the phase without a shotgun rush", __LINE__);
        FBuildFightSituation HighSituation = Situation;
        HighSituation.EnemyDistance = 1400.0f;
        HighSituation.HeightDelta = 420.0f;
        HighSituation.bEnemyAbove = true;
        const FBuildFightDecision HighDecision = ChooseBuildPattern(HighSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.5f);
        Check(HighDecision.bEngage && StyleHasPattern(Style, HighDecision.Kind), "enemy above picks a tower or ceiling style pattern", __LINE__);
        FBuildFightSituation NearSituation = Situation;
        NearSituation.EnemyDistance = 200.0f;
        const FBuildFightDecision NearDecision = ChooseBuildPattern(NearSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.5f);
        Check(NearDecision.bEngage && StyleHasPattern(Style, NearDecision.Kind), "contact picks a cone or blocking style pattern", __LINE__);
        FBuildFightSituation MaterialSituation = Situation;
        MaterialSituation.Health = 100.0f;
        MaterialSituation.Shield = 100.0f;
        MaterialSituation.Wood = 20;
        MaterialSituation.Stone = 100;
        MaterialSituation.Materials = 120;
        const FBuildFightDecision MaterialDecision = ChooseBuildPattern(MaterialSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.5f);
        Check(MaterialDecision.bEngage && MaterialDecision.MaterialKind == 1, "short wood switches to stone", __LINE__);
        MaterialSituation.Wood = 0;
        MaterialSituation.Stone = 0;
        MaterialSituation.Metal = 0;
        MaterialSituation.Materials = 0;
        Check(!ChooseBuildPattern(MaterialSituation, Style, 0, EBuildPhase::Full, 8, 4500.0f, 30, 25.0f, 0.12f, 0.5f).bEngage,
            "no pattern without payable material", __LINE__);
        (void)FirstDecision;
    }

    void TestBuildFightCombat()
    {
        using namespace CustomBots;
        Check(static_cast<int32_t>(EBuildFightMode::Count) == 7, "buildfight mode count", __LINE__);
        Check(std::wstring(BuildFightModeName(EBuildFightMode::Rush)) == L"rush", "buildfight rush name", __LINE__);
        Check(std::wstring(BuildFightModeName(EBuildFightMode::Defense)) == L"defense", "buildfight defense name", __LINE__);
        Check(std::wstring(BuildFightModeName(EBuildFightMode::Height)) == L"height", "buildfight height name", __LINE__);
        Check(std::wstring(BuildFightModeName(EBuildFightMode::Edit)) == L"edit", "buildfight edit name", __LINE__);
        Check(std::wstring(BuildFightModeName(EBuildFightMode::Repair)) == L"repair", "buildfight repair name", __LINE__);
        Check(std::wstring(BuildFightModeName(EBuildFightMode::Fallback)) == L"fallback", "buildfight fallback name", __LINE__);
        Check(std::wstring(BuildFightModeName(EBuildFightMode::None)) == L"none", "buildfight none name", __LINE__);
        const FBuildStyle Style = BuildStyleForBot(BuildSeedForBot(3, 0x2E70000u));
        Check(StyleHasPattern(Style, EBuildPatternKind::RetreatBox) && StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp)
            && StyleHasPattern(Style, EBuildPatternKind::ConeOnSelf) && StyleHasPattern(Style, EBuildPatternKind::RestoreEditedWall)
            && StyleHasPattern(Style, EBuildPatternKind::RepairDamaged) && StyleHasPattern(Style, EBuildPatternKind::EnemyConeEdit)
            && StyleHasPattern(Style, EBuildPatternKind::EnemyRampEdit) && StyleHasPattern(Style, EBuildPatternKind::WallWindowEdit),
            "style keeps the mandatory buildfight patterns", __LINE__);
        FBuildStyle BoxStyle = Style;
        FBuildStyle RushStyle = Style;
        FBuildStyle ConeEditStyle = Style;
        {
            bool bHaveBox = false;
            bool bHaveRush = false;
            bool bHaveConeEdit = false;
            for (int32_t Lane = 0; Lane < 64; ++Lane)
            {
                const FBuildStyle Candidate = BuildStyleForBot(BuildSeedForBot(Lane, 0x2E80000u));
                const EBuildStyleRole Role = BuildStyleRole(Candidate);
                if (Role == EBuildStyleRole::Box && !bHaveBox)
                {
                    BoxStyle = Candidate;
                    bHaveBox = true;
                }
                else if (Role == EBuildStyleRole::Rush && !bHaveRush)
                {
                    RushStyle = Candidate;
                    bHaveRush = true;
                }
                else if (Role == EBuildStyleRole::ConeEdit && !bHaveConeEdit)
                {
                    ConeEditStyle = Candidate;
                    bHaveConeEdit = true;
                }
                if (bHaveBox && bHaveRush && bHaveConeEdit)
                {
                    break;
                }
            }
            Check(bHaveBox && bHaveRush && bHaveConeEdit, "style roles cover box, rush and cone-edit", __LINE__);
        }

        FBuildFightSituation Situation;
        Situation.EnemyDistance = 1200.0f;
        Situation.bEnemyVisible = true;
        Situation.bHasWeapon = true;
        Situation.Health = 100.0f;
        Situation.Shield = 50.0f;
        Situation.Wood = 200;
        Situation.Materials = 200;
        Situation.HeldWeapon = EHeldWeapon::Rifle;
        FBuildFightCombatState Combat;

        // Rifle at range: ramp and shoot from high; the shot spacing is due before the first shot.
        FBuildFightLoopDecision Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Height, "rifle at range takes height", __LINE__);
        Check(Loop.bShoot && Loop.bStrafe && Loop.bTakeHeight && Loop.bBuildPiece, "height loop shoots, strafes and builds", __LINE__);
        const bool bRampPattern = Loop.Pattern == EBuildPatternKind::RampUp || Loop.Pattern == EBuildPatternKind::DefensiveTower
            || Loop.Pattern == EBuildPatternKind::RampToEnemy || Loop.Pattern == EBuildPatternKind::RushRampWallRamp;
        Check(bRampPattern, "height loop picks a ramp pattern", __LINE__);
        const float RifleStrafe = Loop.StrafeInterval;
        const float RifleSpacing = Loop.ShotSpacing;
        Check(RifleStrafe <= 0.40f && Loop.MaxActionGap <= 0.40f, "rifle loop delays stay under 0.4 s", __LINE__);

        // Shot spacing guards the trigger only: construction starts right after a shot, never delayed by the spacing.
        Combat.TimeSinceLastShot = 0.02f;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(!Loop.bShoot && Loop.bBuildPiece, "shot spacing holds fire without delaying construction", __LINE__);
        Combat.TimeSinceLastShot = RifleSpacing + 0.01f;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.bShoot && Loop.bBuildPiece, "construction and fire both run after the shot spacing", __LINE__);
        Check(RifleSpacing > 0.10f && RifleSpacing <= 0.24f, "rifle shot spacing within its bounds", __LINE__);

        // Shotgun contact: cone on the enemy or self before the shot, then rush and jump.
        Combat = FBuildFightCombatState();
        Situation.HeldWeapon = EHeldWeapon::Shotgun;
        Situation.EnemyDistance = 200.0f;
        Combat.TimeSinceLastShot = 0.0f;
        Combat.bContactConePlaced = false;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Rush, "shotgun contact is a rush", __LINE__);
        Check(Loop.bConeRequired && Loop.bBuildPiece && !Loop.bShoot, "contact cone goes up before the shot", __LINE__);
        Check(Loop.Pattern == EBuildPatternKind::ConeOnEnemy || Loop.Pattern == EBuildPatternKind::ConeOnSelf, "contact cone pattern", __LINE__);
        Check(Loop.bJump && Loop.bStrafe && Loop.StrafeInterval < RifleStrafe, "shotgun rush jumps, strafes faster than rifle", __LINE__);
        Combat.bContactConePlaced = true;
        Combat.TimeSinceLastShot = 0.15f;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.bShoot && !Loop.bConeRequired && Loop.StrafeInterval <= 0.40f, "shotgun fires after the contact cone", __LINE__);

        // Defense under fire: 40 HP or no shield boxes up, jumps and strafes; 41 HP with shield and no hit is not critical.
        Combat = FBuildFightCombatState();
        Situation.HeldWeapon = EHeldWeapon::Rifle;
        Situation.EnemyDistance = 800.0f;
        Situation.Health = 40.0f;
        Situation.bBeingShot = true;
        Situation.bHasHealItem = true;
        Combat.bSameAttacker = true;
        Combat.TimeSinceDamage = 0.2f;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Defense, "40 health under fire defends", __LINE__);
        Check(Loop.bStrafe && Loop.bJump && Loop.bBuildPiece, "defense moves, jumps and builds a wall or ramp", __LINE__);
        Check(Loop.Pattern == EBuildPatternKind::RetreatBox, "critical defense boxes up", __LINE__);
        Check(Loop.bShoot, "defense still returns fire when visible", __LINE__);
        Situation.Health = 100.0f;
        Situation.Shield = 0.0f;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Defense, "no shield under fire defends", __LINE__);
        Situation.Shield = 50.0f;
        Situation.bBeingShot = false;
        Combat.bSameAttacker = false;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode != EBuildFightMode::Defense, "full health and shield out of fire is not defense", __LINE__);

        // Damaged piece under fire: repair first, keep firing.
        Combat = FBuildFightCombatState();
        Situation.bBeingShot = true;
        Combat.bDamagedPieceNearby = true;
        Combat.TimeSinceDamage = 0.1f;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Repair && Loop.bRepair && Loop.Pattern == EBuildPatternKind::RepairDamaged, "damaged piece under fire is repaired", __LINE__);
        Check(Loop.bShoot && Loop.bStrafe, "repair keeps firing and moving", __LINE__);

        // Edit to shoot: own wall opens a window; a shot through it triggers the restore at once.
        Combat = FBuildFightCombatState();
        Situation.bBeingShot = true;
        Situation.bEnemyVisible = false;
        Combat.bOwnWallBlocks = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Edit && Loop.bEdit && Loop.Pattern == EBuildPatternKind::WallWindowEdit, "own wall opens a firing window", __LINE__);
        Check(!Loop.bShoot && Loop.bStrafe, "edited window fires once the line returns and keeps moving", __LINE__);
        Combat.bEditedPieceOpen = true;
        Combat.bShotSinceEdit = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Edit && Loop.bRestore && Loop.Pattern == EBuildPatternKind::RestoreEditedWall, "edited wall goes back after the shot", __LINE__);
        Check(!Loop.bShoot && Loop.bStrafe, "restore closes the window without firing through it", __LINE__);
        // Own cone: the cone opens a window before the shot and goes back solid after it.
        Combat = FBuildFightCombatState();
        Situation = FBuildFightSituation();
        Situation.EnemyDistance = 800.0f;
        Situation.bEnemyVisible = true;
        Situation.bHasWeapon = true;
        Situation.Health = 100.0f;
        Situation.Shield = 50.0f;
        Situation.Wood = 200;
        Situation.Materials = 200;
        Situation.HeldWeapon = EHeldWeapon::Rifle;
        Situation.bBeingShot = true;
        Situation.bEnemyVisible = false;
        Combat.bOwnConeBlocks = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Edit && Loop.bEdit && Loop.bEditOwnCone && !Loop.bBreakEnemyPiece, "own cone opens a firing window", __LINE__);
        Check(!Loop.bShoot, "own cone edit waits for the line to open", __LINE__);
        Combat.bEditedPieceOpen = true;
        Combat.bShotSinceEdit = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Edit && Loop.bRestore, "own edited cone goes back after the shot", __LINE__);

        // Anti-rush: an enemy ramp, cone or wall is edited to break the rush instead of backing off.
        Combat = FBuildFightCombatState();
        Situation.bEnemyVisible = true;
        Situation.bBeingShot = true;
        Situation.EnemyDistance = 600.0f;
        Combat.bEnemyRushing = true;
        Combat.bEnemyPieceBlocks = true;
        Situation.bEnemyRampBlocks = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        if (StyleHasPattern(Style, EBuildPatternKind::CounterRamp))
        {
            Check(Loop.Mode == EBuildFightMode::Height && Loop.bBuildPiece && !Loop.bEdit && Loop.Pattern == EBuildPatternKind::CounterRamp,
                "enemy rush ramp: counter-ramp retakes the height", __LINE__);
        }
        else
        {
            Check(Loop.Mode == EBuildFightMode::Edit && Loop.bBreakEnemyPiece && Loop.Pattern == EBuildPatternKind::EnemyRampEdit, "enemy rush ramp is edited", __LINE__);
        }
        Situation.bEnemyRampBlocks = false;
        Situation.bEnemyConeBlocks = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        const EBuildPatternKind ConeCounter = StyleHasPattern(Style, EBuildPatternKind::AntiCone) ? EBuildPatternKind::AntiCone : EBuildPatternKind::EnemyConeEdit;
        Check(Loop.Mode == EBuildFightMode::Edit && Loop.bBreakEnemyPiece && Loop.Pattern == ConeCounter, "enemy rush cone is edited or broken before firing", __LINE__);
        Situation.bEnemyConeBlocks = false;
        Situation.bEnemyWallBlocks = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        if (StyleHasPattern(Style, EBuildPatternKind::AntiTunnel))
        {
            Check(Loop.Mode == EBuildFightMode::Rush && Loop.bBuildPiece && !Loop.bEdit && Loop.Pattern == EBuildPatternKind::AntiTunnel,
                "enemy rush wall: anti-tunnel cuts the tunnel", __LINE__);
        }
        else
        {
            Check(Loop.bBreakEnemyPiece && Loop.Pattern == EBuildPatternKind::WallWindowEdit, "enemy rush wall is edited", __LINE__);
        }

        // Indoors or under a roof: walls, ceilings and cones instead of ramps; height is capped.
        Combat = FBuildFightCombatState();
        Situation = FBuildFightSituation();
        Situation.EnemyDistance = 1200.0f;
        Situation.bEnemyVisible = true;
        Situation.bHasWeapon = true;
        Situation.Health = 100.0f;
        Situation.Shield = 50.0f;
        Situation.Wood = 200;
        Situation.Materials = 200;
        Situation.HeldWeapon = EHeldWeapon::Rifle;
        Situation.bIndoors = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode != EBuildFightMode::Height && !Loop.bTakeHeight, "indoors never takes height with a ramp", __LINE__);
        Check(Loop.bBuildPiece && Loop.Pattern != EBuildPatternKind::RampUp && Loop.Pattern != EBuildPatternKind::RampToEnemy
            && Loop.Pattern != EBuildPatternKind::RushRampWallRamp && Loop.Pattern != EBuildPatternKind::WallRamp,
            "indoors uses a wall, a ceiling or a cone", __LINE__);
        Situation.bIndoors = false;
        Combat.bUnderRoof = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode != EBuildFightMode::Height && !Loop.bTakeHeight, "under a roof never takes height with a ramp", __LINE__);
        Combat = FBuildFightCombatState();
        Combat.RushLevel = MaxBuildHeightLevels;
        Situation.HeldWeapon = EHeldWeapon::Shotgun;
        Situation.EnemyDistance = 400.0f;
        Situation.bShotgunRush = true;
        Situation.RecentDamage = 50.0f;
        Combat.bContactConePlaced = true;
        Combat.TimeSinceLastShot = 1.0f;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Rush && !Loop.bTakeHeight && Loop.bDescend && !Loop.bHoldHeight, "rush at the height cap descends under real pressure", __LINE__);

        // No material: fallback that only shoots, strafes and jumps, with no piece; no shot without line of sight or through an ally.
        Combat = FBuildFightCombatState();
        Situation = FBuildFightSituation();
        Situation.EnemyDistance = 1400.0f;
        Situation.bEnemyVisible = true;
        Situation.bHasWeapon = true;
        Situation.Health = 100.0f;
        Situation.Shield = 50.0f;
        Situation.HeldWeapon = EHeldWeapon::Rifle;
        Combat.TimeSinceLastShot = 1.0f;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Fallback && Loop.bShoot && Loop.bStrafe && !Loop.bBuildPiece, "no material falls back to a moving gunfight", __LINE__);
        Combat.bAllyInLine = true;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(!Loop.bShoot, "no shot through an ally", __LINE__);
        Combat.bAllyInLine = false;
        Situation.bEnemyVisible = false;
        Situation.Health = 30.0f;
        Situation.bBeingShot = true;
        Situation.bHasHealItem = true;
        Situation.Wood = 200;
        Situation.Materials = 200;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::Defense && !Loop.bShoot, "no shot without line of sight", __LINE__);
        Situation.HeldWeapon = EHeldWeapon::None;
        Situation.bHasWeapon = false;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(!Loop.bShoot, "no shot without a weapon", __LINE__);
        Combat = FBuildFightCombatState();
        Situation = FBuildFightSituation();
        Situation.EnemyDistance = 6000.0f;
        Situation.bEnemyVisible = true;
        Situation.bHasWeapon = true;
        Situation.Health = 100.0f;
        Situation.Wood = 200;
        Situation.Materials = 200;
        Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
        Check(Loop.Mode == EBuildFightMode::None && !Loop.bShoot && !Loop.bBuildPiece, "out of trigger reach is idle", __LINE__);
        Check(ChooseBuildFightMode(Situation, Combat, Style, 25.0f, 4500.0f) == EBuildFightMode::None, "out of trigger mode is none", __LINE__);

        // Full chain: contact cone, shot, hit, defensive wall, edit, restore, anti-rush.
        {
            FBuildFightSituation Chain;
            Chain.EnemyDistance = 250.0f;
            Chain.bEnemyVisible = true;
            Chain.bHasWeapon = true;
            Chain.Health = 100.0f;
            Chain.Shield = 50.0f;
            Chain.Wood = 200;
            Chain.Materials = 200;
            Chain.HeldWeapon = EHeldWeapon::Shotgun;
            FBuildFightCombatState Mem;
            FBuildFightLoopDecision Step = ChooseBuildFightLoop(Chain, Mem, Style, 25.0f, 4500.0f);
            Check(Step.Mode == EBuildFightMode::Rush && Step.bConeRequired && !Step.bShoot, "chain: cone before the shot", __LINE__);
            Mem.bContactConePlaced = true;
            Mem.TimeSinceLastShot = 0.2f;
            Step = ChooseBuildFightLoop(Chain, Mem, Style, 25.0f, 4500.0f);
            Check(Step.Mode == EBuildFightMode::Rush && Step.bShoot && Step.bJump, "chain: rush and fire", __LINE__);
            Chain.Health = 35.0f;
            Chain.Shield = 0.0f;
            Chain.bBeingShot = true;
            Chain.bHasHealItem = true;
            Chain.EnemyDistance = 700.0f;
            Mem.bSameAttacker = true;
            Mem.TimeSinceDamage = 0.15f;
            Step = ChooseBuildFightLoop(Chain, Mem, Style, 25.0f, 4500.0f);
            Check(Step.Mode == EBuildFightMode::Defense && Step.bBuildPiece && Step.bJump && Step.bStrafe, "chain: wall up under fire", __LINE__);
            Mem.bOwnWallBlocks = true;
            Chain.bEnemyVisible = false;
            Step = ChooseBuildFightLoop(Chain, Mem, Style, 25.0f, 4500.0f);
            Check(Step.Mode == EBuildFightMode::Edit && Step.bEdit && Step.Pattern == EBuildPatternKind::WallWindowEdit, "chain: window edit", __LINE__);
            Mem.bEditedPieceOpen = true;
            Mem.bShotSinceEdit = true;
            Step = ChooseBuildFightLoop(Chain, Mem, Style, 25.0f, 4500.0f);
            Check(Step.Mode == EBuildFightMode::Edit && Step.bRestore, "chain: restore after the shot", __LINE__);
            Mem = FBuildFightCombatState();
            Mem.bContactConePlaced = true;
            Mem.bEnemyRushing = true;
            Mem.bEnemyPieceBlocks = true;
            Chain.bEnemyVisible = true;
            Chain.bEnemyRampBlocks = true;
            Step = ChooseBuildFightLoop(Chain, Mem, Style, 25.0f, 4500.0f);
            Check(Step.Mode == EBuildFightMode::Edit && Step.bBreakEnemyPiece && Step.Pattern == EBuildPatternKind::EnemyRampEdit, "chain: enemy ramp broken", __LINE__);
        }
    }

    void TestBuildFightHardening()
    {
        using namespace CustomBots;
        // Height cap helper: levels 0 to MaxBuildHeightLevels - 1 only, and never beyond maxRampFloors.
        Check(CanPlaceAtBuildLevel(0, 3) && CanPlaceAtBuildLevel(2, 3), "build levels 0 and 2 allowed under 3 floors", __LINE__);
        Check(!CanPlaceAtBuildLevel(3, 3) && !CanPlaceAtBuildLevel(-1, 3), "level 3 and negative levels refused", __LINE__);
        Check(CanPlaceAtBuildLevel(0, 1) && !CanPlaceAtBuildLevel(1, 1), "one floor cap refuses level 1", __LINE__);
        Check(static_cast<int32_t>(EBuildStyleRole::Count) == 3, "style role count", __LINE__);
        Check(std::wstring(BuildStyleRoleName(EBuildStyleRole::Box)) == L"box" && std::wstring(BuildStyleRoleName(EBuildStyleRole::Rush)) == L"rush"
            && std::wstring(BuildStyleRoleName(EBuildStyleRole::ConeEdit)) == L"cone-edit", "style role names", __LINE__);
        FBuildStyle BoxStyle;
        FBuildStyle RushStyle;
        FBuildStyle ConeStyle;
        bool bHaveBox = false;
        bool bHaveRush = false;
        bool bHaveCone = false;
        int32_t RoleHits[3] = {};
        for (int32_t Lane = 0; Lane < 64; ++Lane)
        {
            const FBuildStyle Candidate = BuildStyleForBot(BuildSeedForBot(Lane, 0x2E90000u));
            const EBuildStyleRole Role = BuildStyleRole(Candidate);
            ++RoleHits[static_cast<int32_t>(Role)];
            if (Role == EBuildStyleRole::Box && !bHaveBox)
            {
                BoxStyle = Candidate;
                bHaveBox = true;
            }
            else if (Role == EBuildStyleRole::Rush && !bHaveRush)
            {
                RushStyle = Candidate;
                bHaveRush = true;
            }
            else if (Role == EBuildStyleRole::ConeEdit && !bHaveCone)
            {
                ConeStyle = Candidate;
                bHaveCone = true;
            }
        }
        Check(bHaveBox && bHaveRush && bHaveCone && RoleHits[0] > 0 && RoleHits[1] > 0 && RoleHits[2] > 0, "styles cover the three combat roles", __LINE__);
        Check(StyleHasPattern(BoxStyle, EBuildPatternKind::RetreatBox) && StyleHasPattern(RushStyle, EBuildPatternKind::RushRampWallRamp)
            && StyleHasPattern(ConeStyle, EBuildPatternKind::ConeOnSelf), "each role style keeps its mandatory pattern", __LINE__);
        Check(NextBuildStyleSlot(BoxStyle, FindStylePattern(BoxStyle, EBuildPatternKind::RetreatBox), false) >= 0, "next style slot wraps", __LINE__);
        {
            const int32_t StartSlot = FindStylePattern(RushStyle, EBuildPatternKind::RushRampWallRamp);
            const int32_t NextSlot = NextBuildStyleSlot(RushStyle, StartSlot, false);
            Check(NextSlot >= 0 && NextSlot != StartSlot, "next style slot changes pattern", __LINE__);
            const EBuildPatternKind NextKind = RushStyle.Order[NextSlot];
            Check(IsPiecePatternKind(NextKind), "next style slot is a piece pattern", __LINE__);
            const int32_t SkipBoxSlot = NextBuildStyleSlot(BoxStyle, FindStylePattern(BoxStyle, EBuildPatternKind::RetreatBox), true);
            Check(SkipBoxSlot >= 0 && BoxStyle.Order[SkipBoxSlot] != EBuildPatternKind::RetreatBox, "next style slot skips the box on cooldown", __LINE__);
        }

        // Same situation under fire, three styles: three different piece patterns, all firing and building.
        FBuildFightSituation Shared;
        Shared.EnemyDistance = 800.0f;
        Shared.bEnemyVisible = true;
        Shared.bHasWeapon = true;
        Shared.Health = 80.0f;
        Shared.Shield = 50.0f;
        Shared.Wood = 200;
        Shared.Materials = 200;
        Shared.HeldWeapon = EHeldWeapon::Rifle;
        Shared.bBeingShot = true;
        FBuildFightCombatState SharedMemory;
        SharedMemory.bSameAttacker = true;
        SharedMemory.TimeSinceDamage = 0.1f;
        SharedMemory.TimeSinceLastShot = 1.0f;
        const FBuildFightLoopDecision BoxLoop = ChooseBuildFightLoop(Shared, SharedMemory, BoxStyle, 25.0f, 4500.0f);
        const FBuildFightLoopDecision RushLoop = ChooseBuildFightLoop(Shared, SharedMemory, RushStyle, 25.0f, 4500.0f);
        const FBuildFightLoopDecision ConeLoop = ChooseBuildFightLoop(Shared, SharedMemory, ConeStyle, 25.0f, 4500.0f);
        Check(BoxLoop.Mode == EBuildFightMode::Defense && BoxLoop.Pattern == EBuildPatternKind::RetreatBox && BoxLoop.bBuildPiece && BoxLoop.bShoot,
            "box style defends and fires from its box", __LINE__);
        Check(RushLoop.Mode == EBuildFightMode::Defense && RushLoop.Pattern == EBuildPatternKind::RushRampWallRamp && RushLoop.bBuildPiece && RushLoop.bShoot,
            "rush style answers fire with a rush ramp", __LINE__);
        Check(ConeLoop.Mode == EBuildFightMode::Defense && ConeLoop.Pattern == EBuildPatternKind::ConeOnSelf && ConeLoop.bBuildPiece && ConeLoop.bShoot,
            "cone/edit style answers fire with a cone and contact", __LINE__);
        Check(BoxLoop.Pattern != RushLoop.Pattern && RushLoop.Pattern != ConeLoop.Pattern && BoxLoop.Pattern != ConeLoop.Pattern,
            "three styles choose three different patterns in the same situation", __LINE__);

        // Rush style: climbs with the shotgun (height), then descends at contact to finish with the shotgun.
        FBuildFightSituation Climb;
        Climb.EnemyDistance = 800.0f;
        Climb.bEnemyVisible = true;
        Climb.bHasWeapon = true;
        Climb.Health = 100.0f;
        Climb.Shield = 50.0f;
        Climb.Wood = 200;
        Climb.Materials = 200;
        Climb.HeldWeapon = EHeldWeapon::Shotgun;
        Climb.bShotgunRush = true;
        FBuildFightCombatState ClimbMemory;
        ClimbMemory.TimeSinceLastShot = 1.0f;
        FBuildFightLoopDecision ClimbLoop = ChooseBuildFightLoop(Climb, ClimbMemory, RushStyle, 25.0f, 4500.0f);
        Check(ClimbLoop.Mode == EBuildFightMode::Height && ClimbLoop.Pattern == EBuildPatternKind::RushRampWallRamp && ClimbLoop.bTakeHeight,
            "rush style climbs before the shotgun finish", __LINE__);
        Climb.EnemyDistance = 300.0f;
        Climb.RecentDamage = 45.0f;
        ClimbMemory.bContactConePlaced = true;
        ClimbMemory.RushLevel = MaxBuildHeightLevels;
        ClimbLoop = ChooseBuildFightLoop(Climb, ClimbMemory, RushStyle, 25.0f, 4500.0f);
        Check(ClimbLoop.Mode == EBuildFightMode::Rush && ClimbLoop.bDescend && !ClimbLoop.bHoldHeight && !ClimbLoop.bTakeHeight && !ClimbLoop.bBuildPiece && ClimbLoop.bShoot,
            "rush style finishes at contact with the shotgun under real pressure", __LINE__);

        // Cone/edit style: plays contact at close range and finishes with the cone and the weapon, no new ramp.
        FBuildFightSituation Close;
        Close.EnemyDistance = 600.0f;
        Close.bEnemyVisible = true;
        Close.bHasWeapon = true;
        Close.Health = 100.0f;
        Close.Shield = 50.0f;
        Close.Wood = 200;
        Close.Materials = 200;
        Close.HeldWeapon = EHeldWeapon::Rifle;
        FBuildFightCombatState CloseMemory;
        CloseMemory.TimeSinceLastShot = 1.0f;
        FBuildFightLoopDecision CloseLoop = ChooseBuildFightLoop(Close, CloseMemory, ConeStyle, 25.0f, 4500.0f);
        Check(CloseLoop.Mode == EBuildFightMode::Rush, "cone/edit style chooses contact at close range", __LINE__);
        Close.EnemyDistance = 250.0f;
        Close.HeldWeapon = EHeldWeapon::Shotgun;
        CloseMemory.bContactConePlaced = true;
        CloseLoop = ChooseBuildFightLoop(Close, CloseMemory, ConeStyle, 25.0f, 4500.0f);
        Check(CloseLoop.Mode == EBuildFightMode::Rush && !CloseLoop.bBuildPiece && CloseLoop.bShoot
            && (CloseLoop.Pattern == EBuildPatternKind::ConeOnEnemy || CloseLoop.Pattern == EBuildPatternKind::ConeOnSelf),
            "cone/edit style finishes contact with the cone and the weapon", __LINE__);

        // Low health or no shield in a buildfight: the bot boxes, holds a heal item and shoots; it returns to combat after.
        FBuildFightSituation Heal;
        Heal.EnemyDistance = 700.0f;
        Heal.bEnemyVisible = true;
        Heal.bHasWeapon = true;
        Heal.Health = 40.0f;
        Heal.Shield = 0.0f;
        Heal.Wood = 200;
        Heal.Materials = 200;
        Heal.HeldWeapon = EHeldWeapon::Rifle;
        Heal.bBeingShot = true;
        Heal.bHasHealItem = true;
        FBuildFightCombatState HealMemory;
        HealMemory.bSameAttacker = true;
        HealMemory.TimeSinceDamage = 0.1f;
        HealMemory.TimeSinceLastShot = 1.0f;
        const FBuildStyle AllStyles[3] = { BoxStyle, RushStyle, ConeStyle };
        for (const FBuildStyle& Candidate : AllStyles)
        {
            const FBuildFightLoopDecision HealLoop = ChooseBuildFightLoop(Heal, HealMemory, Candidate, 25.0f, 4500.0f);
            Check(HealLoop.Mode == EBuildFightMode::Defense && HealLoop.Pattern == EBuildPatternKind::RetreatBox && HealLoop.bHeal
                && HealLoop.bBuildPiece && HealLoop.bShoot, "40 health with heal and wood boxes, heals and keeps firing", __LINE__);
        }
        Heal.Health = 100.0f;
        Heal.Shield = 0.0f;
        FBuildFightLoopDecision NoShieldLoop = ChooseBuildFightLoop(Heal, HealMemory, ConeStyle, 25.0f, 4500.0f);
        Check(NoShieldLoop.Mode == EBuildFightMode::Defense && NoShieldLoop.Pattern == EBuildPatternKind::RetreatBox && NoShieldLoop.bHeal && NoShieldLoop.bBuildPiece,
            "no shield boxes and heals even at full health", __LINE__);
        Heal.Health = 80.0f;
        Heal.Shield = 50.0f;
        Heal.bBeingShot = false;
        FBuildFightCombatState AfterHeal;
        AfterHeal.TimeSinceLastShot = 1.0f;
        const FBuildFightLoopDecision AfterLoop = ChooseBuildFightLoop(Heal, AfterHeal, ConeStyle, 25.0f, 4500.0f);
        Check(AfterLoop.Mode != EBuildFightMode::None && AfterLoop.Mode != EBuildFightMode::Defense && !AfterLoop.bHeal && AfterLoop.bShoot,
            "after the heal the bot returns to the fight at range", __LINE__);
        Heal.Health = 40.0f;
        Heal.Shield = 0.0f;
        Heal.bBeingShot = true;
        Heal.bHasHealItem = false;
        const FBuildFightLoopDecision NoHealLoop = ChooseBuildFightLoop(Heal, HealMemory, BoxStyle, 25.0f, 4500.0f);
        Check(NoHealLoop.Mode == EBuildFightMode::None && NoHealLoop.bDisengage && NoHealLoop.ExitReason == EBuildFightExitReason::LowHealth
            && !NoHealLoop.bHeal && !NoHealLoop.bBuildPiece && !NoHealLoop.bShoot,
            "low health without a heal exits the exchange cleanly", __LINE__);

        // End of exchange: enemy dead, fled or out of reach stops every action and every piece.
        FBuildFightSituation Over;
        Over.EnemyDistance = 6000.0f;
        Over.bEnemyVisible = false;
        Over.bHasWeapon = true;
        Over.Health = 100.0f;
        Over.Shield = 50.0f;
        Over.Wood = 200;
        Over.Materials = 200;
        FBuildFightCombatState OverMemory;
        OverMemory.TimeSinceLastShot = 1.0f;
        const auto IsIdleLoop = [](const FBuildFightLoopDecision& Idle)
        {
            return Idle.Mode == EBuildFightMode::None && !Idle.bShoot && !Idle.bBuildPiece && !Idle.bEdit && !Idle.bRestore && !Idle.bRepair
                && !Idle.bStrafe && !Idle.bJump && !Idle.bHeal && !Idle.bConeRequired && !Idle.bTakeHeight && !Idle.bDescend;
        };
        Check(IsIdleLoop(ChooseBuildFightLoop(Over, OverMemory, BoxStyle, 25.0f, 4500.0f)), "dead or hidden enemy far away stops buildfight", __LINE__);
        Over.bEnemyVisible = true;
        Check(IsIdleLoop(ChooseBuildFightLoop(Over, OverMemory, RushStyle, 25.0f, 4500.0f)), "enemy out of reach stops buildfight", __LINE__);
        Over.EnemyDistance = 250.0f;
        FBuildFightCombatState OverCone;
        OverCone.TimeSinceLastShot = 1.0f;
        OverCone.bContactConePlaced = true;
        Over.bEnemyVisible = true;
        Over.HeldWeapon = EHeldWeapon::Shotgun;
        Check(!IsIdleLoop(ChooseBuildFightLoop(Over, OverCone, BoxStyle, 25.0f, 4500.0f)), "in-reach enemy keeps the buildfight active", __LINE__);

        // Every weapon: all delays stay under 0.4 s and the shot spacing is defined.
        for (const EHeldWeapon Weapon : { EHeldWeapon::Shotgun, EHeldWeapon::Rifle, EHeldWeapon::Sniper, EHeldWeapon::None })
        {
            FBuildFightSituation Timing;
            Timing.EnemyDistance = 800.0f;
            Timing.bEnemyVisible = true;
            Timing.bHasWeapon = true;
            Timing.Health = 100.0f;
            Timing.Shield = 50.0f;
            Timing.Wood = 200;
            Timing.Materials = 200;
            Timing.HeldWeapon = Weapon;
            FBuildFightCombatState TimingMemory;
            TimingMemory.TimeSinceLastShot = 1.0f;
            const FBuildFightLoopDecision TimingLoop = ChooseBuildFightLoop(Timing, TimingMemory, BoxStyle, 25.0f, 4500.0f);
            Check(TimingLoop.MaxActionGap <= 0.40f && TimingLoop.StrafeInterval <= 0.40f && TimingLoop.ThinkDelay <= 0.40f,
                "buildfight delays stay under 0.4 s", __LINE__);
            Check(TimingLoop.ShotSpacing > 0.0f && TimingLoop.ShotSpacing <= 0.30f, "shot spacing is bounded", __LINE__);
        }
    }

    void TestBuildFightAdvanced()
    {
        using namespace CustomBots;
        Check(static_cast<int32_t>(EBuildMaterialPressure::Count) == 3, "material pressure count", __LINE__);
        Check(std::wstring(BuildMaterialPressureName(EBuildMaterialPressure::FastExchange)) == L"fast"
            && std::wstring(BuildMaterialPressureName(EBuildMaterialPressure::Sustained)) == L"sustained"
            && std::wstring(BuildMaterialPressureName(EBuildMaterialPressure::Heavy)) == L"heavy", "material pressure names", __LINE__);

        FBuildStyle BoxStyle;
        FBuildStyle RushStyle;
        FBuildStyle ConeStyle;
        bool bHaveBox = false;
        bool bHaveRush = false;
        bool bHaveCone = false;
        for (int32_t Lane = 0; Lane < 64; ++Lane)
        {
            const FBuildStyle Candidate = BuildStyleForBot(BuildSeedForBot(Lane, 0x2EA0000u));
            const EBuildStyleRole Role = BuildStyleRole(Candidate);
            if (Role == EBuildStyleRole::Box && !bHaveBox)
            {
                BoxStyle = Candidate;
                bHaveBox = true;
            }
            else if (Role == EBuildStyleRole::Rush && !bHaveRush)
            {
                RushStyle = Candidate;
                bHaveRush = true;
            }
            else if (Role == EBuildStyleRole::ConeEdit && !bHaveCone)
            {
                ConeStyle = Candidate;
                bHaveCone = true;
            }
            if (bHaveBox && bHaveRush && bHaveCone)
            {
                break;
            }
        }
        Check(bHaveBox && bHaveRush && bHaveCone, "advanced test styles cover the three roles", __LINE__);

        // Complete box: four walls plus a cone or flat roof at level 1, never a ramp or a floor piece.
        const uint32_t Seed = BuildSeedForBot(11, 0x2EB0000u);
        for (int32_t Variant = 0; Variant < 2; ++Variant)
        {
            const FBuildPattern Box = BuildRetreatBoxPattern(Seed, Variant);
            Check(Box.NumSteps == 2 && Box.Steps[0].NumPieces == 4 && Box.Steps[1].NumPieces == 1, "complete box two steps", __LINE__);
            const FBuildPieceSpec& Top = Box.Steps[1].Pieces[0];
            Check((Top.Kind == EBuildPieceKind::Cone || Top.Kind == EBuildPieceKind::Roof) && Top.Level == 1, "complete box roof on top", __LINE__);
            bool bFourWalls = true;
            bool bSides = false;
            for (int32_t Index = 0; Index < Box.Steps[0].NumPieces; ++Index)
            {
                const FBuildPieceSpec& Wall = Box.Steps[0].Pieces[Index];
                bFourWalls = bFourWalls && Wall.Kind == EBuildPieceKind::Wall && Wall.Level == 0;
                bSides = bSides || Wall.Orientation == 1 || Wall.Orientation == 3;
            }
            Check(bFourWalls && bSides, "complete box four walls with sides", __LINE__);
        }

        // Tunnel under fire: the rush style covers both sides, the top and the front, other styles keep their pattern.
        FBuildFightSituation Tunnel;
        Tunnel.EnemyDistance = 900.0f;
        Tunnel.bEnemyVisible = true;
        Tunnel.bHasWeapon = true;
        Tunnel.Health = 80.0f;
        Tunnel.Shield = 50.0f;
        Tunnel.Wood = 200;
        Tunnel.Materials = 200;
        Tunnel.HeldWeapon = EHeldWeapon::Rifle;
        Tunnel.bBeingShot = true;
        FBuildFightCombatState Combat;
        Combat.TimeSinceLastShot = 1.0f;
        Combat.bSameAttacker = true;
        Combat.TimeSinceDamage = 0.1f;
        const FBuildFightLoopDecision TunnelLoop = ChooseBuildFightLoop(Tunnel, Combat, RushStyle, 25.0f, 4500.0f);
        Check(TunnelLoop.Mode == EBuildFightMode::Defense && TunnelLoop.bTunnel && TunnelLoop.bBuildPiece && TunnelLoop.bShoot
            && TunnelLoop.Pattern == EBuildPatternKind::RushRampWallRamp, "rush style advances under a tunnel", __LINE__);
        Check(TunnelLoop.MaterialKind == 0, "fast exchange keeps wood in the tunnel", __LINE__);
        const FBuildFightLoopDecision BoxCoverLoop = ChooseBuildFightLoop(Tunnel, Combat, BoxStyle, 25.0f, 4500.0f);
        Check(BoxCoverLoop.Mode == EBuildFightMode::Defense && !BoxCoverLoop.bTunnel && BoxCoverLoop.Pattern == EBuildPatternKind::RetreatBox,
            "box style defends in its box instead of a tunnel", __LINE__);
        const FBuildStep TunnelStep = BuildTunnelCoverStep(Seed);
        Check(TunnelStep.NumPieces == 5 && TunnelStep.Move == EBuildMove::PushJump && TunnelStep.PieceDelay <= 0.14f, "tunnel step pieces and move", __LINE__);
        bool bTunnelRamp = false;
        bool bTunnelRoof = false;
        bool bTunnelFrontWall = false;
        bool bTunnelRight = false;
        bool bTunnelLeft = false;
        bool bTunnelHeightOk = true;
        for (int32_t Index = 0; Index < TunnelStep.NumPieces; ++Index)
        {
            const FBuildPieceSpec& Piece = TunnelStep.Pieces[Index];
            bTunnelHeightOk = bTunnelHeightOk && Piece.Level >= 0 && Piece.Level < MaxBuildHeightLevels;
            if (Piece.Kind == EBuildPieceKind::Ramp && Piece.Orientation == 0 && Piece.Forward == 0 && Piece.Level == 0)
            {
                bTunnelRamp = true;
            }
            if (Piece.Kind == EBuildPieceKind::Wall && Piece.Orientation == 0 && Piece.Forward == 0 && Piece.Level == 0)
            {
                bTunnelFrontWall = true;
            }
            if (Piece.Kind == EBuildPieceKind::Wall && Piece.Orientation == 1 && Piece.Level == 0)
            {
                bTunnelRight = true;
            }
            if (Piece.Kind == EBuildPieceKind::Wall && Piece.Orientation == 3 && Piece.Level == 0)
            {
                bTunnelLeft = true;
            }
            if ((Piece.Kind == EBuildPieceKind::Cone || Piece.Kind == EBuildPieceKind::Roof) && Piece.Level == 1)
            {
                bTunnelRoof = true;
            }
        }
        Check(bTunnelRamp && bTunnelFrontWall && bTunnelRight && bTunnelLeft && bTunnelRoof && bTunnelHeightOk,
            "tunnel has both side walls, roof, front wall and ramp under the cap", __LINE__);
        Check(TunnelStep.Pieces[TunnelStep.NumPieces - 1].Kind == EBuildPieceKind::Cone, "tunnel cone stays last", __LINE__);

        // Box fight exit: once the box is closed and health is back, the bot opens the front wall and pushes out.
        FBuildFightSituation BoxExit;
        BoxExit.EnemyDistance = 900.0f;
        BoxExit.bEnemyVisible = true;
        BoxExit.bHasWeapon = true;
        BoxExit.Health = 100.0f;
        BoxExit.Shield = 50.0f;
        BoxExit.Wood = 200;
        BoxExit.Materials = 200;
        BoxExit.HeldWeapon = EHeldWeapon::Rifle;
        FBuildFightCombatState BoxMemory;
        BoxMemory.TimeSinceLastShot = 1.0f;
        BoxMemory.bBoxClosed = true;
        const FBuildFightLoopDecision ExitLoop = ChooseBuildFightLoop(BoxExit, BoxMemory, BoxStyle, 25.0f, 4500.0f);
        const EBuildPatternKind ExitPattern = StyleHasPattern(BoxStyle, EBuildPatternKind::ExitCover) ? EBuildPatternKind::ExitCover : EBuildPatternKind::WallWindowEdit;
        Check(ExitLoop.bBoxExit && ExitLoop.bEdit && ExitLoop.bDescend && !ExitLoop.bBuildPiece && !ExitLoop.bTakeHeight
            && ExitLoop.Pattern == ExitPattern && ExitLoop.bShoot, "box exit opens the wall and pushes out with the exit cover", __LINE__);
        BoxMemory.bBoxClosed = false;
        const FBuildFightLoopDecision InsideLoop = ChooseBuildFightLoop(BoxExit, BoxMemory, BoxStyle, 25.0f, 4500.0f);
        Check(!InsideLoop.bBoxExit, "no box exit without a closed box", __LINE__);

        // Retake height: overhead cone first, then ramp, wall, cone under the feet and overhead cone under the cap.
        FBuildFightSituation Above;
        Above.EnemyDistance = 800.0f;
        Above.bEnemyVisible = true;
        Above.bHasWeapon = true;
        Above.Health = 100.0f;
        Above.Shield = 50.0f;
        Above.Wood = 200;
        Above.Materials = 200;
        Above.HeldWeapon = EHeldWeapon::Rifle;
        Above.bEnemyAbove = true;
        Above.HeightDelta = 420.0f;
        FBuildFightCombatState AboveMemory;
        AboveMemory.TimeSinceLastShot = 1.0f;
        const FBuildFightLoopDecision OverheadLoop = ChooseBuildFightLoop(Above, AboveMemory, RushStyle, 25.0f, 4500.0f);
        Check(OverheadLoop.Mode == EBuildFightMode::Height && OverheadLoop.bOverheadCone && OverheadLoop.bConeRequired && !OverheadLoop.bShoot
            && OverheadLoop.bBuildPiece && OverheadLoop.Pattern == EBuildPatternKind::ConeOnSelf, "enemy above raises the overhead cone before firing", __LINE__);
        AboveMemory.bOverheadConePlaced = true;
        const FBuildFightLoopDecision RetakeLoop = ChooseBuildFightLoop(Above, AboveMemory, RushStyle, 25.0f, 4500.0f);
        Check(RetakeLoop.Mode == EBuildFightMode::Height && RetakeLoop.bRetakeHeight && RetakeLoop.bTakeHeight && RetakeLoop.bBuildPiece
            && RetakeLoop.bShoot && !RetakeLoop.bOverheadCone && !RetakeLoop.bConeRequired && RetakeLoop.ClimbDelay >= 0.08f && RetakeLoop.ClimbDelay <= 0.40f,
            "retake height climbs and fires after the overhead cone", __LINE__);
        FBuildFightSituation FromAbove = Tunnel;
        FromAbove.bBeingShot = true;
        FromAbove.bEnemyAbove = false;
        FromAbove.bFireFromAbove = true;
        FBuildFightCombatState FromAboveMemory;
        FromAboveMemory.TimeSinceLastShot = 1.0f;
        const FBuildFightLoopDecision FireAboveLoop = ChooseBuildFightLoop(FromAbove, FromAboveMemory, ConeStyle, 25.0f, 4500.0f);
        Check(FireAboveLoop.Mode == EBuildFightMode::Defense && FireAboveLoop.bOverheadCone && FireAboveLoop.Pattern == EBuildPatternKind::ConeOnSelf
            && !FireAboveLoop.bShoot, "fire from above raises the overhead cone before firing", __LINE__);
        const FBuildStep RetakeStep = BuildRetakeHeightStep(0, 3, Seed);
        Check(RetakeStep.NumPieces == 4 && RetakeStep.Move == EBuildMove::PushJump && RetakeStep.PieceDelay >= 0.08f && RetakeStep.PieceDelay <= 0.20f,
            "retake step ramp wall and two cones with climb timing", __LINE__);
        Check(ContainsPieceKind(RetakeStep, EBuildPieceKind::Ramp) && ContainsPieceKind(RetakeStep, EBuildPieceKind::Wall), "retake has ramp and wall", __LINE__);
        int32_t RetakeConesUnder = 0;
        int32_t RetakeConesOver = 0;
        for (int32_t Index = 0; Index < RetakeStep.NumPieces; ++Index)
        {
            const FBuildPieceSpec& Piece = RetakeStep.Pieces[Index];
            if (Piece.Kind == EBuildPieceKind::Cone && Piece.Level == 0) RetakeConesUnder += 1;
            if (Piece.Kind == EBuildPieceKind::Cone && Piece.Level == 1) RetakeConesOver += 1;
            Check(Piece.Level >= 0 && Piece.Level < MaxBuildHeightLevels, "retake step stays under the height cap", __LINE__);
        }
        Check(RetakeConesUnder == 1 && RetakeConesOver == 1 && RetakeStep.Pieces[RetakeStep.NumPieces - 1].Kind == EBuildPieceKind::Cone,
            "retake cone under the feet and overhead cone last", __LINE__);
        const FBuildStep RetakeTop = BuildRetakeHeightStep(2, 3, Seed);
        bool bRetakeTopCap = RetakeTop.NumPieces == 3;
        for (int32_t Index = 0; Index < RetakeTop.NumPieces; ++Index)
        {
            bRetakeTopCap = bRetakeTopCap && RetakeTop.Pieces[Index].Level <= 2;
        }
        Check(bRetakeTopCap, "retake at level 2 never places a level 3 piece", __LINE__);
        Check(BuildRetakeHeightStep(3, 3, Seed).NumPieces == 0 && BuildRetakeHeightStep(-1, 3, Seed).NumPieces == 0,
            "retake refuses levels outside the build cap", __LINE__);

        // Lateral walls: exposed side covered while reloading and under heal; orientation follows the style seed.
        FBuildFightSituation Reload;
        Reload.EnemyDistance = 1000.0f;
        Reload.bEnemyVisible = true;
        Reload.bHasWeapon = true;
        Reload.Health = 100.0f;
        Reload.Shield = 50.0f;
        Reload.Wood = 200;
        Reload.Materials = 200;
        Reload.HeldWeapon = EHeldWeapon::Rifle;
        Reload.bReloading = true;
        FBuildFightCombatState ReloadMemory;
        ReloadMemory.TimeSinceLastShot = 1.0f;
        const FBuildFightLoopDecision ReloadLoop = ChooseBuildFightLoop(Reload, ReloadMemory, ConeStyle, 25.0f, 4500.0f);
        Check(ReloadLoop.bSideWall && ReloadLoop.bBuildPiece && (ReloadLoop.SideWallOrientation == 1 || ReloadLoop.SideWallOrientation == 3),
            "reload covers the exposed side with a lateral wall", __LINE__);
        FBuildFightSituation HealSide = Reload;
        HealSide.bReloading = false;
        HealSide.Health = 40.0f;
        HealSide.Shield = 0.0f;
        HealSide.bBeingShot = true;
        HealSide.bHasHealItem = true;
        FBuildFightCombatState HealSideMemory;
        HealSideMemory.TimeSinceLastShot = 1.0f;
        HealSideMemory.bSameAttacker = true;
        HealSideMemory.TimeSinceDamage = 0.1f;
        const FBuildFightLoopDecision HealSideLoop = ChooseBuildFightLoop(HealSide, HealSideMemory, ConeStyle, 25.0f, 4500.0f);
        Check(HealSideLoop.bHeal && HealSideLoop.Pattern == EBuildPatternKind::RetreatBox && HealSideLoop.bSideWall,
            "heal in the box keeps the exposed side covered", __LINE__);
        const FBuildStep SideRight = BuildSideWallStep(1);
        const FBuildStep SideLeft = BuildSideWallStep(3);
        const FBuildStep SideDefault = BuildSideWallStep(0);
        Check(SideRight.NumPieces == 1 && SideRight.Pieces[0].Kind == EBuildPieceKind::Wall && SideRight.Pieces[0].Orientation == 1
            && SideRight.Pieces[0].Forward == 0 && SideRight.Pieces[0].Right == 0 && SideRight.Pieces[0].Level == 0,
            "right lateral wall on the current cell", __LINE__);
        Check(SideLeft.NumPieces == 1 && SideLeft.Pieces[0].Kind == EBuildPieceKind::Wall && SideLeft.Pieces[0].Orientation == 3
            && SideDefault.NumPieces == 1 && SideDefault.Pieces[0].Orientation == 1, "left lateral wall and default side", __LINE__);
        Check(SideRight.Move == EBuildMove::Hold && SideRight.PieceDelay <= 0.10f, "lateral wall quick hold beat", __LINE__);

        // Tactical material through the loop: heavy recent damage uses metal, fast shotgun exchange uses wood, stocks bound it.
        FBuildFightSituation Hit;
        Hit.EnemyDistance = 800.0f;
        Hit.bEnemyVisible = true;
        Hit.bHasWeapon = true;
        Hit.Health = 80.0f;
        Hit.Shield = 50.0f;
        Hit.Wood = 100;
        Hit.Stone = 100;
        Hit.Metal = 100;
        Hit.Materials = 300;
        Hit.HeldWeapon = EHeldWeapon::Rifle;
        Hit.bBeingShot = true;
        Hit.RecentDamage = 60.0f;
        FBuildFightCombatState HitMemory;
        HitMemory.TimeSinceLastShot = 1.0f;
        HitMemory.bSameAttacker = true;
        HitMemory.TimeSinceDamage = 0.1f;
        const FBuildFightLoopDecision HeavyLoop = ChooseBuildFightLoop(Hit, HitMemory, ConeStyle, 25.0f, 4500.0f);
        Check(HeavyLoop.Mode == EBuildFightMode::Defense && HeavyLoop.MaterialKind == 2, "heavy recent damage uses metal", __LINE__);
        Hit.Metal = 0;
        Hit.Stone = 0;
        Hit.Wood = 100;
        Hit.Materials = 100;
        const FBuildFightLoopDecision FallbackMaterialLoop = ChooseBuildFightLoop(Hit, HitMemory, ConeStyle, 25.0f, 4500.0f);
        Check(FallbackMaterialLoop.MaterialKind == 0, "heavy damage falls back to the only payable wood", __LINE__);
        Hit.Wood = 5;
        Hit.Materials = 5;
        const FBuildFightLoopDecision NoMaterialLoop = ChooseBuildFightLoop(Hit, HitMemory, ConeStyle, 25.0f, 4500.0f);
        Check(NoMaterialLoop.MaterialKind == -1 && !NoMaterialLoop.bBuildPiece && !NoMaterialLoop.bTakeHeight, "unpayable stock disables building", __LINE__);
        FBuildFightSituation Fast;
        Fast.EnemyDistance = 200.0f;
        Fast.bEnemyVisible = true;
        Fast.bHasWeapon = true;
        Fast.Health = 100.0f;
        Fast.Shield = 50.0f;
        Fast.Wood = 100;
        Fast.Stone = 100;
        Fast.Metal = 100;
        Fast.Materials = 300;
        Fast.HeldWeapon = EHeldWeapon::Shotgun;
        Fast.bShotgunRush = true;
        FBuildFightCombatState FastMemory;
        FastMemory.TimeSinceLastShot = 1.0f;
        const FBuildFightLoopDecision FastLoop = ChooseBuildFightLoop(Fast, FastMemory, ConeStyle, 25.0f, 4500.0f);
        Check(FastLoop.MaterialKind == 0 && FastLoop.bConeRequired, "fast exchange keeps wood and raises the contact cone first", __LINE__);
    }

    void TestBuildFightDecisions()
    {
        using namespace CustomBots;
        // Style combat profile: one existing role, no new style and no duplicated data.
        Check(static_cast<int32_t>(EBuildFightExitReason::Count) == 5, "exit reason count", __LINE__);
        Check(std::wstring(BuildFightExitReasonName(EBuildFightExitReason::NoMaterials)) == L"no-materials"
            && std::wstring(BuildFightExitReasonName(EBuildFightExitReason::LowHealth)) == L"low-health"
            && std::wstring(BuildFightExitReasonName(EBuildFightExitReason::OutOfReach)) == L"out-of-reach"
            && std::wstring(BuildFightExitReasonName(EBuildFightExitReason::ThirdParty)) == L"third-party"
            && std::wstring(BuildFightExitReasonName(EBuildFightExitReason::None)) == L"none", "exit reason names", __LINE__);
        const FBuildStyleCombatProfile BoxProfile = BuildStyleCombatProfile(EBuildStyleRole::Box, 0x1111u);
        const FBuildStyleCombatProfile ConeProfile = BuildStyleCombatProfile(EBuildStyleRole::ConeEdit, 0x2222u);
        const FBuildStyleCombatProfile RushProfile = BuildStyleCombatProfile(EBuildStyleRole::Rush, 0x3333u);
        Check(BoxProfile.Role == EBuildStyleRole::Box && ConeProfile.Role == EBuildStyleRole::ConeEdit && RushProfile.Role == EBuildStyleRole::Rush,
            "profile keeps its style role", __LINE__);
        Check(BoxProfile.EngageDistanceScale < ConeProfile.EngageDistanceScale && ConeProfile.EngageDistanceScale < RushProfile.EngageDistanceScale
            && BoxProfile.EngageDistanceScale >= 0.82f && BoxProfile.EngageDistanceScale <= 0.88f
            && ConeProfile.EngageDistanceScale >= 0.97f && ConeProfile.EngageDistanceScale <= 1.03f
            && RushProfile.EngageDistanceScale >= 1.12f && RushProfile.EngageDistanceScale <= 1.18f,
            "profile engagement distance grows from prudent to aggressive inside role bounds", __LINE__);
        Check(BoxProfile.PiecesBeforeShot >= 3 && BoxProfile.PiecesBeforeShot <= 4 && ConeProfile.PiecesBeforeShot >= 2 && ConeProfile.PiecesBeforeShot <= 3
            && RushProfile.PiecesBeforeShot >= 1 && RushProfile.PiecesBeforeShot <= 2, "profile pieces before first shot stay in role bounds", __LINE__);
        Check(BoxProfile.DefenseShare > ConeProfile.DefenseShare && ConeProfile.DefenseShare > RushProfile.DefenseShare
            && BoxProfile.HealShare > ConeProfile.HealShare && ConeProfile.HealShare > RushProfile.HealShare,
            "profile defense and heal shares stay ordered box, cone-edit, rush", __LINE__);
        int32_t DistinctBoxProfiles = 0;
        uint64_t SeenBoxEngage = 0xFFFFFFFFFFFFFFFFull;
        for (uint32_t Sample = 0; Sample < 64; ++Sample)
        {
            const uint32_t Seed = 0xB07u + Sample * 0x9E3779B9u;
            const FBuildStyleCombatProfile A = BuildStyleCombatProfile(EBuildStyleRole::Box, Seed);
            const FBuildStyleCombatProfile B = BuildStyleCombatProfile(EBuildStyleRole::Box, Seed);
            Check(A.EngageDistanceScale == B.EngageDistanceScale && A.PiecesBeforeShot == B.PiecesBeforeShot && A.HealShare == B.HealShare && A.DefenseShare == B.DefenseShare,
                "bot profile is reproducible from its seed", __LINE__);
            Check(A.EngageDistanceScale >= 0.82f && A.EngageDistanceScale <= 0.88f && A.PiecesBeforeShot >= 3 && A.PiecesBeforeShot <= 4
                && A.HealShare >= 0.56f && A.HealShare <= 0.64f && A.DefenseShare >= 0.66f && A.DefenseShare <= 0.74f,
                "bot profile stays inside its role bounds", __LINE__);
            const uint64_t Quantized = static_cast<uint64_t>(A.EngageDistanceScale * 1000.0f) * 100000ull + static_cast<uint64_t>(A.PiecesBeforeShot) * 10000ull
                + static_cast<uint64_t>(A.HealShare * 1000.0f);
            if (Quantized != SeenBoxEngage)
            {
                SeenBoxEngage = Quantized;
                ++DistinctBoxProfiles;
            }
        }
        Check(DistinctBoxProfiles >= 16, "same role bots get distinct stable profiles", __LINE__);
        const FBuildStyleCombatProfile LowSeed = BuildStyleCombatProfile(EBuildStyleRole::ConeEdit, 0x00000001u);
        const FBuildStyleCombatProfile HighSeed = BuildStyleCombatProfile(EBuildStyleRole::ConeEdit, 0xFFFFFFFEu);
        Check(LowSeed.EngageDistanceScale >= 0.97f && HighSeed.EngageDistanceScale <= 1.03f
            && (LowSeed.EngageDistanceScale != HighSeed.EngageDistanceScale || LowSeed.PiecesBeforeShot != HighSeed.PiecesBeforeShot || LowSeed.HealShare != HighSeed.HealShare),
            "cone-edit variation is bounded and distinguishable by seed", __LINE__);

        FBuildStyle BoxStyle;
        FBuildStyle RushStyle;
        FBuildStyle ConeStyle;
        bool bHaveBox = false;
        bool bHaveRush = false;
        bool bHaveCone = false;
        for (int32_t Lane = 0; Lane < 64; ++Lane)
        {
            const FBuildStyle Candidate = BuildStyleForBot(BuildSeedForBot(Lane, 0x2EC0000u));
            const EBuildStyleRole Role = BuildStyleRole(Candidate);
            if (Role == EBuildStyleRole::Box && !bHaveBox)
            {
                BoxStyle = Candidate;
                bHaveBox = true;
            }
            else if (Role == EBuildStyleRole::Rush && !bHaveRush)
            {
                RushStyle = Candidate;
                bHaveRush = true;
            }
            else if (Role == EBuildStyleRole::ConeEdit && !bHaveCone)
            {
                ConeStyle = Candidate;
                bHaveCone = true;
            }
            if (bHaveBox && bHaveRush && bHaveCone)
            {
                break;
            }
        }
        Check(bHaveBox && bHaveRush && bHaveCone, "decision test styles cover the three roles", __LINE__);

        FBuildFightSituation Base;
        Base.EnemyDistance = 1200.0f;
        Base.bEnemyVisible = true;
        Base.bHasWeapon = true;
        Base.Health = 100.0f;
        Base.Shield = 50.0f;
        Base.Wood = 200;
        Base.Materials = 200;
        Base.HeldWeapon = EHeldWeapon::Rifle;

        // 1. Line of sight: sheltered enemy or fresh enemy piece, ramp / wall / cone / tunnel to regain an angle.
        FBuildFightSituation Hidden = Base;
        Hidden.EnemyDistance = 800.0f;
        Hidden.bEnemyVisible = false;
        Hidden.bBeingShot = true;
        FBuildFightCombatState HiddenMemory;
        HiddenMemory.TimeSinceLastShot = 1.0f;
        HiddenMemory.bSameAttacker = true;
        HiddenMemory.TimeSinceDamage = 0.1f;
        const FBuildFightLoopDecision HiddenRush = ChooseBuildFightLoop(Hidden, HiddenMemory, RushStyle, 25.0f, 4500.0f);
        Check(HiddenRush.Mode == EBuildFightMode::Defense && HiddenRush.bSeekAngle && HiddenRush.bTunnel && HiddenRush.bBuildPiece
            && HiddenRush.Pattern == EBuildPatternKind::RushRampWallRamp && !HiddenRush.bShoot,
            "sheltered enemy: rush seeks an angle under a tunnel", __LINE__);
        const FBuildFightLoopDecision HiddenBox = ChooseBuildFightLoop(Hidden, HiddenMemory, BoxStyle, 25.0f, 4500.0f);
        const FBuildFightLoopDecision HiddenCone = ChooseBuildFightLoop(Hidden, HiddenMemory, ConeStyle, 25.0f, 4500.0f);
        const auto IsSeekPattern = [](const FBuildFightLoopDecision& L)
        {
            return L.Pattern == EBuildPatternKind::RampToEnemy || L.Pattern == EBuildPatternKind::WallRamp
                || L.Pattern == EBuildPatternKind::DefensiveTower || L.Pattern == EBuildPatternKind::ConeOnSelf
                || L.Pattern == EBuildPatternKind::SimpleWall;
        };
        Check(HiddenBox.Mode == EBuildFightMode::Defense && HiddenBox.bSeekAngle && HiddenBox.bBuildPiece && IsSeekPattern(HiddenBox)
            && HiddenBox.bSideWall && !HiddenBox.bShoot, "sheltered enemy: box style ramps or walls to find the angle", __LINE__);
        Check(HiddenCone.Mode == EBuildFightMode::Defense && HiddenCone.bSeekAngle && HiddenCone.bBuildPiece && IsSeekPattern(HiddenCone)
            && HiddenCone.bSideWall && !HiddenCone.bShoot, "sheltered enemy: cone/edit style ramps, walls or cones for the angle", __LINE__);
        FBuildFightSituation Placed = Base;
        Placed.EnemyDistance = 700.0f;
        Placed.bEnemyVisible = false;
        Placed.bEnemyConeBlocks = true;
        FBuildFightCombatState PlacedMemory;
        PlacedMemory.TimeSinceLastShot = 1.0f;
        PlacedMemory.bEnemyPieceBlocks = true;
        PlacedMemory.bEnemyRushing = true;
        const FBuildFightLoopDecision PlacedLoop = ChooseBuildFightLoop(Placed, PlacedMemory, RushStyle, 25.0f, 4500.0f);
        const EBuildPatternKind PlacedConeCounter = StyleHasPattern(RushStyle, EBuildPatternKind::AntiCone) ? EBuildPatternKind::AntiCone : EBuildPatternKind::EnemyConeEdit;
        Check(PlacedLoop.Mode == EBuildFightMode::Edit && PlacedLoop.bSeekAngle && PlacedLoop.bEdit && PlacedLoop.bBreakEnemyPiece
            && PlacedLoop.Pattern == PlacedConeCounter && !PlacedLoop.bShoot, "fresh enemy piece: edited to break the line of sight", __LINE__);

        // 2. Attack window: one shot when line and cadence allow, short window then restore, never into a wall or an ally.
        FBuildFightCombatState WindowMemory;
        WindowMemory.TimeSinceLastShot = 1.0f;
        WindowMemory.bEditedPieceOpen = true;
        WindowMemory.bShotSinceEdit = false;
        WindowMemory.TimeSinceEdit = 0.10f;
        FBuildFightLoopDecision WindowLoop = ChooseBuildFightLoop(Base, WindowMemory, ConeStyle, 25.0f, 4500.0f);
        Check(WindowLoop.Mode == EBuildFightMode::Edit && WindowLoop.bAttackWindow && WindowLoop.bShoot && !WindowLoop.bEdit
            && !WindowLoop.bRestore && !WindowLoop.bBuildPiece && WindowLoop.Pattern == EBuildPatternKind::WallWindowEdit,
            "attack window fires as soon as the line opens, without re-editing", __LINE__);
        WindowMemory.TimeSinceLastShot = 0.05f;
        WindowLoop = ChooseBuildFightLoop(Base, WindowMemory, ConeStyle, 25.0f, 4500.0f);
        Check(WindowLoop.Mode == EBuildFightMode::Edit && WindowLoop.bAttackWindow && !WindowLoop.bShoot && !WindowLoop.bRestore,
            "attack window keeps the weapon cadence", __LINE__);
        WindowMemory.bAllyInLine = true;
        WindowMemory.TimeSinceLastShot = 1.0f;
        WindowLoop = ChooseBuildFightLoop(Base, WindowMemory, ConeStyle, 25.0f, 4500.0f);
        Check(WindowLoop.bAttackWindow && !WindowLoop.bShoot, "attack window never fires through an ally", __LINE__);
        WindowMemory.bAllyInLine = false;
        WindowMemory.bFirstShotFired = false;
        WindowMemory.PiecesPlaced = 0;
        WindowLoop = ChooseBuildFightLoop(Base, WindowMemory, ConeStyle, 25.0f, 4500.0f);
        Check(WindowLoop.Mode == EBuildFightMode::Edit && WindowLoop.bAttackWindow && !WindowLoop.bShoot && WindowLoop.bBuildPiece
            && WindowLoop.Pattern != EBuildPatternKind::WallWindowEdit,
            "attack window places the missing style pieces before the first shot", __LINE__);
        WindowMemory.PiecesPlaced = BuildStyleCombatProfile(EBuildStyleRole::ConeEdit, ConeStyle.Seed).PiecesBeforeShot;
        WindowLoop = ChooseBuildFightLoop(Base, WindowMemory, ConeStyle, 25.0f, 4500.0f);
        Check(WindowLoop.bAttackWindow && WindowLoop.bShoot && !WindowLoop.bBuildPiece,
            "attack window fires as soon as the style pieces are placed", __LINE__);
        WindowMemory.bFirstShotFired = true;
        WindowMemory.PiecesPlaced = 0;
        WindowMemory.TimeSinceEdit = 0.50f;
        WindowLoop = ChooseBuildFightLoop(Base, WindowMemory, ConeStyle, 25.0f, 4500.0f);
        Check(WindowLoop.Mode == EBuildFightMode::Edit && WindowLoop.bRestore && WindowLoop.Pattern == EBuildPatternKind::RestoreEditedWall
            && !WindowLoop.bAttackWindow && !WindowLoop.bShoot, "attack window closes and restores after a short time", __LINE__);
        WindowMemory = FBuildFightCombatState();
        WindowMemory.TimeSinceLastShot = 1.0f;
        WindowMemory.bEditedPieceOpen = true;
        WindowMemory.bShotSinceEdit = true;
        WindowMemory.TimeSinceEdit = 0.05f;
        WindowLoop = ChooseBuildFightLoop(Base, WindowMemory, ConeStyle, 25.0f, 4500.0f);
        Check(WindowLoop.bRestore && !WindowLoop.bShoot && !WindowLoop.bAttackWindow, "attack window restores at once after its shot", __LINE__);
        FBuildFightSituation Wall = Base;
        Wall.EnemyDistance = 500.0f;
        FBuildFightCombatState WallMemory;
        WallMemory.TimeSinceLastShot = 1.0f;
        WallMemory.bOwnWallBlocks = true;
        const FBuildFightLoopDecision WallLoop = ChooseBuildFightLoop(Wall, WallMemory, ConeStyle, 25.0f, 4500.0f);
        Check(WallLoop.Mode == EBuildFightMode::Edit && WallLoop.bEdit && !WallLoop.bShoot && !WallLoop.bAttackWindow,
            "no round wasted in an own wall", __LINE__);

        // 3. Construction pursuit: fleeing or climbing enemy followed with ramp, cone or level change and side protection.
        FBuildFightSituation Chase = Base;
        Chase.EnemyDistance = 1000.0f;
        Chase.bEnemyFleeing = true;
        FBuildFightCombatState ChaseMemory;
        ChaseMemory.TimeSinceLastShot = 1.0f;
        const FBuildFightLoopDecision ChaseRush = ChooseBuildFightLoop(Chase, ChaseMemory, RushStyle, 25.0f, 4500.0f);
        Check(ChaseRush.Mode == EBuildFightMode::Height && ChaseRush.bPursue && ChaseRush.bTakeHeight && ChaseRush.bBuildPiece
            && ChaseRush.bSideWall && ChaseRush.Pattern == EBuildPatternKind::RushRampWallRamp && !ChaseRush.bDescend,
            "fleeing enemy: rush follows with a ramp and a lateral wall", __LINE__);
        const FBuildFightLoopDecision ChaseCone = ChooseBuildFightLoop(Chase, ChaseMemory, ConeStyle, 25.0f, 4500.0f);
        const auto IsPursuitPattern = [](const FBuildFightLoopDecision& L)
        {
            return L.Pattern == EBuildPatternKind::RampToEnemy || L.Pattern == EBuildPatternKind::WallRamp
                || L.Pattern == EBuildPatternKind::RushRampWallRamp || L.Pattern == EBuildPatternKind::DefensiveTower;
        };
        Check(ChaseCone.Mode == EBuildFightMode::Height && ChaseCone.bPursue && ChaseCone.bTakeHeight && ChaseCone.bBuildPiece
            && ChaseCone.bSideWall && IsPursuitPattern(ChaseCone), "fleeing enemy: cone/edit style follows with ramp or wall and side wall", __LINE__);
        FBuildFightSituation Above = Base;
        Above.EnemyDistance = 800.0f;
        Above.bEnemyAbove = true;
        Above.HeightDelta = 420.0f;
        FBuildFightCombatState AboveMemory;
        AboveMemory.TimeSinceLastShot = 1.0f;
        AboveMemory.bOverheadConePlaced = true;
        const FBuildFightLoopDecision AboveLoop = ChooseBuildFightLoop(Above, AboveMemory, RushStyle, 25.0f, 4500.0f);
        Check(AboveLoop.Mode == EBuildFightMode::Height && AboveLoop.bPursue && AboveLoop.bRetakeHeight && AboveLoop.bSideWall
            && AboveLoop.bTakeHeight && AboveLoop.bBuildPiece, "climbing enemy: retake height keeps a lateral wall", __LINE__);
        FBuildFightCombatState TrapMemory = ChaseMemory;
        TrapMemory.bBoxClosed = true;
        const FBuildFightLoopDecision TrapLoop = ChooseBuildFightLoop(Chase, TrapMemory, RushStyle, 25.0f, 4500.0f);
        const EBuildPatternKind TrapExitPattern = StyleHasPattern(RushStyle, EBuildPatternKind::ExitCover) ? EBuildPatternKind::ExitCover : EBuildPatternKind::WallWindowEdit;
        Check(TrapLoop.bBoxExit && TrapLoop.bEdit && TrapLoop.bDescend && !TrapLoop.bBuildPiece && TrapLoop.Pattern == TrapExitPattern,
            "pursuit leaves a closed box instead of staying trapped in it", __LINE__);

        // 4. Height defense: high ground held with cone, edge wall and counter-ramp; descent only under pressure or shortage.
        FBuildFightSituation High = Base;
        High.EnemyDistance = 300.0f;
        High.HeldWeapon = EHeldWeapon::Shotgun;
        High.bShotgunRush = true;
        FBuildFightCombatState HighMemory;
        HighMemory.TimeSinceLastShot = 1.0f;
        HighMemory.RushLevel = MaxBuildHeightLevels;
        HighMemory.bContactConePlaced = true;
        const FBuildFightLoopDecision HoldLoop = ChooseBuildFightLoop(High, HighMemory, RushStyle, 25.0f, 4500.0f);
        const auto IsHoldPattern = [](const FBuildFightLoopDecision& L)
        {
            return L.Pattern == EBuildPatternKind::SlowEnemy || L.Pattern == EBuildPatternKind::WallRamp
                || L.Pattern == EBuildPatternKind::ConeOnSelf || L.Pattern == EBuildPatternKind::CeilingBlock;
        };
        Check(HoldLoop.Mode == EBuildFightMode::Rush && HoldLoop.bHoldHeight && !HoldLoop.bDescend && !HoldLoop.bTakeHeight
            && HoldLoop.bBuildPiece && HoldLoop.bShoot && HoldLoop.bSideWall && IsHoldPattern(HoldLoop),
            "high ground kept with cone, edge wall or counter-ramp and fire", __LINE__);
        FBuildFightSituation Pressure = High;
        Pressure.RecentDamage = 45.0f;
        const FBuildFightLoopDecision PressureLoop = ChooseBuildFightLoop(Pressure, HighMemory, RushStyle, 25.0f, 4500.0f);
        Check(PressureLoop.Mode == EBuildFightMode::Rush && PressureLoop.bDescend && !PressureLoop.bHoldHeight && !PressureLoop.bBuildPiece
            && !PressureLoop.bTakeHeight, "real damage pressure brings the bot down from high ground", __LINE__);
        FBuildFightSituation Short = High;
        Short.Wood = 25;
        Short.Stone = 0;
        Short.Metal = 0;
        Short.Materials = 25;
        const FBuildFightLoopDecision ShortLoop = ChooseBuildFightLoop(Short, HighMemory, RushStyle, 25.0f, 4500.0f);
        Check(ShortLoop.Mode == EBuildFightMode::Rush && ShortLoop.bDescend && !ShortLoop.bHoldHeight && !ShortLoop.bBuildPiece
            && ShortLoop.MaterialKind == 0, "material shortage brings the bot down from high ground", __LINE__);
        FBuildFightSituation HighFire = High;
        HighFire.bBeingShot = true;
        HighFire.Health = 80.0f;
        HighFire.RecentDamage = 0.0f;
        FBuildFightCombatState HighFireMemory = HighMemory;
        HighFireMemory.bSameAttacker = true;
        HighFireMemory.TimeSinceDamage = 0.1f;
        const FBuildFightLoopDecision HoldDefense = ChooseBuildFightLoop(HighFire, HighFireMemory, BoxStyle, 25.0f, 4500.0f);
        Check(HoldDefense.Mode == EBuildFightMode::Defense && HoldDefense.bHoldHeight && !HoldDefense.bDescend && HoldDefense.bBuildPiece
            && HoldDefense.bShoot && IsHoldPattern(HoldDefense), "defense at height holds the high ground under light fire", __LINE__);

        // 5. Style behavior: pieces before the first shot, engagement distance, defense and heal shares.
        for (const FBuildStyle& Candidate : { BoxStyle, ConeStyle, RushStyle })
        {
            const EBuildStyleRole Role = BuildStyleRole(Candidate);
            const int32_t Needed = BuildStyleCombatProfile(Role, Candidate.Seed).PiecesBeforeShot;
            FBuildFightSituation First = Base;
            First.EnemyDistance = 1200.0f;
            FBuildFightCombatState FirstMemory;
            FirstMemory.TimeSinceLastShot = 1.0f;
            FirstMemory.bFirstShotFired = false;
            FirstMemory.PiecesPlaced = 0;
            Check(!ChooseBuildFightLoop(First, FirstMemory, Candidate, 25.0f, 4500.0f).bShoot, "first shot waits for the style pieces", __LINE__);
            for (int32_t Piece = 1; Piece <= 4; ++Piece)
            {
                FirstMemory.PiecesPlaced = Piece;
                const FBuildFightLoopDecision Shot = ChooseBuildFightLoop(First, FirstMemory, Candidate, 25.0f, 4500.0f);
                Check(Shot.bShoot == (Piece >= Needed), "style fires once its piece count is placed", __LINE__);
                Check(Shot.MaxActionGap <= 0.40f && Shot.StrafeInterval <= 0.40f && Shot.ThinkDelay <= 0.40f, "style decision delays under 0.4 s", __LINE__);
            }
        }
        {
            FBuildFightSituation Far = Base;
            Far.EnemyDistance = 4000.0f;
            FBuildFightCombatState FarMemory;
            FarMemory.TimeSinceLastShot = 1.0f;
            Check(ChooseBuildFightMode(Far, FarMemory, BoxStyle, 25.0f, 4500.0f) == EBuildFightMode::None, "prudent box engages closer than the trigger", __LINE__);
            Check(ChooseBuildFightMode(Far, FarMemory, ConeStyle, 25.0f, 4500.0f) != EBuildFightMode::None, "balanced cone/edit engages at the trigger", __LINE__);
            Check(ChooseBuildFightMode(Far, FarMemory, RushStyle, 25.0f, 4500.0f) != EBuildFightMode::None, "aggressive rush engages farther", __LINE__);
            Far.EnemyDistance = 5400.0f;
            Check(ChooseBuildFightMode(Far, FarMemory, RushStyle, 25.0f, 4500.0f) == EBuildFightMode::None, "rush reach stays bounded", __LINE__);
            Check(ChooseBuildFightMode(Far, FarMemory, ConeStyle, 25.0f, 4500.0f) == EBuildFightMode::None, "cone/edit reach stays at the trigger", __LINE__);
        }
        struct FStyleDecisions
        {
            int32_t Total = 0;
            int32_t Defense = 0;
            int32_t Heal = 0;
        };
        const auto Tally = [&](const FBuildStyle& Candidate)
        {
            FStyleDecisions TallyResult;
            const auto Run = [&](const FBuildFightSituation& S, const FBuildFightCombatState& M)
            {
                const FBuildFightLoopDecision L = ChooseBuildFightLoop(S, M, Candidate, 25.0f, 4500.0f);
                ++TallyResult.Total;
                if (L.Mode == EBuildFightMode::Defense)
                {
                    ++TallyResult.Defense;
                }
                if (L.bHeal)
                {
                    ++TallyResult.Heal;
                }
                return L;
            };
            for (const float Distance : { 500.0f, 700.0f, 900.0f, 1100.0f })
            {
                FBuildFightSituation S = Base;
                S.EnemyDistance = Distance;
                FBuildFightCombatState M;
                M.TimeSinceLastShot = 1.0f;
                Run(S, M);
            }
            for (const float Distance : { 500.0f, 700.0f, 900.0f, 1100.0f })
            {
                FBuildFightSituation S = Base;
                S.EnemyDistance = Distance;
                S.bReloading = true;
                FBuildFightCombatState M;
                M.TimeSinceLastShot = 1.0f;
                Run(S, M);
            }
            for (const float Distance : { 500.0f, 700.0f, 900.0f, 1100.0f })
            {
                FBuildFightSituation S = Base;
                S.EnemyDistance = Distance;
                S.Health = 80.0f;
                S.bBeingShot = true;
                FBuildFightCombatState M;
                M.TimeSinceLastShot = 1.0f;
                M.bSameAttacker = true;
                M.TimeSinceDamage = 0.1f;
                Run(S, M);
            }
            for (const float Health : { 48.0f, 45.0f, 40.0f })
            {
                FBuildFightSituation S = Base;
                S.EnemyDistance = 700.0f;
                S.Health = Health;
                S.Shield = 50.0f;
                S.bHasHealItem = true;
                S.bBeingShot = true;
                FBuildFightCombatState M;
                M.TimeSinceLastShot = 1.0f;
                M.bSameAttacker = true;
                M.TimeSinceDamage = 0.1f;
                Run(S, M);
            }
            return TallyResult;
        };
        const FStyleDecisions BoxDecisions = Tally(BoxStyle);
        const FStyleDecisions ConeDecisions = Tally(ConeStyle);
        const FStyleDecisions RushDecisions = Tally(RushStyle);
        Check(BoxDecisions.Total == 15 && ConeDecisions.Total == 15 && RushDecisions.Total == 15, "style decision grid complete", __LINE__);
        Check(BoxDecisions.Defense > ConeDecisions.Defense && ConeDecisions.Defense > RushDecisions.Defense,
            "defense decisions ordered box, cone-edit, rush", __LINE__);
        Check(BoxDecisions.Heal > ConeDecisions.Heal && ConeDecisions.Heal > RushDecisions.Heal,
            "heal decisions ordered box, cone-edit, rush", __LINE__);
        Check(BoxDecisions.Defense == 13 && ConeDecisions.Defense == 9 && RushDecisions.Defense == 7
            && BoxDecisions.Heal == 3 && ConeDecisions.Heal == 2 && RushDecisions.Heal == 1, "style shares exact counts", __LINE__);
        const auto Percent = [](int32_t Count, int32_t Total) { return 100.0f * static_cast<float>(Count) / static_cast<float>(Total); };
        std::printf("Buildfight style decisions: box defense %d/%d (%.1f%%), heal %d/%d (%.1f%%); cone-edit defense %d/%d (%.1f%%), heal %d/%d (%.1f%%); rush defense %d/%d (%.1f%%), heal %d/%d (%.1f%%)\n",
            BoxDecisions.Defense, BoxDecisions.Total, Percent(BoxDecisions.Defense, BoxDecisions.Total), BoxDecisions.Heal, BoxDecisions.Total, Percent(BoxDecisions.Heal, BoxDecisions.Total),
            ConeDecisions.Defense, ConeDecisions.Total, Percent(ConeDecisions.Defense, ConeDecisions.Total), ConeDecisions.Heal, ConeDecisions.Total, Percent(ConeDecisions.Heal, ConeDecisions.Total),
            RushDecisions.Defense, RushDecisions.Total, Percent(RushDecisions.Defense, RushDecisions.Total), RushDecisions.Heal, RushDecisions.Total, Percent(RushDecisions.Heal, RushDecisions.Total));
        // Heal threshold by style: box at 48 HP, cone/edit at 45 HP, rush only at 40 HP (all at 40 or no shield).
        for (const float Health : { 48.0f, 45.0f, 40.0f })
        {
            FBuildFightSituation Heal = Base;
            Heal.EnemyDistance = 700.0f;
            Heal.Health = Health;
            Heal.Shield = 50.0f;
            Heal.bHasHealItem = true;
            Heal.bBeingShot = true;
            FBuildFightCombatState HealMemory;
            HealMemory.TimeSinceLastShot = 1.0f;
            HealMemory.bSameAttacker = true;
            HealMemory.TimeSinceDamage = 0.1f;
            const bool bBoxHeals = ChooseBuildFightLoop(Heal, HealMemory, BoxStyle, 25.0f, 4500.0f).bHeal;
            const bool bConeHeals = ChooseBuildFightLoop(Heal, HealMemory, ConeStyle, 25.0f, 4500.0f).bHeal;
            const bool bRushHeals = ChooseBuildFightLoop(Heal, HealMemory, RushStyle, 25.0f, 4500.0f).bHeal;
            const bool bExpectedBox = true;
            const bool bExpectedCone = Health <= 45.0f;
            const bool bExpectedRush = Health <= 40.0f;
            Check(bBoxHeals == bExpectedBox && bConeHeals == bExpectedCone && bRushHeals == bExpectedRush,
                "style heal thresholds read at 48, 45 and 40 health", __LINE__);
        }

        // 6. End of exchange: materials, low health, out of reach and third party exit cleanly, with no piece or shot.
        {
            FBuildFightSituation NoMaterials = Base;
            NoMaterials.EnemyDistance = 800.0f;
            NoMaterials.Wood = 5;
            NoMaterials.Stone = 0;
            NoMaterials.Metal = 0;
            NoMaterials.Materials = 5;
            NoMaterials.Health = 80.0f;
            NoMaterials.bBeingShot = true;
            FBuildFightCombatState NoMaterialsMemory;
            NoMaterialsMemory.TimeSinceLastShot = 1.0f;
            const FBuildFightLoopDecision NoMaterialsLoop = ChooseBuildFightLoop(NoMaterials, NoMaterialsMemory, ConeStyle, 25.0f, 4500.0f);
            Check(NoMaterialsLoop.bDisengage && NoMaterialsLoop.ExitReason == EBuildFightExitReason::NoMaterials && !NoMaterialsLoop.bBuildPiece
                && !NoMaterialsLoop.bTakeHeight && !NoMaterialsLoop.bTunnel && !NoMaterialsLoop.bRetakeHeight && !NoMaterialsLoop.bSideWall
                && !NoMaterialsLoop.bOverheadCone && !NoMaterialsLoop.bConeRequired, "materials exhausted exits with no piece", __LINE__);
            FBuildFightSituation Low = Base;
            Low.EnemyDistance = 700.0f;
            Low.Health = 35.0f;
            Low.Shield = 50.0f;
            Low.bHasHealItem = false;
            Low.bBeingShot = true;
            FBuildFightCombatState LowMemory;
            LowMemory.TimeSinceLastShot = 1.0f;
            const FBuildFightLoopDecision LowLoop = ChooseBuildFightLoop(Low, LowMemory, BoxStyle, 25.0f, 4500.0f);
            Check(LowLoop.Mode == EBuildFightMode::None && LowLoop.bDisengage && LowLoop.ExitReason == EBuildFightExitReason::LowHealth
                && !LowLoop.bBuildPiece && !LowLoop.bShoot && !LowLoop.bHeal, "low health without heal exits cleanly", __LINE__);
            Low.bHasHealItem = true;
            const FBuildFightLoopDecision KeepLoop = ChooseBuildFightLoop(Low, LowMemory, BoxStyle, 25.0f, 4500.0f);
            Check(KeepLoop.Mode == EBuildFightMode::Defense && KeepLoop.bHeal && KeepLoop.Pattern == EBuildPatternKind::RetreatBox
                && !KeepLoop.bDisengage && KeepLoop.ExitReason == EBuildFightExitReason::None, "low health with heal keeps the exchange for the heal", __LINE__);
            FBuildFightSituation Out = Base;
            Out.EnemyDistance = 6000.0f;
            FBuildFightCombatState OutMemory;
            OutMemory.TimeSinceLastShot = 1.0f;
            const FBuildFightLoopDecision OutLoop = ChooseBuildFightLoop(Out, OutMemory, RushStyle, 25.0f, 4500.0f);
            Check(OutLoop.Mode == EBuildFightMode::None && OutLoop.bDisengage && OutLoop.ExitReason == EBuildFightExitReason::OutOfReach
                && !OutLoop.bBuildPiece && !OutLoop.bShoot, "enemy out of reach exits cleanly", __LINE__);
            FBuildFightSituation Third = Base;
            Third.EnemyDistance = 800.0f;
            Third.bThirdPartyNearby = true;
            const FBuildFightLoopDecision ThirdLoop = ChooseBuildFightLoop(Third, OutMemory, RushStyle, 25.0f, 4500.0f);
            Check(ThirdLoop.Mode == EBuildFightMode::None && ThirdLoop.bDisengage && ThirdLoop.ExitReason == EBuildFightExitReason::ThirdParty
                && !ThirdLoop.bBuildPiece && !ThirdLoop.bShoot, "third player near exits cleanly", __LINE__);
        }

        // 7. Robustness: no gesture without material or target, no shot without line or weapon, never through an ally.
        {
            FBuildFightSituation NoTarget = Base;
            NoTarget.bEnemyVisible = false;
            NoTarget.bBeingShot = false;
            FBuildFightCombatState NoTargetMemory;
            const FBuildFightLoopDecision NoTargetLoop = ChooseBuildFightLoop(NoTarget, NoTargetMemory, BoxStyle, 25.0f, 4500.0f);
            Check(NoTargetLoop.Mode == EBuildFightMode::None && !NoTargetLoop.bBuildPiece && !NoTargetLoop.bShoot && !NoTargetLoop.bEdit
                && !NoTargetLoop.bRestore && !NoTargetLoop.bRepair && !NoTargetLoop.bStrafe && !NoTargetLoop.bJump,
                "no target: no gesture at all", __LINE__);
            FBuildFightSituation Ally = Base;
            Ally.EnemyDistance = 1000.0f;
            FBuildFightCombatState AllyMemory;
            AllyMemory.TimeSinceLastShot = 1.0f;
            AllyMemory.bAllyInLine = true;
            Check(!ChooseBuildFightLoop(Ally, AllyMemory, RushStyle, 25.0f, 4500.0f).bShoot, "no shot through an ally", __LINE__);
            AllyMemory.bAllyInLine = false;
            Ally.bHasWeapon = false;
            Check(!ChooseBuildFightLoop(Ally, AllyMemory, RushStyle, 25.0f, 4500.0f).bShoot, "no shot without a weapon", __LINE__);
            Ally.bHasWeapon = true;
            AllyMemory.bFirstShotFired = false;
            AllyMemory.PiecesPlaced = 0;
            const FBuildFightLoopDecision UnbuiltLoop = ChooseBuildFightLoop(Ally, AllyMemory, RushStyle, 25.0f, 4500.0f);
            Check(!UnbuiltLoop.bShoot && UnbuiltLoop.bBuildPiece, "no first shot before the style pieces without blocking construction", __LINE__);
        }

        // 8. Team support (v2.11.0): duo protection, downed/healing cover, blocking piece break and high-ground spread.
        Check(static_cast<int32_t>(ETeamBuildSupport::Count) == 6, "team support count", __LINE__);
        Check(std::wstring(TeamBuildSupportName(ETeamBuildSupport::CoverDowned)) == L"cover-downed"
            && std::wstring(TeamBuildSupportName(ETeamBuildSupport::CoverHealing)) == L"cover-healing"
            && std::wstring(TeamBuildSupportName(ETeamBuildSupport::ProtectMate)) == L"protect-mate"
            && std::wstring(TeamBuildSupportName(ETeamBuildSupport::BreakEnemyPiece)) == L"break-enemy-piece"
            && std::wstring(TeamBuildSupportName(ETeamBuildSupport::HighGroundSpread)) == L"high-ground-spread"
            && std::wstring(TeamBuildSupportName(ETeamBuildSupport::None)) == L"none", "team support names", __LINE__);
        FTeamBuildSituation TeamBase;
        TeamBase.bTeammateNearby = true;
        TeamBase.TeammateDistance = 500.0f;
        TeamBase.bTeammateBuilding = true;
        TeamBase.bCanPay = true;
        TeamBase.bThreatKnown = true;
        TeamBase.bThreatNearby = true;
        TeamBase.MateEdgeSide = 1;
        const FTeamBuildDecision ProtectWall = ChooseTeamBuildSupport(TeamBase, 0x55u);
        Check(ProtectWall.Support == ETeamBuildSupport::ProtectMate && ProtectWall.bBuildPiece && ProtectWall.bProtectThreatSide
            && ProtectWall.Pattern == EBuildPatternKind::SimpleWall && !ProtectWall.bUseCone && !ProtectWall.bAvoidMateLine,
            "duo protection: wall on the threat side when the mate line stays open", __LINE__);
        FTeamBuildSituation TeamBlocked = TeamBase;
        TeamBlocked.bMateWallWouldBlockLine = true;
        const FTeamBuildDecision ProtectCone = ChooseTeamBuildSupport(TeamBlocked, 0x55u);
        Check(ProtectCone.Support == ETeamBuildSupport::ProtectMate && ProtectCone.bBuildPiece && ProtectCone.bUseCone
            && ProtectCone.Pattern == EBuildPatternKind::ConeOnSelf && ProtectCone.bAvoidMateLine, "duo protection: cone avoids the mate firing line", __LINE__);
        FTeamBuildSituation TeamOwnLine = TeamBase;
        TeamOwnLine.bOwnWallWouldBlockLine = true;
        Check(ChooseTeamBuildSupport(TeamOwnLine, 0x55u).bUseCone, "duo protection: cone also avoids the bot own fire line", __LINE__);
        FTeamBuildSituation TeamNoThreat = TeamBase;
        TeamNoThreat.bThreatKnown = false;
        TeamNoThreat.bThreatNearby = false;
        const FTeamBuildDecision ProtectConeUnknown = ChooseTeamBuildSupport(TeamNoThreat, 0x55u);
        Check(ProtectConeUnknown.Support == ETeamBuildSupport::ProtectMate && ProtectConeUnknown.bUseCone && ProtectConeUnknown.bBuildPiece,
            "duo protection: cone when the threat is unknown", __LINE__);
        FTeamBuildSituation TeamNoMaterial = TeamBase;
        TeamNoMaterial.bCanPay = false;
        const FTeamBuildDecision ProtectBroke = ChooseTeamBuildSupport(TeamNoMaterial, 0x55u);
        Check(ProtectBroke.Support == ETeamBuildSupport::ProtectMate && !ProtectBroke.bBuildPiece, "duo protection: no piece without material", __LINE__);
        FTeamBuildSituation TeamCovered = TeamBase;
        TeamCovered.bMateHasCover = true;
        Check(!ChooseTeamBuildSupport(TeamCovered, 0x55u).bBuildPiece, "duo protection: no piece when the mate already has cover", __LINE__);
        FTeamBuildSituation MateDown = TeamBase;
        MateDown.bTeammateBuilding = false;
        MateDown.bTeammateDown = true;
        const FTeamBuildDecision DownBox = ChooseTeamBuildSupport(MateDown, 0x55u);
        Check(DownBox.Support == ETeamBuildSupport::CoverDowned && DownBox.bBuildPiece && DownBox.bUseBox && DownBox.bProtectThreatSide
            && DownBox.Pattern == EBuildPatternKind::RetreatBox, "downed mate under threat: box cover first", __LINE__);
        MateDown.bThreatNearby = false;
        MateDown.bThreatKnown = false;
        const FTeamBuildDecision DownCone = ChooseTeamBuildSupport(MateDown, 0x55u);
        Check(DownCone.Support == ETeamBuildSupport::CoverDowned && DownCone.bBuildPiece && DownCone.bUseCone && DownCone.bAvoidMateLine
            && DownCone.Pattern == EBuildPatternKind::ConeOnSelf, "downed mate without threat: cone cover", __LINE__);
        MateDown.bMateHasCover = true;
        Check(!ChooseTeamBuildSupport(MateDown, 0x55u).bBuildPiece, "downed mate under cover: revive can run", __LINE__);
        MateDown.bMateHasCover = false;
        MateDown.bThreatKnown = true;
        MateDown.bMateWallWouldBlockLine = false;
        MateDown.bOwnWallWouldBlockLine = false;
        const FTeamBuildDecision DownWall = ChooseTeamBuildSupport(MateDown, 0x55u);
        Check(DownWall.Support == ETeamBuildSupport::CoverDowned && DownWall.Pattern == EBuildPatternKind::SimpleWall && !DownWall.bUseCone,
            "downed mate with known threat and clear line: wall cover", __LINE__);
        FTeamBuildSituation MateHealing = TeamBase;
        MateHealing.bTeammateBuilding = false;
        MateHealing.bTeammateHealing = true;
        const FTeamBuildDecision HealBox = ChooseTeamBuildSupport(MateHealing, 0x55u);
        Check(HealBox.Support == ETeamBuildSupport::CoverHealing && HealBox.bBuildPiece && HealBox.bUseBox, "healing mate under threat: box cover first", __LINE__);
        MateHealing.bThreatNearby = false;
        MateHealing.bThreatKnown = false;
        const FTeamBuildDecision HealCone = ChooseTeamBuildSupport(MateHealing, 0x55u);
        Check(HealCone.Support == ETeamBuildSupport::CoverHealing && HealCone.bUseCone && HealCone.bAvoidMateLine, "healing mate without threat: cone cover", __LINE__);
        FTeamBuildSituation BreakMate = TeamBase;
        BreakMate.bEnemyPieceBlocksMate = true;
        BreakMate.bBlockingPieceIsCone = true;
        const FTeamBuildDecision BreakCone = ChooseTeamBuildSupport(BreakMate, 0x55u);
        Check(BreakCone.Support == ETeamBuildSupport::BreakEnemyPiece && BreakCone.bBreakEnemyPiece && BreakCone.bMatePieceFirst
            && BreakCone.Pattern == EBuildPatternKind::EnemyConeEdit, "enemy cone blocking the mate is broken first", __LINE__);
        BreakMate.bEnemyPieceBlocksMate = false;
        BreakMate.bEnemyPieceBlocksSelf = true;
        BreakMate.bBlockingPieceIsCone = false;
        BreakMate.bBlockingPieceIsRamp = true;
        const FTeamBuildDecision BreakRamp = ChooseTeamBuildSupport(BreakMate, 0x55u);
        Check(BreakRamp.Support == ETeamBuildSupport::BreakEnemyPiece && BreakRamp.bBreakEnemyPiece && !BreakRamp.bMatePieceFirst
            && BreakRamp.Pattern == EBuildPatternKind::EnemyRampEdit, "enemy ramp blocking the bot fire is broken second", __LINE__);
        BreakMate.bBlockingPieceIsRamp = false;
        Check(ChooseTeamBuildSupport(BreakMate, 0x55u).Pattern == EBuildPatternKind::WallWindowEdit, "enemy wall blocking the fire targets a wall window", __LINE__);
        FTeamBuildSituation HighGroundTeam;
        HighGroundTeam.bTeammateNearby = true;
        HighGroundTeam.TeammateDistance = 120.0f;
        HighGroundTeam.bSelfHighGround = true;
        HighGroundTeam.bTeammateHighGround = true;
        HighGroundTeam.bSameHighGroundCell = true;
        HighGroundTeam.bCanPay = true;
        HighGroundTeam.MateEdgeSide = 1;
        const FTeamBuildDecision SpreadEven = ChooseTeamBuildSupport(HighGroundTeam, 0x00u);
        HighGroundTeam.MateEdgeSide = 3;
        const FTeamBuildDecision SpreadMate = ChooseTeamBuildSupport(HighGroundTeam, 0x00u);
        Check(SpreadEven.Support == ETeamBuildSupport::HighGroundSpread && SpreadEven.EdgeSide == 3 && SpreadMate.EdgeSide == 1
            && SpreadEven.bSpreadEdge && SpreadEven.bMoveToEdge && SpreadEven.bUseEdgeWall && SpreadEven.bUseCone && SpreadEven.bBuildPiece,
            "two high-ground mates split opposite edges with cone and edge wall", __LINE__);
        HighGroundTeam.MateEdgeSide = 1;
        const FTeamBuildDecision SpreadOdd = ChooseTeamBuildSupport(HighGroundTeam, 0x02u);
        Check(SpreadOdd.Support == ETeamBuildSupport::HighGroundSpread && SpreadOdd.EdgeSide == 3 && !SpreadOdd.bUseCone && SpreadOdd.bUseEdgeWall && SpreadOdd.bBuildPiece,
            "high-ground cone duty is distributed between the two bots", __LINE__);
        HighGroundTeam.bCanPay = false;
        const FTeamBuildDecision SpreadBroke = ChooseTeamBuildSupport(HighGroundTeam, 0x00u);
        Check(SpreadBroke.Support == ETeamBuildSupport::HighGroundSpread && SpreadBroke.bMoveToEdge && !SpreadBroke.bBuildPiece && !SpreadBroke.bUseCone && !SpreadBroke.bUseEdgeWall,
            "high-ground spread moves to the free edge without material", __LINE__);
        HighGroundTeam.bCanPay = true;
        HighGroundTeam.bSameHighGroundCell = false;
        HighGroundTeam.TeammateDistance = 500.0f;
        HighGroundTeam.bTeammateBuilding = true;
        Check(ChooseTeamBuildSupport(HighGroundTeam, 0x00u).Support == ETeamBuildSupport::ProtectMate, "distant high-ground mates keep normal duo protection", __LINE__);
        FTeamBuildSituation NoMate;
        const FTeamBuildDecision Alone = ChooseTeamBuildSupport(NoMate, 0x55u);
        Check(Alone.Support == ETeamBuildSupport::None && !Alone.bBuildPiece && !Alone.bBreakEnemyPiece, "no nearby mate: no team action", __LINE__);
    }

    void TestBuildFightExtended()
    {
        using namespace CustomBots;
        const uint32_t MixSeed = 0x2EC00000u;
        const auto FindStyle = [MixSeed](EBuildPatternKind Required, EBuildPatternKind Avoid = EBuildPatternKind::Count)
        {
            for (int32_t Lane = 0; Lane < 1024; ++Lane)
            {
                const FBuildStyle Candidate = BuildStyleForBot(BuildSeedForBot(Lane, MixSeed));
                if (StyleHasPattern(Candidate, Required) && (Avoid == EBuildPatternKind::Count || !StyleHasPattern(Candidate, Avoid)))
                {
                    return Candidate;
                }
            }
            return FBuildStyle();
        };
        FBuildFightSituation Base;
        Base.EnemyDistance = 800.0f;
        Base.bEnemyVisible = true;
        Base.bHasWeapon = true;
        Base.Health = 100.0f;
        Base.Shield = 50.0f;
        Base.Wood = 200;
        Base.Materials = 200;
        Base.HeldWeapon = EHeldWeapon::Rifle;
        FBuildFightCombatState Memory;
        Memory.TimeSinceLastShot = 1.0f;

        // Height climb: double ramp when the style has it, cone jump when the style has it without double ramp.
        const FBuildStyle DoubleStyle = FindStyle(EBuildPatternKind::DoubleRamp);
        FBuildFightSituation Climb = Base;
        Climb.bEnemyAbove = true;
        Climb.HeightDelta = 420.0f;
        FBuildFightCombatState ClimbMemory = Memory;
        ClimbMemory.bOverheadConePlaced = true;
        const FBuildFightLoopDecision DoubleLoop = ChooseBuildFightLoop(Climb, ClimbMemory, DoubleStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(DoubleStyle, EBuildPatternKind::DoubleRamp) && DoubleLoop.Mode == EBuildFightMode::Height
            && DoubleLoop.bTakeHeight && DoubleLoop.bBuildPiece && DoubleLoop.Pattern == EBuildPatternKind::DoubleRamp,
            "double ramp climbs toward an enemy above", __LINE__);
        const FBuildStyle ConeJumpStyle = FindStyle(EBuildPatternKind::ConeJump, EBuildPatternKind::DoubleRamp);
        const FBuildFightLoopDecision ConeJumpLoop = ChooseBuildFightLoop(Climb, ClimbMemory, ConeJumpStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(ConeJumpStyle, EBuildPatternKind::ConeJump) && ConeJumpLoop.Mode == EBuildFightMode::Height
            && ConeJumpLoop.bTakeHeight && ConeJumpLoop.bBuildPiece && ConeJumpLoop.Pattern == EBuildPatternKind::ConeJump,
            "cone jump changes level quickly toward an enemy above", __LINE__);

        // Height surplus: enemy already above an existing ramp, the cone goes above the ramp first.
        const FBuildStyle HeightSpaceStyle = FindStyle(EBuildPatternKind::HeightSurplus);
        FBuildFightSituation Surplus = Climb;
        FBuildFightCombatState SurplusMemory = ClimbMemory;
        SurplusMemory.RushLevel = 1;
        const FBuildFightLoopDecision SurplusLoop = ChooseBuildFightLoop(Surplus, SurplusMemory, HeightSpaceStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(HeightSpaceStyle, EBuildPatternKind::HeightSurplus) && SurplusLoop.Mode == EBuildFightMode::Height
            && SurplusLoop.Pattern == EBuildPatternKind::HeightSurplus && SurplusLoop.bBuildPiece,
            "height surplus cones over an existing ramp when the enemy gains ground", __LINE__);

        // Exposed rush: ramp and side wall go up together.
        const FBuildStyle SideWallStyle = FindStyle(EBuildPatternKind::RampSideWall);
        FBuildFightSituation Exposed = Base;
        Exposed.EnemyDistance = 400.0f;
        Exposed.bEnemyRushing = true;
        Exposed.bShotgunRush = true;
        Exposed.HeldWeapon = EHeldWeapon::Shotgun;
        const FBuildFightLoopDecision SideWallLoop = ChooseBuildFightLoop(Exposed, Memory, SideWallStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(SideWallStyle, EBuildPatternKind::RampSideWall) && SideWallLoop.Mode == EBuildFightMode::Rush
            && SideWallLoop.Pattern == EBuildPatternKind::RampSideWall && SideWallLoop.bBuildPiece && SideWallLoop.bTakeHeight,
            "ramp and side wall answer an exposed rush", __LINE__);

        // Partial box while reloading and covered exit under fire.
        const FBuildStyle CornerStyle = FindStyle(EBuildPatternKind::BoxCorner);
        FBuildFightSituation Reloading = Base;
        Reloading.EnemyDistance = 700.0f;
        Reloading.bBeingShot = true;
        Reloading.bReloading = true;
        Reloading.Health = 80.0f;
        const FBuildFightLoopDecision CornerLoop = ChooseBuildFightLoop(Reloading, Memory, CornerStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(CornerStyle, EBuildPatternKind::BoxCorner) && CornerLoop.Mode == EBuildFightMode::Defense
            && CornerLoop.Pattern == EBuildPatternKind::BoxCorner && CornerLoop.bBuildPiece,
            "box corner protects the exposed side while reloading", __LINE__);
        const FBuildStyle ExitStyle = FindStyle(EBuildPatternKind::ExitCover);
        FBuildFightSituation UnderFire = Base;
        UnderFire.EnemyDistance = 500.0f;
        UnderFire.bBeingShot = true;
        UnderFire.Health = 80.0f;
        const FBuildFightLoopDecision ExitCoverLoop = ChooseBuildFightLoop(UnderFire, Memory, ExitStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(ExitStyle, EBuildPatternKind::ExitCover) && ExitCoverLoop.Mode == EBuildFightMode::Defense
            && ExitCoverLoop.Pattern == EBuildPatternKind::ExitCover && ExitCoverLoop.bBuildPiece,
            "exit cover puts a wall ahead then a lateral wall under fire", __LINE__);

        // Counter-constructions chosen from the real detected enemy piece.
        const FBuildStyle AntiBoxStyle = FindStyle(EBuildPatternKind::AntiBox);
        FBuildFightSituation Boxed = Base;
        Boxed.EnemyDistance = 750.0f;
        Boxed.bEnemyWallBlocks = true;
        FBuildFightCombatState BoxedMemory = Memory;
        BoxedMemory.bEnemyPieceBlocks = true;
        const FBuildFightLoopDecision AntiBoxLoop = ChooseBuildFightLoop(Boxed, BoxedMemory, AntiBoxStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(AntiBoxStyle, EBuildPatternKind::AntiBox) && AntiBoxLoop.Mode == EBuildFightMode::Edit
            && AntiBoxLoop.bEdit && AntiBoxLoop.bBreakEnemyPiece && AntiBoxLoop.Pattern == EBuildPatternKind::AntiBox && !AntiBoxLoop.bBuildPiece,
            "anti-box breaks the closed wall or roof with the pickaxe", __LINE__);
        const FBuildStyle AntiTunnelStyle = FindStyle(EBuildPatternKind::AntiTunnel);
        FBuildFightSituation Tunneling = Boxed;
        Tunneling.bEnemyRushing = true;
        FBuildFightCombatState TunnelingMemory = BoxedMemory;
        TunnelingMemory.bEnemyRushing = true;
        const FBuildFightLoopDecision AntiTunnelLoop = ChooseBuildFightLoop(Tunneling, TunnelingMemory, AntiTunnelStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(AntiTunnelStyle, EBuildPatternKind::AntiTunnel) && AntiTunnelLoop.Mode == EBuildFightMode::Rush
            && AntiTunnelLoop.Pattern == EBuildPatternKind::AntiTunnel && AntiTunnelLoop.bBuildPiece && !AntiTunnelLoop.bEdit,
            "anti-tunnel cuts the enemy tunnel with a wall and a ramp", __LINE__);
        const FBuildStyle CounterRampStyle = FindStyle(EBuildPatternKind::CounterRamp);
        FBuildFightSituation Ramping = Base;
        Ramping.EnemyDistance = 700.0f;
        Ramping.bEnemyRampBlocks = true;
        FBuildFightCombatState RampingMemory = Memory;
        RampingMemory.bEnemyPieceBlocks = true;
        RampingMemory.bEnemyRushing = true;
        const FBuildFightLoopDecision CounterRampLoop = ChooseBuildFightLoop(Ramping, RampingMemory, CounterRampStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(CounterRampStyle, EBuildPatternKind::CounterRamp) && CounterRampLoop.Mode == EBuildFightMode::Height
            && CounterRampLoop.Pattern == EBuildPatternKind::CounterRamp && CounterRampLoop.bBuildPiece && CounterRampLoop.bTakeHeight,
            "counter-ramp cones then ramps above the enemy ramp", __LINE__);
        const FBuildStyle AntiConeStyle = FindStyle(EBuildPatternKind::AntiCone);
        FBuildFightSituation ConeBlock = Base;
        ConeBlock.EnemyDistance = 700.0f;
        ConeBlock.bEnemyConeBlocks = true;
        FBuildFightCombatState ConeMemory = Memory;
        ConeMemory.bEnemyPieceBlocks = true;
        const FBuildFightLoopDecision AntiConeLoop = ChooseBuildFightLoop(ConeBlock, ConeMemory, AntiConeStyle, 25.0f, 4500.0f);
        Check(StyleHasPattern(AntiConeStyle, EBuildPatternKind::AntiCone) && AntiConeLoop.Mode == EBuildFightMode::Edit
            && AntiConeLoop.bEdit && AntiConeLoop.bBreakEnemyPiece && AntiConeLoop.Pattern == EBuildPatternKind::AntiCone && !AntiConeLoop.bBuildPiece,
            "anti-cone edits or breaks the cone before firing", __LINE__);

        // New kinds are optional and varied: no bot gets all of them, every bot keeps 14 to 16 patterns.
        int32_t NewKindsPerBot[32] = {};
        int32_t KindPresent[4] = {};
        for (int32_t Lane = 0; Lane < 32; ++Lane)
        {
            const FBuildStyle Candidate = BuildStyleForBot(BuildSeedForBot(Lane, MixSeed));
            Check(Candidate.PatternCount >= 14 && Candidate.PatternCount <= BuildStyleMaxPatterns, "extended styles keep 14 to 16 patterns", __LINE__);
            const EBuildPatternKind NewKinds[10] = { EBuildPatternKind::DoubleRamp, EBuildPatternKind::RampSideWall, EBuildPatternKind::ConeJump,
                EBuildPatternKind::BoxCorner, EBuildPatternKind::ExitCover, EBuildPatternKind::HeightSurplus,
                EBuildPatternKind::AntiBox, EBuildPatternKind::AntiTunnel, EBuildPatternKind::CounterRamp, EBuildPatternKind::AntiCone };
            for (int32_t Index = 0; Index < 10; ++Index)
            {
                if (FindStylePattern(Candidate, NewKinds[Index]) >= 0)
                {
                    ++NewKindsPerBot[Lane];
                    if (Index >= 6)
                    {
                        ++KindPresent[Index - 6];
                    }
                }
            }
        }
        bool bVariedNewKinds = true;
        bool bAnyNewKind = false;
        bool bAllNewKinds = false;
        for (int32_t Lane = 0; Lane < 32; ++Lane)
        {
            bVariedNewKinds = bVariedNewKinds && NewKindsPerBot[Lane] >= 1 && NewKindsPerBot[Lane] < 10;
            bAnyNewKind = bAnyNewKind || NewKindsPerBot[Lane] > 0;
            bAllNewKinds = bAllNewKinds || NewKindsPerBot[Lane] == 10;
        }
        Check(bVariedNewKinds && bAnyNewKind && !bAllNewKinds, "new patterns are optional and vary per bot", __LINE__);
        Check(KindPresent[0] + KindPresent[1] + KindPresent[2] + KindPresent[3] > 0, "counter kinds appear across bot styles", __LINE__);
    }

    void TestLoad100Bots()
    {
        using namespace CustomBots;
        constexpr int32_t Bots = 100;
        constexpr int32_t Ticks = 1800;
        constexpr double BudgetMs = 15.0;
        struct FBotLoad
        {
            uint32_t Seed = 0;
            int32_t Counter = 0;
            FBuildStyle Style;
            uint64_t ProfileSignature = 0;
            FBrainMemory Memory;
            FBotSnapshot Snapshot;
        };
        FBotLoad Load[Bots];
        double TickTimes[Ticks] = {};
        int32_t RoleCounts[3] = {};
        int32_t RoleLoops[3] = {};
        int32_t RoleDefense[3] = {};
        int32_t RoleHeal[3] = {};
        int32_t RoleShots[3] = {};
        int32_t RoleDistinctProfiles[3] = {};
        int32_t TeamProtections = 0;
        int32_t TeamProtectMate = 0;
        int32_t TeamCoverDowned = 0;
        int32_t TeamCoverHealing = 0;
        int32_t TeamHighGround = 0;
        int32_t TeamBreaks = 0;
        int32_t RolePatternSlots[3] = {};
        int32_t RoleConstructionSlots[3] = {};
        int32_t RoleCounterSlots[3] = {};
        int32_t RoleCounterDecisions[3] = {};
        int32_t RoleConstructionDecisions[3] = {};
        int32_t TotalDecisions = 0;
        int32_t CounterDecisions = 0;
        int32_t ConstructionDecisions = 0;
        int32_t LoopCounterDecisions = 0;
        int32_t LoopConstructionDecisions = 0;
        const auto IsConstructionKind = [](EBuildPatternKind Kind)
        {
            return Kind == EBuildPatternKind::DoubleRamp || Kind == EBuildPatternKind::RampSideWall || Kind == EBuildPatternKind::ConeJump
                || Kind == EBuildPatternKind::BoxCorner || Kind == EBuildPatternKind::ExitCover || Kind == EBuildPatternKind::HeightSurplus;
        };
        for (int32_t Bot = 0; Bot < Bots; ++Bot)
        {
            Load[Bot].Seed = BuildSeedForBot(Bot, 0x5EED0000u);
            Load[Bot].Style = BuildStyleForBot(Load[Bot].Seed);
            const int32_t RoleIndex = static_cast<int32_t>(BuildStyleRole(Load[Bot].Style));
            const FBuildStyleCombatProfile Profile = BuildStyleCombatProfile(static_cast<EBuildStyleRole>(RoleIndex), Load[Bot].Style.Seed);
            Load[Bot].ProfileSignature = static_cast<uint64_t>(Profile.EngageDistanceScale * 1000.0f) * 100000000ull
                + static_cast<uint64_t>(Profile.PiecesBeforeShot) * 10000000ull + static_cast<uint64_t>(Profile.DefenseShare * 10000.0f) * 100ull
                + static_cast<uint64_t>(Profile.HealShare * 10000.0f);
            bool bNewProfile = true;
            for (int32_t Other = 0; Other < Bot; ++Other)
            {
                if (static_cast<int32_t>(BuildStyleRole(Load[Other].Style)) == RoleIndex && Load[Other].ProfileSignature == Load[Bot].ProfileSignature)
                {
                    bNewProfile = false;
                    break;
                }
            }
            if (bNewProfile)
            {
                ++RoleDistinctProfiles[RoleIndex];
            }
            for (int32_t Slot = 0; Slot < Load[Bot].Style.PatternCount; ++Slot)
            {
                const EBuildPatternKind Kind = Load[Bot].Style.Order[Slot];
                ++RolePatternSlots[RoleIndex];
                if (IsConstructionKind(Kind))
                {
                    ++RoleConstructionSlots[RoleIndex];
                }
                if (IsCounterPatternKind(Kind))
                {
                    ++RoleCounterSlots[RoleIndex];
                }
            }
            Load[Bot].Snapshot.bEnemyPresent = true;
            Load[Bot].Snapshot.bHasPOI = true;
            ++RoleCounts[RoleIndex];
        }
        Check(RoleCounts[0] > 0 && RoleCounts[1] > 0 && RoleCounts[2] > 0, "load run has the three style roles", __LINE__);
        Check(RoleDistinctProfiles[0] > 1 && RoleDistinctProfiles[1] > 1 && RoleDistinctProfiles[2] > 1, "each role has distinct per-bot profiles", __LINE__);
        double TotalBrainMs = 0.0;
        double TotalTickMs = 0.0;
        double MaxTickMs = 0.0;
        int32_t Reports = 0;
        int32_t BrainUpdates = 0;
        int32_t ActiveLoops = 0;
        for (int32_t Tick = 0; Tick < Ticks; ++Tick)
        {
            const auto TickStart = std::chrono::steady_clock::now();
            for (int32_t Bot = 0; Bot < Bots; ++Bot)
            {
                const auto BrainStart = std::chrono::steady_clock::now();
                FBotLoad& State = Load[Bot];
                State.Snapshot.bEnemyVisible = ((Tick + Bot) % 4) != 0;
                const float EnemyDistance = 500.0f + static_cast<float>((Bot * 37) % 3000);
                State.Snapshot.Health = 20.0f + static_cast<float>((Tick + Bot * 13) % 81);
                State.Snapshot.Materials = 150;
                State.Snapshot.bNeedsHeal = State.Snapshot.Health < 35.0f;
                State.Snapshot.bInStorm = (Bot % 17 == 0) && (Tick % 120 < 10);
                State.Memory.State = ChooseState(State.Snapshot, State.Memory);
                const EBuildPhase Phase = BuildPhaseForAlive(Bots - (Tick / 12), 50, 20);
                FBuildFightSituation Situation;
                Situation.Health = State.Snapshot.Health;
                Situation.EnemyDistance = EnemyDistance;
                Situation.bEnemyVisible = State.Snapshot.bEnemyVisible;
                Situation.bBeingShot = ((Tick + Bot) % 7) == 0;
                Situation.bHasWeapon = true;
                Situation.bHasSniper = (Bot % 11 == 0);
                Situation.bHasHealItem = ((Tick + Bot) % 3) != 0;
                Situation.Materials = 150;
                const float Roll = static_cast<float>((Tick * 31 + Bot * 17) % 1000) / 1000.0f;
                Situation.Shield = 50.0f;
                Situation.Wood = 150;
                Situation.Stone = 20;
                Situation.Metal = 10;
                Situation.HeldWeapon = (Bot % 5 == 0) ? EHeldWeapon::Shotgun : EHeldWeapon::Rifle;
                const int32_t Scenario = (Tick + Bot * 5) % 20;
                Situation.bBeingShot = Situation.bBeingShot || Scenario <= 2 || Scenario == 9 || Scenario == 12;
                Situation.bEnemyConeBlocks = Scenario == 0 || Scenario == 7;
                Situation.bEnemyRampBlocks = Scenario == 1 || Scenario == 8;
                Situation.bEnemyWallBlocks = Scenario == 2 || Scenario == 9 || Scenario == 10;
                Situation.bEnemyRushing = Situation.bEnemyWallBlocks || Scenario == 11;
                Situation.bEnemyAbove = Scenario == 12 || Scenario == 16;
                Situation.HeightDelta = Situation.bEnemyAbove ? 420.0f : 0.0f;
                Situation.bReloading = Scenario == 13;
                Situation.bEnemyFleeing = Scenario == 14;
                const FBuildStyle& Style = State.Style;
                const int32_t RoleIndex = static_cast<int32_t>(BuildStyleRole(Style));
                const FBuildFightDecision Decision = ChooseBuildPattern(Situation, Style, State.Counter, Phase, 8, 4500.0f, 30, 25.0f, 0.12f, Roll);
                FBuildFightCombatState Combat;
                Combat.TimeSinceLastShot = static_cast<float>((Tick + Bot) % 9) * 0.03f;
                Combat.TimeSinceDamage = static_cast<float>((Tick + Bot * 3) % 13) * 0.25f;
                Combat.bSameAttacker = Situation.bBeingShot;
                Combat.bEnemyRushing = Situation.bEnemyRushing;
                Combat.bEnemyPieceBlocks = Situation.bEnemyConeBlocks || Situation.bEnemyRampBlocks || Situation.bEnemyWallBlocks;
                Combat.bContactConePlaced = ((Tick + Bot) % 5) != 0;
                Combat.bIndoors = (Bot % 19) == 0;
                const FBuildFightLoopDecision Loop = ChooseBuildFightLoop(Situation, Combat, Style, 25.0f, 4500.0f);
                if (Decision.bEngage)
                {
                    ++TotalDecisions;
                    if (IsCounterPatternKind(Decision.Kind))
                    {
                        ++CounterDecisions;
                        ++RoleCounterDecisions[RoleIndex];
                    }
                    if (IsConstructionKind(Decision.Kind))
                    {
                        ++ConstructionDecisions;
                        ++RoleConstructionDecisions[RoleIndex];
                    }
                }
                if ((Loop.bBuildPiece || Loop.bEdit) && IsCounterPatternKind(Loop.Pattern))
                {
                    ++LoopCounterDecisions;
                }
                if (Loop.bBuildPiece && IsConstructionKind(Loop.Pattern))
                {
                    ++LoopConstructionDecisions;
                }
                FTeamBuildSituation TeamSituation;
                TeamSituation.bTeammateNearby = true;
                TeamSituation.TeammateDistance = 350.0f;
                TeamSituation.bCanPay = Situation.Materials >= 30;
                TeamSituation.bThreatKnown = true;
                TeamSituation.bThreatNearby = true;
                TeamSituation.MateEdgeSide = ((Bot & 1) != 0) ? 1 : 3;
                switch ((Tick + Bot) % 6)
                {
                case 0:
                    TeamSituation.bTeammateBuilding = true;
                    break;
                case 1:
                    TeamSituation.bTeammateDown = true;
                    TeamSituation.bThreatNearby = false;
                    TeamSituation.bThreatKnown = false;
                    break;
                case 2:
                    TeamSituation.bTeammateHealing = true;
                    TeamSituation.bThreatNearby = false;
                    TeamSituation.bThreatKnown = false;
                    break;
                case 3:
                    TeamSituation.bTeammateBuilding = true;
                    TeamSituation.bEnemyPieceBlocksMate = true;
                    TeamSituation.bBlockingPieceIsCone = true;
                    break;
                case 4:
                    TeamSituation.bTeammateBuilding = true;
                    TeamSituation.bEnemyPieceBlocksSelf = true;
                    TeamSituation.bBlockingPieceIsRamp = true;
                    break;
                default:
                    TeamSituation.bSelfHighGround = true;
                    TeamSituation.bTeammateHighGround = true;
                    TeamSituation.bSameHighGroundCell = true;
                    break;
                }
                const FTeamBuildDecision TeamDecision = ChooseTeamBuildSupport(TeamSituation, Style.Seed);
                if (TeamDecision.bBuildPiece)
                {
                    ++TeamProtections;
                }
                if (TeamDecision.Support == ETeamBuildSupport::ProtectMate)
                {
                    ++TeamProtectMate;
                }
                else if (TeamDecision.Support == ETeamBuildSupport::CoverDowned)
                {
                    ++TeamCoverDowned;
                }
                else if (TeamDecision.Support == ETeamBuildSupport::CoverHealing)
                {
                    ++TeamCoverHealing;
                }
                else if (TeamDecision.Support == ETeamBuildSupport::HighGroundSpread)
                {
                    ++TeamHighGround;
                }
                else if (TeamDecision.Support == ETeamBuildSupport::BreakEnemyPiece)
                {
                    ++TeamBreaks;
                }
                ++RoleLoops[RoleIndex];
                if (Loop.Mode == EBuildFightMode::Defense)
                {
                    ++RoleDefense[RoleIndex];
                }
                if (Loop.bHeal)
                {
                    ++RoleHeal[RoleIndex];
                }
                if (Loop.bShoot)
                {
                    ++RoleShots[RoleIndex];
                }
                if (Loop.Mode != EBuildFightMode::None)
                {
                    ++ActiveLoops;
                }
                if (Decision.bEngage)
                {
                    ++State.Counter;
                    const FBuildPattern Pattern = BuildPatternForSeed(Decision.Seed, Decision.PatternIndex);
                    const uint64_t Signature = TestPatternSignature(Pattern);
                    (void)Signature;
                    if ((Tick + Bot) % 10 == 0)
                    {
                        const int32_t NextSlot = NextBuildStyleSlot(Style, Decision.PatternIndex, false);
                        Check(NextSlot >= 0, "load next style slot", __LINE__);
                    }
                }
                const auto BrainEnd = std::chrono::steady_clock::now();
                TotalBrainMs += std::chrono::duration<double, std::milli>(BrainEnd - BrainStart).count();
                ++BrainUpdates;
            }
            const auto TickEnd = std::chrono::steady_clock::now();
            const double TickMs = std::chrono::duration<double, std::milli>(TickEnd - TickStart).count();
            TickTimes[Tick] = TickMs;
            TotalTickMs += TickMs;
            if (TickMs > MaxTickMs)
            {
                MaxTickMs = TickMs;
            }
            if (TickMs > BudgetMs)
            {
                ++Reports;
            }
        }
        std::sort(TickTimes, TickTimes + Ticks);
        const double P99TickMs = TickTimes[static_cast<int32_t>((Ticks - 1) * 99 / 100)];
        const double AvgBrainMs = TotalBrainMs / static_cast<double>(BrainUpdates);
        const double AvgTickMs = TotalTickMs / static_cast<double>(Ticks);
        std::printf("Load 100 bots: %d ticks, %d brain updates, avg brain %.4f ms/bot, avg tick %.4f ms, p99 tick %.4f ms, max tick %.4f ms, budget %.1f ms, reports %d\n",
            Ticks, BrainUpdates, AvgBrainMs, AvgTickMs, P99TickMs, MaxTickMs, BudgetMs, Reports);
        const auto RolePercent = [](int32_t Count, int32_t Total) { return Total > 0 ? 100.0f * static_cast<float>(Count) / static_cast<float>(Total) : 0.0f; };
        std::printf("Load style decisions: box loops %d defense %d (%.1f%%) heal %d (%.1f%%) shots %d; cone-edit loops %d defense %d (%.1f%%) heal %d (%.1f%%) shots %d; rush loops %d defense %d (%.1f%%) heal %d (%.1f%%) shots %d\n",
            RoleLoops[0], RoleDefense[0], RolePercent(RoleDefense[0], RoleLoops[0]), RoleHeal[0], RolePercent(RoleHeal[0], RoleLoops[0]), RoleShots[0],
            RoleLoops[2], RoleDefense[2], RolePercent(RoleDefense[2], RoleLoops[2]), RoleHeal[2], RolePercent(RoleHeal[2], RoleLoops[2]), RoleShots[2],
            RoleLoops[1], RoleDefense[1], RolePercent(RoleDefense[1], RoleLoops[1]), RoleHeal[1], RolePercent(RoleHeal[1], RoleLoops[1]), RoleShots[1]);
        std::printf("Load style profiles: box %d bots distinct %d; cone-edit %d bots distinct %d; rush %d bots distinct %d; team protections %d (protect %d, downed %d, healing %d, high-ground %d), enemy breaks %d\n",
            RoleCounts[0], RoleDistinctProfiles[0], RoleCounts[1], RoleDistinctProfiles[1], RoleCounts[2], RoleDistinctProfiles[2],
            TeamProtections, TeamProtectMate, TeamCoverDowned, TeamCoverHealing, TeamHighGround, TeamBreaks);
        const int32_t CounterBasisPoints = TotalDecisions > 0 ? (CounterDecisions * 10000) / TotalDecisions : 0;
        std::printf("Load pattern mix: box %d slots (extended %d, counters %d) counter decisions %d extended decisions %d; cone-edit %d slots (extended %d, counters %d) counter decisions %d extended decisions %d; rush %d slots (extended %d, counters %d) counter decisions %d extended decisions %d\n",
            RolePatternSlots[0], RoleConstructionSlots[0], RoleCounterSlots[0], RoleCounterDecisions[0], RoleConstructionDecisions[0],
            RolePatternSlots[1], RoleConstructionSlots[1], RoleCounterSlots[1], RoleCounterDecisions[1], RoleConstructionDecisions[1],
            RolePatternSlots[2], RoleConstructionSlots[2], RoleCounterSlots[2], RoleCounterDecisions[2], RoleConstructionDecisions[2]);
        std::printf("Load pattern share: %d counter decisions of %d engaged (%.2f%%), %d extended construction decisions, loop counter patterns %d, loop extended patterns %d\n",
            CounterDecisions, TotalDecisions, static_cast<double>(CounterBasisPoints) / 100.0, ConstructionDecisions, LoopCounterDecisions, LoopConstructionDecisions);
        Check(TeamProtections > 0 && TeamProtectMate > 0 && TeamCoverDowned > 0 && TeamCoverHealing > 0 && TeamHighGround > 0 && TeamBreaks > 0,
            "load team support covers every support kind", __LINE__);
        Check(RoleCounterSlots[0] > 0 && RoleCounterSlots[1] > 0 && RoleCounterSlots[2] > 0
            && RoleConstructionSlots[0] > 0 && RoleConstructionSlots[1] > 0 && RoleConstructionSlots[2] > 0,
            "every role style carries extended constructions and counters", __LINE__);
        Check(CounterDecisions > 0 && TotalDecisions > 0 && CounterDecisions < TotalDecisions && CounterBasisPoints >= 100,
            "counter-constructions take a real share of engaged decisions", __LINE__);
        Check(ConstructionDecisions > 0 && LoopCounterDecisions > 0 && LoopConstructionDecisions > 0,
            "extended constructions and counters are selected by the buildfight loop", __LINE__);
        Check(AvgBrainMs < 1.0, "load avg brain under 1 ms", __LINE__);
        Check(AvgTickMs < 0.05, "load avg tick under 0.05 ms", __LINE__);
        Check(AvgTickMs < BudgetMs, "load avg tick under budget", __LINE__);
        Check(P99TickMs < BudgetMs, "load p99 tick under budget", __LINE__);
        Check(MaxTickMs < BudgetMs, "load max tick under budget", __LINE__);
        Check(Reports == 0, "load no budget reports", __LINE__);
        Check(ActiveLoops > (Ticks * Bots) / 2, "load runs the buildfight loop on most bot ticks", __LINE__);
        Check(RoleLoops[0] > 0 && RoleLoops[1] > 0 && RoleLoops[2] > 0
            && RoleLoops[0] + RoleLoops[1] + RoleLoops[2] == Ticks * Bots, "load counts every style decision", __LINE__);
    }

    void TestMissingActorsAndInvalidInputs()
    {
        using namespace CustomBots;
        // Missing actors and invalid inputs are ignored cleanly, without touching a null object.
        FCombatMemory Memory;
        Check(!HasLiveMemory(Memory, 1.0f, 5.0f), "missing target memory is dead", __LINE__);
        Check(!HasStrictLineOfSight(nullptr, FVector(), FVector(), nullptr), "missing viewer and target LOS", __LINE__);
        Check(!NoteGunfireNoise(Memory, FVector(), nullptr, FVector(), 1.0f, 8000.0f, 2500.0f), "missing shooter ignored", __LINE__);
        NoteTargetSeen(Memory, nullptr, FVector(), 1.0f);
        Check(!HasLiveMemory(Memory, 1.0f, 5.0f), "missing target not remembered", __LINE__);
        NoteDamaged(Memory, 2.0f);
        Check(Near(Memory.LastDamagedAt, 2.0f), "damage time stored without attacker", __LINE__);
        Check(TrapKindOf(nullptr) == ETrapKind::None, "missing trap definition ignored", __LINE__);
        Check(!IsReadableBotName(nullptr), "missing bot name rejected", __LINE__);
        Check(Near(KeepAwayDistance(EWeaponClass::Sniper, false), 0.0f), "missing sight has no keep away", __LINE__);
        const FTargetAimError NoTarget = TargetMotionAimError(EWeaponClass::Other, 0.0f, 0.0f, false, 0.0f, false);
        Check(Near(NoTarget.Side, 0.0f) && Near(NoTarget.Vertical, 0.0f), "missing target velocity is exact", __LINE__);
        const FVector ClampedExit = VehicleExitPoint(FVector(0.0f, 0.0f, 0.0f), 0.0f, -99);
        Check(Near(ClampedExit.X, 0.0f) && Near(ClampedExit.Y, 180.0f), "invalid exit slot clamped", __LINE__);
        Check(!ShouldTakeEnemyBox(FVector(), FVector(), -1.0f, true), "invalid box distance refused", __LINE__);
        Check(ChooseHealItem(20.0f, 0.0f, 0, 0, 0, 0, 0, 50.0f, 35.0f, 40.0f) == EHealItem::None, "missing heal item ignored", __LINE__);
    }

    void TestCompatRules()
    {
        using namespace FortCompat;
        Check(ChooseQuestToastRoute(true, true) == EQuestToastRoute::SelfCompletedUpdatedQuest, "quest route keeps SelfCompletedUpdatedQuest when both exist", __LINE__);
        Check(ChooseQuestToastRoute(true, false) == EQuestToastRoute::SelfCompletedUpdatedQuest, "quest route 12.41 uses SelfCompletedUpdatedQuest", __LINE__);
        Check(ChooseQuestToastRoute(false, true) == EQuestToastRoute::HandleQuestUpdated, "quest route 13.40 falls back to HandleQuestUpdated", __LINE__);
        Check(ChooseQuestToastRoute(false, false) == EQuestToastRoute::None, "quest route with neither function sends nothing", __LINE__);

        Check(!ShouldCarryCreativeRemoveGuid(false), "12.41 ServerGiveCreativeItem carries no remove guid", __LINE__);
        Check(ShouldCarryCreativeRemoveGuid(true), "13.40 ServerGiveCreativeItem carries the remove guid", __LINE__);
        Check(!ShouldRemoveCreativeItem(false, true), "creative removal is skipped without the ItemToRemoveGuid parameter", __LINE__);
        Check(!ShouldRemoveCreativeItem(true, false), "creative removal is skipped for an empty guid", __LINE__);
        Check(ShouldRemoveCreativeItem(true, true), "creative removal runs for a valid guid when the parameter exists", __LINE__);

        Check(SelectMutatorPayload(false, 42) == 0, "12.41 ServerSelectMutatorItem ignores the payload register", __LINE__);
        Check(SelectMutatorPayload(true, 42) == 42, "13.40 ServerSelectMutatorItem forwards PayloadData", __LINE__);

        // CustomBots enabled: the base defensive build, opportunistic loot and per-bot status log are off; with
        // CustomBots off the base behavior and logs stay unchanged.
        Check(ShouldUseBaseDefensiveBuild(false), "base defensive build runs without CustomBots", __LINE__);
        Check(!ShouldUseBaseDefensiveBuild(true), "base defensive build off under CustomBots", __LINE__);
        Check(ShouldUseBaseOpportunisticLoot(false), "base opportunistic loot runs without CustomBots", __LINE__);
        Check(!ShouldUseBaseOpportunisticLoot(true), "base opportunistic loot off under CustomBots", __LINE__);
        Check(ShouldLogBotStatus(false, false), "base status log runs without CustomBots", __LINE__);
        Check(!ShouldLogBotStatus(true, false), "per-bot status log off in a normal CustomBots match", __LINE__);
        Check(ShouldLogBotStatus(true, true), "debug turns the per-bot status log back on", __LINE__);

        // Native Phoebe bridge: one brain per pawn, owned from the start of the round (warmup, bus, flight).
        // Epic's tree runs only when the bridge does not own the pawn; a taken-over pawn never runs it, and a
        // warmup, aircraft, skydive, rift or respawn stays with CustomBots.
        Check(IsEpicNativeBrainAllowed(false, false, false), "CustomBots off: Epic owns the native pawn", __LINE__);
        Check(!IsEpicNativeBrainAllowed(true, false, false), "CustomBots on: Epic tree stays off", __LINE__);
        Check(IsEpicNativeBrainAllowed(true, true, false), "surplus native bot stays on Epic's tree", __LINE__);
        Check(!IsEpicNativeBrainAllowed(true, false, true), "taken-over pawn never runs Epic's tree", __LINE__);
        Check(!IsEpicNativeBrainAllowed(true, true, true), "taken-over pawn never runs Epic's tree as surplus", __LINE__);
        Check(!IsEpicNativeBrainAllowed(false, false, true), "taken-over pawn with CustomBots off waits for the hand-back", __LINE__);
        Check(BridgeKeepsNativeFlight(true, true, false), "taken-over skydive stays with CustomBots", __LINE__);
        Check(!BridgeKeepsNativeFlight(false, true, false), "skydive before take-over stays with Epic", __LINE__);
        Check(BridgeKeepsNativeFlight(true, false, false), "taken-over grounded pawn stays with CustomBots", __LINE__);
        Check(BridgeKeepsNativeFlight(true, true, true), "taken-over aircraft stays with CustomBots", __LINE__);
        Check(BridgeKeepsNativeFlight(true, false, true), "taken-over warmup/bus pawn never goes back to Epic", __LINE__);
        Check(ShouldTakeOverNative(true, false), "CustomBots on: take over from the start", __LINE__);
        Check(!ShouldTakeOverNative(false, false), "CustomBots off: no takeover", __LINE__);
        Check(!ShouldTakeOverNative(true, true), "surplus native bot stays with Epic", __LINE__);
        Check(NativeKeepsOwnershipAfterPawnLoss(true), "ownership held across death/respawn while enabled", __LINE__);
        Check(!NativeKeepsOwnershipAfterPawnLoss(false), "ownership released when disabled", __LINE__);
    }

    void TestPlayerCombatAndTakeover()
    {
        using namespace CustomBots;
        // Attack plan: deterministic from seed and counter, varied between counts and seeds; cover and height
        // push to flank/overhead, point-blank shotgun stays mostly frontal.
        const FAttackPlan PlanA = ChooseAttackPlan(1800.0f, 0.0f, true, false, true, 12345u, 1);
        const FAttackPlan PlanAgain = ChooseAttackPlan(1800.0f, 0.0f, true, false, true, 12345u, 1);
        Check(PlanA.Approach == PlanAgain.Approach && PlanA.Side == PlanAgain.Side && Near(PlanA.LateralOffset, PlanAgain.LateralOffset),
            "attack plan is deterministic", __LINE__);
        Check(PlanA.Side == 1 || PlanA.Side == -1, "attack plan side is left or right", __LINE__);
        bool bSawFrontal = false;
        bool bSawFlank = false;
        bool bSawOverhead = false;
        for (int32_t Counter = 0; Counter < 64; ++Counter)
        {
            const FAttackPlan Plan = ChooseAttackPlan(1800.0f, 0.0f, true, false, false, 777u, Counter);
            bSawFrontal = bSawFrontal || Plan.Approach == EAttackApproach::Frontal;
            bSawFlank = bSawFlank || Plan.Approach == EAttackApproach::Flank;
            bSawOverhead = bSawOverhead || Plan.Approach == EAttackApproach::Overhead;
            Check(Plan.LateralOffset >= 220.0f && Plan.LateralOffset <= 500.0f, "attack plan lateral offset in range", __LINE__);
        }
        Check(bSawFrontal && bSawFlank && bSawOverhead, "attack plan varies frontal, flank and overhead", __LINE__);
        for (int32_t Counter = 0; Counter < 16; ++Counter)
        {
            const FAttackPlan Covered = ChooseAttackPlan(900.0f, 0.0f, true, true, false, 900u, Counter);
            Check(Covered.Approach == EAttackApproach::Flank || Covered.Approach == EAttackApproach::Overhead, "covered enemy is attacked from flank or overhead", __LINE__);
            const FAttackPlan High = ChooseAttackPlan(900.0f, 200.0f, true, false, false, 901u, Counter);
            Check(High.Approach == EAttackApproach::Flank || High.Approach == EAttackApproach::Overhead, "elevated enemy is attacked from flank or overhead", __LINE__);
        }
        // Shotgun rush.
        Check(Near(ShotgunRushRange(1500.0f, true), 3750.0f), "shotgun rush reach visible", __LINE__);
        Check(Near(ShotgunRushRange(1500.0f, false), 2000.0f), "shotgun rush reach hidden", __LINE__);
        Check(ShouldShotgunRush(true, true, 2500.0f, 1500.0f, true, true), "shotgun rush in reach", __LINE__);
        Check(!ShouldShotgunRush(true, false, 600.0f, 1500.0f, true, true), "no shotgun, no shotgun rush", __LINE__);
        Check(!ShouldShotgunRush(false, true, 600.0f, 1500.0f, true, true), "no enemy, no shotgun rush", __LINE__);
        Check(!ShouldShotgunRush(true, true, 600.0f, 1500.0f, true, false), "rush disabled without CustomBots", __LINE__);
        Check(!ShouldShotgunRush(true, true, 9000.0f, 1500.0f, true, true), "shotgun rush out of reach", __LINE__);
        // Close quarters and firing rules.
        Check(ShouldCloseQuarterEdit(700.0f, true, true, 5.0f, 4.0f, true), "close-quarter edit in range", __LINE__);
        Check(!ShouldCloseQuarterEdit(700.0f, true, true, 3.0f, 4.0f, true), "close-quarter edit respects cooldown", __LINE__);
        Check(!ShouldCloseQuarterEdit(1500.0f, true, true, 5.0f, 4.0f, true), "close-quarter edit out of range", __LINE__);
        Check(!ShouldCloseQuarterEdit(700.0f, true, true, 5.0f, 4.0f, false), "close-quarter edit disabled", __LINE__);
        Check(CanFireAtTarget(true, false, false, true), "fire with line of sight", __LINE__);
        Check(!CanFireAtTarget(false, false, false, true), "no fire without line of sight under CustomBots", __LINE__);
        Check(!CanFireAtTarget(true, true, false, true), "no fire through an ally", __LINE__);
        Check(CanFireAtTarget(false, false, true, true), "box take allows firing through the enemy wall", __LINE__);
        Check(CanFireAtTarget(false, false, false, false), "base behavior without CustomBots unchanged", __LINE__);
        // Rush ramps capped by the build's max height, chained ramp + wall + floor.
        Check(MaxRushRampLevelsForBuild(0) == 1 && MaxRushRampLevelsForBuild(3) == 3 && MaxRushRampLevelsForBuild(10) == 3, "rush ramp levels capped by build height", __LINE__);
        Check(CanRaiseRushRamp(0, 3) && CanRaiseRushRamp(2, 3), "rush ramp can climb below the cap", __LINE__);
        Check(!CanRaiseRushRamp(3, 3), "rush ramp stops at max height", __LINE__);
        Check(ShouldStopRushRamp(true, 1, 3), "rush ramp stops at target height", __LINE__);
        Check(ShouldStopRushRamp(false, 3, 3), "rush ramp stops at build cap", __LINE__);
        Check(!ShouldStopRushRamp(false, 1, 3), "rush ramp continues below cap", __LINE__);
        Check(Near(RushRampHeightUnits(3), 1152.0f), "three levels = 1152 uu", __LINE__);
        Check(RushRampLevelsToTarget(0.0f, 3) == 0, "no ramp needed at equal height", __LINE__);
        Check(RushRampLevelsToTarget(100.0f, 3) == 1, "one level for a low target", __LINE__);
        Check(RushRampLevelsToTarget(800.0f, 3) == 3, "ramp demand capped at three levels", __LINE__);
        Check(RushRampLevelsToTarget(5000.0f, 2) == 2, "ramp demand never passes maxRampFloors", __LINE__);
        const FBuildStep Chain = BuildRushRampStep(0, 3, false, 0);
        bool bHasRamp = false;
        bool bHasWall = false;
        bool bHasFloor = false;
        for (int32_t Index = 0; Index < Chain.NumPieces; ++Index)
        {
            bHasRamp = bHasRamp || Chain.Pieces[Index].Kind == EBuildPieceKind::Ramp;
            bHasWall = bHasWall || Chain.Pieces[Index].Kind == EBuildPieceKind::Wall;
            bHasFloor = bHasFloor || Chain.Pieces[Index].Kind == EBuildPieceKind::Floor;
        }
        Check(Chain.NumPieces == 3 && bHasRamp && bHasWall && bHasFloor, "rush chain is ramp + wall + floor", __LINE__);
        Check(BuildRushRampStep(3, 3, false, 0).NumPieces == 0, "no rush piece above the max height", __LINE__);
        FBuildFightSituation RushSituation;
        RushSituation.EnemyDistance = 900.0f;
        RushSituation.bEnemyVisible = true;
        RushSituation.bHasWeapon = true;
        RushSituation.Shield = 50.0f;
        RushSituation.Wood = 60;
        RushSituation.Materials = 60;
        RushSituation.bShotgunRush = true;
        const FBuildStyle RushStyle = BuildStyleForBot(4242u);
        const FBuildFightDecision RushDecision = ChooseBuildPattern(RushSituation, RushStyle, 0, EBuildPhase::None, 8, 4500.0f, 30, 25.0f, 0.12f, 0.2f);
        Check(RushDecision.bEngage && RushDecision.Kind == EBuildPatternKind::RushRampWallRamp, "shotgun rush builds ramp-wall-ramp outside the phase", __LINE__);
        RushSituation.bShotgunRush = false;
        Check(!ChooseBuildPattern(RushSituation, RushStyle, 0, EBuildPhase::None, 8, 4500.0f, 30, 25.0f, 0.12f, 0.2f).bEngage,
            "no build fight outside the living-player phase without a shotgun rush", __LINE__);
    }

    void TestReactionsAndSummary()
    {
        using namespace CustomBots;
        const FConfig Defaults;
        Check(Near(Defaults.ShotReactionRadius, 2500.0f), "default shotReactionRadius 2500", __LINE__);
        Check(Near(Defaults.ReactionDelaySeconds, 0.50f), "default reactionDelaySeconds 0.50", __LINE__);
        Check(Defaults.bMeleeJump, "default meleeJump on", __LINE__);
        Check(Near(Defaults.BuildFightTurtleHealth, 25.0f), "default buildFightTurtleHealth 25", __LINE__);
        Check(Near(Defaults.BuildFightBoxChance, 0.12f), "default buildFightBoxChance 0.12", __LINE__);
        Check(Defaults.BuildSeed == 0, "default buildSeed 0", __LINE__);
        Check(Defaults.BuildPhaseLightAlive == 50, "default buildPhaseLightAlive 50", __LINE__);
        Check(Defaults.BuildPhaseFullAlive == 20, "default buildPhaseFullAlive 20", __LINE__);
        Check(Near(Defaults.CriticalRetreatHealth, 40.0f), "default criticalRetreatHealth 40", __LINE__);
        Check(Near(Defaults.CriticalRetreatShield, 0.0f), "default criticalRetreatShield 0", __LINE__);
        Check(Near(Defaults.StormContactDistance, 600.0f), "default stormContactDistance 600", __LINE__);
        Check(Near(Defaults.UnarmedMeleeRange, 600.0f), "default unarmedMeleeRange 600", __LINE__);
        Check(Near(Defaults.ReviveSafeEnemyDistance, 5000.0f), "default reviveSafeEnemyDistance 5000", __LINE__);
        Check(Near(Defaults.DownedGraceSeconds, 8.0f), "default downedGraceSeconds 8", __LINE__);
        Check(Near(Defaults.DownedReviveGraceSeconds, 20.0f), "default downedReviveGraceSeconds 20", __LINE__);
        Check(Near(Defaults.HealBandageThreshold, 50.0f), "default healBandageThreshold 50", __LINE__);
        Check(Near(Defaults.HealMedkitThreshold, 35.0f), "default healMedkitThreshold 35", __LINE__);
        Check(Near(Defaults.ShieldPotionThreshold, 40.0f), "default shieldPotionThreshold 40", __LINE__);
        Check(Defaults.TeamSize == 2, "default teamSize 2 (duos)", __LINE__);

        // Gunfire heard and located inside the reaction radius (2500 uu = 25 m).
        AFortPawn Shooter;
        FCombatMemory Gunfire;
        Check(!NoteGunfireNoise(Gunfire, FVector(), nullptr, FVector(1000.0f, 0.0f, 0.0f), 5.0f, 8000.0f, 2500.0f), "gunfire null shooter", __LINE__);
        Check(NoteGunfireNoise(Gunfire, FVector(), &Shooter, FVector(1000.0f, 0.0f, 0.0f), 5.0f, 8000.0f, 2500.0f), "gunfire inside hearing", __LINE__);
        Check(Near(Gunfire.LastGunfireAt, 5.0f) && Near(Gunfire.LastGunfireDistance, 1000.0f) && Gunfire.LastGunfireSource.Get() == &Shooter, "gunfire source stored", __LINE__);
        Check(Near(Gunfire.LastHeardAt, 5.0f), "gunfire is also an audio noise", __LINE__);
        Check(HasRecentGunfire(Gunfire, 6.0f, 5.0f, 2500.0f), "gunfire recent", __LINE__);
        Check(!HasRecentGunfire(Gunfire, 11.0f, 5.0f, 2500.0f), "gunfire expired", __LINE__);
        Check(ShouldReactToGunfire(Gunfire, 6.0f, 5.0f, 2500.0f, false), "gunfire reaction without target", __LINE__);
        Check(!ShouldReactToGunfire(Gunfire, 6.0f, 5.0f, 2500.0f, true), "gunfire no reaction with active target", __LINE__);
        Shooter.bDead = true;
        Check(!HasRecentGunfire(Gunfire, 6.0f, 5.0f, 2500.0f), "dead gunfire source ignored", __LINE__);
        Shooter.bDead = false;

        FCombatMemory Edge;
        Check(NoteGunfireNoise(Edge, FVector(), &Shooter, FVector(2500.0f, 0.0f, 0.0f), 5.0f, 8000.0f, 2500.0f), "gunfire at reaction limit", __LINE__);
        Check(ShouldReactToGunfire(Edge, 5.0f, 5.0f, 2500.0f, false), "gunfire reaction at limit", __LINE__);
        FCombatMemory TooFar;
        Check(NoteGunfireNoise(TooFar, FVector(), &Shooter, FVector(2501.0f, 0.0f, 0.0f), 5.0f, 8000.0f, 2500.0f), "far gunfire still heard", __LINE__);
        Check(TooFar.LastGunfireAt < 0.0f && TooFar.LastGunfireSource.Get() == nullptr, "far gunfire no reaction source", __LINE__);
        Check(!HasRecentGunfire(TooFar, 6.0f, 5.0f, 2500.0f), "far gunfire not a reaction", __LINE__);
        Check(!NoteGunfireNoise(TooFar, FVector(), &Shooter, FVector(8100.0f, 0.0f, 0.0f), 6.0f, 8000.0f, 2500.0f), "gunfire outside hearing", __LINE__);

        // First-hit wall and replacement, by living players.
        Check(ShouldBuildDefensiveWall(50, true, true, 50, 50, 20), "wall light phase", __LINE__);
        Check(ShouldBuildDefensiveWall(50, true, true, 20, 50, 20), "wall full phase", __LINE__);
        Check(!ShouldBuildDefensiveWall(50, true, true, 99, 50, 20), "wall never at match start", __LINE__);
        Check(!ShouldBuildDefensiveWall(0, true, true, 50, 50, 20), "wall needs materials", __LINE__);
        Check(!ShouldBuildDefensiveWall(50, false, true, 50, 50, 20), "wall config off", __LINE__);
        Check(!ShouldBuildDefensiveWall(50, true, false, 50, 50, 20), "wall needs box edit", __LINE__);
        Check(!ShouldReplaceDefensiveWall(false, false, 10.0f, 0.0f, 50, true, true, 50, 50, 20), "replace needs an old wall", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, true, 10.0f, 0.0f, 50, true, true, 50, 50, 20), "replace waits for the break", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, false, 10.0f, 11.0f, 50, true, true, 50, 50, 20), "replace cooldown", __LINE__);
        Check(ShouldReplaceDefensiveWall(true, false, 12.0f, 11.0f, 50, true, true, 50, 50, 20), "replace broken wall", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, false, 12.0f, 11.0f, 50, true, true, 99, 50, 20), "replace never early", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, false, 12.0f, 11.0f, 0, true, true, 50, 50, 20), "replace needs materials", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, false, 12.0f, 11.0f, 50, true, false, 50, 50, 20), "replace needs box edit", __LINE__);

        // Close-quarters jump.
        Check(ShouldMeleeJump(200.0f, true, 5.0f, 4.0f, true), "melee jump in range", __LINE__);
        Check(ShouldMeleeJump(350.0f, true, 5.0f, 5.0f, true), "melee jump at limit", __LINE__);
        Check(!ShouldMeleeJump(351.0f, true, 5.0f, 0.0f, true), "melee jump too far", __LINE__);
        Check(!ShouldMeleeJump(200.0f, false, 5.0f, 0.0f, true), "melee jump needs sight", __LINE__);
        Check(!ShouldMeleeJump(200.0f, true, 5.0f, 6.0f, true), "melee jump cooldown", __LINE__);
        Check(!ShouldMeleeJump(200.0f, true, 5.0f, 0.0f, false), "melee jump config off", __LINE__);
        Check(!ShouldMeleeJump(-1.0f, true, 5.0f, 0.0f, true), "melee jump negative distance", __LINE__);

        // Ranged combat jump (jump fights), up to 3000 uu (30 m).
        Check(ShouldCombatJump(900.0f, true, 5.0f, 4.0f, true), "combat jump in range", __LINE__);
        Check(ShouldCombatJump(3000.0f, true, 5.0f, 5.0f, true), "combat jump at limit", __LINE__);
        Check(!ShouldCombatJump(3001.0f, true, 5.0f, 0.0f, true), "combat jump too far", __LINE__);
        Check(!ShouldCombatJump(900.0f, false, 5.0f, 0.0f, true), "combat jump needs sight", __LINE__);
        Check(!ShouldCombatJump(900.0f, true, 5.0f, 6.0f, true), "combat jump cooldown", __LINE__);
        Check(!ShouldCombatJump(900.0f, true, 5.0f, 0.0f, false), "combat jump config off", __LINE__);
        Check(!ShouldCombatJump(-1.0f, true, 5.0f, 0.0f, true), "combat jump negative distance", __LINE__);

        // Human first-shot reaction: capped at 0.50 s by default, elite's faster value is kept.
        Check(Near(FirstShotDelay(1.09f, 0.50f, true), 0.50f), "medium first shot capped", __LINE__);
        Check(Near(FirstShotDelay(1.20f, 0.50f, true), 0.50f), "slow weapon first shot capped", __LINE__);
        Check(Near(FirstShotDelay(0.30f, 0.50f, true), 0.30f), "elite first shot kept", __LINE__);
        Check(Near(FirstShotDelay(4.00f, 0.50f, true), 0.50f), "sniper first shot capped", __LINE__);
        Check(Near(FirstShotDelay(1.09f, 0.50f, false), 1.09f), "base first shot without CustomBots", __LINE__);
        Check(Near(FirstShotDelay(1.09f, 0.0f, true), 0.05f), "first shot cap floor", __LINE__);
        Check(Near(FirstShotDelay(-1.0f, 0.50f, true), 0.0f), "negative first shot safe", __LINE__);
        // Total native reaction (sight + weapon delay) never passes the 0.50 s cap with CustomBots on.
        Check(Near(CombatReactionDelay(0.30f, 1.09f, 0.50f, true), 0.50f), "native total reaction capped", __LINE__);
        Check(Near(CombatReactionDelay(0.10f, 0.20f, 0.50f, true), 0.30f), "native total reaction kept when under cap", __LINE__);
        Check(Near(CombatReactionDelay(0.30f, 1.09f, 0.50f, false), 1.39f), "total reaction without CustomBots unchanged", __LINE__);
        Check(Near(CombatReactionDelay(-1.0f, -1.0f, 0.50f, true), 0.0f), "negative total reaction safe", __LINE__);

        // Shield heal after every second kill.
        Check(ShouldShieldAfterKill(2, true, 0.0f, 100.0f), "shield after second kill", __LINE__);
        Check(!ShouldShieldAfterKill(1, true, 0.0f, 100.0f), "no shield after first kill", __LINE__);
        Check(!ShouldShieldAfterKill(3, true, 0.0f, 100.0f), "no shield after third kill", __LINE__);
        Check(ShouldShieldAfterKill(4, true, 0.0f, 100.0f), "shield after fourth kill", __LINE__);
        Check(!ShouldShieldAfterKill(2, false, 0.0f, 100.0f), "shield needs a shield item", __LINE__);
        Check(!ShouldShieldAfterKill(2, true, 100.0f, 100.0f), "shield full", __LINE__);
        Check(ChooseShieldAfterKill(0.0f, 1, 1) == EHealItem::SmallShield, "small shield first", __LINE__);
        Check(ChooseShieldAfterKill(0.0f, 0, 1) == EHealItem::ShieldPotion, "shield potion without small", __LINE__);
        Check(ChooseShieldAfterKill(55.0f, 1, 1) == EHealItem::ShieldPotion, "potion above small shield cap", __LINE__);
        Check(ChooseShieldAfterKill(100.0f, 1, 1) == EHealItem::None, "no shield item at full shield", __LINE__);
        Check(ChooseShieldAfterKill(55.0f, 1, 0) == EHealItem::None, "no small shield above its cap", __LINE__);

        // Match summary.
        FMatchSummary Summary;
        Check(Summary.BotsCreated == 0 && Summary.BrainUpdates == 0 && Summary.Deferred == 0, "summary starts empty", __LINE__);
        Check(MatchSummaryAverageMs(Summary) == 0.0, "summary average without updates", __LINE__);
        Check(FormatMatchStates(Summary).ToStdString() == std::wstring(L"none"), "summary states empty", __LINE__);
        Summary.BotsCreated = 3;
        RecordMatchState(Summary, EBrainState::None);
        RecordMatchState(Summary, static_cast<EBrainState>(200));
        Check(FormatMatchStates(Summary).ToStdString() == std::wstring(L"none"), "summary ignores None and invalid states", __LINE__);
        RecordMatchState(Summary, EBrainState::Loot);
        RecordMatchState(Summary, EBrainState::Hunt);
        RecordMatchState(Summary, EBrainState::Hunt);
        Check(Summary.StateEntries[static_cast<int32_t>(EBrainState::Loot)] == 1 && Summary.StateEntries[static_cast<int32_t>(EBrainState::Hunt)] == 2,
            "summary counts state entries", __LINE__);
        Check(FormatMatchStates(Summary).ToStdString() == std::wstring(L"LOOT 1, HUNT 2"), "summary formats reached states", __LINE__);
        Summary.BrainUpdates = 4;
        Summary.TotalMs = 10.0;
        Summary.MaxMs = 4.2;
        Summary.Deferred = 2;
        Check(Near(static_cast<float>(MatchSummaryAverageMs(Summary)), 2.5f, 0.0001f), "summary average brain time", __LINE__);
        Check(Summary.BotsCreated == 3 && Summary.Deferred == 2 && Near(static_cast<float>(Summary.MaxMs), 4.2f), "summary fields kept", __LINE__);

        // Capped-event counters: all fields are formatted, including zeros, for the end-of-match summary.
        FMatchSummary Counters;
        Check(FormatMatchCounters(Counters).ToStdString() == std::wstring(L"alive 0, kills 0, builds 0, storm deaths 0, storm 0/0, damage 0, noise 0/0 clamped, accessors 0/0 warns, surplus 0, bt 0/0, budget 0"),
            "counters format empty", __LINE__);
        Counters.AliveBots = 12;
        Counters.Kills = 13;
        Counters.Builds = 14;
        Counters.StormDeaths = 15;
        Counters.StormRotations = 1;
        Counters.StormDamageTicks = 2;
        Counters.DamageEvents = 3;
        Counters.NoiseEvents = 4;
        Counters.NoiseClamped = 5;
        Counters.MissingAccessorUses = 6;
        Counters.MissingAccessorWarnings = 7;
        Counters.SurplusBots = 8;
        Counters.BTStartFailures = 9;
        Counters.BTStopFailures = 10;
        Counters.BudgetOverruns = 11;
        Check(FormatMatchCounters(Counters).ToStdString() == std::wstring(L"alive 12, kills 13, builds 14, storm deaths 15, storm 1/2, damage 3, noise 4/5 clamped, accessors 6/7 warns, surplus 8, bt 9/10, budget 11"),
            "counters format all fields", __LINE__);

        // Build seed variety: the bot slot stays in the low byte, and a new match seed changes every bot's patterns.
        Check(BuildSeedForBot(3, 0x11223300u) == 0x11223303u, "build seed keeps the bot lane", __LINE__);
        Check(BuildSeedForBot(3, 0x11223300u) != BuildSeedForBot(3, 0x44556600u), "build seed varies with the match seed", __LINE__);

        // Moving-circle storm target: recomputed from the live circles (not a fixed cached point).
        const FVector CurrentCenter(0.0f, 0.0f, 0.0f);
        const FVector NextCenter(1500.0f, 0.0f, 0.0f);
        const FVector OutsideCurrent(950.0f, 0.0f, 100.0f);
        const FVector InwardCurrent = StormMoveTarget(OutsideCurrent, CurrentCenter, 1000.0f, NextCenter, 500.0f, true, true);
        Check(Near(InwardCurrent.X, 550.0f) && Near(InwardCurrent.Y, 0.0f) && Near(InwardCurrent.Z, 100.0f), "storm heads into current circle first", __LINE__);
        const FVector InsideCurrent(1400.0f, 0.0f, 0.0f);
        const FVector NextTarget = StormMoveTarget(InsideCurrent, FVector(0.0f, 0.0f, 0.0f), 2000.0f, NextCenter, 500.0f, true, true);
        Check(Near(NextTarget.X, 1300.0f) && Near(NextTarget.Y, 0.0f), "storm heads into next circle on its side", __LINE__);
        const FVector MovedNextCenter(1600.0f, 0.0f, 0.0f);
        const FVector MovedTarget = StormMoveTarget(InsideCurrent, FVector(0.0f, 0.0f, 0.0f), 2000.0f, MovedNextCenter, 500.0f, true, true);
        Check(Near(MovedTarget.X, 1400.0f) && !Near(MovedTarget.X, NextTarget.X), "storm target moves with the circle", __LINE__);
        const FVector NoRealZone = StormMoveTarget(InsideCurrent, CurrentCenter, 1000.0f, NextCenter, 500.0f, false, false);
        Check(Near(NoRealZone.X, InsideCurrent.X) && Near(NoRealZone.Y, InsideCurrent.Y), "storm keeps location without a circle", __LINE__);
        const FVector CurrentOnly = StormMoveTarget(OutsideCurrent, CurrentCenter, 1000.0f, NextCenter, 0.0f, true, false);
        Check(Near(CurrentOnly.X, 550.0f) && Near(CurrentOnly.Y, 0.0f), "storm uses current circle without next circle", __LINE__);
    }
}

void TestPass2ResourcesLootSquad()
{
    using namespace CustomBots;

    // Weapon priority and shotgun rush readiness.
    Check(WeaponPriorityRank(EWeaponClass::Shotgun) > WeaponPriorityRank(EWeaponClass::AssaultRifle), "shotgun over rifle", __LINE__);
    Check(WeaponPriorityRank(EWeaponClass::AssaultRifle) > WeaponPriorityRank(EWeaponClass::Pistol), "rifle over pistol", __LINE__);
    Check(WeaponPriorityRank(EWeaponClass::Pistol) > WeaponPriorityRank(EWeaponClass::Other), "pistol over pickaxe", __LINE__);
    Check(WeaponTierOf(EWeaponClass::SMG) == EWeaponTier::Pistol && WeaponTierOf(EWeaponClass::Sniper) == EWeaponTier::Rifle, "weapon tiers", __LINE__);
    Check(IsWeaponUpgrade(EWeaponClass::Pistol, 4, EWeaponClass::Shotgun, 0), "class beats rarity", __LINE__);
    Check(IsWeaponUpgrade(EWeaponClass::AssaultRifle, 1, EWeaponClass::AssaultRifle, 2), "rarity inside a class", __LINE__);
    Check(!IsWeaponUpgrade(EWeaponClass::Shotgun, 0, EWeaponClass::AssaultRifle, 4), "keep shotgun over rifle", __LINE__);
    Check(!IsWeaponUpgrade(EWeaponClass::Pistol, 3, EWeaponClass::Pistol, 3), "same weapon is no upgrade", __LINE__);
    Check(WeaponLootPriority(EWeaponClass::Shotgun, 0, true) < WeaponLootPriority(EWeaponClass::AssaultRifle, 0, true), "shotgun picked first in rush", __LINE__);
    Check(WeaponLootPriority(EWeaponClass::Shotgun, 3, false) < WeaponLootPriority(EWeaponClass::Shotgun, 0, false), "rarer shotgun picked first", __LINE__);
    Check(AmmoReserveTarget(EWeaponClass::Shotgun, true) == 80 && AmmoReserveTarget(EWeaponClass::AssaultRifle, true) == 120
        && AmmoReserveTarget(EWeaponClass::Pistol, true) == 100 && AmmoReserveTarget(EWeaponClass::Shotgun, false) == 30, "ammo reserve targets", __LINE__);
    Check(IsShotgunRushReady(true, true, false) && !IsShotgunRushReady(true, false, false), "rush needs a loaded shotgun", __LINE__);
    Check(!IsShotgunRushReady(false, true, false) && IsShotgunRushReady(true, false, true), "rush readiness edge cases", __LINE__);
    Check(LootPickupPriority(false, EWeaponClass::Other, 0, true, false, false, true, false, false, true)
        < LootPickupPriority(false, EWeaponClass::Other, 0, true, false, false, false, false, false, true), "ammo priority when needed", __LINE__);
    Check(LootPickupPriority(false, EWeaponClass::Other, 0, false, true, false, false, true, false, false)
        < LootPickupPriority(false, EWeaponClass::Other, 0, false, true, false, false, false, false, false), "material priority when low", __LINE__);
    Check(LootPickupPriority(false, EWeaponClass::Other, 0, false, false, true, false, false, true, false)
        < LootPickupPriority(false, EWeaponClass::Other, 0, false, false, true, false, false, false, false), "heal priority when hurt", __LINE__);

    // Material thresholds and rush fallback.
    Check(TotalMaterials(10, 20, 30) == 60 && TotalMaterials(-5, 20, 0) == 20, "total materials clamps negatives", __LINE__);
    Check(NeedsMaterials(80, 80, 80, 250, 30, false, false), "farm under target", __LINE__);
    Check(!NeedsMaterials(100, 100, 100, 250, 30, true, false), "no farm in combat", __LINE__);
    Check(!NeedsMaterials(100, 100, 100, 250, 30, false, true), "no farm while rotating", __LINE__);
    Check(!NeedsMaterials(100, 80, 70, 250, 30, false, false), "reserve full", __LINE__);
    Check(NeedsMaterials(0, 250, 0, 200, 30, false, false), "one material kind too low", __LINE__);
    Check(MostNeededMaterial(0, 200, 10, 30) == 0 && MostNeededMaterial(100, 200, 150, 30) == -1, "most needed material", __LINE__);
    Check(CanAffordRushStep(30, 0, 0, 10, 3) && !CanAffordRushStep(20, 20, 20, 10, 3), "rush step cost", __LINE__);
    Check(ShouldFallBackToGroundFight(0, 0, 0, 10, true) && !ShouldFallBackToGroundFight(40, 0, 0, 10, true), "ground fallback without materials", __LINE__);
    Check(!ShouldFallBackToGroundFight(0, 0, 0, 10, false), "no rush fallback flag", __LINE__);

    // Bus spot score, roof choice and landing spread.
    Check(LandingSpotScore(20.0f, true, 0, 0) > LandingSpotScore(20.0f, false, 0, 0), "named city bonus", __LINE__);
    Check(LandingSpotScore(20.0f, false, 1, 0) < LandingSpotScore(20.0f, false, 0, 0), "crowd lowers the score", __LINE__);
    Check(LandingSpotScore(20.0f, true, 0, 0) > LandingSpotScore(8.0f, false, 0, 0), "big city over small corner", __LINE__);
    Check(LandingSpotScore(20.0f, false, 0, 1) < LandingSpotScore(20.0f, false, 0, 0), "squad lowers the score", __LINE__);
    Check(!ShouldLandOnRoof(false, true, 123u, 0) && !ShouldLandOnRoof(true, false, 123u, 0), "roof needs a roof and loot", __LINE__);
    int32_t RoofCount = 0;
    for (int32_t Bot = 0; Bot < 100; ++Bot)
    {
        const bool bRoof = ShouldLandOnRoof(true, true, 0x1234u, Bot);
        RoofCount += bRoof ? 1 : 0;
        Check(bRoof == ShouldLandOnRoof(true, true, 0x1234u, Bot), "roof choice deterministic", __LINE__);
    }
    Check(RoofCount > 50 && RoofCount < 95, "roof choice mixes roof and ground", __LINE__);
    const FVector OffsetA = LandingSpreadOffset(0x1111u, 1, 1000.0f);
    const FVector OffsetB = LandingSpreadOffset(0x1111u, 2, 1000.0f);
    const float OffsetLengthA = FMath::Sqrt(OffsetA.X * OffsetA.X + OffsetA.Y * OffsetA.Y);
    const float OffsetLengthB = FMath::Sqrt(OffsetB.X * OffsetB.X + OffsetB.Y * OffsetB.Y);
    const float SpreadDX = OffsetA.X - OffsetB.X;
    const float SpreadDY = OffsetA.Y - OffsetB.Y;
    Check(FMath::Sqrt(SpreadDX * SpreadDX + SpreadDY * SpreadDY) > 1.0f, "landing spread differs per bot", __LINE__);
    Check(OffsetLengthA >= 149.0f && OffsetLengthA <= 701.0f && OffsetLengthB >= 149.0f && OffsetLengthB <= 701.0f, "landing spread stays in the spot", __LINE__);
    Check(LandingSpreadOffset(0x1111u, 1, 0.0f).SizeSquared() == 0.0f, "zero radius no spread", __LINE__);
    Check(!IsLootInStorm(FVector(0.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 1000.0f, false), "loot at center is safe", __LINE__);
    Check(IsLootInStorm(FVector(1200.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 1000.0f, false), "loot outside zone is left", __LINE__);
    Check(IsLootInStorm(FVector(0.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 1000.0f, true), "rotation leaves all loot", __LINE__);

    // Duo rush: different angle, opposite side, support point and build cell.
    for (uint32_t Seed = 0; Seed < 8; ++Seed)
    {
        for (int32_t Follower = 0; Follower < 4; ++Follower)
        {
            const EAttackApproach Frontal = SquadFollowApproach(EAttackApproach::Frontal, Seed, Follower);
            const EAttackApproach Flank = SquadFollowApproach(EAttackApproach::Flank, Seed, Follower);
            const EAttackApproach Overhead = SquadFollowApproach(EAttackApproach::Overhead, Seed, Follower);
            Check(Frontal != EAttackApproach::Frontal && (Frontal == EAttackApproach::Flank || Frontal == EAttackApproach::Overhead), "frontal leader gets flank or overhead", __LINE__);
            Check(Flank != EAttackApproach::Flank && (Flank == EAttackApproach::Frontal || Flank == EAttackApproach::Overhead), "flank leader gets frontal or overhead", __LINE__);
            Check(Overhead == EAttackApproach::Flank, "overhead leader gets flank", __LINE__);
            Check(SquadFollowApproach(EAttackApproach::Frontal, Seed, Follower) == Frontal, "squad angle deterministic", __LINE__);
            Check(FollowerUsesRamp(Overhead) == (Overhead == EAttackApproach::Overhead), "follower ramp only overhead", __LINE__);
        }
    }
    Check(SquadFollowSide(1, 7u, 1) == -1 && SquadFollowSide(-1, 7u, 1) == 1, "follower takes the other side", __LINE__);
    Check(SquadFollowSide(0, 7u, 1) == 1 || SquadFollowSide(0, 7u, 1) == -1, "neutral leader side pick", __LINE__);
    const FVector Support = SquadSupportPoint(FVector(0.0f, 0.0f, 0.0f), FVector(0.0f, 600.0f, 0.0f), 1, 550.0f, 450.0f);
    Check(Support.X < -400.0f && Support.Y > 700.0f, "support point is beside and behind the attacker", __LINE__);
    const FVector OtherSupport = SquadSupportPoint(FVector(0.0f, 0.0f, 0.0f), FVector(0.0f, 600.0f, 0.0f), -1, 550.0f, 450.0f);
    Check(Support.X < 0.0f && OtherSupport.X > 0.0f && Near(Support.Y, OtherSupport.Y), "support side flips", __LINE__);
    Check(SharesBuildCell(FVector(10.0f, 10.0f, 10.0f), FVector(100.0f, 100.0f, 50.0f)), "same build cell", __LINE__);
    Check(!SharesBuildCell(FVector(10.0f, 10.0f, 10.0f), FVector(600.0f, 10.0f, 10.0f)), "different x cell", __LINE__);
    Check(!SharesBuildCell(FVector(10.0f, 10.0f, 10.0f), FVector(10.0f, 10.0f, 450.0f)), "different level", __LINE__);
    Check(ShouldFollowRushAttacker(true, 600.0f, 1200.0f, 5, 3, 2000.0f), "follower follows a closer mate", __LINE__);
    Check(!ShouldFollowRushAttacker(true, 1200.0f, 600.0f, 5, 3, 2000.0f), "closer bot attacks itself", __LINE__);
    Check(ShouldFollowRushAttacker(true, 600.0f, 600.0f, 5, 3, 2000.0f) && !ShouldFollowRushAttacker(true, 600.0f, 600.0f, 2, 3, 2000.0f), "tie breaks on bot index", __LINE__);
    Check(!ShouldFollowRushAttacker(false, 600.0f, 1200.0f, 5, 3, 2000.0f) && !ShouldFollowRushAttacker(true, 2500.0f, 3000.0f, 5, 3, 2000.0f), "follow needs same target in range", __LINE__);

    // Staged stagnation: 1.5 / 2 / 2.5 s, abandonment 3.5 to 5 s after the stall.
    Check(Near(StuckRecoveryDelay(true, false, false), 1.5f) && Near(StuckRecoveryDelay(false, false, false), 2.0f)
        && Near(StuckRecoveryDelay(false, false, true), 2.5f), "stuck delays 1.5/2/2.5", __LINE__);
    Check(Near(StuckRecoveryDelay(true, false, false) + 0.8f + 1.2f, 3.5f) && Near(StuckRecoveryDelay(false, false, true) + 0.8f + 1.2f, 4.5f), "abandon after 3.5 to 4.5 s", __LINE__);
}

void TestPass3EndgameVehicles()
{
    using namespace CustomBots;

    // Next circle: inside the buffered next circle no rotation, outside it leaves when travel at sprint speed plus the
    // 15 s reserve no longer fits before the shrink ends, and always when already in the storm.
    const FVector NextCenter(0.0f, 0.0f, 0.0f);
    Check(!ShouldRotateToNextCircle(FVector(600.0f, 0.0f, 0.0f), NextCenter, 1000.0f, 1.0f, 400.0f, 100.0f, false, true, 15.0f),
        "next circle inside buffered edge stays", __LINE__);
    Check(!ShouldRotateToNextCircle(FVector(1300.0f, 0.0f, 0.0f), NextCenter, 1000.0f, 20.0f, 400.0f, 100.0f, false, true, 15.0f),
        "next circle enough time waits", __LINE__);
    Check(ShouldRotateToNextCircle(FVector(1300.0f, 0.0f, 0.0f), NextCenter, 1000.0f, 16.0f, 400.0f, 100.0f, false, true, 15.0f),
        "next circle travel plus reserve due", __LINE__);
    Check(ShouldRotateToNextCircle(FVector(0.0f, 0.0f, 0.0f), NextCenter, 1000.0f, 100.0f, 400.0f, 100.0f, true, true, 15.0f),
        "next circle in storm rotates now", __LINE__);
    Check(ShouldRotateToNextCircle(FVector(1300.0f, 0.0f, 0.0f), NextCenter, 1000.0f, -1.0f, 400.0f, 100.0f, false, true, 15.0f),
        "next circle unknown shrink leaves now", __LINE__);
    Check(!ShouldRotateToNextCircle(FVector(1300.0f, 0.0f, 0.0f), NextCenter, 1000.0f, 1.0f, 400.0f, 100.0f, false, false, 15.0f),
        "next circle absent no rotation", __LINE__);

    // Storm over fight: no fight in the storm, late on the zone, against an enemy in the storm, on a losing or far
    // exchange; only a visible contact outside the storm while not losing is fought during a rotation.
    Check(!ShouldFightDuringRotation(false, false, false, false, true, 300.0f, 100.0f, 50.0f, 50.0f, 0.0f, 600.0f),
        "no rotation no rotation fight", __LINE__);
    Check(!ShouldFightDuringRotation(true, true, false, false, true, 300.0f, 100.0f, 50.0f, 50.0f, 0.0f, 600.0f),
        "in storm runs", __LINE__);
    Check(!ShouldFightDuringRotation(true, false, true, false, true, 300.0f, 100.0f, 50.0f, 50.0f, 0.0f, 600.0f),
        "late on zone runs", __LINE__);
    Check(!ShouldFightDuringRotation(true, false, false, true, true, 300.0f, 100.0f, 50.0f, 50.0f, 0.0f, 600.0f),
        "enemy in storm runs", __LINE__);
    Check(!ShouldFightDuringRotation(true, false, false, false, true, 800.0f, 100.0f, 50.0f, 50.0f, 0.0f, 600.0f),
        "far enemy runs", __LINE__);
    Check(!ShouldFightDuringRotation(true, false, false, false, true, 300.0f, 40.0f, 0.0f, 80.0f, 50.0f, 600.0f),
        "losing exchange runs", __LINE__);
    Check(!ShouldFightDuringRotation(true, false, false, false, false, 300.0f, 100.0f, 50.0f, 50.0f, 0.0f, 600.0f),
        "no sight runs", __LINE__);
    Check(ShouldFightDuringRotation(true, false, false, false, true, 300.0f, 100.0f, 50.0f, 50.0f, 0.0f, 600.0f),
        "winning contact fight during rotation", __LINE__);

    // Heal before rotation in the safe zone when hurt or shield empty; never in the storm or without an item.
    Check(ShouldHealBeforeRotation(false, 45.0f, 0.0f, true, 50.0f), "hurt heals before rotation", __LINE__);
    Check(ShouldHealBeforeRotation(false, 100.0f, 0.0f, true, 50.0f), "missing shield heals before rotation", __LINE__);
    Check(!ShouldHealBeforeRotation(false, 100.0f, 50.0f, true, 50.0f), "healthy leaves", __LINE__);
    Check(!ShouldHealBeforeRotation(true, 45.0f, 0.0f, true, 50.0f), "in storm runs before heal", __LINE__);
    Check(!ShouldHealBeforeRotation(false, 45.0f, 0.0f, false, 50.0f), "no heal item leaves", __LINE__);

    // Final circle: small next circle or ten players left; tighter squad radius; hold position and angle sweep.
    Check(IsEndgameCircle(3000.0f, true, 30), "small next circle is endgame", __LINE__);
    Check(IsEndgameCircle(20000.0f, false, 6), "few alive is endgame", __LINE__);
    Check(!IsEndgameCircle(9000.0f, true, 30), "large circle early is not endgame", __LINE__);
    Check(!IsEndgameCircle(0.0f, false, 30), "no circle no endgame", __LINE__);
    Check(Near(EffectiveRegroupRadius(true, 2500.0f), 1400.0f), "endgame regroup radius tightens", __LINE__);
    Check(Near(EffectiveRegroupRadius(true, 900.0f), 900.0f), "endgame regroup keeps smaller radius", __LINE__);
    Check(Near(EffectiveRegroupRadius(false, 2500.0f), 2500.0f), "normal regroup radius kept", __LINE__);
    Check(ShouldHoldEndgamePosition(true, false, false), "endgame idle holds", __LINE__);
    Check(!ShouldHoldEndgamePosition(true, true, false), "endgame in storm does not hold", __LINE__);
    Check(!ShouldHoldEndgamePosition(true, false, true), "endgame rotating does not hold", __LINE__);
    Check(!ShouldHoldEndgamePosition(false, false, false), "outside endgame does not hold", __LINE__);

    const FVector ZoneCenter(0.0f, 0.0f, 0.0f);
    const FVector Inner(100.0f, 0.0f, 10.0f);
    const FVector Outside(1800.0f, 0.0f, 20.0f);
    const FVector InnerHold = EndgameHoldPosition(ZoneCenter, 2000.0f, Inner, 7u, 3, true);
    Check(Near(InnerHold.X, Inner.X) && Near(InnerHold.Y, Inner.Y) && Near(InnerHold.Z, Inner.Z), "endgame inner cover kept", __LINE__);
    const FVector HoldA = EndgameHoldPosition(ZoneCenter, 2000.0f, Outside, 7u, 3, true);
    const FVector HoldARep = EndgameHoldPosition(ZoneCenter, 2000.0f, Outside, 7u, 3, true);
    const FVector HoldB = EndgameHoldPosition(ZoneCenter, 2000.0f, Outside, 7u, 4, true);
    const float HoldRadius = std::sqrt(HoldA.X * HoldA.X + HoldA.Y * HoldA.Y);
    Check(HoldRadius >= 500.0f && HoldRadius <= 801.0f, "endgame hold spot inside circle", __LINE__);
    Check(Near(HoldA.X, HoldARep.X) && Near(HoldA.Y, HoldARep.Y), "endgame hold deterministic", __LINE__);
    Check(!Near(HoldA.X, HoldB.X) || !Near(HoldA.Y, HoldB.Y), "endgame hold spreads bots", __LINE__);
    Check(Near(HoldA.Z, Outside.Z), "endgame hold keeps height", __LINE__);
    const FVector NoZoneHold = EndgameHoldPosition(ZoneCenter, 2000.0f, Outside, 7u, 3, false);
    Check(Near(NoZoneHold.X, Outside.X) && Near(NoZoneHold.Y, Outside.Y), "endgame hold without zone stays", __LINE__);
    const float YawA = EndgameLookYaw(0.0f, 30.0f, 0u, 0);
    const float YawB = EndgameLookYaw(2.0f, 30.0f, 0u, 0);
    Check(Near(YawA, 30.0f), "endgame look starts at base yaw", __LINE__);
    Check(std::fabs(YawB - 30.0f) <= 70.001f && !Near(YawA, YawB), "endgame look sweeps angles", __LINE__);

    // Endgame defensive build: visible enemy close inside the small circle, never while rotating or without materials.
    Check(ShouldBuildEndgameDefense(true, 1, 100.0f, false, true, 3000.0f, false, true, 2, 200, 4500.0f), "endgame defense builds on close enemy", __LINE__);
    Check(!ShouldBuildEndgameDefense(true, 1, 100.0f, false, true, 5000.0f, false, true, 2, 200, 4500.0f), "endgame defense far enemy no build", __LINE__);
    Check(!ShouldBuildEndgameDefense(true, 1, 100.0f, false, true, 3000.0f, true, true, 2, 200, 4500.0f), "endgame defense no build while rotating", __LINE__);
    Check(!ShouldBuildEndgameDefense(true, 1, 100.0f, false, true, 3000.0f, false, true, 2, 0, 4500.0f), "endgame defense no materials no build", __LINE__);
    Check(ShouldBuildEndgameDefense(false, 3, 50.0f, false, false, -1.0f, false, true, 2, 200, 4500.0f), "low health tarp still builds", __LINE__);

    // Vehicles: water context, Car over Motorboat on land, stuck > 2 s leaves, safe exit ground only.
    Check(IsWaterContext(false, 0.0f, 250.0f), "missing ground is water", __LINE__);
    Check(IsWaterContext(true, 400.0f, 250.0f), "deep ground drop is water", __LINE__);
    Check(!IsWaterContext(true, 90.0f, 250.0f), "ground under feet is dry", __LINE__);
    Check(ChooseVehicleKind(30000.0f, false, false, false, false, true, true, 20000.0f) == EVehicleKind::Car, "car before boat on land", __LINE__);
    Check(ChooseVehicleKind(30000.0f, false, false, false, false, true, false, 20000.0f) == EVehicleKind::None, "boat ignored on land", __LINE__);
    Check(ShouldAbandonStuckVehicle(2.0f, 50.0f, 2.0f, 200.0f), "stuck 2 s leaves", __LINE__);
    Check(!ShouldAbandonStuckVehicle(1.9f, 50.0f, 2.0f, 200.0f), "stuck 1.9 s still drives", __LINE__);
    Check(!ShouldAbandonStuckVehicle(3.0f, 200.0f, 2.0f, 200.0f), "moving vehicle keeps going", __LINE__);
    Check(IsSafeVehicleExitGround(120.0f, 350.0f), "near ground exit safe", __LINE__);
    Check(!IsSafeVehicleExitGround(-400.0f, 350.0f), "deep drop exit refused", __LINE__);
    Check(!IsSafeVehicleExitGround(400.0f, 350.0f), "high wall exit refused", __LINE__);

    // Squad sharing: only surplus above own reserve, only for a mate with a matching weapon, only when safe; one heal
    // item kept for self.
    Check(ShareAmmoCount(150, 80, 0, true, true) == 40, "ammo shares needed up to half reserve", __LINE__);
    Check(ShareAmmoCount(150, 80, 20, true, true) == 20, "ammo fills mate to half reserve", __LINE__);
    Check(ShareAmmoCount(100, 80, 0, true, true) == 20, "ammo shares only surplus", __LINE__);
    Check(ShareAmmoCount(70, 80, 20, true, true) == 0, "ammo under own reserve no share", __LINE__);
    Check(ShareAmmoCount(150, 80, 20, false, true) == 0, "ammo no matching mate weapon", __LINE__);
    Check(ShareAmmoCount(150, 80, 20, true, false) == 0, "ammo unsafe no share", __LINE__);
    Check(ShareHealCount(2, true, true) == 1, "heal shares one spare", __LINE__);
    Check(ShareHealCount(1, true, true) == 0, "heal last item kept", __LINE__);
    Check(ShareHealCount(2, false, true) == 0, "heal healthy mate no share", __LINE__);
    Check(ShareHealCount(2, true, false) == 0, "heal unsafe no share", __LINE__);

    // Match summary winner remains appended only when recorded (empty format unchanged above).
    FMatchSummary Won;
    Won.WinnerName = FString(L"BotA");
    const std::wstring WonText = FormatMatchCounters(Won).ToStdString();
    Check(WonText.find(L", winner BotA") != std::wstring::npos, "summary names the winner", __LINE__);
}

void TestPass4SeasonGameplay()
{
    using namespace CustomBots;

    // Build-to-season mapping and names.
    Check(SeasonOfBuild(10) == ESeason::Syndicate, "build 10.40 season", __LINE__);
    Check(SeasonOfBuild(12) == ESeason::Phoebe, "build 12.41 season", __LINE__);
    Check(SeasonOfBuild(13) == ESeason::Apollo, "build 13.40 season", __LINE__);
    Check(SeasonOfBuild(14) == ESeason::Marvel, "build 14.60 season", __LINE__);
    Check(SeasonOfBuild(99) == ESeason::Unknown, "unknown build season", __LINE__);
    Check(std::wstring(SeasonName(ESeason::Apollo)) == std::wstring(L"13.40 apollo"), "season name", __LINE__);
    Check(std::wstring(SeasonObjectiveName(ESeasonObjective::Chest)) == std::wstring(L"chest"), "objective name", __LINE__);

    // Season objective targets and deterministic weighted choice: every season mixes all six goals.
    Check(SeasonObjectiveTarget(ESeason::Syndicate, ESeasonObjective::Chest) == 2, "syndicate chest target", __LINE__);
    Check(SeasonObjectiveTarget(ESeason::Phoebe, ESeasonObjective::Chest) == 3, "phoebe chest target", __LINE__);
    Check(SeasonObjectiveTarget(ESeason::Marvel, ESeasonObjective::Eliminations) == 3, "marvel eliminations target", __LINE__);
    Check(SeasonObjectiveTarget(ESeason::Apollo, ESeasonObjective::None) == 0, "none target", __LINE__);
    for (const ESeason Season : { ESeason::Syndicate, ESeason::Phoebe, ESeason::Apollo, ESeason::Marvel, ESeason::Unknown })
    {
        bool Seen[static_cast<int32_t>(ESeasonObjective::Count)] = {};
        for (int32_t Bot = 0; Bot < 100; ++Bot)
        {
            const ESeasonObjective First = ChooseSeasonObjective(Season, 0x1234u, Bot);
            const ESeasonObjective Again = ChooseSeasonObjective(Season, 0x1234u, Bot);
            Check(First == Again, "objective choice deterministic", __LINE__);
            Check(First != ESeasonObjective::None && static_cast<int32_t>(First) < static_cast<int32_t>(ESeasonObjective::Count),
                "objective choice valid", __LINE__);
            Seen[static_cast<int32_t>(First)] = true;
        }
        for (int32_t Objective = static_cast<int32_t>(ESeasonObjective::Eliminations); Objective < static_cast<int32_t>(ESeasonObjective::Count); ++Objective)
        {
            Check(Seen[Objective], "season objective pool mixes all goals", __LINE__);
        }
    }
    int32_t PhoebeChestCount = 0;
    int32_t SyndicateChestCount = 0;
    for (int32_t Bot = 0; Bot < 200; ++Bot)
    {
        PhoebeChestCount += ChooseSeasonObjective(ESeason::Phoebe, 0xCAFEu, Bot) == ESeasonObjective::Chest ? 1 : 0;
        SyndicateChestCount += ChooseSeasonObjective(ESeason::Syndicate, 0xCAFEu, Bot) == ESeasonObjective::Chest ? 1 : 0;
    }
    Check(PhoebeChestCount > SyndicateChestCount, "phoebe favours chests", __LINE__);

    // Objective progress: advance clamps and completes once, observed counters never go backwards.
    FSeasonObjectiveState State;
    State.Objective = ESeasonObjective::Chest;
    State.Target = SeasonObjectiveTarget(ESeason::Phoebe, ESeasonObjective::Chest);
    AdvanceSeasonObjective(State, -5);
    Check(State.Progress == 0 && !IsSeasonObjectiveComplete(State), "objective ignores negative advance", __LINE__);
    AdvanceSeasonObjective(State, 2);
    Check(State.Progress == 2 && !IsSeasonObjectiveComplete(State), "objective partial progress", __LINE__);
    SetSeasonObjectiveProgress(State, 1);
    Check(State.Progress == 2, "objective progress never goes backwards", __LINE__);
    AdvanceSeasonObjective(State, 5);
    Check(State.Progress == 3 && State.bComplete && IsSeasonObjectiveComplete(State), "objective completes at target", __LINE__);
    AdvanceSeasonObjective(State, 2);
    Check(State.Progress == 3, "completed objective stays complete", __LINE__);
    Check(!IsSeasonObjectiveComplete(FSeasonObjectiveState()), "none objective never completes", __LINE__);

    // Loot order: weapon > ammo > heal > shield > material > season item, needed before unneeded.
    Check(ClassifyLootCategory(true, true, true, true, true, true) == ELootCategory::Weapon, "loot weapon first", __LINE__);
    Check(ClassifyLootCategory(false, true, true, true, true, true) == ELootCategory::Ammo, "loot ammo second", __LINE__);
    Check(ClassifyLootCategory(false, false, true, true, true, true) == ELootCategory::Heal, "loot heal third", __LINE__);
    Check(ClassifyLootCategory(false, false, false, true, true, true) == ELootCategory::Shield, "loot shield fourth", __LINE__);
    Check(ClassifyLootCategory(false, false, false, false, true, true) == ELootCategory::Material, "loot material fifth", __LINE__);
    Check(ClassifyLootCategory(false, false, false, false, false, true) == ELootCategory::SeasonItem, "loot season item last", __LINE__);
    Check(ClassifyLootCategory(false, false, false, false, false, false) == ELootCategory::None, "loot none", __LINE__);
    Check(std::wstring(LootCategoryName(ELootCategory::SeasonItem)) == std::wstring(L"season item"), "loot category name", __LINE__);
    Check(SeasonLootPriority(ELootCategory::Weapon, true) < SeasonLootPriority(ELootCategory::Ammo, true), "priority weapon over ammo", __LINE__);
    Check(SeasonLootPriority(ELootCategory::Ammo, true) < SeasonLootPriority(ELootCategory::Heal, true), "priority ammo over heal", __LINE__);
    Check(SeasonLootPriority(ELootCategory::Heal, true) < SeasonLootPriority(ELootCategory::Shield, true), "priority heal over shield", __LINE__);
    Check(SeasonLootPriority(ELootCategory::Shield, true) < SeasonLootPriority(ELootCategory::Material, true), "priority shield over material", __LINE__);
    Check(SeasonLootPriority(ELootCategory::Material, true) < SeasonLootPriority(ELootCategory::SeasonItem, true), "priority material over season item", __LINE__);
    Check(SeasonLootPriority(ELootCategory::Heal, true) < SeasonLootPriority(ELootCategory::Heal, false), "needed heal first", __LINE__);
    Check(SeasonLootPriority(ELootCategory::None, true) == 1.0f, "none loot priority", __LINE__);

    // Trap decision: rushing enemy in range, retreat coverage when low health and pursuer close enough.
    Check(ChooseTrapDecision(500.0f, true, true, 100.0f, false, 900.0f, 40.0f, true) == ETrapDecision::Rush, "trap rush", __LINE__);
    Check(ChooseTrapDecision(1000.0f, true, false, 30.0f, true, 900.0f, 40.0f, true) == ETrapDecision::Retreat, "trap retreat cover", __LINE__);
    Check(ChooseTrapDecision(1000.0f, true, false, 70.0f, true, 900.0f, 40.0f, true) == ETrapDecision::None, "trap retreat needs low health", __LINE__);
    Check(ChooseTrapDecision(1500.0f, true, false, 30.0f, true, 900.0f, 40.0f, true) == ETrapDecision::None, "trap retreat out of range", __LINE__);
    Check(ChooseTrapDecision(500.0f, false, true, 100.0f, false, 900.0f, 40.0f, true) == ETrapDecision::None, "trap needs item", __LINE__);
    Check(ChooseTrapDecision(500.0f, true, true, 100.0f, false, 900.0f, 40.0f, false) == ETrapDecision::None, "trap disabled", __LINE__);
    Check(ChooseTrapDecision(-1.0f, true, true, 100.0f, false, 900.0f, 40.0f, true) == ETrapDecision::None, "trap invalid distance", __LINE__);

    // Explosive safety: visible target in range, clear zone, no ally in the splash.
    Check(ShouldUseExplosive(true, true, 1500.0f, 600.0f, 4000.0f, true, false), "explosive valid shot", __LINE__);
    Check(!ShouldUseExplosive(true, true, 400.0f, 600.0f, 4000.0f, true, false), "explosive too close", __LINE__);
    Check(!ShouldUseExplosive(true, true, 4500.0f, 600.0f, 4000.0f, true, false), "explosive too far", __LINE__);
    Check(!ShouldUseExplosive(true, true, 1500.0f, 600.0f, 4000.0f, false, false), "explosive blocked zone", __LINE__);
    Check(!ShouldUseExplosive(true, true, 1500.0f, 600.0f, 4000.0f, true, true), "explosive ally in splash", __LINE__);
    Check(!ShouldUseExplosive(false, true, 1500.0f, 600.0f, 4000.0f, true, false), "explosive needs item", __LINE__);
    Check(!ShouldUseExplosive(true, false, 1500.0f, 600.0f, 4000.0f, true, false), "explosive needs sight", __LINE__);

    // Frontal power: in range and facing the target.
    Check(ShouldUseFrontalPower(true, true, 2000.0f, 3000.0f, 0.8f), "power frontal valid", __LINE__);
    Check(ShouldUseFrontalPower(true, true, 3000.0f, 3000.0f, 0.5f), "power at range and facing edge", __LINE__);
    Check(!ShouldUseFrontalPower(true, true, 2000.0f, 3000.0f, 0.2f), "power not facing", __LINE__);
    Check(!ShouldUseFrontalPower(true, true, 4000.0f, 3000.0f, 0.9f), "power out of range", __LINE__);
    Check(!ShouldUseFrontalPower(false, true, 2000.0f, 3000.0f, 0.9f), "power missing", __LINE__);

    // Fuel before departure.
    Check(Near(FuelNeededForTrip(1000.0f, 0.01f, 5.0f), 15.0f), "fuel needed", __LINE__);
    Check(Near(FuelNeededForTrip(-10.0f, -1.0f, -2.0f), 0.0f), "fuel clamps negatives", __LINE__);
    Check(ShouldRefuelBeforeTrip(10.0f, 1000.0f, 0.01f, 5.0f, true, true), "refuel before long trip", __LINE__);
    Check(!ShouldRefuelBeforeTrip(20.0f, 1000.0f, 0.01f, 5.0f, true, true), "enough fuel leaves", __LINE__);
    Check(!ShouldRefuelBeforeTrip(10.0f, 1000.0f, 0.01f, 5.0f, false, true), "no fuel source", __LINE__);
    Check(!ShouldRefuelBeforeTrip(10.0f, 1000.0f, 0.01f, 5.0f, true, false), "not at fuel source", __LINE__);

    // Spectator choice order: killer alive, else alive teammate, else last alive, else none.
    Check(ChooseSpectateTarget(true, true, true) == ESpectateChoice::Killer, "spectate killer first", __LINE__);
    Check(ChooseSpectateTarget(false, true, true) == ESpectateChoice::Mate, "spectate mate second", __LINE__);
    Check(ChooseSpectateTarget(false, false, true) == ESpectateChoice::LastAlive, "spectate last alive third", __LINE__);
    Check(ChooseSpectateTarget(false, false, false) == ESpectateChoice::None, "spectate none", __LINE__);

    // Objective is a first-class brain goal: after survival/combat, before loot/search.
    FBrainMemory Memory;
    FBotSnapshot Snapshot;
    Snapshot.bLootNearby = true;
    Snapshot.bContainerNearby = true;
    Snapshot.bPursueObjective = true;
    Snapshot.ObjectiveState = EBrainState::TravelToPOI;
    Check(ChooseState(Snapshot, Memory) == EBrainState::TravelToPOI, "objective overrides loot when active", __LINE__);
    Snapshot.bEnemyVisible = true;
    Check(ChooseState(Snapshot, Memory) == EBrainState::Hunt, "enemy still before objective", __LINE__);
    Snapshot.bEnemyVisible = false;
    Snapshot.bInStorm = true;
    Check(ChooseState(Snapshot, Memory) == EBrainState::Storm, "storm still before objective", __LINE__);

    // Match summary marks completed objectives and names the breakdown.
    FMatchSummary Summary;
    Summary.ObjectivesChosen = 3;
    Summary.ObjectivesCompleted = 2;
    Summary.ObjectiveCompletions[static_cast<int32_t>(ESeasonObjective::Eliminations)] = 1;
    Summary.ObjectiveCompletions[static_cast<int32_t>(ESeasonObjective::Chest)] = 1;
    const std::wstring Counters = FormatMatchCounters(Summary).ToStdString();
    Check(Counters.find(L"objectives 2/3") != std::wstring::npos, "summary counters include objectives", __LINE__);
    Check(FormatMatchObjectives(Summary).ToStdString() == std::wstring(L"eliminations 1, chest 1"), "summary objective breakdown", __LINE__);
    Check(FormatMatchObjectives(FMatchSummary()).ToStdString() == std::wstring(L"none"), "summary objective none", __LINE__);
}

    void TestPass5StabilityAndDiagnostics()
    {
        using namespace CustomBots;
        Check(std::wstring(VersionName()) == L"2.12.0", "version 2.12.0", __LINE__);
        FMatchSummary Summary;
        Summary.MatchSeed = 0x5EED0000u;
        Summary.DurationSeconds = 612.0f;
        Summary.BotsCreated = 100;
        Summary.BrainUpdates = 5000;
        Summary.TotalMs = 25.0;
        Summary.MaxMs = 0.4;
        Summary.Deferred = 2;
        Summary.BudgetOverruns = 0;
        Summary.Kills = 7;
        Summary.Builds = 42;
        Summary.StormDeaths = 3;
        Summary.WinnerName = L"Orlan_01";
        Summary.ObjectivesChosen = 100;
        Summary.ObjectivesCompleted = 3;
        Summary.ObjectiveCompletions[static_cast<int32_t>(ESeasonObjective::Eliminations)] = 2;
        Summary.ObjectiveCompletions[static_cast<int32_t>(ESeasonObjective::Chest)] = 1;
        const std::wstring SummaryLine = FormatMatchSummaryLine(Summary).ToStdString();
        Check(SummaryLine.find(L"v2.12.0") != std::wstring::npos, "summary line has version", __LINE__);
        Check(SummaryLine.find(L"seed 0x5EED0000") != std::wstring::npos, "summary line has seed", __LINE__);
        Check(SummaryLine.find(L"duration 612s") != std::wstring::npos, "summary line has duration", __LINE__);
        Check(SummaryLine.find(L"100 bots") != std::wstring::npos, "summary line has bots", __LINE__);
        Check(SummaryLine.find(L"objectives 3/100 [eliminations 2, chest 1]") != std::wstring::npos, "summary line has objectives", __LINE__);
        Check(SummaryLine.find(L"kills 7, builds 42, storm deaths 3, winner Orlan_01") != std::wstring::npos, "summary line has outcome", __LINE__);
        Check(SummaryLine.find(L"avg 0.005 ms, max 0.400 ms") != std::wstring::npos, "summary line has brain timing", __LINE__);
        const std::wstring IdleLine = FormatMatchStatusLine(Summary, false, true, 0).ToStdString();
        Check(IdleLine.find(L"no active match") != std::wstring::npos, "status inactive", __LINE__);
        const std::wstring MatchLine = FormatMatchStatusLine(Summary, true, true, 97).ToStdString();
        Check(MatchLine.find(L"tracked 97") != std::wstring::npos && MatchLine.find(L"seed 0x5EED0000") != std::wstring::npos, "status active", __LINE__);
        FBotStatus Bot;
        Bot.bFound = true;
        Bot.Name = L"Orlan_01";
        Bot.BotIndex = 5;
        Bot.Team = 12;
        Bot.State = EBrainState::Hunt;
        Bot.bAlive = true;
        Bot.Health = 74.9f;
        Bot.Shield = 25.2f;
        Bot.Materials = 150;
        Bot.Kills = 2;
        Bot.Builds = 8;
        Bot.Pickups = 6;
        Bot.Containers = 1;
        Bot.Objective = ESeasonObjective::Chest;
        Bot.ObjectiveProgress = 1;
        Bot.ObjectiveTarget = 2;
        Bot.BuildStyleRole = static_cast<uint8_t>(EBuildStyleRole::ConeEdit);
        Bot.EngageDistanceScale = 1.02f;
        Bot.PiecesBeforeShot = 3;
        Bot.HealThreshold = 47.0f;
        Bot.BuildFightMode = static_cast<uint8_t>(EBuildFightMode::Defense);
        Bot.TeamSupport = static_cast<uint8_t>(ETeamBuildSupport::ProtectMate);
        Bot.TeamProtections = 4;
        const std::wstring BotLine = FormatBotStatusLine(Bot).ToStdString();
        Check(BotLine.find(L"bot Orlan_01 #5 team 12 state HUNT alive yes") != std::wstring::npos, "bot status identity", __LINE__);
        Check(BotLine.find(L"health 74 shield 25 materials 150 kills 2 builds 8 pickups 6 chests 1") != std::wstring::npos, "bot status counters", __LINE__);
        Check(BotLine.find(L"objective chest 1/2 in progress") != std::wstring::npos, "bot status objective", __LINE__);
        Check(BotLine.find(L"buildstyle cone-edit engage 1.02 pieces 3 heal 47 buildfight defense team protect-mate protections 4") != std::wstring::npos,
            "bot status style, profile and team support", __LINE__);
        Bot.bObjectiveComplete = true;
        Bot.ObjectiveProgress = 2;
        Check(FormatBotStatusLine(Bot).ToStdString().find(L"objective chest 2/2 done") != std::wstring::npos, "bot status objective done", __LINE__);
        Check(FormatBotStatusLine(FBotStatus()).ToStdString().find(L"no matching bot") != std::wstring::npos, "bot status not found", __LINE__);
    }

int main()
{
    TestTypesAndBrain();
    TestGoalRouting();
    TestNavigation();
    TestCombat();
    TestSurvival();
    TestTeam();
    TestWeaponClassesAndSpread();
    TestBuildFight();
    TestBuildPatternLibrary();
    TestBuildFightCombat();
    TestBuildFightHardening();
    TestBuildFightAdvanced();
    TestBuildFightDecisions();
    TestBuildFightExtended();
    TestLoad100Bots();
    TestMissingActorsAndInvalidInputs();
    TestReactionsAndSummary();
    TestCompatRules();
    TestPlayerCombatAndTakeover();
    TestPass2ResourcesLootSquad();
    TestPass3EndgameVehicles();
    TestPass4SeasonGameplay();
    TestPass5StabilityAndDiagnostics();
    if (Failures == 0)
    {
        std::printf("CustomBots tests OK\n");
        return 0;
    }
    std::printf("CustomBots tests FAILED: %d\n", Failures);
    return 1;
}
