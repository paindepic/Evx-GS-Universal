#include "pch.h"

#include "CustomBots/CustomBotsRuntime.h"

#include "Athena/AI/CoreAthenaBotController.h"
#include "Athena/AI/CoreAthenaBotManager.h"
#include "Athena/FortGameModeAthena.h"
#include "Athena/FortPlayerPawnAthena.h"
#include "CustomBots/CustomBotsBrain.h"
#include "CustomBots/CustomBotsCombat.h"
#include "CustomBots/CustomBotsConfig.h"
#include "CustomBots/CustomBotsSurvival.h"
#include "CustomBots/CustomBotsTeam.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Log.h"
#include "Math/Rotator.h"
#include "Math/Transform.h"
#include "Math/UnrealMathUtility.h"
#include "Pawns/FortPawn.h"

// The runtime overlay of the CustomBots layer (docs/custom-bots/01_BRAIN_AND_STATES.md).
// It runs the 9-state brain for each bot at most every ThinkIntervalSeconds (0.20 s),
// staggered inside the interval, inside a strict per-frame wall-clock budget (15 ms).
// It never reflects UObjects and never reads hard-coded offsets: every value comes from
// the public getters of FCoreAthenaBotManager and FCoreAthenaBotController.
namespace
{
    struct FBotRuntime
    {
        TWeakObjectPtr<AFortPawn> Pawn;
        TWeakObjectPtr<FCoreAthenaBotController> Bot;
        CustomBots::FBrainMemory Brain;
        CustomBots::FCombatMemory Combat;
        FString DebugLabel;
        bool bInitialized = false;
    };

    struct FRuntimeState
    {
        bool bMatchActive = false;
        int32_t Updates = 0;
        int32_t Deferred = 0;
        double TotalMs = 0.0;
        double MaxMs = 0.0;
        float NextSummaryAt = 0.0f;
        TArray<FBotRuntime> Bots;
    };

    FRuntimeState GRuntime;

    float Dist2D(const FVector& A, const FVector& B)
    {
        const float DX = B.X - A.X;
        const float DY = B.Y - A.Y;
        return FMath::Sqrt(DX * DX + DY * DY);
    }

    float Dist3D(const FVector& A, const FVector& B)
    {
        const float DX = B.X - A.X;
        const float DY = B.Y - A.Y;
        const float DZ = B.Z - A.Z;
        return FMath::Sqrt(DX * DX + DY * DY + DZ * DZ);
    }

    FVector LocationOf(const AActor* Actor)
    {
        return Actor ? Actor->GetTransform().GetLocation() : FVector(0.0f, 0.0f, 0.0f);
    }

    FBotRuntime* FindRuntime(const FCoreAthenaBotController* Bot)
    {
        if (!Bot)
        {
            return nullptr;
        }
        for (FBotRuntime& Runtime : GRuntime.Bots)
        {
            if (Runtime.Bot.Get() == Bot)
            {
                return &Runtime;
            }
        }
        return nullptr;
    }

    // Notes a noise for every bot of another team than Source, except Source's own pawn.
    void NoteNoiseForBots(FCoreAthenaBotManager& Manager, const AFortPawn* Source, const FVector& NoiseLocation, float Now, float NoiseRadius)
    {
        if (!Source)
        {
            return;
        }
        const uint8_t SourceTeam = Manager.TeamOfPawn(Source);
        for (FBotRuntime& Runtime : GRuntime.Bots)
        {
            FCoreAthenaBotController* const ListenerBot = Runtime.Bot.Get();
            AFortPlayerPawnAthena* const ListenerPawn = ListenerBot ? ListenerBot->GetPawn() : nullptr;
            if (!ListenerBot || !ListenerPawn || reinterpret_cast<const AFortPawn*>(ListenerPawn) == Source || ListenerPawn->IsPendingKill() || ListenerBot->GetTeam() == SourceTeam)
            {
                continue;
            }
            CustomBots::NoteAudioNoise(Runtime.Combat, LocationOf(ListenerPawn), NoiseLocation, Now, NoiseRadius);
        }
    }

