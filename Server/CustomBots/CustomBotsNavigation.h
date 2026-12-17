#pragma once

#include "CustomBots/CustomBotsTypes.h"

// Bus drop, dive and human-like ground movement helpers
// (docs/custom-bots/02_BUS_DROP_AND_NAVIGATION.md). Pure math: the base bot
// controller executes the moves; this layer supplies the decisions.
namespace CustomBots
{
    // Unit-length copy of V (zero vector when V is degenerate).
    FVector Normalize(const FVector& V);

    // Horizontal distance a skydiver covers in FallTimeSeconds at GlideSpeed
    // (Unreal units per second), from an altitude of HeightAboveGround.
    // Zero when HeightAboveGround <= 0; FallTimeSeconds is clamped to 0.1-10 s.
    float HorizontalReach(float HeightAboveGround, float FallTimeSeconds, float GlideSpeed);

    // Optimal bus jump: the point of the flight path from which the target is
    // exactly Reach away. OutSecondsToJump is the time until the bus reaches that
    // point (0 = jump now). False when the target is out of reach of the path.
    bool ComputeBusJump(const FVector& BusLocation, const FVector& FlightDirection, float FlightSpeed,
        const FVector& Target, float HeightAboveGround, float FallTimeSeconds, float GlideSpeed,
        float& OutSecondsToJump);

    // Skydive steering input towards To (docs: pique on the far leg, steep
    // dive right over the target). bOutDive is true while the pawn should dive.
    FVector DiveSteering(const FVector& From, const FVector& To, float FarDistance, bool& bOutDive);

    // Camera glance offset in degrees ("Look Around"): slow sine between
    // -Amplitude and +Amplitude with a PeriodSeconds cycle.
    float LookAroundYaw(float TimeSeconds, float AmplitudeDegrees, float PeriodSeconds);

    // Human-like sprint-jump cadence: true when the next jump is due, then
    // advances NextJumpTime by Interval (one jump per call at most).
    bool ShouldSprintJump(float Now, float& NextJumpTime, float Interval);

    // Material run while moving: gather when below Target, out of combat and
    // the bot is not already stuck in a fight.
    bool ShouldHarvestInMotion(int32_t Materials, int32_t Target, bool bInCombat, bool bNeedsRotation);

    // Direction that moves around a blocking obstacle or cliff (perpendicular to
    // GoalDirection, SideSign -1 = left, +1 = right).
    FVector UnstickDirection(const FVector& GoalDirection, float SideSign);

    // v1.11.0: slopes and mountains. Ground Z under the bot, 1 m ahead and 2.5 m
    // ahead. Walkable rises stay under 70/90 uu; a single steep rise is Steep;
    // both rises together are Mountain.
    enum class ESlopeKind : uint8_t
    {
        Walkable,
        Steep,
        Mountain,
    };
    ESlopeKind ClassifySlope(float UnderZ, float NearZ, float FarZ);

    // Arrival radius for a POI: a third of its radius, never under 15 m.
    float POIArrivalRadius(float POIRadius);

    // Bus landing spot score: big named cities get a bonus, a crowd or a squad already there lowers it, so the
    // biggest cities draw bots first and small corners stay quiet.
    float LandingSpotScore(float Loot, bool bNamed, int32_t Bots, int32_t SquadmatesAtSpot);

    // Roof landing: at a spot with a roof over loot, most bots land on the roof (then break in to loot below);
    // some land at ground level. Deterministic per bot and round seed.
    bool ShouldLandOnRoof(bool bRoofAvailable, bool bLootUnderRoof, uint32_t Seed, int32_t BotIndex);

    // Deterministic landing point around the spot so two bots never aim the same spot: within Radius (0.15-0.70 R).
    FVector LandingSpreadOffset(uint32_t Seed, int32_t BotIndex, float Radius);

    // Loot out of reach of the safe zone, or any loot while the bot must rotate: left on the ground.
    bool IsLootInStorm(const FVector& LootLocation, const FVector& SafeCenter, float SafeRadius, bool bNeedsRotation);

    // Vehicle exit spots around the vehicle at its yaw: right and left at 1.8 m,
    // right and left at 2.4 m, then behind and in front at 2.6 m. Z is the
    // vehicle's origin; the controller drops the pawn onto the ground there.
    int32_t VehicleExitCandidateCount();
    FVector VehicleExitPoint(const FVector& VehicleLocation, float VehicleYaw, int32_t Slot);

    // v1.12.5: stuck recovery and allied movement quality. The controller
    // tracks the pawn itself; these helpers keep the timing and directions
    // deterministic and testable for both native Phoebe and Core bots.
    enum class EStuckAction : uint8_t
    {
        None = 0,
        JumpSide,
        LateralBypass,
        Abandon,
    };

    // How long a moving bot may stay within 1.4 m of its anchor before the
    // first recovery step: shorter in combat or in the storm, longer on a
    // long rotation.
    float StuckRecoveryDelay(bool bInCombat, bool bInStorm, bool bLongTravel);

    // Advances the recovery stages: JumpSide, then LateralBypass 0.8 s later,
    // then Abandon 1.2 s after that while the bot is still stuck. Moving more
    // than 1.4 m from the anchor, stopping or a voluntary stationary action
    // (heal, build, revive) resets the tracker. Stage is 0 tracking, 1 after
    // jump/side step, 2 after lateral bypass, 3 abandoned until the caller
    // resets it.
    EStuckAction AdvanceStuckRecovery(FVector& Anchor, float& Since, float& StageSince, uint8_t& Stage,
        bool bMoving, bool bVoluntaryStill, const FVector& Location, float Now, float Delay);

    // Soft separation push away from one ally (unit direction, 0 when out of
    // Range). OutWeight is 0 at the edge and 1 at the same spot.
    FVector AllySeparation(const FVector& Location, const FVector& AllyLocation, float Radius, float& OutWeight);

    // A side point `Distance` away at 90 degrees from the way to Destination
    // (SideSign +1 right, -1 left), used to walk around a blocking bot or
    // obstacle before giving up.
    FVector LateralBypassPoint(const FVector& Location, const FVector& Destination, float SideSign, float Distance);

    // A target with no line of sight and no approach progress is abandoned:
    // 3.5 s without sight and 2.5 s without getting closer, or 5 s without
    // sight regardless (roof, wall, out of reach).
    bool ShouldAbandonTarget(bool bHasLos, float NoLosSeconds, float NoProgressSeconds);

    // Two allies in a corridor or doorway: the lower BotIndex has priority
    // (a player teammate is -1). Only an ally ahead blocks the other.
    bool ShouldYieldToAlly(int32_t SelfIndex, int32_t AllyIndex, bool bAllyInFront);
}
