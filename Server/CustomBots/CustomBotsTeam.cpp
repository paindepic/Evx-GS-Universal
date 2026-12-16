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

    FString FormatOverheadLabel(EBrainState State, const FString& BotName)
    {
        return FString::Printf(L"[%s] %s", StateName(State), *BotName);
    }

    bool IsTestBotCommand(const FString& Message)
    {
        return Message.Equals(L"testbot", ESearchCase::IgnoreCase) || Message.StartsWith(L"testbot ", ESearchCase::IgnoreCase);
    }
}
