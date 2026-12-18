#pragma once

#include <cstdint>

#include "Containers/UnrealString.h"

// bots_config.json: the external tunables of the CustomBots layer.
// Defaults match docs/custom-bots/01_BRAIN_AND_STATES.md to 04_SURVIVAL_VEHICLES_AND_ITEMS.md.
// A missing or invalid file never fails a match: the defaults are used and one warning is logged.
namespace CustomBots
{
    struct FConfig
    {
        // Master switch. False: every entry point returns at once and the layer changes nothing.
        bool bEnabled = true;
        // Logs each bot's state changes ([STATE] Name) to the server log.
        bool bDebugLog = false;
        // Shows the live state above each bot's head (replicated PlayerState name, [STATE] Name).
        bool bDebugOverheadLabels = false;

        // Wanted number of bots for the match from bots_config.json; 0 keeps the admin panel/backend count, 20 is
        // the default so bots show up on the first match without any admin or backend setting.
        int32_t BotsCount = 20;
        // Hard cap of bot spawns per server tick (CPU guard, 1 to 4).
        int32_t MaxSpawnsPerTick = 4;

        // --- Brain and CPU cadence (01_BRAIN_AND_STATES.md) ---
        // Seconds between two brain updates of one bot. Bots are staggered inside this interval.
        float ThinkIntervalSeconds = 0.20f;
        // Strict per-frame wall-clock budget for the brain, in milliseconds (100 bots).
        float FrameBudgetMs = 15.0f;
        // Highest number of bot contexts the layer keeps.
        int32_t MaxBots = 100;

        // Difficulty mix: percentages of the bot list per difficulty (sum handled as relative weights).
        bool bDifficultyMixEnabled = true;
        int32_t MediumPercent = 40;
        int32_t GoodPercent = 40;
        int32_t ElitePercent = 20;
        // Skill levels handed to FCoreAthenaBotManager::SkillsForLevel (1 to 10 on the supported builds).
        int32_t MediumSkillLevel = 4;
        int32_t GoodSkillLevel = 7;
        int32_t EliteSkillLevel = 9;

        // --- Bus drop and navigation (02_BUS_DROP_AND_NAVIGATION.md) ---
        float OptimalJumpGlideSpeed = 1600.0f;
        float OptimalJumpFallTime = 4.5f;
        float DiveFarDistance = 300.0f;
        bool bBreakRoofOnLanding = true;
        float SprintJumpInterval = 1.15f;
        float LookAroundPeriod = 3.5f;
        float LookAroundYaw = 25.0f;
        float MaterialHarvestTarget = 250.0f;
        float CliffCheckDistance = 120.0f;

        // --- Combat and building (03_COMBAT_AND_TURBO_BUILDING.md) ---
        float VisionConeDegrees = 100.0f;
        float VisionRange = 12000.0f;
        float TargetMemorySeconds = 5.0f;
        float HearingRadius = 8000.0f;
        // Gunfire heard inside this radius (25 m by default) sends a bot with no active target to its source.
        float ShotReactionRadius = 2500.0f;
        // Human first-shot reaction: caps the game's DelayBeforeFirstShot (1.2 s at medium skill, 2-4 s for a sniper)
        // so a bot reacts and fires in about half a second while keeping the faster elite value.
        float ReactionDelaySeconds = 0.50f;
        bool bTurboBuildDefensive = true;
        float TurboBuildWindow = 1.5f;
        float TurboBuildCooldown = 0.35f;
        int32_t MaxRampFloors = 3;
        float ShotgunRange = 1500.0f;
        // Close-range combo: crouch/uncrouch jiggle while the pump and SMG are both in hand under shotgunRange.
        bool bComboCrouch = true;
        // Jump in combat (melee and ranged) while fighting a target in sight.
        bool bMeleeJump = true;
        bool bBoxTakeEnabled = true;
        bool bResetEdits = true;
        float BoxTakeMaxDistance = 600.0f;
        // Box edit: solid walls between the bot and a known enemy into a triangle or window (ReplaceBuildingActor
        // with a null placer). On by default so build fights include their front walls; set false to turn it off if a
        // live build has trouble with the null placer (boot validation still pending in alpha).
        bool bBoxEditEnabled = true;
        float BoxEditMaxDistance = 4000.0f;
        // Enemy walls too (needs boxEditEnabled): the wall between the bot and the enemy is edited, its team kept.
        bool bBoxEditEnemyWalls = true;
        // Edits a triangle when the build has a triangle class, else falls back to the window edit.
        bool bBoxEditTriangle = true;
        // Build fight: each bot gets a seed at creation and draws its subset and order from the 15 540-combination
        // pattern library (box, rush, cone, walls, ramps, ceilings, tower, edits and repair). Since v2.7.0 a per-tick
        // combat loop picks the mode (rush, defense, height, edit, repair, fallback) and keeps the bot firing and moving
        // while a non-blocking fight queue places its pieces. Since v2.8.0 the loop keeps all delays under 0.4 s, drops a
        // blocked piece to the next style pattern, picks patterns by style role (box, rush, cone/edit), boxes and heals
        // at 40 health or without shield, and clears every fight action when the exchange ends. Since v2.9.0 the loop
        // also drives the tunnel, the complete box with clean exit, height retake, overhead and lateral cover, and the
        // tactical material chosen from the pressure and the real stocks. Since v2.10.0 the style role also drives the
        // engagement distance, pieces before the first shot, defense and heal shares, and the combat decisions seek an
        // angle, fire in the short edited window, pursue, hold high ground and exit cleanly when the exchange ends.
        // Since v2.11.0 the role profile varies per bot from the existing style seed inside role bounds, team support
        // covers a downed, healing or building teammate and breaks the blocking enemy piece, and two high-ground
        // teammates spread across opposite edges; debug logs and botsstatus show the style, profile and support.
        // Since v2.12.0 the library holds 28 patterns (six extended constructions and four counter-constructions
        // answering the real detected enemy piece) selected by the same decisions, style role and seed.
        bool bBuildFightEnabled = true;
        // 1 to 10: reach and determination (higher widens the engage distance and shortens the pause between patterns).
        int32_t BuildFightAggression = 8;
        float BuildFightTriggerDistance = 4500.0f;
        int32_t BuildFightMinMaterials = 30;
        // Very low health threshold for the rare box family (not a general turtle threshold).
        float BuildFightTurtleHealth = 25.0f;
        // Chance (0 to 1) that the low-health box family is picked when health is at or under the threshold.
        float BuildFightBoxChance = 0.12f;
        // Base seed mixed into each bot's seed; a fresh random part is added at match init so each match differs
        // (0 = random per match; the bot slot stays in the low byte).
        uint32_t BuildSeed = 0;
        // Build phases by living players (players + bots): none above LightAlive, light at or under LightAlive,
        // full at or under FullAlive. No timer is used.
        int32_t BuildPhaseLightAlive = 50;
        int32_t BuildPhaseFullAlive = 20;
        // Boss and henchman hunting (12.00 MANG guards): bots without a legendary or mythic gun go after them.
        bool bBossHuntingEnabled = true;
        float BossHuntRange = 35000.0f;
        int32_t BossMaxHunters = 4;
        // Two unarmed bots closer than this fight with their pickaxes instead of standing still.
        float UnarmedMeleeRange = 600.0f;

