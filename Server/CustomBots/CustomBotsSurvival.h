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

    // True when the bot must leave for the next circle now: in the storm, or outside the next circle with the run to
    // its buffered edge (at RunSpeed) plus ReserveSeconds no longer fitting before the shrink finishes.
    bool ShouldRotateToNextCircle(const FVector& Location, const FVector& NextCenter, float NextRadius, float SecondsToShrink,
        float RunSpeed, float Buffer, bool bInStorm, bool bHasNextZone, float ReserveSeconds);

    // Storm priority over combat: while rotating, only a visible enemy in contact, outside the storm, while the bot is
    // not losing the exchange, is fought; in the storm or late on the zone the bot runs for the circle instead.
    bool ShouldFightDuringRotation(bool bNeedsRotation, bool bInStorm, bool bLateOnZone, bool bEnemyInStorm, bool bEnemyVisible,
        float EnemyDistance, float SelfHealth, float SelfShield, float EnemyHealth, float EnemyShield, float ContactDistance);

    // A hurt bot that is still inside the safe zone takes a heal before setting off for the next circle.
    bool ShouldHealBeforeRotation(bool bInStorm, float Health, float Shield, bool bHasHealItem, float HealthThreshold);

    // Final circles: small next circle or few players left.
    bool IsEndgameCircle(float NextRadius, bool bHasNextZone, int32_t AlivePlayers);

    // Squad spacing shrinks in the final circle so the duo stays together.
    float EffectiveRegroupRadius(bool bEndgameCircle, float ConfiguredRadius);

    // True when an idle bot in the final circle holds its spot (scans angles) instead of wandering in circles.
    bool ShouldHoldEndgamePosition(bool bEndgameCircle, bool bInStorm, bool bNeedsRotation);

    // Deterministic final-circle hold point: a bot already inside the inner half keeps its cover; otherwise it walks to
    // its own spread spot inside the circle (seed and bot index choose the angle).
    FVector EndgameHoldPosition(const FVector& Center, float Radius, const FVector& Location, uint32_t Seed, int32_t BotIndex, bool bHasZone);

    // Watchful sweep around BaseYaw while holding a final-circle spot (degrees).
    float EndgameLookYaw(float Now, float BaseYaw, uint32_t Seed, int32_t BotIndex);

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

    // Endgame defensive build: the tarp rules, or an enemy visible inside the small circle, with materials, never while
    // rotating.
    bool ShouldBuildEndgameDefense(bool bEndgameCircle, int32_t StormPhase, float Health, bool bBeingShot, bool bEnemyVisible,
        float EnemyDistance, bool bNeedsRotation, bool bConfigEnabled, int32_t MinPhase, int32_t Materials, float DefendDistance);

    // Vehicle for a long rotation (> VehicleMinDistance, 200 m by default).
    EVehicleKind ChooseVehicleKind(float DistanceToSafeZone, bool bOnWater, bool bHasQuadcrasher, bool bHasHoverboard, bool bHasMobileBubble, bool bHasMotorboat, bool bHasCar, float MinDistance);

    // A vehicle with no 200 uu progress for 2 s (StuckSeconds) is left for walking.
    bool ShouldAbandonStuckVehicle(float SecondsWithoutProgress, float MovedDistance, float StuckSeconds, float MinProgress);

    // True when the ground beside a vehicle is close enough to place the pawn on (never under deep water or a pit).
    bool IsSafeVehicleExitGround(float HeightDelta, float MaxDrop);

    // Water surface (a missing ground trace or a deep ground drop): chooses the Motorboat branch.
    bool IsWaterContext(bool bHasGround, float GroundDrop, float DryGroundDrop);

    // Loot sharing with a safe teammate: amount of ammo or one heal item the giver can drop without going under
    // its own reserve.
    int32_t ShareAmmoCount(int32_t MyHeld, int32_t MyReserveTarget, int32_t MateHeld, bool bMateHasWeapon, bool bSafe);
    int32_t ShareHealCount(int32_t MyCount, bool bMateNeedsHeal, bool bSafe);

    // Tactical utility item by situation, highest value first. Executed by CustomBotsUtilityTick (doc 04, section 5).
    EUtilityKind ChooseUtility(bool bNeedsRotation, bool bNeedsEscape, bool bEnemyNearby, bool bEnemyIsPlayer, bool bTeamFight,
        bool bHasRift, bool bHasShieldBubble, bool bHasGrappler, bool bHasLaunchPad, bool bHasBoogieBomb);

    // Trap placement: enabled, a trap carried and an enemy inside the placement distance.
    bool ShouldPlaceTrap(float DistanceToEnemy, bool bHasTrap, float TrapPlaceDistance, bool bConfigEnabled);

    // Trap kind from the trap blueprint class name ("Trap_Floor_...", "Trap_Wall_...", "Trap_Ceiling_..."),
    // case-insensitive; None when the class is not a known floor, wall or ceiling trap.
    ETrapKind TrapKindOf(const wchar_t* ClassName);
}