    // The label above the bot's head: brain state, or the two live overlays
    // TURBO-BUILD (hit while holding materials) and HEAL (low health, no enemy in sight).
    const wchar_t* DebugStateLabel(const CustomBots::FBotSnapshot& Snapshot, const CustomBots::FCombatMemory& Combat, const CustomBots::FConfig& Config, float Now, int32_t StormPhase, CustomBots::EBrainState State)
    {
        if (Snapshot.bDead || Snapshot.bWarmup)
        {
            return L"NONE";
        }
        if (Config.bTurboBuildDefensive && StormPhase >= Config.BuildFightStartPhase && Snapshot.Materials > 0 && Combat.LastDamagedAt >= 0.0f
            && Now - Combat.LastDamagedAt <= Config.TurboBuildWindow)
        {
            return L"TURBO-BUILD";
        }
        if (Snapshot.bNeedsHeal && !Snapshot.bEnemyVisible)
        {
            return L"HEAL";
        }
        return CustomBots::StateName(State);
    }

    void ResetRuntime()
    {
        GRuntime.bMatchActive = false;
        GRuntime.Updates = 0;
        GRuntime.Deferred = 0;
        GRuntime.TotalMs = 0.0;
        GRuntime.MaxMs = 0.0;
        GRuntime.NextSummaryAt = 0.0f;
        GRuntime.Bots.Reset();
    }

