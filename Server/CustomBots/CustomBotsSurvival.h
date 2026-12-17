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
        Motorboat,
        Car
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

    enum class ETrapKind : uint8_t
    {
        None = 0,
        Floor,
        Wall,
        Ceiling
    };

    // After some eliminations (every second kill), a bot that has shield items and shield under MaxShield takes a
    // shield item once it is out of combat.
    bool ShouldShieldAfterKill(int32_t Kills, bool bHasShieldItem, float Shield, float MaxShield);

    // The shield item to use after a kill: a small shield under 50 shield when carried, else a shield potion under 100.
    EHealItem ChooseShieldAfterKill(float Shield, int32_t SmallShields, int32_t ShieldPotions);

    // Healing under cover, in strict order: Medkit (health below the medkit
    // threshold), Bandage (health below the bandage threshold), Small Shield then
    // Shield Potion (shield below the shield threshold), then the Chug Jug when
    // both health and shield are low.
    EHealItem ChooseHealItem(float Health, float Shield, int32_t Bandages, int32_t Medkits, int32_t SmallShields, int32_t ShieldPotions, int32_t ChugJugs,
        float BandageThreshold, float MedkitThreshold, float ShieldThreshold);

    // Canonical use time (seconds) of a healing item kind when the build's ability has no TriggerDuration:
    // mini shield 2 s, bandage 4 s, medkit 10 s, shield potion 5 s, Chug Jug 15 s.
    float HealUseTimeFor(EHealItem Item);

    // True when a bot carrying a healing item should leave the fight to heal: health at or under
    // HealthThreshold (about 40 HP), or shield at or under ShieldThreshold (0 = no shield).
    bool ShouldRetreatForHeal(float Health, float Shield, bool bHasHealItem, float HealthThreshold, float ShieldThreshold);

    // True when the bot should run for the next circle rather than fight or loot:
    // in the storm, or outside the next zone with the shrink closer than ReserveSeconds.
    bool ShouldRotateToStorm(const FVector& Location, const FVector& SafeCenter, float SafeRadius, bool bInStorm, float SecondsToShrink, float ReserveSeconds);

    // True when a bot that must rotate fights instead of running: only an enemy already in contact
    // (visible and within ContactDistance) is fought.
    bool ShouldFightInStorm(bool bNeedsRotation, bool bEnemyVisible, float EnemyDistance, float ContactDistance);

    // True when two unarmed bots are close enough to fight with their pickaxes.
    bool ShouldEngageUnarmedDuel(bool bSelfArmed, bool bOtherArmed, float Distance, float MaxDistance);

    // True when no standing enemy is inside SafeDistance of the bot that wants to revive.
    bool IsReviveSafeFromEnemies(float NearestEnemyDistance, float SafeDistance);

    // A downed enemy is given grace seconds before being finished: longer when a standing
    // squadmate is within ReviveRange, none when no squadmate can reach it.
    bool ShouldDeferDowned(float Elapsed, float NearestMateDistance, float ReviveRange, float NoReviverRange, float Grace, float ReviveGrace);

    // Low tunnel ("Endgame Tarp") in the final circles: phase >= min phase, low
    // health or being shot, no need to rotate yet.
    bool ShouldBuildEndgameTarp(int32_t StormPhase, float Health, bool bBeingShot, bool bNeedsRotation, bool bConfigEnabled, int32_t MinPhase);

    // Vehicle for a long rotation (> VehicleMinDistance, 200 m by default).
    EVehicleKind ChooseVehicleKind(float DistanceToSafeZone, bool bOnWater, bool bHasQuadcrasher, bool bHasHoverboard, bool bHasMobileBubble, bool bHasMotorboat, bool bHasCar, float MinDistance);

    // Tactical utility item by situation, highest value first. Executed by CustomBotsUtilityTick (doc 04, section 5).
    EUtilityKind ChooseUtility(bool bNeedsRotation, bool bNeedsEscape, bool bEnemyNearby, bool bEnemyIsPlayer, bool bTeamFight,
        bool bHasRift, bool bHasShieldBubble, bool bHasGrappler, bool bHasLaunchPad, bool bHasBoogieBomb);

    // Trap placement: enabled, a trap carried and an enemy inside the placement distance.
    bool ShouldPlaceTrap(float DistanceToEnemy, bool bHasTrap, float TrapPlaceDistance, bool bConfigEnabled);

    // Trap kind from the trap blueprint class name ("Trap_Floor_...", "Trap_Wall_...", "Trap_Ceiling_..."),
    // case-insensitive; None when the class is not a known floor, wall or ceiling trap.
    ETrapKind TrapKindOf(const wchar_t* ClassName);
}
