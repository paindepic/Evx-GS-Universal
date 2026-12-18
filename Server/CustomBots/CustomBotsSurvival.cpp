#include "pch.h"

#include "CustomBots/CustomBotsSurvival.h"

#include <cmath>

namespace CustomBots
{
    bool ShouldShieldAfterKill(int32_t Kills, bool bHasShieldItem, float Shield, float MaxShield)
    {
        return bHasShieldItem && Kills > 0 && Kills % 2 == 0 && Shield < MaxShield;
    }

    EHealItem ChooseShieldAfterKill(float Shield, int32_t SmallShields, int32_t ShieldPotions)
    {
        if (Shield < 50.0f && SmallShields > 0)
        {
            return EHealItem::SmallShield;
        }
        if (Shield < 100.0f && ShieldPotions > 0)
        {
            return EHealItem::ShieldPotion;
        }
        return EHealItem::None;
    }

    EHealItem ChooseHealItem(float Health, float Shield, int32_t Bandages, int32_t Medkits, int32_t SmallShields, int32_t ShieldPotions, int32_t ChugJugs,
        float BandageThreshold, float MedkitThreshold, float ShieldThreshold)
    {
        if (Health <= 0.0f)
        {
            return EHealItem::None;
        }
        // Critical health first, then shields, then a full Chug Jug.
        if (Health < MedkitThreshold && Medkits > 0)
        {
            return EHealItem::Medkit;
        }
        if (Health < BandageThreshold && Bandages > 0)
        {
            return EHealItem::Bandage;
        }
        if (Shield < ShieldThreshold && SmallShields > 0)
        {
            return EHealItem::SmallShield;
        }
        if (Shield < ShieldThreshold && ShieldPotions > 0)
        {
            return EHealItem::ShieldPotion;
        }
        if (Health < BandageThreshold && Shield < ShieldThreshold && ChugJugs > 0)
        {
            return EHealItem::ChugJug;
        }
        return EHealItem::None;
    }

    float HealUseTimeFor(EHealItem Item)
    {
        switch (Item)
        {
        case EHealItem::Bandage: return 4.0f;
        case EHealItem::Medkit: return 10.0f;
        case EHealItem::SmallShield: return 2.0f;
        case EHealItem::ShieldPotion: return 5.0f;
        case EHealItem::ChugJug: return 15.0f;
        default: return 0.0f;
        }
    }

    bool ShouldRetreatForHeal(float Health, float Shield, bool bHasHealItem, float HealthThreshold, float ShieldThreshold)
    {
        return bHasHealItem && Health > 0.0f && (Health <= HealthThreshold || Shield <= ShieldThreshold);
    }

    bool ShouldRotateToNextCircle(const FVector& Location, const FVector& NextCenter, float NextRadius, float SecondsToShrink,
        float RunSpeed, float Buffer, bool bInStorm, bool bHasNextZone, float ReserveSeconds)
    {
        if (bInStorm)
        {
            return true;
        }
        if (!bHasNextZone || NextRadius <= 0.0f)
        {
            return false;
        }
        const float SafeRadius = NextRadius > Buffer ? NextRadius - Buffer : 0.0f;
        const float DX = Location.X - NextCenter.X;
        const float DY = Location.Y - NextCenter.Y;
        const float Distance = std::sqrt(DX * DX + DY * DY);
        if (Distance <= SafeRadius)
        {
            return false;
        }
        if (SecondsToShrink < 0.0f)
        {
            // Shrink time unknown: leave now rather than be caught outside.
            return true;
        }
        const float Speed = RunSpeed > 50.0f ? RunSpeed : 50.0f;
        const float Travel = (Distance - SafeRadius) / Speed + ReserveSeconds;
        return Travel >= SecondsToShrink;
    }

    bool ShouldFightDuringRotation(bool bNeedsRotation, bool bInStorm, bool bLateOnZone, bool bEnemyInStorm, bool bEnemyVisible,
        float EnemyDistance, float SelfHealth, float SelfShield, float EnemyHealth, float EnemyShield, float ContactDistance)
    {
        if (!bNeedsRotation || !bEnemyVisible || bInStorm || bLateOnZone || bEnemyInStorm)
        {
            return false;
        }
        if (EnemyDistance < 0.0f || EnemyDistance > ContactDistance || EnemyHealth <= 0.0f)
        {
            return false;
        }
        return SelfHealth + SelfShield >= EnemyHealth + EnemyShield;
    }

    bool ShouldHealBeforeRotation(bool bInStorm, float Health, float Shield, bool bHasHealItem, float HealthThreshold)
    {
        return !bInStorm && bHasHealItem && Health > 0.0f && (Health <= HealthThreshold || Shield <= 20.0f);
    }

