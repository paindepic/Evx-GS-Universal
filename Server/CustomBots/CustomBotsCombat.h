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
        TWeakObjectPtr<AFortPawn> LastAttacker;
        float LastHeardAt = -1000.0f;
        FVector LastHeardLocation;

        // Gunfire heard from a shooter inside shotReactionRadius (2500 uu = 25 m by default).
        TWeakObjectPtr<AFortPawn> LastGunfireSource;
        float LastGunfireAt = -1000.0f;
        float LastGunfireDistance = -1.0f;

        // Turbo-build defensive state.
        float NextTurboBuildAt = 0.0f;
        float LastTurboBuildAt = -1000.0f;
        int32_t RampFloors = 0;

        // Close-range combo state (shotgun then SMG).
        bool bUsingSmg = false;
        float NextComboSwapAt = 0.0f;

        // Box-taking state.
        bool bBoxTakeActive = false;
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

    void NoteDamaged(FCombatMemory& Memory, const AFortPawn* Attacker, float Now);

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

    // Jump combat: target in sight within 1800 uu and the jump cooldown has passed (the most frequent combat family).
    bool ShouldCombatJump(float Distance, bool bTargetVisible, float Now, float NextJumpAt, bool bConfigEnabled);

    // Infinite stairs ban: the number of ramp floors may never pass MaxFloors (2 to 3).
    bool CanAddRampFloor(const FCombatMemory& Memory, int32_t MaxFloors);

    // Build pacing by living players: nothing above LightAlive, light at or under LightAlive, full at or under FullAlive.
    bool ShouldAllowBuild(int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive);

    // Offensive build fights follow the same living-player phases (none / light / full).
    bool ShouldStartBuildFight(int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive);

    // Close-range (under ShotgunRange) weapon rule: shotgun first, switch to the SMG
    // after the pump shot; returns true when the SMG should be in hand.
    bool ShouldSwapToSmg(const FCombatMemory& Memory, float Distance, float ShotgunRange, bool bHasShotgun, bool bHasSmg, float Now);

    // Enemy box taking: the enemy is editing or holding a box close enough to take.
    bool ShouldTakeEnemyBox(const FVector& SelfLocation, const FVector& EnemyLocation, float MaxDistance, bool bConfigEnabled);

    // The edit target point on the wall facing Self: a window then a triangle, reset after.
    FVector BoxEditPoint(const FVector& EnemyLocation, const FVector& SelfLocation);
}
