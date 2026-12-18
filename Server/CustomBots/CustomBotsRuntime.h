#pragma once

#include "Containers/UnrealString.h"
#include "Math/Vector.h"

class AFortGameModeAthena;
class AFortPawn;
class AFortWeapon;
class FCoreAthenaBotController;

// The four anchors of CoreV2 the CustomBots layer plugs into
// (docs/custom-bots/01_BRAIN_AND_STATES.md, "Anchors"):
//   1. match init   : FCoreAthenaBotManager::Create
//   2. cadenced tick: FCoreAthenaBotManager::Tick
//   3. shots/damage : FCoreAthenaBotManager::ApplyBotDamage, the base bot's hurt check and FireShot
//   4. match end    : FCoreAthenaBotManager::Tick's GetEndGame branch
// Every entry point is null-safe and returns at once while the layer is disabled.
namespace CustomBots
{
    void OnMatchInit(AFortGameModeAthena* GameMode);
    void OnManagerTick(float Now, float DeltaSeconds);
    void OnBotDamaged(const AFortPawn* Victim, const AFortPawn* Attacker, float Damage);
    // A bot's shot (FCoreAthenaBotController::FireShot): heard by the enemy bots inside hearingRadius.
    void OnBotFired(const AFortPawn* Shooter);
    // A pawn equipped or swapped a weapon (AFortPawn::OnWeaponEquippedDelegate, through a native on the class).
    void OnPawnWeaponChanged(const AFortPawn* Pawn);
    // A weapon's local ammo dropped (AFortWeapon::OnLocalAmmoChanged, through a native on the class): a shot.
    void OnWeaponAmmoChanged(const AFortWeapon* Weapon);
    // Noise from an existing trigger (player building or repair): heard by the enemy bots inside NoiseRadius.
    void OnNoise(const AFortPawn* Source, const FVector& NoiseLocation, float NoiseRadius);
    void OnMatchEnded();
    // A bot wrapper is about to be freed by the manager: its runtime entry drops its raw pointer before use.
    void OnBotRemoved(const FCoreAthenaBotController* Bot);
    // One-line state for the "cheat botsstatus [index | name]" diagnostic: the match when Query is empty, else one bot.
    FString DescribeState(const FString& Query);

    // Counters of the capped bridge events, folded into the end-of-match summary (no per-event log line in a match).
    void NoteMissingAccessor(bool bWarning);
    void NoteBTFailure(bool bStart);
    void NoteSurplusBots(int32_t Count);
    void NoteStormRotation();
    void NoteStormDamage();
    // A bot eliminated by the storm (its death cause is OutsideSafeZone), counted for the match summary.
    void NoteStormDeath();
    // The match's winning player or bot name, shown in the end-of-match summary.
    void NoteMatchWinner(const FString& Name);

    // The match's build seed: bots_config.json buildSeed mixed with a random part chosen at match init, so each match
    // gives every bot new building patterns and engagement choices.
    uint32_t GetMatchSeed();

    bool IsEnabled();

    // bots_config.json: wanted bot count for the match (default 20; 0 = keep the admin panel/backend count).
    int32_t GetConfiguredBotCount();

    // bots_config.json: hard cap of bot spawns per server tick (1 to 4).
    int32_t GetMaxSpawnsPerTick();
}
