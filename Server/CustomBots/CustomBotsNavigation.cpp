#include "pch.h"

#include "CustomBots/CustomBotsNavigation.h"

#include "Math/UnrealMathUtility.h"

namespace CustomBots
{
    FVector Normalize(const FVector& V)
    {
        const float Length = V.Size();
        if (Length <= 0.0001f)
        {
            return FVector(0.0f, 0.0f, 0.0f);
        }
        const float Scale = 1.0f / Length;
        return FVector(V.X * Scale, V.Y * Scale, V.Z * Scale);
    }

    float HorizontalDistance(const FVector& A, const FVector& B)
    {
        const float DX = B.X - A.X;
        const float DY = B.Y - A.Y;
        return FMath::Sqrt(DX * DX + DY * DY);
    }

    float YawFromTo(const FVector& From, const FVector& To)
    {
        return FMath::Atan2(To.Y - From.Y, To.X - From.X) * (180.0f / 3.1415926535897932f);
    }

    float HorizontalReach(float HeightAboveGround, float FallTimeSeconds, float GlideSpeed)
    {
        // Horizontal distance covered while falling for FallTimeSeconds at GlideSpeed.
        // No height, no reach; the fall time is clamped to 0.1-10 s so a bad config
        // cannot produce an unbounded lead.
        if (HeightAboveGround <= 0.0f)
        {
            return 0.0f;
        }
        const float FallTime = FMath::Clamp(FallTimeSeconds, 0.1f, 10.0f);
        return FMath::Max(GlideSpeed, 0.0f) * FallTime;
    }

    bool ComputeBusJump(const FVector& BusLocation, const FVector& FlightDirection, float FlightSpeed,
        const FVector& Target, float HeightAboveGround, float FallTimeSeconds, float GlideSpeed,
        float& OutSecondsToJump)
    {
        OutSecondsToJump = 0.0f;
        FVector Direction = Normalize(FVector(FlightDirection.X, FlightDirection.Y, 0.0f));
        if (Direction.SizeSquared() < 0.5f || FlightSpeed <= 1.0f)
        {
            return false;
        }
        const float Reach = HorizontalReach(HeightAboveGround, FallTimeSeconds, GlideSpeed);
        const float DX = Target.X - BusLocation.X;
        const float DY = Target.Y - BusLocation.Y;
        // Projection of the target on the horizontal flight path (Unreal units).
        const float Along = DX * Direction.X + DY * Direction.Y;
        const float PerpendicularSq = FMath::Max(DX * DX + DY * DY - Along * Along, 0.0f);
        if (PerpendicularSq > Reach * Reach)
        {
            return false;
        }
        // Jump Lead before the closest approach: at that point the target is exactly Reach away.
        const float Lead = FMath::Sqrt(FMath::Max(Reach * Reach - PerpendicularSq, 0.0f));
        const float JumpDistance = Along - Lead;
        OutSecondsToJump = FMath::Max(JumpDistance / FlightSpeed, 0.0f);
        return true;
    }

    FVector DiveSteering(const FVector& From, const FVector& To, float FarDistance, bool& bOutDive)
    {
        const float DX = To.X - From.X;
        const float DY = To.Y - From.Y;
        const float Distance = FMath::Sqrt(DX * DX + DY * DY);
        const float Inv = Distance > 0.001f ? 1.0f / Distance : 0.0f;
        const float DirX = DX * Inv;
        const float DirY = DY * Inv;
        bOutDive = Distance > FarDistance;
        return Normalize(bOutDive ? FVector(DirX * 0.8f, DirY * 0.8f, -0.6f) : FVector(DirX * 0.5f, DirY * 0.5f, -0.87f));
    }

    float LookAroundYaw(float TimeSeconds, float AmplitudeDegrees, float PeriodSeconds)
    {
        const float Period = FMath::Max(PeriodSeconds, 0.5f);
        const float Phase = (TimeSeconds / Period) * 2.0f * 3.1415926535897932f;
        return FMath::Sin(Phase) * FMath::Max(AmplitudeDegrees, 0.0f);
    }

    bool ShouldSprintJump(float Now, float& NextJumpTime, float Interval)
    {
        if (Now < NextJumpTime)
        {
            return false;
        }
        NextJumpTime = Now + FMath::Max(Interval, 0.1f);
        return true;
    }

    bool ShouldHarvestInMotion(int32_t Materials, int32_t Target, bool bInCombat, bool bNeedsRotation)
    {
        return !bInCombat && !bNeedsRotation && Materials < Target;
    }

    FVector UnstickDirection(const FVector& GoalDirection, float SideSign)
    {
        const FVector Goal = Normalize(FVector(GoalDirection.X, GoalDirection.Y, 0.0f));
        const float Sign = SideSign < 0.0f ? -1.0f : 1.0f;
        return FVector(-Goal.Y * Sign, Goal.X * Sign, 0.0f);
    }

    ESlopeKind ClassifySlope(float UnderZ, float NearZ, float FarZ)
    {
        const float NearRise = NearZ - UnderZ;
        const float FarRise = FarZ - NearZ;
        if (NearRise > 70.0f && FarRise > 90.0f)
        {
            return ESlopeKind::Mountain;
        }
        if (NearRise > 70.0f || FarRise > 90.0f || NearRise + FarRise > 120.0f)
        {
            return ESlopeKind::Steep;
        }
        return ESlopeKind::Walkable;
    }

    float POIArrivalRadius(float POIRadius)
    {
        return FMath::Max(POIRadius * 0.33f, 1500.0f);
    }

    int32_t VehicleExitCandidateCount()
    {
        return 6;
    }

    FVector VehicleExitPoint(const FVector& VehicleLocation, float VehicleYaw, int32_t Slot)
    {
        const float Radians = VehicleYaw * (3.1415926535897932f / 180.0f);
        const float SinYaw = FMath::Sin(Radians);
        const float CosYaw = FMath::Cos(Radians);
        const FVector Right(-SinYaw, CosYaw, 0.0f);
        const FVector Forward(CosYaw, SinYaw, 0.0f);
        const FVector Offset = [&](int32_t InSlot) -> FVector
        {
            switch (InSlot)
            {
            case 0: return Right * 180.0f;
            case 1: return Right * -180.0f;
            case 2: return Right * 240.0f;
            case 3: return Right * -240.0f;
            case 4: return Forward * -260.0f;
            default: return Forward * 260.0f;
            }
        }(FMath::Clamp(Slot, 0, VehicleExitCandidateCount() - 1));
        return VehicleLocation + Offset;
    }
}
