#include "pch.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>

#include "Athena/FortPlayerPawnAthena.h"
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

    bool ContainsPiece(const CustomBots::FBuildFightStep& Step, CustomBots::EBuildFightPiece Piece)
    {
        for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
        {
            if (Step.Pieces[Index].Piece == Piece)
            {
                return true;
            }
        }
        return false;
    }

    std::string Fingerprint(const CustomBots::FBuildFightPattern& Pattern)
    {
        std::string Text = std::to_string(static_cast<int>(Pattern.Archetype)) + ":" + std::to_string(Pattern.NumSteps) + "|";
        for (int32_t StepIndex = 0; StepIndex < Pattern.NumSteps; ++StepIndex)
        {
            const CustomBots::FBuildFightStep& Step = Pattern.Steps[StepIndex];
            Text += std::to_string(static_cast<int>(Step.Move)) + "," + std::to_string(static_cast<int>(Step.MoveSeconds * 1000.0f)) + ","
                + std::to_string(static_cast<int>(Step.PieceDelay * 1000.0f)) + ":";
            for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
            {
                const CustomBots::FBuildFightPiece& Piece = Step.Pieces[Index];
                Text += std::to_string(static_cast<int>(Piece.Piece)) + std::to_string(static_cast<int>(Piece.Forward)) + std::to_string(static_cast<int>(Piece.Right))
                    + std::to_string(static_cast<int>(Piece.Level)) + ";";
            }
            Text += "/";
        }
        return Text;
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
        Check(DifficultyName(EDifficulty::Medium) == std::wstring(L"Medium"), "DifficultyName(Medium)", __LINE__);
        Check(DifficultyName(EDifficulty::Good) == std::wstring(L"Good"), "DifficultyName(Good)", __LINE__);
        Check(DifficultyName(EDifficulty::Elite) == std::wstring(L"Elite"), "DifficultyName(Elite)", __LINE__);
        Check(DifficultyName(static_cast<EDifficulty>(200)) == std::wstring(L"Unknown"), "DifficultyName(unknown)", __LINE__);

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

        Check(IsUrgentState(EBrainState::Storm), "Storm is urgent", __LINE__);
        Check(IsUrgentState(EBrainState::Regroup), "Regroup is urgent", __LINE__);
        Check(IsUrgentState(EBrainState::Hunt), "Hunt is urgent", __LINE__);
        Check(!IsUrgentState(EBrainState::Search), "Search is not urgent", __LINE__);
        Check(!IsUrgentState(EBrainState::Wander), "Wander is not urgent", __LINE__);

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

    void TestNavigation()
    {
        using namespace CustomBots;
        const FVector Zero = Normalize(FVector(0.0f, 0.0f, 0.0f));
        Check(Near(Zero.X, 0.0f) && Near(Zero.Y, 0.0f) && Near(Zero.Z, 0.0f), "Normalize zero", __LINE__);
        const FVector Unit = Normalize(FVector(3.0f, 4.0f, 0.0f));
        Check(Near(Unit.X, 0.6f) && Near(Unit.Y, 0.8f) && Near(Unit.Z, 0.0f), "Normalize 3-4-0", __LINE__);
        Check(Near(HorizontalDistance(FVector(0.0f, 0.0f, 0.0f), FVector(3.0f, 4.0f, 100.0f)), 5.0f), "HorizontalDistance ignores Z", __LINE__);
        Check(Near(YawFromTo(FVector(0.0f, 0.0f, 0.0f), FVector(0.0f, 10.0f, 0.0f)), 90.0f), "YawFromTo +Y", __LINE__);
        Check(Near(std::fabs(YawFromTo(FVector(0.0f, 0.0f, 0.0f), FVector(-10.0f, 0.0f, 0.0f))), 180.0f), "YawFromTo -X", __LINE__);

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
        NoteDamaged(Turbo, &Wall, 9.0f);
        Check(Near(Turbo.LastDamagedAt, 9.0f) && Turbo.LastAttacker.Get() == &Wall, "NoteDamaged stores attacker", __LINE__);
        Check(ShouldTurboBuild(Turbo, 10.0f, 1.5f, 0.35f, 10, true), "turbo active", __LINE__);
        Check(!ShouldTurboBuild(Turbo, 10.0f, 1.5f, 0.35f, 0, true), "turbo no materials", __LINE__);
        Check(!ShouldTurboBuild(Turbo, 10.0f, 1.5f, 0.35f, 10, false), "turbo config off", __LINE__);
        Turbo.NextTurboBuildAt = 11.0f;
        Check(!ShouldTurboBuild(Turbo, 10.0f, 1.5f, 0.35f, 10, true), "turbo cooldown", __LINE__);
        Check(!ShouldTurboBuild(Turbo, 12.0f, 1.5f, 0.35f, 10, true), "turbo window expired", __LINE__);
        NoteDamaged(Turbo, nullptr, 12.5f);
        Check(Near(Turbo.LastDamagedAt, 12.5f) && Turbo.LastAttacker.Get() == &Wall, "NoteDamaged null keeps attacker", __LINE__);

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

        Check(!ShouldAllowBuild(0, 4, 0.05f, 0.10f), "early build roll above chance", __LINE__);
        Check(ShouldAllowBuild(0, 4, 0.05f, 0.01f), "early build roll below chance", __LINE__);
        Check(ShouldAllowBuild(4, 4, 0.0f, 0.99f), "late build open", __LINE__);
        Check(!ShouldAllowBuild(0, 4, 0.0f, 0.0f), "early build zero chance", __LINE__);
        Check(!ShouldAllowBuild(0, 4, 0.0f, 0.0f) && ShouldAllowBuild(0, 4, 1.0f, 0.5f), "early build chance clamped", __LINE__);
        Check(ShouldAllowBuild(0, 0, 0.0f, 0.99f), "start phase 0 opens builds", __LINE__);
        Check(!ShouldStartBuildFight(3, 4), "build fight before phase", __LINE__);
        Check(ShouldStartBuildFight(4, 4), "build fight at phase", __LINE__);
        Check(ShouldStartBuildFight(0, 0), "build fight phase 0", __LINE__);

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

        Check(ShouldRotateToStorm(FVector(0.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 1000.0f, true, -1.0f, 15.0f), "storm inside", __LINE__);
        Check(ShouldRotateToStorm(FVector(2000.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 1000.0f, false, 15.0f, 15.0f), "storm shrink due", __LINE__);
        Check(!ShouldRotateToStorm(FVector(2000.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 1000.0f, false, 16.0f, 15.0f), "storm shrink later", __LINE__);
        Check(!ShouldRotateToStorm(FVector(1000.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 1000.0f, false, 1.0f, 15.0f), "storm at edge is inside", __LINE__);
        Check(!ShouldRotateToStorm(FVector(2000.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f), 1000.0f, false, -1.0f, 15.0f), "storm no shrink time", __LINE__);

        Check(ShouldBuildEndgameTarp(2, 50.0f, false, false, true, 2), "tarp low health", __LINE__);
        Check(ShouldBuildEndgameTarp(3, 100.0f, true, false, true, 2), "tarp being shot", __LINE__);
        Check(!ShouldBuildEndgameTarp(1, 50.0f, false, false, true, 2), "tarp phase too early", __LINE__);
        Check(!ShouldBuildEndgameTarp(2, 100.0f, false, false, true, 2), "tarp healthy", __LINE__);
        Check(!ShouldBuildEndgameTarp(2, 50.0f, false, true, true, 2), "tarp during rotation", __LINE__);
        Check(!ShouldBuildEndgameTarp(2, 50.0f, false, false, false, 2), "tarp config off", __LINE__);

        Check(ChooseVehicleKind(1000.0f, false, true, true, true, true, 20000.0f) == EVehicleKind::None, "vehicle too close", __LINE__);
        Check(ChooseVehicleKind(30000.0f, false, true, true, true, true, 20000.0f) == EVehicleKind::Quadcrasher, "vehicle prefers quad", __LINE__);
        Check(ChooseVehicleKind(30000.0f, false, false, true, true, true, 20000.0f) == EVehicleKind::Hoverboard, "vehicle hoverboard", __LINE__);
        Check(ChooseVehicleKind(30000.0f, false, false, false, true, true, 20000.0f) == EVehicleKind::MobileBubble, "vehicle baller", __LINE__);
        Check(ChooseVehicleKind(30000.0f, false, false, false, false, true, 20000.0f) == EVehicleKind::None, "vehicle none on land", __LINE__);
        Check(ChooseVehicleKind(30000.0f, true, true, true, true, true, 20000.0f) == EVehicleKind::Motorboat, "vehicle boat on water", __LINE__);
        Check(ChooseVehicleKind(30000.0f, true, true, true, true, false, 20000.0f) == EVehicleKind::None, "vehicle no boat on water", __LINE__);

        Check(ChooseUtility(true, false, false, false, false, true, true, true, true, true) == EUtilityKind::RiftToGo, "utility rift rotation", __LINE__);
        Check(ChooseUtility(false, false, false, false, true, true, true, true, true, true) == EUtilityKind::ShieldBubble, "utility bubble team fight", __LINE__);
        Check(ChooseUtility(false, false, true, true, false, true, false, true, true, true) == EUtilityKind::BoogieBomb, "utility boogie player", __LINE__);
        Check(ChooseUtility(false, true, false, false, false, true, false, false, true, true) == EUtilityKind::LaunchPad, "utility launch pad escape", __LINE__);
        Check(ChooseUtility(false, false, true, false, false, false, false, true, false, false) == EUtilityKind::Grappler, "utility grappler", __LINE__);
        Check(ChooseUtility(false, false, true, false, false, false, false, true, false, true) == EUtilityKind::Grappler, "utility grappler beats boogie on bots", __LINE__);
        Check(ChooseUtility(false, false, true, false, false, false, false, false, false, true) == EUtilityKind::None, "utility none", __LINE__);

        Check(ShouldPlaceTrap(500.0f, true, 900.0f, true), "trap in range", __LINE__);
        Check(!ShouldPlaceTrap(1200.0f, true, 900.0f, true), "trap out of range", __LINE__);
        Check(!ShouldPlaceTrap(500.0f, false, 900.0f, true), "trap no item", __LINE__);
        Check(!ShouldPlaceTrap(500.0f, true, 900.0f, false), "trap config off", __LINE__);
        Check(ShouldPlaceTrap(50.0f, true, 20.0f, true), "trap min range", __LINE__);
        Check(ShouldPlaceTrap(100.0f, true, 20.0f, true), "trap min range limit", __LINE__);
        Check(!ShouldPlaceTrap(101.0f, true, 20.0f, true), "trap outside min range", __LINE__);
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
    }

    void TestBuildFight()
    {
        using namespace CustomBots;
        std::set<std::string> AllPieces;
        std::set<std::string> AllFull;
        std::set<std::string> PerArchetype[static_cast<int32_t>(EBuildFightArchetype::Count)];
        int32_t BadPatterns = 0;
        for (int32_t Id = 0; Id < BuildFightPatternCount; ++Id)
        {
            const FBuildFightPattern Pattern = BuildFightPattern(Id);
            if (Pattern.Id != Id || Pattern.NumSteps < 1 || Pattern.NumSteps > FBuildFightPattern::MaxSteps || Pattern.Variant != Id % 100
                || static_cast<int32_t>(Pattern.Archetype) != Id / 100)
            {
                ++BadPatterns;
            }
            std::string Layout = std::to_string(static_cast<int>(Pattern.Archetype)) + ":";
            for (int32_t StepIndex = 0; StepIndex < Pattern.NumSteps; ++StepIndex)
            {
                const FBuildFightStep& Step = Pattern.Steps[StepIndex];
                if (Step.NumPieces < 1 || Step.NumPieces > FBuildFightStep::MaxPieces || Step.PieceDelay < 0.05f || Step.PieceDelay > 0.15f
                    || (Step.Move != EBuildFightMove::Hold && (Step.MoveSeconds < 0.20f || Step.MoveSeconds > 0.90f)))
                {
                    ++BadPatterns;
                }
                for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
                {
                    const FBuildFightPiece& Piece = Step.Pieces[Index];
                    if (static_cast<int>(Piece.Piece) > static_cast<int>(EBuildFightPiece::Cone) || Piece.Level < 0 || Piece.Level > 1 || Piece.Forward < -1
                        || Piece.Forward > 2 || Piece.Right < -1 || Piece.Right > 2)
                    {
                        ++BadPatterns;
                    }
                    for (int32_t Other = 0; Other < Index; ++Other)
                    {
                        const FBuildFightPiece& Previous = Step.Pieces[Other];
                        if (Previous.Piece == Piece.Piece && Previous.Forward == Piece.Forward && Previous.Right == Piece.Right && Previous.Level == Piece.Level)
                        {
                            ++BadPatterns;
                        }
                    }
                    if (Piece.Piece == EBuildFightPiece::Cone && Index != Step.NumPieces - 1)
                    {
                        ++BadPatterns;
                    }
                    Layout += std::to_string(static_cast<int>(Piece.Piece)) + "," + std::to_string(static_cast<int>(Piece.Forward)) + ","
                        + std::to_string(static_cast<int>(Piece.Right)) + "," + std::to_string(static_cast<int>(Piece.Level)) + ";";
                }
                Layout += "|";
            }
            AllPieces.insert(Layout);
            AllFull.insert(Fingerprint(Pattern));
            PerArchetype[static_cast<int32_t>(Pattern.Archetype)].insert(Layout);
        }
        Check(BadPatterns == 0, "build fight pattern invariants", __LINE__);
        Check(AllPieces.size() == static_cast<size_t>(BuildFightPatternCount), "1000 unique piece layouts", __LINE__);
        Check(AllFull.size() == static_cast<size_t>(BuildFightPatternCount), "1000 unique full patterns", __LINE__);
        for (int32_t Archetype = 0; Archetype < static_cast<int32_t>(EBuildFightArchetype::Count); ++Archetype)
        {
            Check(PerArchetype[Archetype].size() == 100, "100 unique variants per archetype", __LINE__);
            Check(BuildFightPattern(Archetype * 100).Archetype == static_cast<EBuildFightArchetype>(Archetype), "archetype id split", __LINE__);
        }
        Check(BuildFightPattern(-1).Id == 0, "pattern id clamps low", __LINE__);
        Check(BuildFightPattern(BuildFightPatternCount + 50).Id == BuildFightPatternCount - 1, "pattern id clamps high", __LINE__);
        Check(ContainsPiece(BuildFightPattern(300).Steps[0], EBuildFightPiece::Cone), "box turtle has a cone", __LINE__);

        FBuildFightSituation Situation;
        Situation.EnemyDistance = 2000.0f;
        Situation.bEnemyVisible = true;
        Situation.bHasWeapon = true;
        Situation.Materials = 150;
        const FBuildFightDecision First = ChooseBuildFight(Situation, 7, 9, 0, 8, 4500.0f, 30, 35.0f);
        const FBuildFightDecision Again = ChooseBuildFight(Situation, 7, 9, 0, 8, 4500.0f, 30, 35.0f);
        Check(First.bEngage && First.PatternId >= 0 && First.PatternId < BuildFightPatternCount, "build fight engages", __LINE__);
        Check(First.PatternId == Again.PatternId && First.Archetype == Again.Archetype && First.Style == Again.Style, "build fight deterministic", __LINE__);
        Check(First.PatternId / 100 == static_cast<int32_t>(First.Archetype), "decision pattern matches archetype", __LINE__);
        Check(First.PatternCooldown >= 0.12f && First.PatternCooldown <= 0.45f, "decision cooldown bounds", __LINE__);

        Situation.Materials = 10;
        Check(!ChooseBuildFight(Situation, 7, 9, 0, 8, 4500.0f, 30, 35.0f).bEngage, "build fight low materials", __LINE__);
        Situation.Materials = 150;
        Situation.bHasWeapon = false;
        Situation.bBeingShot = false;
        Check(!ChooseBuildFight(Situation, 7, 9, 0, 8, 4500.0f, 30, 35.0f).bEngage, "build fight unarmed not shot", __LINE__);
        Situation.bBeingShot = true;
        Check(ChooseBuildFight(Situation, 7, 9, 0, 8, 4500.0f, 30, 35.0f).bEngage, "build fight unarmed and shot", __LINE__);
        Situation.bHasWeapon = true;
        Situation.bBeingShot = false;
        Situation.EnemyDistance = 9000.0f;
        Check(!ChooseBuildFight(Situation, 7, 9, 0, 8, 4500.0f, 30, 35.0f).bEngage, "build fight too far", __LINE__);

        FBuildFightSituation Low;
        Low.Health = 20.0f;
        Low.EnemyDistance = 300.0f;
        Low.bBeingShot = true;
        Low.bHasWeapon = true;
        Low.Materials = 100;
        const FBuildFightDecision LowDecision = ChooseBuildFight(Low, 3, 4, 0, 8, 4500.0f, 30, 35.0f);
        Check(LowDecision.bEngage
                && (LowDecision.Archetype == EBuildFightArchetype::BoxTurtle || LowDecision.Archetype == EBuildFightArchetype::BoxPeek
                    || LowDecision.Archetype == EBuildFightArchetype::ProtectedRush),
            "build fight low health boxes up", __LINE__);

        FBuildFightSituation High;
        High.EnemyDistance = 1000.0f;
        High.EnemyHeight = 400.0f;
        High.bEnemyVisible = true;
        High.bHasWeapon = true;
        High.Materials = 100;
        const FBuildFightDecision HighDecision = ChooseBuildFight(High, 3, 4, 0, 8, 4500.0f, 30, 35.0f);
        Check(HighDecision.bEngage && HighDecision.Archetype == EBuildFightArchetype::HighGroundRetake, "build fight high ground", __LINE__);

        FBuildFightSituation Far;
        Far.EnemyDistance = 3000.0f;
        Far.bEnemyVisible = true;
        Far.bHasWeapon = true;
        Far.Materials = 150;
        const FBuildFightDecision Aggressive = ChooseBuildFight(Far, 1, 7, 0, 10, 4500.0f, 30, 35.0f);
        const FBuildFightDecision Cautious = ChooseBuildFight(Far, 1, 7, 0, 1, 4500.0f, 30, 35.0f);
        Check(Aggressive.bEngage && !Cautious.bEngage, "build fight aggression widens reach", __LINE__);
        Far.EnemyDistance = 500.0f;
        const FBuildFightDecision AggressiveClose = ChooseBuildFight(Far, 1, 7, 0, 10, 4500.0f, 30, 35.0f);
        const FBuildFightDecision CautiousClose = ChooseBuildFight(Far, 1, 7, 0, 1, 4500.0f, 30, 35.0f);
        Check(AggressiveClose.bEngage && CautiousClose.bEngage && AggressiveClose.PatternCooldown < CautiousClose.PatternCooldown,
            "build fight aggression shortens cooldown", __LINE__);

        std::set<int32_t> Styles;
        for (int32_t Bot = 0; Bot < 4; ++Bot)
        {
            const EBuildFightStyle Style = BuildFightStyleForBot(Bot, 7);
            Check(static_cast<int>(Style) < 4, "build fight style bounds", __LINE__);
            Styles.insert(static_cast<int32_t>(Style));
        }
        Check(Styles.size() == 4, "all 4 build fight styles spread", __LINE__);
        Check(BuildFightStyleForBot(-3, 7) == BuildFightStyleForBot(1, 7), "build fight style negative modulo", __LINE__);

        Situation = FBuildFightSituation();
        Situation.EnemyDistance = 2000.0f;
        Situation.bEnemyVisible = true;
        Situation.bHasWeapon = true;
        Situation.Materials = 150;
        std::set<int32_t> Patterns;
        for (int32_t Counter = 0; Counter < 100; ++Counter)
        {
            const FBuildFightDecision Decision = ChooseBuildFight(Situation, 2, 6, Counter, 8, 4500.0f, 30, 35.0f);
            Check(Decision.bEngage && Decision.PatternId >= 0 && Decision.PatternId < BuildFightPatternCount, "build fight rotation in range", __LINE__);
            Patterns.insert(Decision.PatternId);
        }
        Check(Patterns.size() >= 50, "build fight rotation varies patterns", __LINE__);
    }

    void TestReactionsAndSummary()
    {
        using namespace CustomBots;
        const FConfig Defaults;
        Check(Near(Defaults.ShotReactionRadius, 2500.0f), "default shotReactionRadius 2500", __LINE__);
        Check(Defaults.bMeleeJump, "default meleeJump on", __LINE__);
        Check(Near(Defaults.EarlyGameBuildChance, 0.0f), "default earlyGameBuildChance 0", __LINE__);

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

        // First-hit wall and replacement, only from the mid/late game.
        Check(ShouldBuildDefensiveWall(50, true, true, 4, 4, 0.0f, 0.99f), "wall mid game", __LINE__);
        Check(!ShouldBuildDefensiveWall(50, true, true, 3, 4, 0.0f, 0.0f), "wall never before start phase", __LINE__);
        Check(!ShouldBuildDefensiveWall(50, true, true, 0, 4, 0.0f, 0.0f), "wall never at match start", __LINE__);
        Check(!ShouldBuildDefensiveWall(0, true, true, 4, 4, 0.0f, 0.99f), "wall needs materials", __LINE__);
        Check(!ShouldBuildDefensiveWall(50, false, true, 4, 4, 0.0f, 0.99f), "wall config off", __LINE__);
        Check(!ShouldBuildDefensiveWall(50, true, false, 4, 4, 0.0f, 0.99f), "wall needs box edit", __LINE__);
        Check(!ShouldReplaceDefensiveWall(false, false, 10.0f, 0.0f, 50, true, true, 4, 4, 0.0f, 0.99f), "replace needs an old wall", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, true, 10.0f, 0.0f, 50, true, true, 4, 4, 0.0f, 0.99f), "replace waits for the break", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, false, 10.0f, 11.0f, 50, true, true, 4, 4, 0.0f, 0.99f), "replace cooldown", __LINE__);
        Check(ShouldReplaceDefensiveWall(true, false, 12.0f, 11.0f, 50, true, true, 4, 4, 0.0f, 0.99f), "replace broken wall", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, false, 12.0f, 11.0f, 50, true, true, 0, 4, 0.0f, 0.99f), "replace never early", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, false, 12.0f, 11.0f, 0, true, true, 4, 4, 0.0f, 0.99f), "replace needs materials", __LINE__);
        Check(!ShouldReplaceDefensiveWall(true, false, 12.0f, 11.0f, 50, true, false, 4, 4, 0.0f, 0.99f), "replace needs box edit", __LINE__);

        // Close-quarters jump.
        Check(ShouldMeleeJump(200.0f, true, 5.0f, 4.0f, true), "melee jump in range", __LINE__);
        Check(ShouldMeleeJump(350.0f, true, 5.0f, 5.0f, true), "melee jump at limit", __LINE__);
        Check(!ShouldMeleeJump(351.0f, true, 5.0f, 0.0f, true), "melee jump too far", __LINE__);
        Check(!ShouldMeleeJump(200.0f, false, 5.0f, 0.0f, true), "melee jump needs sight", __LINE__);
        Check(!ShouldMeleeJump(200.0f, true, 5.0f, 6.0f, true), "melee jump cooldown", __LINE__);
        Check(!ShouldMeleeJump(200.0f, true, 5.0f, 0.0f, false), "melee jump config off", __LINE__);
        Check(!ShouldMeleeJump(-1.0f, true, 5.0f, 0.0f, true), "melee jump negative distance", __LINE__);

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
    }
}

int main()
{
    TestTypesAndBrain();
    TestNavigation();
    TestCombat();
    TestSurvival();
    TestTeam();
    TestBuildFight();
    TestReactionsAndSummary();
    if (Failures == 0)
    {
        std::printf("CustomBots tests OK\n");
        return 0;
    }
    std::printf("CustomBots tests FAILED: %d\n", Failures);
    return 1;
}
