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

    FString FormatOverheadLabel(EBrainState State, const FString& BotName)
    {
        return FormatDebugLabel(StateName(State), BotName);
    }
}
