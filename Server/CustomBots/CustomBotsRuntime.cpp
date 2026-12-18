#include "pch.h"

#include "CustomBots/CustomBotsRuntime.h"

#include "Athena/AI/CoreAthenaBotController.h"
#include "Athena/AI/CoreAthenaBotManager.h"
#include "Athena/FortGameModeAthena.h"
#include "Athena/FortPlayerPawnAthena.h"
#include "CustomBots/CustomBotsBrain.h"
#include "CustomBots/CustomBotsBuildFight.h"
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
#include "Containers/ScriptArray.h"
#include "GameFramework/Actor.h"
#include "Templates/Casts.h"
#include "UObject/Class.h"
#include "UObject/ScriptDelegates.h"
#include "UObject/Stack.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"
#include "Weapons/FortWeapon.h"

// The runtime overlay of the CustomBots layer (docs/custom-bots/01_BRAIN_AND_STATES.md).
// It runs the 9-state brain for each bot at most every ThinkIntervalSeconds (0.20 s),
// staggered inside the interval, inside a strict per-frame wall-clock budget (15 ms).
// It reads bot state through the public getters of FCoreAthenaBotManager and FCoreAthenaBotController,
// takes gunfire from the game's own delegates (OnWeaponEquippedDelegate, OnLocalAmmoChanged) and reads
// UAISense_Hearing's NoiseEvents queue by reflection for footsteps and other noises.
namespace
{
    struct FBotRuntime
    {
        TWeakObjectPtr<AFortPawn> Pawn;
        // Owned by FCoreAthenaBotManager for the whole match (wrappers are never freed mid-match): this is not a UObject.
        FCoreAthenaBotController* Bot = nullptr;
        CustomBots::FBrainMemory Brain;
        CustomBots::FCombatMemory Combat;
        FString DebugLabel;
        bool bInitialized = false;
        bool bActive = false;
        float LastReactionLogAt = -1000.0f;
        TWeakObjectPtr<AFortPawn> LastReactionLogSource;
        // Season objective: chosen at first bind, followed by the brain and marked done in the summary.
        CustomBots::FSeasonObjectiveState Objective;
        int32_t ObjectiveStartKills = 0;
        int32_t ObjectiveStartPickedUp = 0;
        int32_t ObjectiveStartChests = 0;
        float ObjectiveDamage = 0.0f;
        bool bObjectiveNotified = false;
        bool bWasInStorm = false;
        bool bHasObjectiveLocation = false;
        FVector ObjectiveLocation;
    };

    struct FRuntimeState
    {
        bool bMatchActive = false;
        bool bBudgetWarned = false;
        CustomBots::FMatchSummary Summary;
        float NextSummaryAt = 0.0f;
        uint32_t MatchSeed = 0;
        double MatchStartRealSeconds = 0.0;
        // Persistent per-bot contexts, synced in place every frame (no per-frame copy or allocation).
        TArray<FBotRuntime> Bots;
        // Reused scratch arrays: capacity is kept across frames and bots.
        TArray<FCoreAthenaBotController*> FrameBots;
        TArray<FCoreAthenaBotController*> ScratchTeammates;
        TArray<AFortPlayerPawnAthena*> ScratchPlayerTeammates;
    };

