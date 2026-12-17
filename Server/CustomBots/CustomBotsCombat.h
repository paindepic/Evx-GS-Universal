#pragma once

#include <cstdint>

#include "Math/Vector.h"
#include "UObject/WeakObjectPtr.h"

class AFortPawn;
class AFortPlayerPawnAthena;

// Combat decisions and target memory (docs/custom-bots/03_COMBAT_AND_TURBO_BUILDING.md).
// Line-of-sight uses UKismetSystemLibrary::LineTraceSingle, the engine API the base
// bot controller already uses (no hard-coded offsets).
namespace CustomBots
{
    struct FCombatMemory
    {
        // Last seen target, its last known location and the 5 s memory.
        TWeakObjectPtr<AFortPawn> Target;
        FVector LastKnownLocation;
        float LastSeenAt = -1000.0f;

        // Damage and audio memory (80 m third-party noise).
        float LastDamagedAt = -1000.0f;
        float LastHeardAt = -1000.0f;
        FVector LastHeardLocation;

        // Gunfire heard from a shooter inside shotReactionRadius (2500 uu = 25 m by default).
        TWeakObjectPtr<AFortPawn> LastGunfireSource;
        float LastGunfireAt = -1000.0f;
        float LastGunfireDistance = -1.0f;

        // Turbo-build defensive state.
        float NextTurboBuildAt = 0.0f;
        int32_t RampFloors = 0;

        // Close-range combo state (shotgun then SMG).
        bool bUsingSmg = false;
        float NextComboSwapAt = 0.0f;
    };

    // Inside the horizontal vision cone (ConeDegrees full angle) of a viewer facing ViewerYaw.
    bool IsInVisionCone(const FVector& ViewerLocation, float ViewerYaw, const FVector& TargetLocation, float ConeDegrees);

    // Strict line of sight: the first blocking hit on the Visibility channel must be Target.
    bool HasStrictLineOfSight(AFortPlayerPawnAthena* Viewer, const FVector& Start, const FVector& End, const AFortPawn* Target);

    void NoteTargetSeen(FCombatMemory& Memory, AFortPawn* Target, const FVector& Location, float Now);

    // A third-party noise: remembered only inside HearingRadius (8000 = 80 m).
    bool NoteAudioNoise(FCombatMemory& Memory, const FVector& ListenerLocation, const FVector& NoiseLocation, float Now, float HearingRadius);

    // Gunfire: remembered inside HearingRadius; the shooter is also kept as the reaction source when the
    // noise is inside ReactionRadius. Returns false when the shooter or the noise is out of hearing range.
    bool NoteGunfireNoise(FCombatMemory& Memory, const FVector& ListenerLocation, AFortPawn* Shooter, const FVector& NoiseLocation, float Now,
        float HearingRadius, float ReactionRadius);

    // A live gunfire source heard inside ReactionRadius within MemorySeconds.
    bool HasRecentGunfire(const FCombatMemory& Memory, float Now, float MemorySeconds, float ReactionRadius);

    // A shot reaction: gunfire heard inside ReactionRadius while no active target is held.
    bool ShouldReactToGunfire(const FCombatMemory& Memory, float Now, float MemorySeconds, float ReactionRadius, bool bHasActiveTarget);

    // Whether the target is still inside the memory window (5 s by default).
    bool HasLiveMemory(const FCombatMemory& Memory, float Now, float MemorySeconds);

    void NoteDamaged(FCombatMemory& Memory, float Now);

    // Defensive turbo-build: true once the bot was shot inside WindowSeconds, out of
    // CooldownSeconds, with at least one material, and the config allows it.
    bool ShouldTurboBuild(const FCombatMemory& Memory, float Now, float WindowSeconds, float CooldownSeconds, int32_t Materials, bool bConfigEnabled);

    // First-hit defensive wall: config, wall edit and materials allow it and the living-player build phase is open.
    bool ShouldBuildDefensiveWall(int32_t Materials, bool bConfigEnabled, bool bEditEnabled, int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive);