    void RunBotThink(FCoreAthenaBotManager& Manager, FCoreAthenaBotController& Bot, const CustomBots::FConfig& Config, float Now, FBotRuntime& Runtime)
    {
        AFortPlayerPawnAthena* const Pawn = Bot.GetPawn();
        if (!Pawn || Pawn->IsPendingKill())
        {
            return;
        }
        const FVector Location = LocationOf(Pawn);
        Runtime.Pawn = TWeakObjectPtr<AFortPawn>(reinterpret_cast<AFortPawn*>(Pawn));
        // Ramp floors counted by the base controller's current turbo-build burst (CustomBotsTurboBuild).
        Runtime.Combat.RampFloors = Bot.GetCustomRampFloors();

        CustomBots::FBotSnapshot Snapshot;
        Snapshot.Now = Now;
        Snapshot.Location = Location;
        Snapshot.Health = Pawn->GetHealth();
        Snapshot.Shield = Pawn->GetShield();
        Snapshot.Materials = Bot.GetMaterialCount();
        Snapshot.bWarmup = Manager.IsWarmup();
        Snapshot.bDead = !Bot.IsAlive();

        // Safe zones: inside the current circle, outside the next one, and the shrink timer.
        float NextRadius = 0.0f;
        FVector NextCenter;
        const bool bHasNextZone = Manager.GetSafeZone(NextCenter, NextRadius);
        FVector CurrentCenter;
        float CurrentRadius = 0.0f;
        if (Manager.GetCurrentSafeZone(CurrentCenter, CurrentRadius))
        {
            Snapshot.bInStorm = Dist2D(Location, CurrentCenter) > CurrentRadius;
        }
        float DistanceToNextEdge = -1.0f;
        if (bHasNextZone)
        {
            // safeZoneEdgeBuffer: head for the inside of the next circle, not its exact edge.
            const float SafeRadius = FMath::Max(NextRadius - Config.SafeZoneEdgeBuffer, 0.0f);
            DistanceToNextEdge = SafeRadius - Dist2D(Location, NextCenter);
            Snapshot.bOutsideNextZone = DistanceToNextEdge < 0.0f;
            const float Finish = Manager.GetSafeZoneFinishShrinkTime();
            const float SecondsToShrink = Finish >= 0.0f ? Finish - Now : -1.0f;
            // ShouldRotateToStorm: in the storm, or outside the buffered circle with the shrink inside the 15 s reserve.
            Snapshot.bStormUrgent = CustomBots::ShouldRotateToStorm(Location, NextCenter, SafeRadius, Snapshot.bInStorm, SecondsToShrink, 15.0f);
        }

        // Heal need (the base controller chooses the item; this is the brain's flag).
        Snapshot.bNeedsHeal = Snapshot.Health < Config.HealBandageThreshold;

        // Enemies: nearest one, sight cone + strict line trace, 5 s memory.
        float BestEnemyDistance = -1.0f;
        const FVector Eye = Location + FVector(0.0f, 0.0f, 60.0f);
        const float ViewerYaw = Pawn->GetActorRotation().Yaw;
        for (const TWeakObjectPtr<AFortPawn>& Weak : Manager.GetEnemyPawns())
        {
            AFortPawn* const Enemy = Weak.Get();
            if (!Enemy || Enemy == reinterpret_cast<AFortPawn*>(Pawn) || Enemy->bIsDying || Enemy->IsPendingKill() || Manager.TeamOfPawn(Enemy) == Bot.GetTeam())
            {
                continue;
            }
            const FVector EnemyLocation = LocationOf(Enemy);
            const float Distance = Dist3D(Location, EnemyLocation);
            if (Distance > Config.VisionRange)
            {
                continue;
            }
            if (BestEnemyDistance >= 0.0f && Distance >= BestEnemyDistance)
            {
                continue;
            }
            const bool bInCone = CustomBots::IsInVisionCone(Location, ViewerYaw, EnemyLocation, Config.VisionConeDegrees);
            const bool bSeen = bInCone && CustomBots::HasStrictLineOfSight(Pawn, Eye, EnemyLocation + FVector(0.0f, 0.0f, 50.0f), Enemy);
            if (bSeen)
            {
                CustomBots::NoteTargetSeen(Runtime.Combat, Enemy, EnemyLocation, Now);
                Snapshot.bEnemyVisible = true;
                Snapshot.EnemyLocation = EnemyLocation;
                Snapshot.EnemyDistance = Distance;
                BestEnemyDistance = Distance;
            }
            if (!Snapshot.bEnemyVisible && Snapshot.EnemyLocation.SizeSquared() <= 0.0f)
            {
                Snapshot.EnemyLocation = EnemyLocation;
                Snapshot.EnemyDistance = Distance;
            }
        }
        // MANG bosses and henchmen are fought too, whatever their team.
        for (const TWeakObjectPtr<AFortPawn>& Weak : Manager.GetBossPawns())
        {
            AFortPawn* const Guard = Weak.Get();
            if (!Guard || Guard == reinterpret_cast<AFortPawn*>(Pawn) || Guard->bIsDying || Guard->IsPendingKill() || Guard->GetHealth() <= 0.0f)
            {
                continue;
            }
            const FVector GuardLocation = LocationOf(Guard);
            const float Distance = Dist3D(Location, GuardLocation);
            if (Distance > Config.VisionRange || (BestEnemyDistance >= 0.0f && Distance >= BestEnemyDistance))
            {
                continue;
            }
            const bool bInCone = CustomBots::IsInVisionCone(Location, ViewerYaw, GuardLocation, Config.VisionConeDegrees);
            const bool bSeen = bInCone && CustomBots::HasStrictLineOfSight(Pawn, Eye, GuardLocation + FVector(0.0f, 0.0f, 50.0f), Guard);
            if (bSeen)
            {
                CustomBots::NoteTargetSeen(Runtime.Combat, Guard, GuardLocation, Now);
                Snapshot.bEnemyVisible = true;
                Snapshot.EnemyLocation = GuardLocation;
                Snapshot.EnemyDistance = Distance;
                BestEnemyDistance = Distance;
            }
            if (!Snapshot.bEnemyVisible && Snapshot.EnemyLocation.SizeSquared() <= 0.0f)
            {
                Snapshot.EnemyLocation = GuardLocation;
                Snapshot.EnemyDistance = Distance;
            }
        }
        const bool bLiveMemory = CustomBots::HasLiveMemory(Runtime.Combat, Now, Config.TargetMemorySeconds);
        const bool bHeardRecently = Runtime.Combat.LastHeardAt >= 0.0f && Now - Runtime.Combat.LastHeardAt <= Config.TargetMemorySeconds;
        if (!Snapshot.bEnemyVisible && bLiveMemory)
        {
            Snapshot.EnemyLocation = Runtime.Combat.LastKnownLocation;
            Snapshot.EnemyDistance = Dist3D(Location, Snapshot.EnemyLocation);
        }
        else if (!Snapshot.bEnemyVisible && bHeardRecently)
        {
            // A heard shot (another bot's gunfire or a hit taken): investigate where the noise came from.
            Snapshot.EnemyLocation = Runtime.Combat.LastHeardLocation;
            Snapshot.EnemyDistance = Dist3D(Location, Snapshot.EnemyLocation);
        }
        Snapshot.bEnemyPresent = Snapshot.bEnemyVisible || bLiveMemory || bHeardRecently;

        // Loot and containers close by.
        float BestLootSq = 3000.0f * 3000.0f;
        for (const FCoreAthenaBotLoot& Entry : Manager.GetLoot())
        {
            const float DX = Entry.Location.X - Location.X;
            const float DY = Entry.Location.Y - Location.Y;
            const float DZ = Entry.Location.Z - Location.Z;
            const float Sq = DX * DX + DY * DY + DZ * DZ;
            if (Sq < BestLootSq)
            {
                BestLootSq = Sq;
                Snapshot.bLootNearby = true;
                Snapshot.LootLocation = Entry.Location;
            }
        }
        float BestContainerSq = 4500.0f * 4500.0f;
        for (const FCoreAthenaBotContainer& Entry : Manager.GetContainers())
        {
            const float DX = Entry.Location.X - Location.X;
            const float DY = Entry.Location.Y - Location.Y;
            const float DZ = Entry.Location.Z - Location.Z;
            const float Sq = DX * DX + DY * DY + DZ * DZ;
            if (Sq < BestContainerSq)
            {
                BestContainerSq = Sq;
                Snapshot.bContainerNearby = true;
                Snapshot.ContainerLocation = Entry.Location;
            }
        }

        // The base controller's next landing spot, if it has one.
        const int32_t PoiIndex = Bot.GetNextPOI();
        if (const FCoreAthenaBotLandingSpot* const Spot = PoiIndex >= 0 ? Manager.GetPOI(PoiIndex) : nullptr)
        {
            Snapshot.bHasPOI = true;
            Snapshot.POILocation = Spot->Location;
        }

        // Squad: downed teammate or a split squad, and the nearest squadmate's location for the Regroup directive.
        float BestRegroupSq = 1e18f;
        bool bBestRegroupDown = false;
        const auto ConsiderSquadMate = [&](const FVector& MateLocation, bool bMateDown)
        {
            const float DX = MateLocation.X - Location.X;
            const float DY = MateLocation.Y - Location.Y;
            const float DZ = MateLocation.Z - Location.Z;
            const float DistSq = DX * DX + DY * DY + DZ * DZ;
            const bool bBetter = (bMateDown && !bBestRegroupDown) || (bMateDown == bBestRegroupDown && DistSq < BestRegroupSq);
            if (bBetter)
            {
                bBestRegroupDown = bMateDown;
                BestRegroupSq = DistSq;
                Snapshot.bHasRegroupTarget = true;
                Snapshot.RegroupLocation = MateLocation;
            }
        };
        for (FCoreAthenaBotController* Teammate : Manager.TeammatesOf(&Bot))
        {
            if (!Teammate || Teammate == &Bot)
            {
                continue;
            }
            const AFortPlayerPawnAthena* const MatePawn = Teammate->GetPawn();
            if (!MatePawn)
            {
                continue;
            }
            if (Teammate->IsDBNO())
            {
                Snapshot.bTeammateDown = true;
            }
            const FVector MateLocation = LocationOf(MatePawn);
            if (Teammate->IsDBNO() || Dist3D(Location, MateLocation) > Config.RegroupRadius)
            {
                ConsiderSquadMate(MateLocation, Teammate->IsDBNO());
            }
            if (Dist3D(Location, MateLocation) > Config.RegroupRadius)
            {
                Snapshot.bSquadSeparated = true;
            }
        }
        for (AFortPlayerPawnAthena* PlayerMate : Manager.PlayerTeammatesOf(&Bot))
        {
            if (!PlayerMate)
            {
                continue;
            }
            if (PlayerMate->bIsDBNO)
            {
                Snapshot.bTeammateDown = true;
            }
            const FVector MateLocation = LocationOf(PlayerMate);
            if (PlayerMate->bIsDBNO || Dist3D(Location, MateLocation) > Config.RegroupRadius)
            {
                ConsiderSquadMate(MateLocation, PlayerMate->bIsDBNO);
            }
            if (Dist3D(Location, MateLocation) > Config.RegroupRadius)
            {
                Snapshot.bSquadSeparated = true;
            }
        }

        // Materials: below the target, an objective to swing at (the base controller picks it).
        Snapshot.bNeedsMaterials = Snapshot.Materials < static_cast<int32_t>(Config.MaterialHarvestTarget);
        Snapshot.bHarvestTargetAvailable = Snapshot.bNeedsMaterials && !Snapshot.bEnemyVisible;
        Snapshot.HarvestLocation = Location;

        const CustomBots::EBrainState Previous = Runtime.Brain.State;
        const CustomBots::EBrainState Next = CustomBots::ChooseState(Snapshot, Runtime.Brain);
        AFortGameModeAthena* const GameMode = Manager.GetGameMode();
        const int32_t StormPhase = GameMode ? static_cast<int32_t>(GameMode->SafeZonePhase) : 0;
        const wchar_t* const DisplayName = DebugStateLabel(Snapshot, Runtime.Combat, Config, Now, StormPhase, Next);
        if (Next != Previous)
        {
            Runtime.Brain.State = Next;
            Runtime.Brain.StateEnteredAt = Now;
            if (Config.bDebugLog)
            {
                const FString Label = CustomBots::FormatDebugLabel(DisplayName, Bot.GetBotName());
                Log::Info(L"CustomBots: {} -> {} ({})", CustomBots::StateName(Previous), CustomBots::StateName(Next), *Label);
            }
        }
        if (Config.bDebugOverheadLabels)
        {
            const FString Label = CustomBots::FormatDebugLabel(DisplayName, Bot.GetBotName());
            if (!Runtime.DebugLabel.Equals(Label, ESearchCase::CaseSensitive))
            {
                Runtime.DebugLabel = Label;
                Bot.SetDebugDisplayName(Runtime.DebugLabel);
            }
        }
        // Executor directive (Phase 1): the base controller runs these decisions through its own
        // movement, combat, building and healing functions (no new hook, no direct pawn calls here).
        FVector FocusLocation;
        bool bHasFocus = false;
        switch (Next)
        {
        case CustomBots::EBrainState::Storm:
            if (bHasNextZone)
            {
                FocusLocation = NextCenter;
                bHasFocus = true;
            }
            break;
        case CustomBots::EBrainState::Regroup:
            if (Snapshot.bHasRegroupTarget)
            {
                FocusLocation = Snapshot.RegroupLocation;
                bHasFocus = true;
            }
            break;
        case CustomBots::EBrainState::Hunt:
            if (Snapshot.bEnemyPresent)
            {
                FocusLocation = Snapshot.EnemyLocation;
                bHasFocus = true;
            }
            break;
        case CustomBots::EBrainState::Search:
            if (Snapshot.bContainerNearby)
            {
                FocusLocation = Snapshot.ContainerLocation;
                bHasFocus = true;
            }
            break;
        case CustomBots::EBrainState::Loot:
            if (Snapshot.bLootNearby)
            {
                FocusLocation = Snapshot.LootLocation;
                bHasFocus = true;
            }
            break;
        case CustomBots::EBrainState::TravelToPOI:
            if (Snapshot.bHasPOI)
            {
                FocusLocation = Snapshot.POILocation;
                bHasFocus = true;
            }
            break;
        default:
            break;
        }
        const bool bBeingShot = Runtime.Combat.LastDamagedAt >= 0.0f && Now - Runtime.Combat.LastDamagedAt <= Config.TurboBuildWindow;
        const bool bNeedsRotation = Snapshot.bInStorm || Snapshot.bOutsideNextZone || Snapshot.bStormUrgent;
        const bool bTurboBuild = CustomBots::ShouldTurboBuild(Runtime.Combat, Now, Config.TurboBuildWindow, Config.TurboBuildCooldown,
            Snapshot.Materials, Config.bTurboBuildDefensive);
        const bool bEndgameTarp = CustomBots::ShouldBuildEndgameTarp(StormPhase, Snapshot.Health, bBeingShot, bNeedsRotation,
            Config.bEndgameTarp, Config.EndgameTarpMinPhase);
        Bot.SetCustomBotsDirective(static_cast<uint8_t>(Next), FocusLocation, bHasFocus, bTurboBuild, bEndgameTarp);
        Runtime.Brain.LastThinkAt = Now;
    }
}

