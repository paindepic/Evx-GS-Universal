#include "pch.h"

#include "CustomBots/CustomBotsSurvival.h"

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

    bool ShouldRotateToStorm(const FVector& Location, const FVector& SafeCenter, float SafeRadius, bool bInStorm, float SecondsToShrink, float ReserveSeconds)
    {
        if (bInStorm)
        {
            return true;
        }
        const float DX = Location.X - SafeCenter.X;
        const float DY = Location.Y - SafeCenter.Y;
        const bool bOutside = DX * DX + DY * DY > SafeRadius * SafeRadius;
        return bOutside && SecondsToShrink >= 0.0f && SecondsToShrink <= ReserveSeconds;
    }

    bool ShouldBuildEndgameTarp(int32_t StormPhase, float Health, bool bBeingShot, bool bNeedsRotation, bool bConfigEnabled, int32_t MinPhase)
    {
        return bConfigEnabled && StormPhase >= MinPhase && !bNeedsRotation && (Health < 60.0f || bBeingShot);
    }

    EVehicleKind ChooseVehicleKind(float DistanceToSafeZone, bool bOnWater, bool bHasQuadcrasher, bool bHasHoverboard, bool bHasMobileBubble, bool bHasMotorboat, float MinDistance)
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
