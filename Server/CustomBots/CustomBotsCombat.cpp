#include "pch.h"

#include "CustomBots/CustomBotsCombat.h"

#include "CustomBots/CustomBotsBuildFight.h"
#include "Athena/FortPlayerPawnAthena.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Math/UnrealMathUtility.h"
#include "Pawns/FortPawn.h"

namespace CustomBots
{
    bool IsInVisionCone(const FVector& ViewerLocation, float ViewerYaw, const FVector& TargetLocation, float ConeDegrees)
    {
        const float DX = TargetLocation.X - ViewerLocation.X;
        const float DY = TargetLocation.Y - ViewerLocation.Y;
        if (DX * DX + DY * DY < 1.0f)
        {
            return true;
        }
        const float TargetYaw = FMath::Atan2(DY, DX) * (180.0f / 3.1415926535897932f);
        float OffAxis = TargetYaw - ViewerYaw;
        OffAxis = FMath::Abs(FMath::Fmod(OffAxis + 540.0f, 360.0f) - 180.0f);
        return OffAxis <= FMath::Clamp(ConeDegrees, 0.0f, 360.0f) * 0.5f;
    }

    bool HasStrictLineOfSight(AFortPlayerPawnAthena* Viewer, const FVector& Start, const FVector& End, const AFortPawn* Target)
    {
        if (!Viewer || !Target)
        {
            return false;
        }
        FVector Hit;
        UObject* HitActor = nullptr;
        UObject* HitComponent = nullptr;
        // Visibility channel 0, as AFortGameplayAbility_RangedWeapon and the base bot's
        // HasClearShot trace. A wall between the two stops the sight: no shooting through walls.
        const bool bHit = UKismetSystemLibrary::LineTraceSingle(Viewer, Start, End, 0, false, true, Hit, HitActor, HitComponent);
        return !bHit || HitActor == reinterpret_cast<const UObject*>(Target);
    }

    void NoteTargetSeen(FCombatMemory& Memory, AFortPawn* Target, const FVector& Location, float Now)
    {
        if (!Target)
        {
            return;
        }
        Memory.Target = TWeakObjectPtr<AFortPawn>(Target);
        Memory.LastKnownLocation = Location;
        Memory.LastSeenAt = Now;
    }

    bool NoteAudioNoise(FCombatMemory& Memory, const FVector& ListenerLocation, const FVector& NoiseLocation, float Now, float HearingRadius)
    {
        const float DX = NoiseLocation.X - ListenerLocation.X;
        const float DY = NoiseLocation.Y - ListenerLocation.Y;
        const float DZ = NoiseLocation.Z - ListenerLocation.Z;
        if (DX * DX + DY * DY + DZ * DZ > HearingRadius * HearingRadius)
        {
            return false;
        }
        Memory.LastHeardAt = Now;
        Memory.LastHeardLocation = NoiseLocation;
        return true;
    }

    bool NoteGunfireNoise(FCombatMemory& Memory, const FVector& ListenerLocation, AFortPawn* Shooter, const FVector& NoiseLocation, float Now,
        float HearingRadius, float ReactionRadius)
    {
        if (!Shooter || !NoteAudioNoise(Memory, ListenerLocation, NoiseLocation, Now, HearingRadius))
        {
            return false;
        }
        const float DX = NoiseLocation.X - ListenerLocation.X;
        const float DY = NoiseLocation.Y - ListenerLocation.Y;
        const float DZ = NoiseLocation.Z - ListenerLocation.Z;
        const float DistSq = DX * DX + DY * DY + DZ * DZ;
        const float Reaction = FMath::Clamp(ReactionRadius, 0.0f, HearingRadius);
        if (DistSq <= Reaction * Reaction)
        {
            Memory.LastGunfireSource = TWeakObjectPtr<AFortPawn>(Shooter);
            Memory.LastGunfireAt = Now;
            Memory.LastGunfireDistance = FMath::Sqrt(DistSq);
        }
        return true;
    }

    bool HasRecentGunfire(const FCombatMemory& Memory, float Now, float MemorySeconds, float ReactionRadius)
    {
        const AFortPawn* const Source = Memory.LastGunfireSource.Get();
        if (!Source || Source->bIsDying || Source->IsDead() || Memory.LastGunfireAt < 0.0f || Now - Memory.LastGunfireAt > MemorySeconds)
        {
            return false;
        }
        const float Radius = FMath::Max(ReactionRadius, 0.0f);
        return Memory.LastGunfireDistance >= 0.0f && Memory.LastGunfireDistance <= Radius;
    }

