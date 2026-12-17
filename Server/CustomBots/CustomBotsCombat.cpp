#include "pch.h"

#include "CustomBots/CustomBotsCombat.h"

#include "CustomBots/CustomBotsBuildFight.h"
#include "Athena/FortPlayerPawnAthena.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Math/UnrealMathUtility.h"
#include "Pawns/FortPawn.h"

#include <cmath>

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

    void NoteDamaged(FCombatMemory& Memory, float Now)
    {
        Memory.LastDamagedAt = Now;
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
        return bConfigEnabled && bTargetVisible && Distance >= 0.0f && Distance <= 3000.0f && Now >= NextJumpAt;
    }

    float FirstShotDelay(float BaseDelaySeconds, float MaxReactionSeconds, bool bCustomBotsEnabled)
    {
        const float Base = std::isfinite(BaseDelaySeconds) ? FMath::Max(BaseDelaySeconds, 0.0f) : 0.0f;
        if (!bCustomBotsEnabled)
        {
            return Base;
        }
        const float Cap = std::isfinite(MaxReactionSeconds) ? FMath::Clamp(MaxReactionSeconds, 0.05f, 1.5f) : 0.50f;
        return FMath::Min(Base, Cap);
    }

    float CombatReactionDelay(float SightReactionSeconds, float DelayBeforeFirstShotSeconds, float MaxReactionSeconds, bool bCustomBotsEnabled)
    {
        const float Sight = std::isfinite(SightReactionSeconds) ? FMath::Max(SightReactionSeconds, 0.0f) : 0.0f;
        const float Shot = std::isfinite(DelayBeforeFirstShotSeconds) ? FMath::Max(DelayBeforeFirstShotSeconds, 0.0f) : 0.0f;
        const float Sum = Sight + Shot;
        return bCustomBotsEnabled ? FirstShotDelay(Sum, MaxReactionSeconds, true) : Sum;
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

    FAttackPlan ChooseAttackPlan(float Distance, float HeightDelta, bool bEnemyVisible, bool bHasCover, bool bShotgunRush, uint32_t Seed, int32_t Counter)
    {
        FAttackPlan Plan;
        uint32_t Hash = Seed * 2654435761u ^ (static_cast<uint32_t>(Counter + 1) * 40503u) ^ 0x9E3779B9u;
        Hash ^= Hash >> 16;
        Hash *= 0x7FEB352Du;
        Hash ^= Hash >> 15;
        const int32_t Roll = static_cast<int32_t>(Hash % 100u);
        Plan.Side = (Hash & 0x100u) ? 1 : -1;
        Plan.LateralOffset = 220.0f + static_cast<float>(Hash % 280u);
        const float SafeDistance = FMath::Max(Distance, 0.0f);
        if (!bEnemyVisible || bHasCover || HeightDelta > 120.0f)
        {
            // Covered or elevated enemy: come from the side or over the top, never straight through the cover.
            Plan.Approach = (Roll % 100 < 55) ? EAttackApproach::Overhead : EAttackApproach::Flank;
        }
        else if (bShotgunRush && SafeDistance <= 900.0f)
        {
            // Point-blank shotgun: mostly frontal, sometimes offset to keep the enemy's aim off balance.
            Plan.Approach = Roll < 65 ? EAttackApproach::Frontal : EAttackApproach::Flank;
        }
        else if (Roll < 35)
        {
            Plan.Approach = EAttackApproach::Frontal;
        }
        else if (Roll < 75)
        {
            Plan.Approach = EAttackApproach::Flank;
        }
        else
        {
            Plan.Approach = EAttackApproach::Overhead;
        }
        Plan.bUseRamp = Plan.Approach == EAttackApproach::Overhead;
        return Plan;
    }

    float ShotgunRushRange(float ShotgunRange, bool bEnemyVisible)
    {
        const float SafeRange = FMath::Clamp(ShotgunRange, 500.0f, 4000.0f);
        return bEnemyVisible ? FMath::Max(3000.0f, SafeRange * 2.5f) : 2000.0f;
    }

    bool ShouldShotgunRush(bool bEnemyPresent, bool bHasShotgun, float Distance, float ShotgunRange, bool bEnemyVisible, bool bEnabled)
    {
        return bEnabled && bEnemyPresent && bHasShotgun && Distance >= 0.0f && Distance <= ShotgunRushRange(ShotgunRange, bEnemyVisible);
    }

    bool ShouldCloseQuarterEdit(float Distance, bool bEnemyVisible, bool bLineOfSight, float Now, float NextEditAt, bool bConfigEnabled)
    {
        return bConfigEnabled && bEnemyVisible && Distance >= 0.0f && Distance <= 1200.0f && Now >= NextEditAt && (bLineOfSight || Distance <= 900.0f);
    }

    bool CanFireAtTarget(bool bLineOfSight, bool bAllyInLine, bool bBoxTake, bool bCustomBotsEnabled)
    {
        return !bAllyInLine && (!bCustomBotsEnabled || bLineOfSight || bBoxTake);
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

    EWeaponTier WeaponTierOf(EWeaponClass Class)
    {
        switch (Class)
        {
        case EWeaponClass::Shotgun: return EWeaponTier::Shotgun;
        case EWeaponClass::AssaultRifle:
        case EWeaponClass::Sniper: return EWeaponTier::Rifle;
        case EWeaponClass::SMG:
        case EWeaponClass::Pistol:
        case EWeaponClass::Launcher: return EWeaponTier::Pistol;
        default: return EWeaponTier::Pickaxe;
        }
    }

    int32_t WeaponPriorityRank(EWeaponClass Class)
    {
        switch (WeaponTierOf(Class))
        {
        case EWeaponTier::Shotgun: return 3;
        case EWeaponTier::Rifle: return 2;
        case EWeaponTier::Pistol: return 1;
        default: return 0;
        }
    }

    bool IsWeaponUpgrade(EWeaponClass HeldClass, uint8_t HeldRarity, EWeaponClass FoundClass, uint8_t FoundRarity)
    {
        const int32_t HeldRank = WeaponPriorityRank(HeldClass);
        const int32_t FoundRank = WeaponPriorityRank(FoundClass);
        if (FoundRank != HeldRank)
        {
            return FoundRank > HeldRank;
        }
        return FoundRarity > HeldRarity;
    }

    float WeaponLootPriority(EWeaponClass Class, uint8_t Rarity, bool bNeedsShotgunRush)
    {
        float Base = 1.0f;
        switch (WeaponTierOf(Class))
        {
        case EWeaponTier::Shotgun: Base = 0.40f; break;
        case EWeaponTier::Rifle: Base = 0.60f; break;
        case EWeaponTier::Pistol: Base = 0.80f; break;
        default: Base = 1.0f; break;
        }
        if (bNeedsShotgunRush && WeaponTierOf(Class) == EWeaponTier::Shotgun)
        {
            Base *= 0.75f;
        }
        return FMath::Clamp(Base - 0.07f * static_cast<float>(Rarity > 6 ? 6 : Rarity), 0.25f, 1.0f);
    }

    int32_t AmmoReserveTarget(EWeaponClass Class, bool bForHeldGun)
    {
        if (!bForHeldGun)
        {
            return 30;
        }
        switch (WeaponTierOf(Class))
        {
        case EWeaponTier::Shotgun: return 80;
        case EWeaponTier::Rifle: return 120;
        case EWeaponTier::Pistol: return 100;
        default: return 60;
        }
    }

    bool IsShotgunRushReady(bool bCarried, bool bLoaded, bool bInfiniteAmmo)
    {
        return bCarried && (bLoaded || bInfiniteAmmo);
    }

    float LootPickupPriority(bool bWeapon, EWeaponClass WeaponClass, uint8_t Rarity, bool bAmmo, bool bMaterial, bool bConsumable,
        bool bNeedsAmmo, bool bNeedsMaterials, bool bNeedsHeal, bool bNeedsShotgunRush)
    {
        if (bWeapon)
        {
            return WeaponLootPriority(WeaponClass, Rarity, bNeedsShotgunRush);
        }
        if (bAmmo)
        {
            return bNeedsAmmo ? 0.35f : 0.95f;
        }
        if (bMaterial)
        {
            return bNeedsMaterials ? 0.30f : 0.90f;
        }
        if (bConsumable)
        {
            return bNeedsHeal ? 0.45f : 0.85f;
        }
        return 1.0f;
    }
}
