#pragma once

#include <cstdint>

#include "CustomBots/CustomBotsTypes.h"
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

    // Trap kind from the trap blueprint class name ("Trap_Floor_...", "Trap_Wall_...", "Trap_Ceiling_..."),
    // case-insensitive; None when the class is not a known floor, wall or ceiling trap.
    ETrapKind TrapKindOf(const wchar_t* ClassName);

    // --- Pass 4: season gameplay (v2.4.0) ---

    enum class ESeason : uint8_t
    {
        Unknown = 0,
        Syndicate,  // 10.40 (Chapter 1 / Syndicate)
        Phoebe,     // 12.41 (Chapter 2 Season 2)
        Apollo,     // 13.40 (Chapter 2 Season 3)
        Marvel      // 14.60 / 14.30 (Chapter 2 Season 4)
    };

    // The season of a targeted build from its major version (10, 12, 13, 14); Unknown otherwise.
    ESeason SeasonOfBuild(int32_t MajorVersion);
    const wchar_t* SeasonName(ESeason Season);

    // How many units of Objective (eliminations, damage, pickups, chests, storm survivals, named POIs) the bot's
    // objective needs. None returns 0.
    int32_t SeasonObjectiveTarget(ESeason Season, ESeasonObjective Objective);

    // Deterministic objective for one bot (Seed and BotIndex), weighted by season: all six objectives are possible
    // on every build, each season shifts the mix (Phoebe chests/pickups, Apollo POIs, Marvel kills/damage).
    ESeasonObjective ChooseSeasonObjective(ESeason Season, uint32_t Seed, int32_t BotIndex);

    struct FSeasonObjectiveState
    {
        ESeasonObjective Objective = ESeasonObjective::None;
        int32_t Progress = 0;
        int32_t Target = 0;
        bool bComplete = false;
    };

    // Adds Amount (clamped at 0) to the state's progress and marks it complete at Target.
    void AdvanceSeasonObjective(FSeasonObjectiveState& State, int32_t Amount);
    // Sets the progress from an observed counter (never goes backwards) and marks the objective complete at Target.
    void SetSeasonObjectiveProgress(FSeasonObjectiveState& State, int32_t Progress);
    bool IsSeasonObjectiveComplete(const FSeasonObjectiveState& State);

    // Loot pickup category order: Weapon > Ammo > Heal > Shield > Material > Season item. The first matching flag
    // wins. SeasonLootPriority is the lower-is-better distance multiplier (needed items first, +0.20 when not needed).
    enum class ELootCategory : uint8_t
    {
        None = 0,
        Weapon,
        Ammo,
        Heal,
        Shield,
        Material,
        SeasonItem,
        Count
    };
    ELootCategory ClassifyLootCategory(bool bWeapon, bool bAmmo, bool bHeal, bool bShield, bool bMaterial, bool bSeasonItem);
    const wchar_t* LootCategoryName(ELootCategory Category);
    float SeasonLootPriority(ELootCategory Category, bool bNeeded);

    // Trap placement decision: Rush on a rushing enemy inside TrapPlaceDistance, Retreat to cover a retreat when
    // health is at or under HealthThreshold and the pursuer is within 1.5x TrapPlaceDistance.
    enum class ETrapDecision : uint8_t
    {
        None = 0,
        Rush,
        Retreat
    };
    ETrapDecision ChooseTrapDecision(float DistanceToEnemy, bool bHasTrap, bool bEnemyRushing, float Health, bool bRetreating,
        float TrapPlaceDistance, float HealthThreshold, bool bConfigEnabled);

    // Explosive (rocket launcher, grenade launcher, grenades, bazooka, C4): only with a visible target inside
    // [MinRange, MaxRange], a clear blast zone and no ally inside the splash.
    bool ShouldUseExplosive(bool bHasExplosive, bool bTargetVisible, float Distance, float MinRange, float MaxRange,
        bool bZoneClear, bool bAllyInSplash);

    // Frontal power (Marvel abilities on 14.60/14.30): held, target visible in range and the bot facing it
    // (dot product of the facing and target directions >= 0.5, about 60 degrees).
    bool ShouldUseFrontalPower(bool bHasPower, bool bEnemyVisible, float EnemyDistance, float MaxRange, float FacingDot);

    // Fuel before a long trip: needed fuel is Distance * FuelPerUnitDistance + Reserve (never negative).
    float FuelNeededForTrip(float Distance, float FuelPerUnitDistance, float Reserve);
    bool ShouldRefuelBeforeTrip(float CurrentFuel, float Distance, float FuelPerUnitDistance, float Reserve,
        bool bFuelAvailable, bool bAtFuelSource);

    // Spectator choice after death: the killer while alive, else an alive teammate, else the last player or bot alive;
    // None when nobody else is alive.
    enum class ESpectateChoice : uint8_t
    {
        None = 0,
        Killer,
        Mate,
        LastAlive
    };
    ESpectateChoice ChooseSpectateTarget(bool bKillerAlive, bool bMateAlive, bool bAnyAlive);
}