    // Wall replacement: a wall was built, it is gone or broken, the rebuild cooldown has passed and the wall may be built.
    bool ShouldReplaceDefensiveWall(bool bHadWall, bool bWallAlive, float Now, float NextRebuildAt, int32_t Materials, bool bConfigEnabled, bool bEditEnabled,
        int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive);

    // Close-quarters jump: target in sight within 350 uu (melee range) and the jump cooldown has passed.
    bool ShouldMeleeJump(float Distance, bool bTargetVisible, float Now, float NextJumpAt, bool bConfigEnabled);

    // Jump combat: target in sight within 3000 uu (30 m) and the jump cooldown has passed (the most frequent combat family).
    bool ShouldCombatJump(float Distance, bool bTargetVisible, float Now, float NextJumpAt, bool bConfigEnabled);

    // Human first-shot reaction: with CustomBots on, the game's DelayBeforeFirstShot is capped at MaxReactionSeconds
    // (never below zero). With CustomBots off, the base delay is returned unchanged.
    float FirstShotDelay(float BaseDelaySeconds, float MaxReactionSeconds, bool bCustomBotsEnabled);

    // Total reaction (sight + first-shot delay) for a native bridge bot: with CustomBots on the sum is capped at
    // MaxReactionSeconds (0.50 s by default), so a slow weapon never pushes the native bot past the cap. Without
    // CustomBots the raw sum is returned unchanged.
    float CombatReactionDelay(float SightReactionSeconds, float DelayBeforeFirstShotSeconds, float MaxReactionSeconds, bool bCustomBotsEnabled);

    // Infinite stairs ban: the number of ramp floors may never pass MaxFloors (2 to 3).
    bool CanAddRampFloor(const FCombatMemory& Memory, int32_t MaxFloors);

    // Build pacing by living players: nothing above LightAlive, light at or under LightAlive, full at or under FullAlive.
    bool ShouldAllowBuild(int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive);

    // Offensive build fights follow the same living-player phases (none / light / full).
    bool ShouldStartBuildFight(int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive);

    // Player-like attack plan: frontal, flanked (offset to one side) or overhead (ramp above cover or height).
    // The round/chapter seed and the bot's counter vary the choice from one bot and one fight to the next.
    enum class EAttackApproach : uint8_t
    {
        Frontal = 0,
        Flank,
        Overhead,
        Count
    };

    struct FAttackPlan
    {
        EAttackApproach Approach = EAttackApproach::Frontal;
        int32_t Side = 1;
        float LateralOffset = 0.0f;
        bool bUseRamp = false;
    };

    FAttackPlan ChooseAttackPlan(float Distance, float HeightDelta, bool bEnemyVisible, bool bHasCover, bool bShotgunRush, uint32_t Seed, int32_t Counter);

    // Shotgun rush: an enemy at shotgun reach (or quickly reachable with the shotgun in hand) is rushed with the
    // shotgun equipped, firing as soon as it is in range, never held at a distance.
    float ShotgunRushRange(float ShotgunRange, bool bEnemyVisible);
    bool ShouldShotgunRush(bool bEnemyPresent, bool bHasShotgun, float Distance, float ShotgunRange, bool bEnemyVisible, bool bEnabled);

    // Close quarters: a visible enemy inside Range, with an edit cooldown passed and the edit enabled.
    bool ShouldCloseQuarterEdit(float Distance, bool bEnemyVisible, bool bLineOfSight, float Now, float NextEditAt, bool bConfigEnabled);

    // A shot is allowed only with a line of sight (or a box being taken) and never through or at an ally.
    bool CanFireAtTarget(bool bLineOfSight, bool bAllyInLine, bool bBoxTake, bool bCustomBotsEnabled);

    // Close-range (under ShotgunRange) weapon rule: shotgun first, switch to the SMG
    // after the pump shot; returns true when the SMG should be in hand.
    bool ShouldSwapToSmg(const FCombatMemory& Memory, float Distance, float ShotgunRange, bool bHasShotgun, bool bHasSmg, float Now);

    // Enemy box taking: the enemy is editing or holding a box close enough to take.
    bool ShouldTakeEnemyBox(const FVector& SelfLocation, const FVector& EnemyLocation, float MaxDistance, bool bConfigEnabled);

