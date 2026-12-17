#include "pch.h"

#include "CustomBots/CustomBotsCombat.h"

#include "CustomBots/CustomBotsBuildFight.h"
#include "Athena/FortPlayerPawnAthena.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Math/UnrealMathUtility.h"
#include "Pawns/FortPawn.h"

#include <cmath>
#include <string>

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
        if (!bConfigEnabled || MaxDistance < 0.0f)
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

    EWeaponClass WeaponClassFromName(const wchar_t* Name, int32_t Pellets)
    {
        if (!Name)
        {
            return Pellets > 1 ? EWeaponClass::Shotgun : EWeaponClass::Other;
        }
        const std::wstring Text(Name);
        const auto Has = [&Text](const wchar_t* Token) { return Text.find(Token) != std::wstring::npos; };
        if (Has(L"Shotgun") || Pellets > 1)
        {
            return EWeaponClass::Shotgun;
        }
        if (Has(L"Sniper"))
        {
            return EWeaponClass::Sniper;
        }
        if (Has(L"Assault"))
        {
            return EWeaponClass::AssaultRifle;
        }
        if (Has(L"Pistol_AutoHeavy") || Has(L"Pistol_Scavenger") || Has(L"SMG"))
        {
            return EWeaponClass::SMG;
        }
        if (Has(L"Pistol"))
        {
            return EWeaponClass::Pistol;
        }
        if (Has(L"Launcher"))
        {
            return EWeaponClass::Launcher;
        }
        return EWeaponClass::Other;
    }

    FWeaponRangeBand WeaponRangeBand(EWeaponClass WeaponClass)
    {
        switch (WeaponClass)
        {
        case EWeaponClass::Pistol: return { 800.0f, 2200.0f, 4000.0f, 0.0f };
        case EWeaponClass::SMG: return { 1000.0f, 1800.0f, 3200.0f, 0.0f };
        case EWeaponClass::AssaultRifle: return { 2500.0f, 4500.0f, 8000.0f, 0.0f };
        case EWeaponClass::Shotgun: return { 700.0f, 800.0f, 1400.0f, 0.0f };
        case EWeaponClass::Sniper: return { 5500.0f, 6000.0f, 22000.0f, 2000.0f };
        case EWeaponClass::Launcher: return { 2500.0f, 4500.0f, 7000.0f, 600.0f };
        default: return { 2500.0f, 4000.0f, 7000.0f, 0.0f };
        }
    }

    FWeaponRangeBand ClampWeaponRangeBand(EWeaponClass WeaponClass, float Ideal, float TargetingIdeal, float Max)
    {
        const FWeaponRangeBand Band = WeaponRangeBand(WeaponClass);
        FWeaponRangeBand Out;
        Out.KeepAway = Band.KeepAway;
        Out.Ideal = Ideal > 0.0f && std::isfinite(Ideal) ? FMath::Clamp(Ideal, 200.0f, Band.Ideal) : Band.Ideal;
        Out.TargetingIdeal = TargetingIdeal > 0.0f && std::isfinite(TargetingIdeal) ? FMath::Clamp(TargetingIdeal, Out.Ideal, Band.TargetingIdeal) : Band.TargetingIdeal;
        const float Floor = FMath::Max(Out.Ideal, Out.TargetingIdeal);
        Out.Max = Max > 0.0f && std::isfinite(Max) ? FMath::Clamp(Max, Floor, Band.Max) : Band.Max;
        return Out;
    }

    float ClampSpreadHalfAngle(float HalfAngleDegrees)
    {
        if (!std::isfinite(HalfAngleDegrees))
        {
            return 1.5f;
        }
        return FMath::Clamp(HalfAngleDegrees, 0.02f, 12.0f);
    }

    float FallbackSpreadHalfAngle(EWeaponClass WeaponClass, bool bTargeting, bool bStandingStill, bool bInAir)
    {
        struct FBaseAngles
        {
            float Hip;
            float Ads;
        };
        FBaseAngles Base;
        switch (WeaponClass)
        {
        case EWeaponClass::Pistol: Base = { 1.2f, 0.5f }; break;
        case EWeaponClass::SMG: Base = { 1.8f, 0.9f }; break;
        case EWeaponClass::AssaultRifle: Base = { 1.3f, 0.55f }; break;
        case EWeaponClass::Shotgun: Base = { 4.5f, 3.2f }; break;
        case EWeaponClass::Sniper: Base = { 0.35f, 0.08f }; break;
        case EWeaponClass::Launcher: Base = { 0.9f, 0.45f }; break;
        default: Base = { 1.6f, 0.8f }; break;
        }
        float HalfAngle = bTargeting ? Base.Ads : Base.Hip;
        if (bStandingStill)
        {
            HalfAngle *= 0.65f;
        }
        if (bInAir)
        {
            HalfAngle *= 1.6f;
        }
        return ClampSpreadHalfAngle(HalfAngle);
    }

    FTargetAimError TargetMotionAimError(EWeaponClass WeaponClass, float TargetVelocitySide, float TargetVelocityZ, bool bTargetInAir, float Distance, bool bTargeting)
    {
        const float SideSpeed = FMath::Abs(std::isfinite(TargetVelocitySide) ? TargetVelocitySide : 0.0f);
        const float VerticalSpeed = FMath::Abs(std::isfinite(TargetVelocityZ) ? TargetVelocityZ : 0.0f);
        if (SideSpeed < 1.0f && VerticalSpeed < 1.0f && !bTargetInAir)
        {
            return {};
        }
        float ClassFactor = 1.0f;
        switch (WeaponClass)
        {
        case EWeaponClass::Shotgun: ClassFactor = 0.8f; break;
        case EWeaponClass::Sniper: ClassFactor = 0.6f; break;
        case EWeaponClass::Launcher: ClassFactor = 1.2f; break;
        case EWeaponClass::SMG: ClassFactor = 1.1f; break;
        case EWeaponClass::AssaultRifle: ClassFactor = 0.9f; break;
        default: break;
        }
        const float ValidDistance = std::isfinite(Distance) ? FMath::Max(Distance, 0.0f) : 0.0f;
        const float DistanceFactor = 0.7f + FMath::Clamp(ValidDistance / 8000.0f, 0.0f, 1.0f) * 0.6f;
        const float AdsFactor = bTargeting ? 0.75f : 1.0f;
        const float Scale = ClassFactor * DistanceFactor * AdsFactor;
        const float Side = (SideSpeed * 0.11f + (bTargetInAir ? 60.0f : 0.0f)) * Scale;
        const float Vertical = (VerticalSpeed * 0.08f + (bTargetInAir ? 80.0f : 0.0f)) * Scale;
        return { FMath::Clamp(Side, 0.0f, 260.0f), FMath::Clamp(Vertical, 0.0f, 200.0f) };
    }

    float KeepAwayDistance(EWeaponClass WeaponClass, bool bHasVisualLineOfSight)
    {
        if (!bHasVisualLineOfSight)
        {
            return 0.0f;
        }
        return WeaponRangeBand(WeaponClass).KeepAway;
    }
}
