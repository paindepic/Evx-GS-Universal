#pragma once

#include "Containers/UnrealString.h"
#include "CustomBots/CustomBotsTypes.h"
#include "Math/Vector.h"

// Squad play, revives, emotes and debug labels
// (docs/custom-bots/05_TEAMPLAY_AND_DEBUG_TOOLS.md).
namespace CustomBots
{
    // Within ReviveSearchRadius (5000 = 50 m) of a downed squadmate.
    bool IsReviveCandidateInRange(const FVector& SelfLocation, const FVector& DownedLocation, float Radius);

    // Squads stay together inside RegroupRadius; false moves the bot back to the squad leader.
    bool IsInsideRegroupRadius(const FVector& SelfLocation, const FVector& LeaderLocation, float Radius);

    // Human emote after an elimination: safe zone (no damage) and either no enemy
    // within EmoteSafeDistance (45 m) or the bot is inside the circle and quiet
    // for EmoteCombatQuietTime seconds.
    bool CanEmoteAfterElimination(float Now, float LastCombatTime, float NearestEnemyDistance, float DistanceToSafeZoneEdge,
        bool bHasSafeZone, float EmoteSafeDistance, float EmoteCombatQuietTime);

    // True when Name is readable for a player: letters and single spaces only, 2 to 24 characters.
    // Rejects technical strings such as Bot_1, [HUNT] Name or names with digits and underscores.
    bool IsReadableBotName(const wchar_t* Name);

    // The debug label shown above a bot: "[STATE] Name".
    FString FormatOverheadLabel(EBrainState State, const FString& BotName);

    // The same label for a live display state (including TURBO-BUILD and HEAL).
    FString FormatDebugLabel(const wchar_t* StateLabel, const FString& BotName);
}