    // The edit target point on the wall facing Self: a window then a triangle, reset after.
    FVector BoxEditPoint(const FVector& EnemyLocation, const FVector& SelfLocation);

    // v1.11.0: credible combat by weapon class. Each class has its own range band
    // and dispersion fallback so a shotgun closes in and a sniper keeps its distance.

    enum class EWeaponClass : uint8_t
    {
        Pistol,
        SMG,
        AssaultRifle,
        Shotgun,
        Sniper,
        Launcher,
        Other,
    };

    // Player-like weapon order: shotgun > rifle > pistol > pickaxe.
    enum class EWeaponTier : uint8_t
    {
        Pickaxe = 0,
        Pistol,
        Rifle,
        Shotgun,
    };

    EWeaponTier WeaponTierOf(EWeaponClass Class);
    int32_t WeaponPriorityRank(EWeaponClass Class);

    // A found weapon replaces a held one when its class is higher, or the same class with a higher rarity.
    bool IsWeaponUpgrade(EWeaponClass HeldClass, uint8_t HeldRarity, EWeaponClass FoundClass, uint8_t FoundRarity);

    // Pickup distance multiplier for a floor weapon (lower = picked first): class order first, then rarity;
    // a shotgun is even more urgent while the bot has no shotgun for its rush.
    float WeaponLootPriority(EWeaponClass Class, uint8_t Rarity, bool bNeedsShotgunRush);

    // Ammo the bot keeps for a gun class: 80 shotgun shells, 120 rifle rounds, 100 pistol rounds for a held gun;
    // 30 for a gun it does not carry yet.
    int32_t AmmoReserveTarget(EWeaponClass Class, bool bForHeldGun);

    // A rush starts only with a loaded shotgun: carried, at least one shell loaded (or infinite ammo).
    bool IsShotgunRushReady(bool bCarried, bool bLoaded, bool bInfiniteAmmo);

    // Floor pickup priority multiplier (lower = picked first) for the whole loot table: weapons by class and
    // rarity, ammo and materials when low, healing when hurt.
    float LootPickupPriority(bool bWeapon, EWeaponClass WeaponClass, uint8_t Rarity, bool bAmmo, bool bMaterial, bool bConsumable,
        bool bNeedsAmmo, bool bNeedsMaterials, bool bNeedsHeal, bool bNeedsShotgunRush);

    struct FWeaponRangeBand
    {
        float Ideal = 2500.0f;
        float TargetingIdeal = 4000.0f;
        float Max = 7000.0f;
        float KeepAway = 0.0f;
    };

    // Target band per class: pistol 8-22-40 m, SMG 10-18-32 m, AR 25-45-80 m,
    // shotgun 7-8-14 m (keep away 0), sniper 55-60-220 m (keep away 20 m),
    // launcher 25-45-70 m (keep away 6 m), other 25-40-70 m.
    FWeaponRangeBand WeaponRangeBand(EWeaponClass WeaponClass);
    // Clamps game-provided ranges into the class band (invalid/zero values use the band).
    FWeaponRangeBand ClampWeaponRangeBand(EWeaponClass WeaponClass, float Ideal, float TargetingIdeal, float Max);
    // Half-angle in degrees when the stats row has no usable spread: never 0 (no laser) and
    // capped at 12 degrees (no random fire). Standing still narrows, air widens, ADS narrows.
    float FallbackSpreadHalfAngle(EWeaponClass WeaponClass, bool bTargeting, bool bStandingStill, bool bInAir);
    float ClampSpreadHalfAngle(float HalfAngleDegrees);
    // Extra aim error in world units at the target when it moves sideways or jumps/is in the air.
    // Zero for a grounded target that is not moving.
    struct FTargetAimError
    {
        float Side = 0.0f;
        float Vertical = 0.0f;
    };
    FTargetAimError TargetMotionAimError(EWeaponClass WeaponClass, float TargetVelocitySide, float TargetVelocityZ, bool bTargetInAir, float Distance, bool bTargeting);
    // Distance a bot tries to keep from a visible target (sniper 20 m, launcher 6 m, others 0; 0 without sight).
    float KeepAwayDistance(EWeaponClass WeaponClass, bool bHasVisualLineOfSight);
}