namespace CustomBots
{
    void OnMatchInit(AFortGameModeAthena* GameMode)
    {
#if WITH_SERVER_CODE
        (void)GameMode;
        const FConfig& Config = GetConfig();
        ResetRuntime();
        GRuntime.bMatchActive = true;
        Log::Info(L"CustomBots: match init (enabled {}, think {} s, budget {} ms, max bots {}, difficulty mix {}/{}/{} % at levels {}/{}/{})",
            Config.bEnabled, Config.ThinkIntervalSeconds, Config.FrameBudgetMs, Config.MaxBots,
            Config.MediumPercent, Config.GoodPercent, Config.ElitePercent, Config.MediumSkillLevel, Config.GoodSkillLevel, Config.EliteSkillLevel);
#endif
    }

    void OnManagerTick(float Now, float DeltaSeconds)
    {
#if WITH_SERVER_CODE
        const FConfig& Config = GetConfig();
        if (!Config.bEnabled)
        {
            return;
        }
        FCoreAthenaBotManager* const Manager = FCoreAthenaBotManager::Get();
        if (!Manager || !GRuntime.bMatchActive)
        {
            return;
        }
        const TArray<TUniquePtr<FCoreAthenaBotController>>& Bots = Manager->GetBots();
        const int32_t Count = FMath::Min(Bots.Num(), Config.MaxBots);
        while (GRuntime.Bots.Num() < Count)
        {
            GRuntime.Bots.Add(FBotRuntime());
        }
        const float Interval = FMath::Max(Config.ThinkIntervalSeconds, 0.01f);
        const double FrameStartMs = FPlatformTime::Seconds() * 1000.0;
        for (int32_t Index = 0; Index < Count; ++Index)
        {
            FCoreAthenaBotController* const Bot = Bots[Index].Get();
            if (!Bot)
            {
                continue;
            }
            FBotRuntime& Runtime = GRuntime.Bots[Index];
            Runtime.Bot = TWeakObjectPtr<FCoreAthenaBotController>(Bot);
            if (!Runtime.bInitialized)
            {
                Runtime.bInitialized = true;
                // Spread the bots over the interval: index % 8 starts in its own eighth.
                Runtime.Brain.NextThinkAt = Now + static_cast<float>(Index % 8) * (Interval * 0.125f);
            }
            if (Now < Runtime.Brain.NextThinkAt)
            {
                continue;
            }
            const double SpentMs = FPlatformTime::Seconds() * 1000.0 - FrameStartMs;
            if (SpentMs >= Config.FrameBudgetMs)
            {
                // Budget spent: the rest of the due bots wait for the next frame.
                ++GRuntime.Deferred;
                continue;
            }
            const double ThinkStartMs = FPlatformTime::Seconds() * 1000.0;
            RunBotThink(*Manager, *Bot, Config, Now, Runtime);
            const double ThinkMs = FPlatformTime::Seconds() * 1000.0 - ThinkStartMs;
            GRuntime.TotalMs += ThinkMs;
            GRuntime.MaxMs = FMath::Max(GRuntime.MaxMs, ThinkMs);
            ++GRuntime.Updates;
            Runtime.Brain.NextThinkAt = Now + Interval;
        }
        (void)DeltaSeconds;
#endif
    }

