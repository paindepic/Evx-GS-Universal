#pragma once

#include "CustomBots/CustomBotsTypes.h"

// Bus drop, dive and human-like ground movement helpers
// (docs/custom-bots/02_BUS_DROP_AND_NAVIGATION.md). Pure math: the base bot
// controller executes the moves; this layer supplies the decisions.
namespace CustomBots
{
    // Unit-length copy of V (zero vector when V is degenerate).
    FVector Normalize(const FVector& V);

    float HorizontalDistance(const FVector& A, const FVector& B);

    // Compass yaw in degrees from From to To (0 = +X).
    float YawFromTo(const FVector& From, const FVector& To);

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

    // Vehicle exit spots around the vehicle at its yaw: right and left at 1.8 m,
    // right and left at 2.4 m, then behind and in front at 2.6 m. Z is the
    // vehicle's origin; the controller drops the pawn onto the ground there.
    int32_t VehicleExitCandidateCount();
    FVector VehicleExitPoint(const FVector& VehicleLocation, float VehicleYaw, int32_t Slot);
}