    bool IsEndgameCircle(float NextRadius, bool bHasNextZone, int32_t AlivePlayers)
    {
        if (AlivePlayers > 0 && AlivePlayers <= 10)
        {
            return true;
        }
        return bHasNextZone && NextRadius > 0.0f && NextRadius <= 4500.0f;
    }

    float EffectiveRegroupRadius(bool bEndgameCircle, float ConfiguredRadius)
    {
        const float Clamped = ConfiguredRadius < 500.0f ? 500.0f : ConfiguredRadius > 10000.0f ? 10000.0f : ConfiguredRadius;
        return bEndgameCircle ? (Clamped < 1400.0f ? Clamped : 1400.0f) : Clamped;
    }

    bool ShouldHoldEndgamePosition(bool bEndgameCircle, bool bInStorm, bool bNeedsRotation)
    {
        return bEndgameCircle && !bInStorm && !bNeedsRotation;
    }

    FVector EndgameHoldPosition(const FVector& Center, float Radius, const FVector& Location, uint32_t Seed, int32_t BotIndex, bool bHasZone)
    {
        if (!bHasZone || Radius <= 0.0f)
        {
            return Location;
        }
        const float DX = Location.X - Center.X;
        const float DY = Location.Y - Center.Y;
        if (DX * DX + DY * DY <= Radius * Radius * 0.25f)
        {
            return Location;
        }
        uint32_t Hash = Seed ^ (static_cast<uint32_t>(BotIndex) * 2654435761u);
        Hash ^= Hash >> 16;
        Hash *= 2246822519u;
        Hash ^= Hash >> 13;
        const float Angle = static_cast<float>(Hash & 0xFFFFu) * (6.2831853f / 65536.0f);
        const float Fraction = 0.25f + static_cast<float>((Hash >> 16) & 0xFFu) * (0.15f / 255.0f);
        return FVector(Center.X + std::cos(Angle) * Radius * Fraction, Center.Y + std::sin(Angle) * Radius * Fraction, Location.Z);
    }

    float EndgameLookYaw(float Now, float BaseYaw, uint32_t Seed, int32_t BotIndex)
    {
        const float Phase = static_cast<float>((Seed + static_cast<uint32_t>(BotIndex) * 37u) % 360u) * (3.14159265f / 180.0f);
        return BaseYaw + std::sin(Now * 0.55f + Phase) * 70.0f;
    }

    bool ShouldEngageUnarmedDuel(bool bSelfArmed, bool bOtherArmed, float Distance, float MaxDistance)
    {
        return !bSelfArmed && !bOtherArmed && Distance >= 0.0f && Distance <= MaxDistance;
    }

    bool IsReviveSafeFromEnemies(float NearestEnemyDistance, float SafeDistance)
    {
        return NearestEnemyDistance < 0.0f || NearestEnemyDistance >= SafeDistance;
    }

    bool ShouldDeferDowned(float Elapsed, float NearestMateDistance, float ReviveRange, float NoReviverRange, float Grace, float ReviveGrace)
    {
        if (NearestMateDistance >= NoReviverRange)
        {
            return false;
        }
        const float Hold = NearestMateDistance <= ReviveRange ? ReviveGrace : Grace;
        return Elapsed < Hold;
    }

    bool ShouldBuildEndgameTarp(int32_t StormPhase, float Health, bool bBeingShot, bool bNeedsRotation, bool bConfigEnabled, int32_t MinPhase)
    {
        return bConfigEnabled && StormPhase >= MinPhase && !bNeedsRotation && (Health < 60.0f || bBeingShot);
    }

    bool ShouldBuildEndgameDefense(bool bEndgameCircle, int32_t StormPhase, float Health, bool bBeingShot, bool bEnemyVisible,
        float EnemyDistance, bool bNeedsRotation, bool bConfigEnabled, int32_t MinPhase, int32_t Materials, float DefendDistance)
    {
        if (!bConfigEnabled || bNeedsRotation || Materials <= 0)
        {
            return false;
        }
        if (ShouldBuildEndgameTarp(StormPhase, Health, bBeingShot, bNeedsRotation, bConfigEnabled, MinPhase))
        {
            return true;
        }
        return bEndgameCircle && bEnemyVisible && EnemyDistance >= 0.0f && EnemyDistance <= DefendDistance;
    }