    void OnBotDamaged(const AFortPawn* Victim, const AFortPawn* Attacker, float Damage)
    {
#if WITH_SERVER_CODE
        const FConfig& Config = GetConfig();
        if (!Config.bEnabled || !Victim || Damage <= 0.0f)
        {
            return;
        }
        FCoreAthenaBotManager* const Manager = FCoreAthenaBotManager::Get();
        if (!Manager)
        {
            return;
        }
        FCoreAthenaBotController* const Bot = Manager->FindBot(reinterpret_cast<const UObject*>(Victim));
        if (!Bot)
        {
            return;
        }
        FBotRuntime* const Runtime = FindRuntime(Bot);
        if (!Runtime)
        {
            // Not bound yet: the next staggered think binds it (at most ThinkIntervalSeconds).
            return;
        }
        AFortGameModeAthena* const GameMode = Manager->GetGameMode();
        UWorld* const World = GameMode ? GameMode->GetWorld() : nullptr;
        const float Now = World ? World->GetTimeSeconds() : 0.0f;
        FCombatMemory& Memory = Runtime->Combat;
        NoteDamaged(Memory, Attacker, Now);
        // The attacker's position is the noise heard on the hit (80 m by default).
        if (Attacker)
        {
            NoteAudioNoise(Memory, LocationOf(Victim), LocationOf(Attacker), Now, Config.HearingRadius);
            // The other enemy bots in range hear the attacker's shot too.
            NoteNoiseForBots(*Manager, Attacker, LocationOf(Attacker), Now, Config.HearingRadius);
        }
#endif
    }