    FRuntimeState GRuntime;
    TWeakObjectPtr<AFortPawn> GLastGunfireShooter;
    float GLastGunfireTime = -1000.0f;
    FVector GLastGunfireLocation;
    // One noise queue scan forwards at most this many entries; the rest is counted as clamped.
    constexpr int32_t MaxNoiseEventsPerScan = 32;
    constexpr int32_t MaxNoiseListeners = 100;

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
            if (Runtime.Bot == Bot)
            {
                return &Runtime;
            }
        }
        return nullptr;
    }

    int32_t FindRuntimeIndex(const FCoreAthenaBotController* Bot)
    {
        if (!Bot)
        {
            return -1;
        }
        for (int32_t Index = 0; Index < GRuntime.Bots.Num(); ++Index)
        {
            if (GRuntime.Bots[Index].Bot == Bot)
            {
                return Index;
            }
        }
        return -1;
    }

    // Notes a noise for every bot of another team than Source, except Source's own pawn. A gunfire noise also
    // records Source as the reaction target when the listener is inside shotReactionRadius (2500 uu by default).
    // Iterates the persistent contexts directly: no temporary bot list and no linear runtime lookup per listener.
    void NoteNoiseForBots(FCoreAthenaBotManager& Manager, const AFortPawn* Source, const FVector& NoiseLocation, float Now, float NoiseRadius, bool bGunfire)
    {
        if (!Source || !GRuntime.bMatchActive || Source->IsPendingKill() || Source->bIsDying || Source->IsDead())
        {
            return;
        }
        if (bGunfire)
        {
            // A shot can arrive through both the ammo delegate and the hit's damage callback: one noise per shot.
            const FVector Delta = NoiseLocation - GLastGunfireLocation;
            if (GLastGunfireShooter.Get() == Source && Now >= GLastGunfireTime && Now - GLastGunfireTime < 0.05f && Delta.SizeSquared() <= 8100.0f)
            {
                return;
            }
            GLastGunfireShooter = const_cast<AFortPawn*>(Source);
            GLastGunfireTime = Now;
            GLastGunfireLocation = NoiseLocation;
        }
        const uint8_t SourceTeam = Manager.TeamOfPawn(Source);
        AFortPawn* const Shooter = const_cast<AFortPawn*>(Source);
        const float ReactionRadius = bGunfire ? CustomBots::GetConfig().ShotReactionRadius : 0.0f;
        int32_t Listeners = 0;
        for (FBotRuntime& Runtime : GRuntime.Bots)
        {
            FCoreAthenaBotController* const ListenerBot = Runtime.Bot;
            if (!Runtime.bActive || !ListenerBot)
            {
                continue;
            }
            AFortPlayerPawnAthena* const ListenerPawn = ListenerBot->GetPawn();
            if (!ListenerPawn || ListenerPawn->IsPendingKill() || ListenerPawn->bIsDying || ListenerPawn->IsDead()
                || reinterpret_cast<const AFortPawn*>(ListenerPawn) == Source || ListenerBot->GetTeam() == SourceTeam)
            {
                continue;
            }
            if (Listeners >= MaxNoiseListeners)
            {
                ++GRuntime.Summary.NoiseClamped;
                break;
            }
            ++Listeners;
            const FVector ListenerLocation = LocationOf(ListenerPawn);
            if (bGunfire)
            {
                CustomBots::NoteGunfireNoise(Runtime.Combat, ListenerLocation, Shooter, NoiseLocation, Now, NoiseRadius, ReactionRadius);
            }
            else
            {
                CustomBots::NoteAudioNoise(Runtime.Combat, ListenerLocation, NoiseLocation, Now, NoiseRadius);
            }
        }
        ++GRuntime.Summary.NoiseEvents;
    }

    void NotifyGunfire(const AFortPawn* Shooter)
    {
        if (!Shooter || !CustomBots::GetConfig().bEnabled || !GRuntime.bMatchActive || Shooter->IsPendingKill() || Shooter->bIsDying || Shooter->IsDead())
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
        NoteNoiseForBots(*Manager, Shooter, LocationOf(Shooter) + FVector(0.0f, 0.0f, 60.0f), Now, CustomBots::GetConfig().HearingRadius, true);
    }

    UProperty* FindReflectedProperty(const UStruct* Owner, const wchar_t* Name, EClassCastFlags CastFlag)
    {
        UProperty* const Property = Owner ? Owner->FindPropertyByName(FName(Name, FNAME_Find)) : nullptr;
        return Property && Property->GetClass()->HasAnyCastFlag(CastFlag) ? Property : nullptr;
    }

    UFunction* AddDelegateNative(UClass* Class, const wchar_t* Name, FNativeFuncPtr Native, const wchar_t* DelegateName)
    {
        const UProperty* const Property = Class ? Class->FindPropertyByName(FName(DelegateName, FNAME_Find)) : nullptr;
        const UFunction* const Signature = Property && Property->GetClass()->HasAnyCastFlag(CASTCLASS_UMulticastDelegateProperty)
            ? static_cast<const UMulticastDelegateProperty*>(Property)->SignatureFunction : nullptr;
        return Signature ? Class->AddNativeFunction(Name, Native, Signature) : nullptr;
    }

    // Watched pawns and their current weapons. The delegates are bound only on these; the ammo fallback scan
    // in OnManagerTick catches a drop if a delegate is missing on an older build.
    struct FPawnWatch
    {
        TWeakObjectPtr<AFortPawn> Pawn;
        TWeakObjectPtr<AFortWeapon> Weapon;
        int32_t LastAmmo = 0;
        bool bPawnBound = false;
    };

    UFunction* GWeaponEquippedHandler = nullptr;
    UFunction* GAmmoChangedHandler = nullptr;
    TArray<FPawnWatch> GPawnWatches;
    uint64_t GLastNoiseHash = 0;

    FPawnWatch* FindWatch(const AFortPawn* Pawn)
    {
        for (FPawnWatch& Watch : GPawnWatches)
        {
            if (Watch.Pawn.Get() == Pawn)
            {
                return &Watch;
            }
        }
        return nullptr;
    }

    void UnbindWatchWeapon(FPawnWatch& Watch)
    {
        if (AFortWeapon* const Old = Watch.Weapon.Get())
        {
            if (GAmmoChangedHandler && !Old->IsPendingKill())
            {
                Old->OnLocalAmmoChanged.RemoveDynamic(Old, GAmmoChangedHandler->GetFName());
            }
        }
        Watch.Weapon = nullptr;
        Watch.LastAmmo = 0;
    }

    void UnbindWatchPawn(FPawnWatch& Watch)
    {
        if (Watch.bPawnBound)
        {
            if (AFortPawn* const Pawn = Watch.Pawn.Get())
            {
                if (GWeaponEquippedHandler && !Pawn->IsPendingKill())
                {
                    Pawn->OnWeaponEquippedDelegate.RemoveDynamic(Pawn, GWeaponEquippedHandler->GetFName());
                }
            }
        }
        Watch.bPawnBound = false;
    }

    void UnbindWatch(FPawnWatch& Watch)
    {
        UnbindWatchWeapon(Watch);
        UnbindWatchPawn(Watch);
    }

    void WatchPawnWeapon(AFortPawn* Pawn)
    {
        if (!Pawn || Pawn->IsPendingKill() || Pawn->bIsDying || Pawn->IsDead())
        {
            return;
        }
        FPawnWatch* Watch = FindWatch(Pawn);
        if (!Watch)
        {
            FCoreAthenaBotManager* const Manager = FCoreAthenaBotManager::Get();
            if (Manager && Manager->IsCoreBotPawn(reinterpret_cast<const UObject*>(Pawn)))
            {
                // Core bots already report their shots through OnBotFired (FireShot). Native bots are watched too.
                return;
            }
            Watch = &GPawnWatches[GPawnWatches.Emplace()];
            Watch->Pawn = TWeakObjectPtr<AFortPawn>(Pawn);
        }
        AFortWeapon* const Weapon = Pawn->CurrentWeapon;
        if (Watch->Weapon.Get() != Weapon)
        {
            UnbindWatchWeapon(*Watch);
            Watch->Weapon = TWeakObjectPtr<AFortWeapon>(Weapon);
            Watch->LastAmmo = Weapon && AFortWeapon::HasAmmoCount() ? static_cast<int32_t>(Weapon->AmmoCount) : 0;
            if (Weapon && !Weapon->IsPendingKill() && GAmmoChangedHandler)
            {
                Weapon->OnLocalAmmoChanged.AddUniqueDynamic(Weapon, GAmmoChangedHandler->GetFName());
            }
        }
        if (GWeaponEquippedHandler && !Watch->bPawnBound)
        {
            Pawn->OnWeaponEquippedDelegate.AddUniqueDynamic(Pawn, GWeaponEquippedHandler->GetFName());
            Watch->bPawnBound = true;
        }
    }

    void RefreshWeaponWatchers(FCoreAthenaBotManager& Manager)
    {
        for (const TWeakObjectPtr<AFortPawn>& Weak : Manager.GetEnemyPawns())
        {
            WatchPawnWeapon(Weak.Get());
        }
        for (const TWeakObjectPtr<AFortPawn>& Weak : Manager.GetBossPawns())
        {
            WatchPawnWeapon(Weak.Get());
        }
        GPawnWatches.RemoveAll([](FPawnWatch& Watch)
        {
            const AFortPawn* const Pawn = Watch.Pawn.Get();
            if (Pawn && !Pawn->IsPendingKill() && !Pawn->bIsDying && !Pawn->IsDead())
            {
                return false;
            }
            UnbindWatch(Watch);
            return true;
        });
    }

    void NoteWatchAmmoDrop(FPawnWatch& Watch)
    {
        AFortWeapon* const Weapon = Watch.Weapon.Get();
        if (!Weapon || Weapon->IsPendingKill())
        {
            return;
        }
        if (!AFortWeapon::HasAmmoCount())
        {
            // Native 12.x without the property: the gunfire watcher can't read the magazine; the native delegates
            // still report noise. Warn once and skip instead of firing on a constant zero.
            static bool bWarnedNoAmmo = false;
            if (!bWarnedNoAmmo)
            {
                bWarnedNoAmmo = true;
                Log::Warning(L"CustomBots: AFortWeapon::AmmoCount missing on this build: gunfire ammo watcher skipped, native noise delegates stay");
            }
            return;
        }
        const int32_t Ammo = static_cast<int32_t>(Weapon->AmmoCount);
        if (Ammo < Watch.LastAmmo)
        {
            AFortPawn* Shooter = Watch.Pawn.Get();
            if (!Shooter || Shooter->IsPendingKill())
            {
                Shooter = Cast<AFortPawn>(static_cast<AActor*>(Weapon->Instigator));
            }
            if (Shooter && !Shooter->IsPendingKill() && !Shooter->bIsDying && !Shooter->IsDead())
            {
                NotifyGunfire(Shooter);
            }
        }
        Watch.LastAmmo = Ammo;
    }

    void PollWeaponWatchers()
    {
        for (FPawnWatch& Watch : GPawnWatches)
        {
            NoteWatchAmmoDrop(Watch);
        }
    }

    // Reads UAISense_Hearing's NoiseEvents queue (PerceptionSystem -> Senses -> AISense_Hearing -> NoiseEvents,
    // the same fields FortCheatManager's DescribeHearingSenses shows) without touching engine code. The queue's
    // hash keeps an AI sense that leaves old events in place from reporting them again on every tick.
    void ScanGameNoiseQueue(FCoreAthenaBotManager& Manager, float Now)
    {
        AFortGameModeAthena* const GameMode = Manager.GetGameMode();
        UWorld* const World = GameMode ? GameMode->GetWorld() : nullptr;
        UObject* const AISystem = World ? reinterpret_cast<UObject*>(World->GetAISystem()) : nullptr;
        if (!AISystem)
        {
            return;
        }
        UProperty* const SystemProperty = FindReflectedProperty(AISystem->GetClass(), L"PerceptionSystem", CASTCLASS_UObjectProperty);
        UObject* const Perception = SystemProperty ? *SystemProperty->ContainerPtrToValuePtr<UObject*>(AISystem) : nullptr;
        UArrayProperty* const SensesProperty = Perception ? static_cast<UArrayProperty*>(FindReflectedProperty(Perception->GetClass(), L"Senses", CASTCLASS_UArrayProperty)) : nullptr;
        UClass* const HearingClass = FindObject<UClass>(nullptr, L"/Script/AIModule.AISense_Hearing");
        if (!SensesProperty || !Cast<UObjectProperty>(SensesProperty->Inner) || !HearingClass)
        {
            return;
        }
        const CustomBots::FConfig& Config = CustomBots::GetConfig();
        for (UObject* const Sense : *SensesProperty->ContainerPtrToValuePtr<TArray<UObject*>>(Perception))
        {
            if (!Sense || !Sense->IsA(HearingClass))
            {
                continue;
            }
            UArrayProperty* const EventsProperty = static_cast<UArrayProperty*>(FindReflectedProperty(Sense->GetClass(), L"NoiseEvents", CASTCLASS_UArrayProperty));
            UStructProperty* const EventProperty = EventsProperty ? Cast<UStructProperty>(EventsProperty->Inner) : nullptr;
            if (!EventsProperty || !EventProperty || !EventProperty->Struct)
            {
                continue;
            }
            const UScriptStruct* const EventStruct = EventProperty->Struct;
            UProperty* const InstigatorProperty = FindReflectedProperty(EventStruct, L"Instigator", CASTCLASS_UObjectProperty);
            UStructProperty* const LocationProperty = static_cast<UStructProperty*>(FindReflectedProperty(EventStruct, L"NoiseLocation", CASTCLASS_UStructProperty));
            UProperty* const MaxRangeProperty = FindReflectedProperty(EventStruct, L"MaxRange", CASTCLASS_UFloatProperty);
            if (!InstigatorProperty || !LocationProperty || LocationProperty->ElementSize != static_cast<int32_t>(sizeof(FVector)))
            {
                continue;
            }
            const FScriptArray& Events = *EventsProperty->ContainerPtrToValuePtr<FScriptArray>(Sense);
            const int32_t Num = Events.Num();
            if (Num <= 0)
            {
                GLastNoiseHash = 0;
                continue;
            }
            const int32_t EntryStride = EventProperty->ElementSize;
            const uint8_t* const Data = static_cast<const uint8_t*>(Events.GetData());
            uint64_t Hash = 1469598103934665603ull;
            const auto Mix = [&Hash](uint64_t Value)
            {
                Hash ^= Value;
                Hash *= 1099511628211ull;
            };
            Mix(static_cast<uint64_t>(Num));
            for (int32_t Index = 0; Index < Num; ++Index)
            {
                const uint8_t* const Entry = Data + static_cast<size_t>(Index) * static_cast<size_t>(EntryStride);
                UObject* const Instigator = *InstigatorProperty->ContainerPtrToValuePtr<UObject*>(Entry);
                const FVector& Location = *LocationProperty->ContainerPtrToValuePtr<FVector>(Entry);
                const float MaxRange = MaxRangeProperty ? *MaxRangeProperty->ContainerPtrToValuePtr<float>(Entry) : 0.0f;
                Mix(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Instigator)));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(Location.X * 10.0f)));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(Location.Y * 10.0f)));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(Location.Z * 10.0f)));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(MaxRange * 10.0f)));
            }
            if (Hash == GLastNoiseHash)
            {
                continue;
            }
            GLastNoiseHash = Hash;
            const int32_t StartIndex = Num > MaxNoiseEventsPerScan ? Num - MaxNoiseEventsPerScan : 0;
            if (StartIndex > 0)
            {
                GRuntime.Summary.NoiseClamped += StartIndex;
            }
            for (int32_t Index = StartIndex; Index < Num; ++Index)
            {
                const uint8_t* const Entry = Data + static_cast<size_t>(Index) * static_cast<size_t>(EntryStride);
                UObject* const Instigator = *InstigatorProperty->ContainerPtrToValuePtr<UObject*>(Entry);
                AFortPawn* const Source = Instigator ? Cast<AFortPawn>(Instigator) : nullptr;
                if (!Source || Source->IsPendingKill() || Source->bIsDying || Source->IsDead())
                {
                    continue;
                }
                FVector Location = *LocationProperty->ContainerPtrToValuePtr<FVector>(Entry);
                if (Location.SizeSquared() <= 0.0f)
                {
                    Location = LocationOf(Source);
                }
                const float MaxRange = MaxRangeProperty ? *MaxRangeProperty->ContainerPtrToValuePtr<float>(Entry) : 0.0f;
                if (MaxRange <= 0.0f)
                {
                    continue;
                }
                const float Range = FMath::Min(MaxRange, Config.HearingRadius);
                if (Range <= 0.0f)
                {
                    continue;
                }
                NoteNoiseForBots(Manager, Source, Location, Now, Range, false);
            }
        }
    }

    DEFINE_FUNCTION(execCustomBotsWeaponEquipped)
    {
        P_FINISH;
        P_NATIVE_BEGIN;
#if WITH_SERVER_CODE
        if (AFortPawn* const Pawn = Cast<AFortPawn>(Context))
        {
            CustomBots::OnPawnWeaponChanged(Pawn);
        }
#endif
        P_NATIVE_END;
    }

    DEFINE_FUNCTION(execCustomBotsAmmoChanged)
    {
        P_FINISH;
        P_NATIVE_BEGIN;
#if WITH_SERVER_CODE
        if (AFortWeapon* const Weapon = Cast<AFortWeapon>(Context))
        {
            CustomBots::OnWeaponAmmoChanged(Weapon);
        }
#endif
        P_NATIVE_END;
    }

    void InitDelegateNativesImpl();

    void InitDelegateNatives()
    {
        static bool bNativesTried = false;
        if (!bNativesTried)
        {
            bNativesTried = true;
            InitDelegateNativesImpl();
        }
    }

    void InitDelegateNativesImpl()
    {
        if (!GWeaponEquippedHandler)
        {
            GWeaponEquippedHandler = AddDelegateNative(AFortPawn::StaticClass(), L"CustomBotsHandleWeaponEquipped", &execCustomBotsWeaponEquipped, L"OnWeaponEquippedDelegate");
        }
        if (!GAmmoChangedHandler)
        {
            GAmmoChangedHandler = AddDelegateNative(AFortWeapon::StaticClass(), L"CustomBotsHandleAmmoChanged", &execCustomBotsAmmoChanged, L"OnLocalAmmoChanged");
        }
        // One warning at most, never per tick: the ammo scan in OnManagerTick covers a missing delegate.
        static bool bWarnedMissingDelegate = false;
        if (!GWeaponEquippedHandler || !GAmmoChangedHandler)
        {
            if (!bWarnedMissingDelegate)
            {
                bWarnedMissingDelegate = true;
                CustomBots::NoteMissingAccessor(true);
                Log::Warning(L"CustomBots: gunfire delegate missing ({}); the ammo scanning fallback is in use",
                    !GWeaponEquippedHandler && !GAmmoChangedHandler ? L"weapon equipped and ammo changed"
                        : !GWeaponEquippedHandler ? L"weapon equipped" : L"ammo changed");
            }
        }
    }

    // The label above the bot's head: brain state, or the two live overlays
    // TURBO-BUILD (hit while holding materials) and HEAL (low health, no enemy in sight).
    const wchar_t* DebugStateLabel(const CustomBots::FBotSnapshot& Snapshot, const CustomBots::FCombatMemory& Combat, const CustomBots::FConfig& Config, float Now, int32_t Alive,
        CustomBots::EBrainState State)
    {
        if (Snapshot.bDead || Snapshot.bWarmup)
        {
            return L"NONE";
        }
        if (Config.bTurboBuildDefensive && CustomBots::BuildPhaseForAlive(Alive, Config.BuildPhaseLightAlive, Config.BuildPhaseFullAlive) != CustomBots::EBuildPhase::None
            && Snapshot.Materials > 0 && Combat.LastDamagedAt >= 0.0f && Now - Combat.LastDamagedAt <= Config.TurboBuildWindow)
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
        GRuntime.bBudgetWarned = false;
        GRuntime.Summary = CustomBots::FMatchSummary();
        GRuntime.NextSummaryAt = 0.0f;
        GRuntime.MatchSeed = 0;
        GRuntime.MatchStartRealSeconds = 0.0;
        GRuntime.Bots.Reset();
        GRuntime.FrameBots.Reset();
        GRuntime.ScratchTeammates.Reset();
        GRuntime.ScratchPlayerTeammates.Reset();
        // Unbind both delegates before dropping the watches (a reset can happen while a pawn or weapon is still alive).
        for (FPawnWatch& Watch : GPawnWatches)
        {
            UnbindWatch(Watch);
        }
        GPawnWatches.Reset();
        GLastNoiseHash = 0;
        GLastGunfireShooter = nullptr;
        GLastGunfireTime = -1000.0f;
        GLastGunfireLocation = FVector();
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
        Snapshot.Health = Pawn->GetHealth();
        Snapshot.Shield = Pawn->GetShield();
        Snapshot.Materials = Bot.GetMaterialCount();
        Snapshot.bWarmup = Manager.IsWarmup();
        Snapshot.bDead = !Bot.IsAlive() || Pawn->bIsDying || Pawn->IsDead();

        // Safe zones: inside the current circle, outside the next one, and the shrink timer.
        float NextRadius = 0.0f;
        FVector NextCenter;
        const bool bHasNextZone = Manager.GetSafeZone(NextCenter, NextRadius);
        FVector CurrentCenter;
        float CurrentRadius = 0.0f;
        const bool bHasCurrentZone = Manager.GetCurrentSafeZone(CurrentCenter, CurrentRadius);
        if (bHasCurrentZone)
        {
            Snapshot.bInStorm = Dist2D(Location, CurrentCenter) > CurrentRadius;
        }
        if (bHasNextZone)
        {
            // safeZoneEdgeBuffer: head for the inside of the next circle, not its exact edge.
            const float SafeRadius = FMath::Max(NextRadius - Config.SafeZoneEdgeBuffer, 0.0f);
            const float DistanceToNextEdge = SafeRadius - Dist2D(Location, NextCenter);
            Snapshot.bOutsideNextZone = DistanceToNextEdge < 0.0f;
            const float Finish = Manager.GetSafeZoneFinishShrinkTime();
            const float SecondsToShrink = Finish >= 0.0f ? Finish - Now : -1.0f;
            // Next-circle deadline: travel to the buffered circle at sprint speed plus the 15 s reserve.
            Snapshot.bStormUrgent = CustomBots::ShouldRotateToNextCircle(Location, NextCenter, NextRadius, SecondsToShrink,
                450.0f, Config.SafeZoneEdgeBuffer, Snapshot.bInStorm, true, 15.0f);
        }
        const int32_t Alive = Manager.PlayersLeft();
        const bool bEndgameCircle = CustomBots::IsEndgameCircle(NextRadius, bHasNextZone, Alive);
        const float RegroupRadius = CustomBots::EffectiveRegroupRadius(bEndgameCircle, Config.RegroupRadius);
        const bool bNeedsRotation = Snapshot.bInStorm || Snapshot.bOutsideNextZone || Snapshot.bStormUrgent;

        // Heal need (the base controller chooses the item; this is the brain's flag).
        Snapshot.bNeedsHeal = Snapshot.Health < Config.HealBandageThreshold || Snapshot.Shield <= 0.0f;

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
                BestEnemyDistance = Distance;
            }
            if (!Snapshot.bEnemyVisible && Snapshot.EnemyLocation.SizeSquared() <= 0.0f)
            {
                Snapshot.EnemyLocation = EnemyLocation;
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
                BestEnemyDistance = Distance;
            }
            if (!Snapshot.bEnemyVisible && Snapshot.EnemyLocation.SizeSquared() <= 0.0f)
            {
                Snapshot.EnemyLocation = GuardLocation;
            }
        }
        const bool bLiveMemory = CustomBots::HasLiveMemory(Runtime.Combat, Now, Config.TargetMemorySeconds);
        const bool bHeardRecently = Runtime.Combat.LastHeardAt >= 0.0f && Now - Runtime.Combat.LastHeardAt <= Config.TargetMemorySeconds;
        const AFortPawn* const ActiveTarget = Bot.GetCurrentTarget();
        const bool bHasActiveTarget = ActiveTarget && !ActiveTarget->bIsDying && !ActiveTarget->IsPendingKill() && !ActiveTarget->IsDead();
        const bool bHeardGunfire = CustomBots::HasRecentGunfire(Runtime.Combat, Now, Config.TargetMemorySeconds, Config.ShotReactionRadius);
        const bool bReactToGunfire = !Snapshot.bEnemyVisible
            && CustomBots::ShouldReactToGunfire(Runtime.Combat, Now, Config.TargetMemorySeconds, Config.ShotReactionRadius, bHasActiveTarget);
        AFortPawn* const GunfireSource = Runtime.Combat.LastGunfireSource.Get();
        // No log per thought in a normal match: only the opt-in debug log names gunfire reactions, max once per 2 s per source.
        if (Config.bDebugLog && bHeardGunfire && (GunfireSource != Runtime.LastReactionLogSource.Get() || Now - Runtime.LastReactionLogAt >= 2.0f))
        {
            Runtime.LastReactionLogAt = Now;
            Runtime.LastReactionLogSource = TWeakObjectPtr<AFortPawn>(GunfireSource);
            const FString SourceName = GunfireSource ? GunfireSource->GetName() : FString(L"unknown");
            const bool bSourceIsBot = GunfireSource && Manager.FindBot(reinterpret_cast<const UObject*>(GunfireSource)) != nullptr;
            FString TargetState;
            if (bHasActiveTarget)
            {
                TargetState = FString(L"target ") + ActiveTarget->GetName() + FString(L" (active, kept)");
            }
            else
            {
                TargetState = bReactToGunfire ? FString(L"no active target -> hunt") : FString(L"no active target (visible)");
            }
            Log::Info(L"CustomBots: {} hears gunfire from {} ({}) at {:.0f} uu: {}", *Bot.GetBotName(), *SourceName, bSourceIsBot ? L"bot" : L"player",
                static_cast<double>(Runtime.Combat.LastGunfireDistance), *TargetState);
        }
        if (!Snapshot.bEnemyVisible && bReactToGunfire && GunfireSource)
        {
            // A shot inside shotReactionRadius (25 m by default) with no active target: go to its source.
            Snapshot.EnemyLocation = LocationOf(GunfireSource) + FVector(0.0f, 0.0f, 60.0f);
        }
        else if (!Snapshot.bEnemyVisible && bLiveMemory)
        {
            Snapshot.EnemyLocation = Runtime.Combat.LastKnownLocation;
        }
        else if (!Snapshot.bEnemyVisible && bHeardRecently)
        {
            // A heard shot (another bot's gunfire or a hit taken): investigate where the noise came from.
            Snapshot.EnemyLocation = Runtime.Combat.LastHeardLocation;
        }
        Snapshot.bEnemyPresent = Snapshot.bEnemyVisible || bLiveMemory || bHeardRecently || bReactToGunfire;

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
        Manager.TeammatesOf(&Bot, GRuntime.ScratchTeammates);
        for (FCoreAthenaBotController* Teammate : GRuntime.ScratchTeammates)
        {
            if (!Teammate || Teammate == &Bot)
            {
                continue;
            }
            const AFortPlayerPawnAthena* const MatePawn = Teammate->GetPawn();
            if (!MatePawn || MatePawn->IsPendingKill() || MatePawn->bIsDying || MatePawn->IsDead())
            {
                continue;
            }
            if (Teammate->IsDBNO())
            {
                Snapshot.bTeammateDown = true;
            }
            const FVector MateLocation = LocationOf(MatePawn);
            if (Teammate->IsDBNO() || Dist3D(Location, MateLocation) > RegroupRadius)
            {
                ConsiderSquadMate(MateLocation, Teammate->IsDBNO());
            }
            if (Dist3D(Location, MateLocation) > RegroupRadius)
            {
                Snapshot.bSquadSeparated = true;
            }
        }
        Manager.PlayerTeammatesOf(&Bot, GRuntime.ScratchPlayerTeammates);
        for (AFortPlayerPawnAthena* PlayerMate : GRuntime.ScratchPlayerTeammates)
        {
            if (!PlayerMate || PlayerMate->IsPendingKill() || PlayerMate->bIsDying || PlayerMate->IsDead())
            {
                continue;
            }
            if (PlayerMate->bIsDBNO)
            {
                Snapshot.bTeammateDown = true;
            }
            const FVector MateLocation = LocationOf(PlayerMate);
            if (PlayerMate->bIsDBNO || Dist3D(Location, MateLocation) > RegroupRadius)
            {
                ConsiderSquadMate(MateLocation, PlayerMate->bIsDBNO);
            }
            if (Dist3D(Location, MateLocation) > RegroupRadius)
            {
                Snapshot.bSquadSeparated = true;
            }
        }

        // Materials: below the target (one kind under 30 is handled by the controller's own check), an objective to
        // swing at (the base controller picks it); never while rotating to the circle.
        // No harvesting in the final circle either: the bot holds its spot instead of swinging at a tree.
        Snapshot.bNeedsMaterials = CustomBots::NeedsMaterials(Snapshot.Materials, 0, 0, static_cast<int32_t>(Config.MaterialHarvestTarget), 0, false,
            bNeedsRotation || bEndgameCircle);
        Snapshot.bHarvestTargetAvailable = Snapshot.bNeedsMaterials && !Snapshot.bEnemyVisible;

        // Season objective progress from the live counters, then the objective as a brain goal of its own.
        if (Runtime.Objective.Objective != CustomBots::ESeasonObjective::None && !Runtime.Objective.bComplete)
        {
            int32_t Progress = Runtime.Objective.Progress;
            switch (Runtime.Objective.Objective)
            {
            case CustomBots::ESeasonObjective::Eliminations:
                Progress = Bot.GetKills() - Runtime.ObjectiveStartKills;
                break;
            case CustomBots::ESeasonObjective::Damage:
                Progress = static_cast<int32_t>(Runtime.ObjectiveDamage);
                break;
            case CustomBots::ESeasonObjective::Pickup:
                Progress = Bot.GetPickedUpItems() - Runtime.ObjectiveStartPickedUp;
                break;
            case CustomBots::ESeasonObjective::Chest:
                Progress = Bot.GetContainersSearched() - Runtime.ObjectiveStartChests;
                break;
            case CustomBots::ESeasonObjective::StormSurvived:
                Runtime.bWasInStorm = Runtime.bWasInStorm || Snapshot.bInStorm;
                Progress = Runtime.bWasInStorm && !Snapshot.bInStorm ? 1 : 0;
                break;
            case CustomBots::ESeasonObjective::NamedPOI:
                if (Snapshot.bHasPOI)
                {
                    Runtime.ObjectiveLocation = Snapshot.POILocation;
                    Runtime.bHasObjectiveLocation = true;
                }
                Progress = Runtime.bHasObjectiveLocation && Dist3D(Location, Runtime.ObjectiveLocation) <= 1500.0f ? 1 : 0;
                break;
            default:
                break;
            }
            CustomBots::SetSeasonObjectiveProgress(Runtime.Objective, Progress);
            if (CustomBots::IsSeasonObjectiveComplete(Runtime.Objective) && !Runtime.bObjectiveNotified)
            {
                Runtime.bObjectiveNotified = true;
                ++GRuntime.Summary.ObjectivesCompleted;
                const int32_t ObjectiveIndex = static_cast<int32_t>(Runtime.Objective.Objective);
                if (ObjectiveIndex > 0 && ObjectiveIndex < static_cast<int32_t>(CustomBots::ESeasonObjective::Count))
                {
                    ++GRuntime.Summary.ObjectiveCompletions[ObjectiveIndex];
                }
                // Visible console toast, capped so a match with 99 bots never spams the log.
                if (GRuntime.Summary.ObjectivesCompleted <= 12)
                {
                    Log::Warning(L"CustomBots: {} completed its {} objective ({}/{})", *Bot.GetBotName(),
                        CustomBots::SeasonObjectiveName(Runtime.Objective.Objective), Runtime.Objective.Progress, Runtime.Objective.Target);
                }
            }
        }
        if (Runtime.Objective.Objective != CustomBots::ESeasonObjective::None && !Runtime.Objective.bComplete)
        {
            switch (Runtime.Objective.Objective)
            {
            case CustomBots::ESeasonObjective::NamedPOI:
                if (Runtime.bHasObjectiveLocation)
                {
                    Snapshot.bHasPOI = true;
                    Snapshot.POILocation = Runtime.ObjectiveLocation;
                    Snapshot.bPursueObjective = true;
                    Snapshot.ObjectiveState = CustomBots::EBrainState::TravelToPOI;
                }
                break;
            case CustomBots::ESeasonObjective::Chest:
                if (Snapshot.bContainerNearby)
                {
                    Snapshot.bPursueObjective = true;
                    Snapshot.ObjectiveState = CustomBots::EBrainState::Search;
                }
                break;
            case CustomBots::ESeasonObjective::Pickup:
                if (Snapshot.bLootNearby)
                {
                    Snapshot.bPursueObjective = true;
                    Snapshot.ObjectiveState = CustomBots::EBrainState::Loot;
                }
                break;
            case CustomBots::ESeasonObjective::Eliminations:
            case CustomBots::ESeasonObjective::Damage:
                if (Snapshot.bEnemyPresent || Snapshot.bEnemyVisible)
                {
                    Snapshot.bPursueObjective = true;
                    Snapshot.ObjectiveState = CustomBots::EBrainState::Hunt;
                }
                break;
            default:
                break;
            }
        }

        const CustomBots::EBrainState Previous = Runtime.Brain.State;
        const CustomBots::EBrainState Next = CustomBots::ChooseState(Snapshot, Runtime.Brain);
        const wchar_t* const DisplayName = DebugStateLabel(Snapshot, Runtime.Combat, Config, Now, Alive, Next);
        if (Next != Previous)
        {
            Runtime.Brain.State = Next;
            CustomBots::RecordMatchState(GRuntime.Summary, Next);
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
        else if (!Runtime.DebugLabel.IsEmpty())
        {
            // Debug labels turned off (hot reload): put the readable bot name back on the player state.
            Runtime.DebugLabel.Empty();
            Bot.SetDebugDisplayName(Bot.GetBotName());
        }
        // Executor directive (Phase 1): the base controller runs these decisions through its own
        // movement, combat, building and healing functions (no new hook, no direct pawn calls here).
        FVector FocusLocation;
        bool bHasFocus = false;
        switch (Next)
        {
        case CustomBots::EBrainState::Storm:
            if (bHasNextZone || (bHasCurrentZone && Snapshot.bInStorm))
            {
                // Recomputed from the live zones on every thought: follows a moving/shrinking circle instead of a fixed center.
                FocusLocation = CustomBots::StormMoveTarget(Location, CurrentCenter, CurrentRadius, NextCenter, NextRadius, bHasCurrentZone, bHasNextZone);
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
        const bool bTurboBuild = CustomBots::ShouldTurboBuild(Runtime.Combat, Now, Config.TurboBuildWindow, Config.TurboBuildCooldown,
            Snapshot.Materials, Config.bTurboBuildDefensive);
        AFortGameModeAthena* const GameMode = Manager.GetGameMode();
        const int32_t StormPhase = GameMode ? static_cast<int32_t>(GameMode->SafeZonePhase) : 0;
        const float EnemyDistance = Snapshot.bEnemyVisible ? Dist3D(Location, Snapshot.EnemyLocation) : -1.0f;
        const bool bEndgameTarp = CustomBots::ShouldBuildEndgameDefense(bEndgameCircle, StormPhase, Snapshot.Health, bBeingShot,
            Snapshot.bEnemyVisible, EnemyDistance, bNeedsRotation, Config.bEndgameTarp, Config.EndgameTarpMinPhase, Snapshot.Materials,
            Config.BuildFightTriggerDistance);
        AFortPawn* const HeardTarget = bReactToGunfire ? GunfireSource : nullptr;
        Bot.SetCustomBotsDirective(static_cast<uint8_t>(Next), FocusLocation, bHasFocus, bTurboBuild, bEndgameTarp, HeardTarget);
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
        // Per-match seed: buildSeed is the base and a fresh time/random part makes each match's patterns different.
        const uint32_t TimeBits = static_cast<uint32_t>(static_cast<uint64_t>(FPlatformTime::Seconds() * 1000000.0));
        GRuntime.MatchSeed = (Config.BuildSeed ^ TimeBits ^ (static_cast<uint32_t>(FMath::Rand()) << 8)) & 0xFFFFFF00u;
        GRuntime.MatchStartRealSeconds = FPlatformTime::Seconds();
        GRuntime.Summary.MatchSeed = GRuntime.MatchSeed;
        if (Config.bEnabled)
        {
            InitDelegateNatives();
        }
        Log::Info(L"CustomBots: match init v{} (enabled {}, think {} s, budget {} ms, max bots {}, seed {}, difficulty mix {}/{}/{} % at levels {}/{}/{})",
            CustomBots::VersionName(), Config.bEnabled, Config.ThinkIntervalSeconds, Config.FrameBudgetMs, Config.MaxBots,
            GRuntime.MatchSeed, Config.MediumPercent, Config.GoodPercent, Config.ElitePercent, Config.MediumSkillLevel, Config.GoodSkillLevel, Config.EliteSkillLevel);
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
        const double FrameStartMs = FPlatformTime::Seconds() * 1000.0;
        // The delegates are added at the first active tick so a match started with CustomBots off never touches the classes.
        InitDelegateNatives();
        ScanGameNoiseQueue(*Manager, Now);
        RefreshWeaponWatchers(*Manager);
        PollWeaponWatchers();
        Manager->GetAllBots(GRuntime.FrameBots);
        const int32_t Count = FMath::Min(GRuntime.FrameBots.Num(), Config.MaxBots);
        // Bind runtimes by wrapper pointer, in place: no per-frame array rebuild, FString copy or allocation. Surplus
        // changes, a testbot taking the last slot or a scan reordering the manager's list never swap two bots' memory.
        for (FBotRuntime& Runtime : GRuntime.Bots)
        {
            Runtime.bActive = false;
        }
        for (int32_t Index = 0; Index < Count; ++Index)
        {
            FCoreAthenaBotController* const Bot = GRuntime.FrameBots[Index];
            if (!Bot)
            {
                continue;
            }
            int32_t RuntimeIndex = FindRuntimeIndex(Bot);
            if (RuntimeIndex < 0)
            {
                RuntimeIndex = GRuntime.Bots.Emplace();
            }
            FBotRuntime& Runtime = GRuntime.Bots[RuntimeIndex];
            if (Runtime.bActive)
            {
                continue;
            }
            AFortPawn* const Pawn = reinterpret_cast<AFortPawn*>(Bot->GetPawn());
            if (Runtime.bInitialized && Runtime.Pawn.Get() != Pawn)
            {
                // A new pawn (respawn or pawn swap): fresh brain and combat memory, no stale target or label.
                Runtime.Brain = CustomBots::FBrainMemory();
                Runtime.Combat = CustomBots::FCombatMemory();
                Runtime.DebugLabel.Reset();
                Runtime.LastReactionLogAt = -1000.0f;
                Runtime.LastReactionLogSource = TWeakObjectPtr<AFortPawn>();
            }
            Runtime.Bot = Bot;
            Runtime.Pawn = Pawn;
            Runtime.bActive = true;
        }
        GRuntime.Bots.RemoveAll([](const FBotRuntime& Runtime) { return !Runtime.bActive; });
        const float Interval = FMath::Max(Config.ThinkIntervalSeconds, 0.01f);
        const double BudgetMs = FMath::Max(static_cast<double>(Config.FrameBudgetMs), 0.1);
        for (int32_t Index = 0; Index < GRuntime.Bots.Num(); ++Index)
        {
            FBotRuntime& Runtime = GRuntime.Bots[Index];
            FCoreAthenaBotController* const Bot = Runtime.Bot;
            if (!Bot || !Runtime.bActive)
            {
                continue;
            }
            if (!Runtime.bInitialized)
            {
                Runtime.bInitialized = true;
                ++GRuntime.Summary.BotsCreated;
                // Spread the bots over the interval: index % 8 starts in its own eighth.
                Runtime.Brain.NextThinkAt = Now + static_cast<float>(Index % 8) * (Interval * 0.125f);
                // Pick a season objective. The build's season is not exposed to the server as a version
                // number here, so the balanced Unknown pool is used; ChooseSeasonObjective carries each season's mix
                // for callers that know the build (10.40, 12.41, 13.40, 14.60).
                Runtime.Objective = CustomBots::FSeasonObjectiveState();
                Runtime.Objective.Objective = CustomBots::ChooseSeasonObjective(CustomBots::ESeason::Unknown, GRuntime.MatchSeed, Bot->GetBotIndex());
                Runtime.Objective.Target = CustomBots::SeasonObjectiveTarget(CustomBots::ESeason::Unknown, Runtime.Objective.Objective);
                Runtime.ObjectiveStartKills = Bot->GetKills();
                Runtime.ObjectiveStartPickedUp = Bot->GetPickedUpItems();
                Runtime.ObjectiveStartChests = Bot->GetContainersSearched();
                Runtime.ObjectiveDamage = 0.0f;
                Runtime.bObjectiveNotified = false;
                Runtime.bWasInStorm = false;
                Runtime.bHasObjectiveLocation = false;
                ++GRuntime.Summary.ObjectivesChosen;
            }
            if (Now < Runtime.Brain.NextThinkAt)
            {
                continue;
            }
            const double SpentMs = FPlatformTime::Seconds() * 1000.0 - FrameStartMs;
            if (SpentMs >= BudgetMs)
            {
                // Budget spent: the rest of the due bots wait for the next frame.
                ++GRuntime.Summary.Deferred;
                continue;
            }
            const double ThinkStartMs = FPlatformTime::Seconds() * 1000.0;
            RunBotThink(*Manager, *Bot, Config, Now, Runtime);
            const double ThinkMs = FPlatformTime::Seconds() * 1000.0 - ThinkStartMs;
            GRuntime.Summary.TotalMs += ThinkMs;
            GRuntime.Summary.MaxMs = FMath::Max(GRuntime.Summary.MaxMs, ThinkMs);
            ++GRuntime.Summary.BrainUpdates;
            Runtime.Brain.NextThinkAt = Now + Interval;
            if (ThinkMs > BudgetMs)
            {
                // A single thought overran the whole frame budget: put this bot back on its cadence, defer every other
                // due bot to the next frame (the caller's loop stops here), and warn at most once per match.
                ++GRuntime.Summary.BudgetOverruns;
                Runtime.Brain.NextThinkAt = Now + Interval;
                for (int32_t Rest = Index + 1; Rest < GRuntime.Bots.Num(); ++Rest)
                {
                    FBotRuntime& Other = GRuntime.Bots[Rest];
                    if (Other.bActive && Other.bInitialized && Now >= Other.Brain.NextThinkAt)
                    {
                        ++GRuntime.Summary.Deferred;
                    }
                }
                if (!GRuntime.bBudgetWarned)
                {
                    GRuntime.bBudgetWarned = true;
                    Log::Warning(L"CustomBots: a brain thought took {:.2f} ms, over the {:.2f} ms frame budget; remaining due bots are deferred until the next frame", ThinkMs, BudgetMs);
                }
                break;
            }
        }
        (void)DeltaSeconds;
#endif
    }

    void OnBotDamaged(const AFortPawn* Victim, const AFortPawn* Attacker, float Damage)
    {
#if WITH_SERVER_CODE
        const FConfig& Config = GetConfig();
        if (!Config.bEnabled || !GRuntime.bMatchActive || !Victim || Damage <= 0.0f || Victim->IsPendingKill() || Victim->bIsDying || Victim->IsDead())
        {
            return;
        }
        FCoreAthenaBotManager* const Manager = FCoreAthenaBotManager::Get();
        if (!Manager)
        {
            return;
        }
        // Damage dealt by a bot counts for its Damage objective, even when the victim is a player or AI.
        if (Attacker && Attacker != Victim && !Attacker->IsPendingKill() && !Attacker->bIsDying && !Attacker->IsDead())
        {
            if (FCoreAthenaBotController* const AttackerBot = Manager->FindBot(reinterpret_cast<const UObject*>(Attacker)))
            {
                if (FBotRuntime* const AttackerRuntime = FindRuntime(AttackerBot))
                {
                    if (AttackerRuntime->bActive && AttackerRuntime->bInitialized && !AttackerRuntime->Objective.bComplete
                        && AttackerRuntime->Objective.Objective == CustomBots::ESeasonObjective::Damage)
                    {
                        AttackerRuntime->ObjectiveDamage += Damage;
                    }
                }
            }
        }
        FCoreAthenaBotController* const Bot = Manager->FindBot(reinterpret_cast<const UObject*>(Victim));
        if (!Bot)
        {
            return;
        }
        FBotRuntime* const Runtime = FindRuntime(Bot);
        if (!Runtime || !Runtime->bActive)
        {
            // Not bound yet: the next staggered think binds it (at most ThinkIntervalSeconds).
            return;
        }
        if (Attacker && (Attacker->IsPendingKill() || Attacker->bIsDying || Attacker->IsDead()))
        {
            Attacker = nullptr;
        }
        AFortGameModeAthena* const GameMode = Manager->GetGameMode();
        UWorld* const World = GameMode ? GameMode->GetWorld() : nullptr;
        const float Now = World ? World->GetTimeSeconds() : 0.0f;
        FCombatMemory& Memory = Runtime->Combat;
        NoteDamaged(Memory, Now);
        ++GRuntime.Summary.DamageEvents;
        // The attacker's position is the gunfire heard on the hit (25 m reaction, 80 m hearing by default).
        if (Attacker)
        {
            NoteGunfireNoise(Memory, LocationOf(Victim), const_cast<AFortPawn*>(Attacker), LocationOf(Attacker), Now, Config.HearingRadius, Config.ShotReactionRadius);
            // The other enemy bots in range hear the attacker's shot too.
            NoteNoiseForBots(*Manager, Attacker, LocationOf(Attacker), Now, Config.HearingRadius, true);
        }
#endif
    }

    void OnBotFired(const AFortPawn* Shooter)
    {
#if WITH_SERVER_CODE
        NotifyGunfire(Shooter);
#endif
    }

    void OnPawnWeaponChanged(const AFortPawn* Pawn)
    {
#if WITH_SERVER_CODE
        if (!GetConfig().bEnabled || !GRuntime.bMatchActive || !Pawn || Pawn->IsPendingKill() || Pawn->bIsDying || Pawn->IsDead())
        {
            return;
        }
        WatchPawnWeapon(const_cast<AFortPawn*>(Pawn));
#endif
    }

    void OnWeaponAmmoChanged(const AFortWeapon* Weapon)
    {
#if WITH_SERVER_CODE
        if (!GetConfig().bEnabled || !GRuntime.bMatchActive || !Weapon || Weapon->IsPendingKill())
        {
            return;
        }
        for (FPawnWatch& Watch : GPawnWatches)
        {
            if (Watch.Weapon.Get() == Weapon)
            {
                NoteWatchAmmoDrop(Watch);
                return;
            }
        }
#endif
    }

    void OnNoise(const AFortPawn* Source, const FVector& NoiseLocation, float NoiseRadius)
    {
#if WITH_SERVER_CODE
        const FConfig& Config = GetConfig();
        if (!Config.bEnabled || !GRuntime.bMatchActive || !Source || Source->IsPendingKill() || Source->bIsDying || Source->IsDead() || NoiseRadius <= 0.0f)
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
        NoteNoiseForBots(*Manager, Source, NoiseLocation, Now, NoiseRadius, false);
#endif
    }

    void OnMatchEnded()
    {
#if WITH_SERVER_CODE
        const FConfig& Config = GetConfig();
        if (GRuntime.bMatchActive && (Config.bEnabled || GRuntime.Summary.BrainUpdates > 0))
        {
            if (FCoreAthenaBotManager* const Manager = FCoreAthenaBotManager::Get())
            {
                Manager->GetAllBots(GRuntime.FrameBots);
                int32_t Kills = 0;
                int32_t Builds = 0;
                for (FCoreAthenaBotController* Bot : GRuntime.FrameBots)
                {
                    if (Bot)
                    {
                        Kills += Bot->GetKills();
                        Builds += Bot->GetPiecesBuilt();
                    }
                }
                GRuntime.Summary.AliveBots = Manager->GetAliveBotCount();
                GRuntime.Summary.Kills = Kills;
                GRuntime.Summary.Builds = Builds;
            }
            GRuntime.Summary.DurationSeconds = static_cast<float>(FMath::Max(FPlatformTime::Seconds() - GRuntime.MatchStartRealSeconds, 0.0));
            const FString Line = CustomBots::FormatMatchSummaryLine(GRuntime.Summary);
            Log::Info(L"CustomBots: match summary: {}", *Line);
        }
        ResetRuntime();
#endif
    }

    void OnBotRemoved(const FCoreAthenaBotController* Bot)
    {
#if WITH_SERVER_CODE
        if (!Bot)
        {
            return;
        }
        for (FBotRuntime& Runtime : GRuntime.Bots)
        {
            if (Runtime.Bot == Bot)
            {
                Runtime.bActive = false;
                Runtime.Bot = nullptr;
                Runtime.Pawn = nullptr;
                Runtime.Brain = CustomBots::FBrainMemory();
                Runtime.Combat = CustomBots::FCombatMemory();
                Runtime.DebugLabel.Reset();
                Runtime.LastReactionLogSource = nullptr;
            }
        }
#else
        (void)Bot;
#endif
    }

    FString DescribeState(const FString& Query)
    {
#if WITH_SERVER_CODE
        const FConfig& Config = GetConfig();
        const double NowSeconds = FPlatformTime::Seconds();
        FMatchSummary Live = GRuntime.Summary;
        if (GRuntime.bMatchActive)
        {
            Live.DurationSeconds = static_cast<float>(FMath::Max(NowSeconds - GRuntime.MatchStartRealSeconds, 0.0));
        }
        int32_t Tracked = 0;
        for (const FBotRuntime& Runtime : GRuntime.Bots)
        {
            if (Runtime.bActive && Runtime.Bot)
            {
                ++Tracked;
            }
        }
        const FString Wanted = Query.TrimStartAndEnd();
        if (Wanted.IsEmpty())
        {
            return CustomBots::FormatMatchStatusLine(Live, GRuntime.bMatchActive, Config.bEnabled, Tracked);
        }
        bool bNumeric = true;
        int32_t WantedIndex = 0;
        for (int32_t Position = 0; Position < Wanted.Len(); ++Position)
        {
            const wchar_t Char = (*Wanted)[Position];
            if (Char < L'0' || Char > L'9')
            {
                bNumeric = false;
                break;
            }
            WantedIndex = WantedIndex * 10 + static_cast<int32_t>(Char - L'0');
        }
        if (!GRuntime.bMatchActive)
        {
            return FString(L"CustomBots v") + CustomBots::VersionName() + L": no active match";
        }
        for (const FBotRuntime& Runtime : GRuntime.Bots)
        {
            FCoreAthenaBotController* const Bot = Runtime.bActive ? Runtime.Bot : nullptr;
            if (!Bot)
            {
                continue;
            }
            const bool bMatch = bNumeric ? Bot->GetBotIndex() == WantedIndex : Bot->GetBotName().Equals(Wanted, ESearchCase::IgnoreCase);
            if (!bMatch)
            {
                continue;
            }
            const AFortPlayerPawnAthena* Pawn = Bot->GetPawn();
            const bool bPawnValid = Pawn && !Pawn->IsPendingKill() && !Pawn->bIsDying && !Pawn->IsDead();
            CustomBots::FBotStatus Status;
            Status.bFound = true;
            Status.Name = Bot->GetBotName();
            Status.BotIndex = Bot->GetBotIndex();
            Status.Team = Bot->GetTeam();
            Status.State = Runtime.Brain.State;
            Status.bAlive = Bot->IsAlive() && bPawnValid;
            Status.Health = bPawnValid ? Pawn->GetHealth() : 0.0f;
            Status.Shield = bPawnValid ? Pawn->GetShield() : 0.0f;
            Status.Materials = Bot->GetMaterialCount();
            Status.Kills = Bot->GetKills();
            Status.Builds = Bot->GetPiecesBuilt();
            Status.Pickups = Bot->GetPickedUpItems();
            Status.Containers = Bot->GetContainersSearched();
            Status.Objective = Runtime.Objective.Objective;
            Status.ObjectiveProgress = Runtime.Objective.Progress;
            Status.ObjectiveTarget = Runtime.Objective.Target;
            Status.bObjectiveComplete = CustomBots::IsSeasonObjectiveComplete(Runtime.Objective);
            const CustomBots::FBuildStyle Style = CustomBots::BuildStyleForBot(Bot->GetCustomBotsSeed());
            const CustomBots::EBuildStyleRole Role = CustomBots::BuildStyleRole(Style);
            const CustomBots::FBuildStyleCombatProfile Profile = CustomBots::BuildStyleCombatProfile(Role, Style.Seed);
            Status.BuildStyleRole = static_cast<uint8_t>(Role);
            Status.EngageDistanceScale = Profile.EngageDistanceScale;
            Status.PiecesBeforeShot = Profile.PiecesBeforeShot;
            Status.HealThreshold = CustomBots::BuildFightHealThreshold(GetConfig().BuildFightTurtleHealth, Profile.HealShare);
            Status.BuildFightMode = Bot->GetCustomBuildFightMode();
            Status.TeamSupport = Bot->GetCustomTeamSupport();
            Status.TeamProtections = Bot->GetCustomTeamProtections();
            return CustomBots::FormatBotStatusLine(Status);
        }
        return FString::Printf(L"CustomBots v%s: no bot matches '%s' (created %d, tracked %d)", CustomBots::VersionName(), *Wanted, Live.BotsCreated, Tracked);
#else
        (void)Query;
        return FString(L"CustomBots: server code only");
#endif
    }

    void NoteMissingAccessor(bool bWarning)
    {
#if WITH_SERVER_CODE
        if (bWarning)
        {
            ++GRuntime.Summary.MissingAccessorWarnings;
        }
        else
        {
            ++GRuntime.Summary.MissingAccessorUses;
        }
#else
        (void)bWarning;
#endif
    }

    void NoteBTFailure(bool bStart)
    {
#if WITH_SERVER_CODE
        if (bStart)
        {
            ++GRuntime.Summary.BTStartFailures;
        }
        else
        {
            ++GRuntime.Summary.BTStopFailures;
        }
#else
        (void)bStart;
#endif
    }

    void NoteSurplusBots(int32_t Count)
    {
#if WITH_SERVER_CODE
        GRuntime.Summary.SurplusBots += FMath::Max(Count, 0);
#else
        (void)Count;
#endif
    }

    void NoteStormRotation()
    {
#if WITH_SERVER_CODE
        ++GRuntime.Summary.StormRotations;
#endif
    }

    void NoteStormDamage()
    {
#if WITH_SERVER_CODE
        ++GRuntime.Summary.StormDamageTicks;
#endif
    }

    void NoteStormDeath()
    {
#if WITH_SERVER_CODE
        ++GRuntime.Summary.StormDeaths;
#endif
    }

    void NoteMatchWinner(const FString& Name)
    {
#if WITH_SERVER_CODE
        if (GRuntime.Summary.WinnerName.IsEmpty() && !Name.IsEmpty())
        {
            GRuntime.Summary.WinnerName = Name;
        }
#else
        (void)Name;
#endif
    }

    uint32_t GetMatchSeed()
    {
        return GRuntime.MatchSeed;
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
}