    EVehicleKind ChooseVehicleKind(float DistanceToSafeZone, bool bOnWater, bool bHasQuadcrasher, bool bHasHoverboard, bool bHasMobileBubble, bool bHasMotorboat, bool bHasCar, float MinDistance)
    {
        if (DistanceToSafeZone <= MinDistance)
        {
            return EVehicleKind::None;
        }
        if (bOnWater)
        {
            return bHasMotorboat ? EVehicleKind::Motorboat : EVehicleKind::None;
        }
        if (bHasQuadcrasher)
        {
            return EVehicleKind::Quadcrasher;
        }
        // Chapter 2 Season 3/4 cars: Antelope, Goat, SimpleCar and WaterJackal.
        if (bHasCar)
        {
            return EVehicleKind::Car;
        }
        if (bHasHoverboard)
        {
            return EVehicleKind::Hoverboard;
        }
        if (bHasMobileBubble)
        {
            return EVehicleKind::MobileBubble;
        }
        return EVehicleKind::None;
    }

    bool ShouldAbandonStuckVehicle(float SecondsWithoutProgress, float MovedDistance, float StuckSeconds, float MinProgress)
    {
        const float Limit = StuckSeconds > 0.0f ? StuckSeconds : 2.0f;
        return SecondsWithoutProgress >= Limit && MovedDistance < MinProgress;
    }

    bool IsSafeVehicleExitGround(float HeightDelta, float MaxDrop)
    {
        return HeightDelta >= -MaxDrop && HeightDelta <= MaxDrop;
    }

    bool IsWaterContext(bool bHasGround, float GroundDrop, float DryGroundDrop)
    {
        return !bHasGround || GroundDrop > DryGroundDrop;
    }

    int32_t ShareAmmoCount(int32_t MyHeld, int32_t MyReserveTarget, int32_t MateHeld, bool bMateHasWeapon, bool bSafe)
    {
        if (!bSafe || !bMateHasWeapon)
        {
            return 0;
        }
        const int32_t MateGoal = MyReserveTarget > 0 ? MyReserveTarget / 2 : 40;
        const int32_t Excess = MyHeld - MyReserveTarget;
        const int32_t Needed = MateGoal - MateHeld;
        return Excess > 0 && Needed > 0 ? (Excess < Needed ? Excess : Needed) : 0;
    }

    int32_t ShareHealCount(int32_t MyCount, bool bMateNeedsHeal, bool bSafe)
    {
        return bSafe && bMateNeedsHeal && MyCount > 1 ? 1 : 0;
    }

    EUtilityKind ChooseUtility(bool bNeedsRotation, bool bNeedsEscape, bool bEnemyNearby, bool bEnemyIsPlayer, bool bTeamFight,
        bool bHasRift, bool bHasShieldBubble, bool bHasGrappler, bool bHasLaunchPad, bool bHasBoogieBomb)
    {
        if (bNeedsRotation && bHasRift)
        {
            return EUtilityKind::RiftToGo;
        }
        if (bTeamFight && bHasShieldBubble)
        {
            return EUtilityKind::ShieldBubble;
        }
        if (bEnemyNearby && bEnemyIsPlayer && bHasBoogieBomb)
        {
            return EUtilityKind::BoogieBomb;
        }
        if (bNeedsEscape && bHasLaunchPad)
        {
            return EUtilityKind::LaunchPad;
        }
        if (bEnemyNearby && bHasGrappler)
        {
            return EUtilityKind::Grappler;
        }
        return EUtilityKind::None;
    }

    bool ShouldPlaceTrap(float DistanceToEnemy, bool bHasTrap, float TrapPlaceDistance, bool bConfigEnabled)
    {
        const float Range = TrapPlaceDistance < 100.0f ? 100.0f : TrapPlaceDistance;
        return bConfigEnabled && bHasTrap && DistanceToEnemy >= 0.0f && DistanceToEnemy <= Range;
    }

    static wchar_t LowerAscii(wchar_t Character)
    {
        return Character >= L'A' && Character <= L'Z' ? static_cast<wchar_t>(Character - L'A' + L'a') : Character;
    }

    static bool ContainsNoCase(const wchar_t* Text, const wchar_t* Needle)
    {
        if (!Text || !Needle || !*Needle)
        {
            return false;
        }
        for (const wchar_t* Start = Text; *Start; ++Start)
        {
            const wchar_t* Left = Start;
            const wchar_t* Right = Needle;
            while (*Left && *Right && LowerAscii(*Left) == LowerAscii(*Right))
            {
                ++Left;
                ++Right;
            }
            if (!*Right)
            {
                return true;
            }
        }
        return false;
    }

    ETrapKind TrapKindOf(const wchar_t* ClassName)
    {
        if (ContainsNoCase(ClassName, L"wall"))
        {
            return ETrapKind::Wall;
        }
        if (ContainsNoCase(ClassName, L"ceiling"))
        {
            return ETrapKind::Ceiling;
        }
        if (ContainsNoCase(ClassName, L"floor"))
        {
            return ETrapKind::Floor;
        }
        return ETrapKind::None;
    }
}