    void OnBotFired(const AFortPawn* Shooter)
    {
#if WITH_SERVER_CODE
        const FConfig& Config = GetConfig();
        if (!Config.bEnabled || !Shooter)
        {
            return;
        }
        FCoreAthenaBotManager* const Manager = FCoreAthenaBotManager::Get();
        if (!Manager)
        {
            return;
        }
        AFortGameModeAthena* const GameMode = Manager->GetGameMode();
        UWorld* const World = GameMode ? GameMode->GetWorld() : nullptr;
        const float Now = World ? World->GetTimeSeconds() : 0.0f;
        const FVector NoiseLocation = LocationOf(Shooter) + FVector(0.0f, 0.0f, 60.0f);
        NoteNoiseForBots(*Manager, Shooter, NoiseLocation, Now, Config.HearingRadius);
#endif
    }

    void OnNoise(const AFortPawn* Source, const FVector& NoiseLocation, float NoiseRadius)
    {
#if WITH_SERVER_CODE
        const FConfig& Config = GetConfig();
        if (!Config.bEnabled || !Source || NoiseRadius <= 0.0f)
        {
            return;
        }
        FCoreAthenaBotManager* const Manager = FCoreAthenaBotManager::Get();
        if (!Manager)
        {
            return;
        }
        AFortGameModeAthena* const GameMode = Manager->GetGameMode();
        UWorld* const World = GameMode ? GameMode->GetWorld() : nullptr;
        const float Now = World ? World->GetTimeSeconds() : 0.0f;
        NoteNoiseForBots(*Manager, Source, NoiseLocation, Now, NoiseRadius);
#endif
    }

