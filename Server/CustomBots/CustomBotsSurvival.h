#pragma once

#include <cstdint>

#include "Math/Vector.h"

// Critical retreat, healing order, storm rotation, vehicles, utilities and traps
// (docs/custom-bots/04_SURVIVAL_VEHICLES_AND_ITEMS.md).
namespace CustomBots
{
    enum class EHealItem : uint8_t
    {
        None = 0,
        Bandage,
        Medkit,
        SmallShield,
        ShieldPotion,
        ChugJug
    };

    enum class EVehicleKind : uint8_t
    {
        None = 0,
        Quadcrasher,
        Hoverboard,
        MobileBubble,
        Motorboat
    };

    enum class EUtilityKind : uint8_t
    {
        None = 0,
        RiftToGo,
        ShieldBubble,
        Grappler,
        LaunchPad,
        BoogieBomb
    };

    // Healing under cover, in strict order: Medkit (health below the medkit
    // threshold), Bandage (health below the bandage threshold), Small Shield then
    // Shield Potion (shield below the shield threshold), then the Chug Jug when
    // both health and shield are low.
    EHealItem ChooseHealItem(float Health, float Shield, int32_t Bandages, int32_t Medkits, int32_t SmallShields, int32_t ShieldPotions, int32_t ChugJugs,
        float BandageThreshold, float MedkitThreshold, float ShieldThreshold);

    // True when the bot should run for the next circle rather than fight or loot:
    // in the storm, or outside the next zone with the shrink closer than ReserveSeconds.
    bool ShouldRotateToStorm(const FVector& Location, const FVector& SafeCenter, float SafeRadius, bool bInStorm, float SecondsToShrink, float ReserveSeconds);

    // Low tunnel ("Endgame Tarp") in the final circles: phase >= min phase, low
    // health or being shot, no need to rotate yet.
    bool ShouldBuildEndgameTarp(int32_t StormPhase, float Health, bool bBeingShot, bool bNeedsRotation, bool bConfigEnabled, int32_t MinPhase);

    // Vehicle for a long rotation (> VehicleMinDistance, 200 m by default).
    EVehicleKind ChooseVehicleKind(float DistanceToSafeZone, bool bOnWater, bool bHasQuadcrasher, bool bHasHoverboard, bool bHasMobileBubble, bool bHasMotorboat, float MinDistance);

    // Tactical utility item by situation, highest value first. Decision helper only: the brain's bot inventory carries
    // weapons, ammo, healing consumables and materials (the optional AFortInventory is a spectator HUD mirror); utility
    // gadgets need a gadget ability set and traps need AFortDecoTool with a player controller (doc 04, section 5).
    EUtilityKind ChooseUtility(bool bNeedsRotation, bool bNeedsEscape, bool bEnemyNearby, bool bEnemyIsPlayer, bool bTeamFight,
        bool bHasRift, bool bHasShieldBubble, bool bHasGrappler, bool bHasLaunchPad, bool bHasBoogieBomb);
}
