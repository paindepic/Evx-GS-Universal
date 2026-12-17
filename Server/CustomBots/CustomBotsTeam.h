#pragma once

#include "Containers/UnrealString.h"
#include "CustomBots/CustomBotsCombat.h"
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

    // The same label for a live display state (including TURBO-BUILD and HEAL).
    FString FormatDebugLabel(const wchar_t* StateLabel, const FString& BotName);

    // Duo rush: the nearest squadmate already attacking the same enemy is followed when it is closer to the enemy
    // (or the same distance and it has the lower bot index).
    bool ShouldFollowRushAttacker(bool bMateTargetsSameEnemy, float MateDistanceToEnemy, float SelfDistanceToEnemy, int32_t SelfIndex, int32_t MateIndex, float FollowRange);

    // The follower takes a different angle from the attacker: frontal -> flank or overhead, flank -> frontal or
    // overhead, overhead -> flank. Never the same angle as the leader.
    EAttackApproach SquadFollowApproach(EAttackApproach LeaderApproach, uint32_t Seed, int32_t FollowerIndex);

    // The follower keeps to the other side of the enemy than the leader's side.
    int32_t SquadFollowSide(int32_t LeaderSide, uint32_t Seed, int32_t FollowerIndex);

    // Point the follower holds during the rush: beside and a little behind the attacker, away from the direct line.
    FVector SquadSupportPoint(const FVector& EnemyLocation, const FVector& AttackerLocation, int32_t Side, float SupportDistance, float LateralOffset);

    // Build grid cells (512 uu x/y, 384 uu a level) are compared so a follower never builds in the same cell as its mate.
    uint64_t SquadBuildCellKey(const FVector& Location);
    bool SharesBuildCell(const FVector& A, const FVector& B);

    // The follower builds its own ramp only when it climbs overhead; a frontal or flank follower keeps the ground.
    bool FollowerUsesRamp(EAttackApproach FollowerApproach);
}