    void OnMatchEnded()
    {
#if WITH_SERVER_CODE
        const FConfig& Config = GetConfig();
        if (Config.bEnabled)
        {
            const double AverageMs = GRuntime.Updates > 0 ? GRuntime.TotalMs / static_cast<double>(GRuntime.Updates) : 0.0;
            Log::Info(L"CustomBots: match ended ({} brain updates, avg {} ms, max {} ms, {} deferred for the frame budget)", GRuntime.Updates, AverageMs, GRuntime.MaxMs, GRuntime.Deferred);
        }
        ResetRuntime();
#endif
    }

    bool IsEnabled()
    {
        return GetConfig().bEnabled;
    }

    int32_t GetConfiguredBotCount()
    {
        const FConfig& Config = GetConfig();
        return Config.bEnabled ? Config.BotsCount : 0;
    }

    int32_t GetMaxSpawnsPerTick()
    {
        return FMath::Clamp(GetConfig().MaxSpawnsPerTick, 1, 4);
    }

    FString BuildOverheadLabel(const AFortPawn* Pawn)
    {
        if (!Pawn || !GetConfig().bEnabled || !GetConfig().bDebugOverheadLabels)
        {
            return FString();
        }
        FCoreAthenaBotManager* const Manager = FCoreAthenaBotManager::Get();
        FCoreAthenaBotController* const Bot = Manager ? Manager->FindBot(reinterpret_cast<const UObject*>(Pawn)) : nullptr;
        if (!Bot)
        {
            return FString();
        }
        const FBotRuntime* const Runtime = FindRuntime(Bot);
        if (!Runtime)
        {
            return FormatOverheadLabel(EBrainState::None, Bot->GetBotName());
        }
        return Runtime->DebugLabel.IsEmpty() ? FormatOverheadLabel(Runtime->Brain.State, Bot->GetBotName()) : Runtime->DebugLabel;
    }
}
