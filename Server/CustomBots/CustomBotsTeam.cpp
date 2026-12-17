#include "pch.h"

#include "CustomBots/CustomBotsTeam.h"

#include "Math/UnrealMathUtility.h"

namespace CustomBots
{
    bool IsReviveCandidateInRange(const FVector& SelfLocation, const FVector& DownedLocation, float Radius)
    {
        const float DX = DownedLocation.X - SelfLocation.X;
        const float DY = DownedLocation.Y - SelfLocation.Y;
        const float DZ = DownedLocation.Z - SelfLocation.Z;
        return DX * DX + DY * DY + DZ * DZ <= Radius * Radius;
    }

    bool IsInsideRegroupRadius(const FVector& SelfLocation, const FVector& LeaderLocation, float Radius)
    {
        const float DX = LeaderLocation.X - SelfLocation.X;
        const float DY = LeaderLocation.Y - SelfLocation.Y;
        return DX * DX + DY * DY <= Radius * Radius;
    }

    bool CanEmoteAfterElimination(float Now, float LastCombatTime, float NearestEnemyDistance, float DistanceToSafeZoneEdge,
        bool bHasSafeZone, float EmoteSafeDistance, float EmoteCombatQuietTime)
    {
        if (Now - LastCombatTime < EmoteCombatQuietTime)
        {
            return false;
        }
        if (NearestEnemyDistance >= 0.0f && NearestEnemyDistance < EmoteSafeDistance)
        {
            return false;
        }
        if (bHasSafeZone && DistanceToSafeZoneEdge < 0.0f)
        {
            return false;
        }
        return true;
    }

    bool IsReadableBotName(const wchar_t* Name)
    {
        if (!Name)
        {
            return false;
        }
        int32_t Length = 0;
        bool bPreviousSpace = true;
        for (const wchar_t* Cursor = Name; *Cursor; ++Cursor)
        {
            const wchar_t Character = *Cursor;
            const bool bLetter = (Character >= L'A' && Character <= L'Z') || (Character >= L'a' && Character <= L'z');
            if (bLetter)
            {
                bPreviousSpace = false;
            }
            else if (Character == L' ' && !bPreviousSpace)
            {
                bPreviousSpace = true;
            }
            else
            {
                return false;
            }
            if (++Length > 24)
            {
                return false;
            }
        }
        return Length >= 2 && !bPreviousSpace;
    }

    FString FormatDebugLabel(const wchar_t* StateLabel, const FString& BotName)
    {
        return FString::Printf(L"[%s] %s", StateLabel ? StateLabel : L"None", *BotName);
    }

    bool ShouldFollowRushAttacker(bool bMateTargetsSameEnemy, float MateDistanceToEnemy, float SelfDistanceToEnemy, int32_t SelfIndex, int32_t MateIndex, float FollowRange)
    {
        if (!bMateTargetsSameEnemy || SelfIndex == MateIndex || FollowRange <= 0.0f || MateDistanceToEnemy > FollowRange)
        {
            return false;
        }
        if (MateDistanceToEnemy < SelfDistanceToEnemy - 120.0f)
        {
            return true;
        }
        return FMath::Abs(MateDistanceToEnemy - SelfDistanceToEnemy) <= 120.0f && MateIndex < SelfIndex;
    }

    EAttackApproach SquadFollowApproach(EAttackApproach LeaderApproach, uint32_t Seed, int32_t FollowerIndex)
    {
        uint32_t Hash = Seed ^ (static_cast<uint32_t>(FollowerIndex) * 2654435761u);
        Hash ^= Hash >> 13;
        Hash *= 0x5bd1e995u;
        Hash ^= Hash >> 15;
        switch (LeaderApproach)
        {
        case EAttackApproach::Frontal:
            return (Hash & 1u) ? EAttackApproach::Overhead : EAttackApproach::Flank;
        case EAttackApproach::Flank:
            return (Hash & 1u) ? EAttackApproach::Overhead : EAttackApproach::Frontal;
        case EAttackApproach::Overhead:
            return EAttackApproach::Flank;
        default:
            return EAttackApproach::Flank;
        }
    }

    int32_t SquadFollowSide(int32_t LeaderSide, uint32_t Seed, int32_t FollowerIndex)
    {
        if (LeaderSide > 0)
        {
            return -1;
        }
        if (LeaderSide < 0)
        {
            return 1;
        }
        return ((Seed + static_cast<uint32_t>(FollowerIndex)) & 1u) ? 1 : -1;
    }

    FVector SquadSupportPoint(const FVector& EnemyLocation, const FVector& AttackerLocation, int32_t Side, float SupportDistance, float LateralOffset)
    {
        const float DX = AttackerLocation.X - EnemyLocation.X;
        const float DY = AttackerLocation.Y - EnemyLocation.Y;
        const float Length = FMath::Sqrt(DX * DX + DY * DY);
        const FVector Away = Length > 1.0f ? FVector(DX / Length, DY / Length, 0.0f) : FVector(1.0f, 0.0f, 0.0f);
        const FVector SideVector(-Away.Y, Away.X, 0.0f);
        const float Sign = Side < 0 ? -1.0f : 1.0f;
        const float Back = FMath::Max(SupportDistance, 0.0f) * 0.35f;
        const float Lateral = FMath::Max(LateralOffset, 0.0f);
        return FVector(AttackerLocation.X + Away.X * Back + SideVector.X * Sign * Lateral, AttackerLocation.Y + Away.Y * Back + SideVector.Y * Sign * Lateral, AttackerLocation.Z);
    }

    uint64_t SquadBuildCellKey(const FVector& Location)
    {
        const int32_t CellX = static_cast<int32_t>(FMath::FloorToFloat(Location.X / 512.0f));
        const int32_t CellY = static_cast<int32_t>(FMath::FloorToFloat(Location.Y / 512.0f));
        return (static_cast<uint64_t>(static_cast<uint32_t>(CellX)) << 32) | static_cast<uint32_t>(CellY);
    }

    bool SharesBuildCell(const FVector& A, const FVector& B)
    {
        if (SquadBuildCellKey(A) != SquadBuildCellKey(B))
        {
            return false;
        }
        return static_cast<int32_t>(FMath::FloorToFloat(A.Z / 384.0f)) == static_cast<int32_t>(FMath::FloorToFloat(B.Z / 384.0f));
    }

    bool FollowerUsesRamp(EAttackApproach FollowerApproach)
    {
        return FollowerApproach == EAttackApproach::Overhead;
    }
}