    bool ShouldReactToGunfire(const FCombatMemory& Memory, float Now, float MemorySeconds, float ReactionRadius, bool bHasActiveTarget)
    {
        return !bHasActiveTarget && HasRecentGunfire(Memory, Now, MemorySeconds, ReactionRadius);
    }

    bool HasLiveMemory(const FCombatMemory& Memory, float Now, float MemorySeconds)
    {
        const AFortPawn* Target = Memory.Target.Get();
        return Target && !Target->bIsDying && !Target->IsDead() && Now - Memory.LastSeenAt <= MemorySeconds;
    }

    void NoteDamaged(FCombatMemory& Memory, const AFortPawn* Attacker, float Now)
    {
        Memory.LastDamagedAt = Now;
        if (Attacker)
        {
            Memory.LastAttacker = TWeakObjectPtr<AFortPawn>(const_cast<AFortPawn*>(Attacker));
        }
    }

    bool ShouldTurboBuild(const FCombatMemory& Memory, float Now, float WindowSeconds, float CooldownSeconds, int32_t Materials, bool bConfigEnabled)
    {
        if (!bConfigEnabled || Materials <= 0)
        {
            return false;
        }
        if (Now - Memory.LastDamagedAt > WindowSeconds)
        {
            return false;
        }
        if (Now < Memory.NextTurboBuildAt)
        {
            return false;
        }
        return true;
    }

    bool ShouldBuildDefensiveWall(int32_t Materials, bool bConfigEnabled, bool bEditEnabled, int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive)
    {
        return bConfigEnabled && bEditEnabled && Materials > 0 && ShouldAllowBuild(AlivePlayers, LightAlive, FullAlive);
    }

    bool ShouldReplaceDefensiveWall(bool bHadWall, bool bWallAlive, float Now, float NextRebuildAt, int32_t Materials, bool bConfigEnabled, bool bEditEnabled,
        int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive)
    {
        return bHadWall && !bWallAlive && Now >= NextRebuildAt
            && ShouldBuildDefensiveWall(Materials, bConfigEnabled, bEditEnabled, AlivePlayers, LightAlive, FullAlive);
    }

    bool ShouldMeleeJump(float Distance, bool bTargetVisible, float Now, float NextJumpAt, bool bConfigEnabled)
    {
        return bConfigEnabled && bTargetVisible && Distance >= 0.0f && Distance <= 350.0f && Now >= NextJumpAt;
    }

    bool ShouldCombatJump(float Distance, bool bTargetVisible, float Now, float NextJumpAt, bool bConfigEnabled)
    {
        return bConfigEnabled && bTargetVisible && Distance >= 0.0f && Distance <= 1800.0f && Now >= NextJumpAt;
    }

    bool CanAddRampFloor(const FCombatMemory& Memory, int32_t MaxFloors)
    {
        return Memory.RampFloors < FMath::Clamp(MaxFloors, 1, 3);
    }

    bool ShouldAllowBuild(int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive)
    {
        return BuildPhaseForAlive(AlivePlayers, LightAlive, FullAlive) != EBuildPhase::None;
    }

    bool ShouldStartBuildFight(int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive)
    {
        return BuildPhaseForAlive(AlivePlayers, LightAlive, FullAlive) != EBuildPhase::None;
    }

    bool ShouldSwapToSmg(const FCombatMemory& Memory, float Distance, float ShotgunRange, bool bHasShotgun, bool bHasSmg, float Now)
    {
        if (Distance > ShotgunRange || !bHasSmg)
        {
            return false;
        }
        if (!bHasShotgun)
        {
            return true;
        }
        if (Memory.bUsingSmg)
        {
            return true;
        }
        // One pump shot, then the SMG while the shotgun cycles.
        return Memory.LastDamagedAt >= 0.0f && Now >= Memory.NextComboSwapAt;
    }

    bool ShouldTakeEnemyBox(const FVector& SelfLocation, const FVector& EnemyLocation, float MaxDistance, bool bConfigEnabled)
    {
        if (!bConfigEnabled)
        {
            return false;
        }
        const float DX = EnemyLocation.X - SelfLocation.X;
        const float DY = EnemyLocation.Y - SelfLocation.Y;
        const float DZ = EnemyLocation.Z - SelfLocation.Z;
        return DX * DX + DY * DY + DZ * DZ <= MaxDistance * MaxDistance;
    }

    FVector BoxEditPoint(const FVector& EnemyLocation, const FVector& SelfLocation)
    {
        // Mid-height on the wall between the two, biased to the enemy's side.
        return FVector(EnemyLocation.X, EnemyLocation.Y, EnemyLocation.Z + 45.0f);
    }
}