        // --- Survival, vehicles and items (04_SURVIVAL_VEHICLES_AND_ITEMS.md) ---
        float HealBandageThreshold = 50.0f;
        float HealMedkitThreshold = 35.0f;
        float ShieldPotionThreshold = 40.0f;
        // Critical retreat: at or under CriticalRetreatHealth (about 40 HP) or CriticalRetreatShield (0 = no shield)
        // with a useful healing item and a threat, box up (or break line of sight), heal, then re-engage.
        bool bCriticalRetreat = true;
        float CriticalRetreatHealth = 40.0f;
        float CriticalRetreatShield = 0.0f;
        // A bot that must rotate only fights an enemy already in contact (visible within this distance, uu).
        float StormContactDistance = 600.0f;
        float VehicleMinDistance = 20000.0f;
        bool bEndgameTarp = true;
        int32_t EndgameTarpMinPhase = 2;
        float SafeZoneEdgeBuffer = 500.0f;
        // Utility items (Rift-To-Go, Boogie Bomb, Grappler, Launch Pad) and traps carried by the bots.
        bool bUtilitiesEnabled = true;
        float UtilityCooldown = 4.0f;
        float UtilityEnemyRadius = 2500.0f;
        float BoogieBombRadius = 900.0f;
        // Trap placement (floor, wall and ceiling traps spawned near a known enemy).
        bool bTrapsEnabled = true;
        float TrapPlaceDistance = 900.0f;
        float TrapCooldown = 2.5f;

        // --- Squad, emotes and debug (05_TEAMPLAY_AND_DEBUG_TOOLS.md) ---
        // Bots' team size when the playlist gives none or in a bots-only match (-CoreBotMatch): 2 = duos by default,
        // 1 = solo, 4 = squads, 0 = playlist only. A normal Duos/Squads playlist keeps its own team size.
        int32_t TeamSize = 2;
        float ReviveSearchRadius = 5000.0f;
        // A bot only starts or continues a revive when no standing enemy is closer than this (50 m).
        float ReviveSafeEnemyDistance = 5000.0f;
        // Downed enemy grace: short grace, longer when a standing squadmate can revive it.
        float DownedGraceSeconds = 8.0f;
        float DownedReviveGraceSeconds = 20.0f;
        float RegroupRadius = 2500.0f;
        float EmoteSafeDistance = 4500.0f;
        float EmoteCombatQuietTime = 4.0f;
        bool bTestBotCommandEnabled = true;

        // Path of the loaded file, empty when the defaults are in use.
        FString SourcePath;
    };

    // Loads bots_config.json once (next to Core.dll, or BOTS_CONFIG_PATH when set).
    // Safe to call again: a file already read is kept.
    void LoadConfig();

    // The active configuration. Loads the file on first use.
    const FConfig& GetConfig();

    // Reads bots_config.json again now ("cheat reloadbotsconfig"), without rebuilding. A missing or invalid file
    // keeps the previous configuration and logs why; true when the new values were applied.
    bool ReloadConfig();
}
