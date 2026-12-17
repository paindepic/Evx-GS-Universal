#pragma once

#include <cstdint>

// CustomBots build fight (docs/custom-bots/06_BUILD_FIGHT.md).
// Pure decisions and a deterministic grammar: no engine calls and no allocation on the hot path.
// Each bot gets a seed at creation and uses 12 patterns generated from it on demand.
namespace CustomBots
{
    // The 12 patterns generated for each bot from its seed.
    constexpr int32_t BuildPatternBookSize = 12;
    constexpr int32_t BuildPatternMaxSteps = 4;
    constexpr int32_t BuildPatternMaxPieces = 8;
    struct FBuildStep;
    // One building level is 384 uu (the player building grid). A rush ramp never passes the build's height limit
    // (maxRampFloors, 1 to 3 levels by default, capped at MaxBuildHeightLevels).
    constexpr float BuildLevelHeight = 384.0f;
    constexpr int32_t MaxBuildHeightLevels = 3;

    // The highest ramp level the build allows, clamped to 1..MaxBuildHeightLevels.
    int32_t MaxRushRampLevelsForBuild(int32_t MaxFloors);
    // Whether the rush ramp can go up one more level from CurrentLevel.
    bool CanRaiseRushRamp(int32_t CurrentLevel, int32_t MaxLevel);
    // The climb stops once the target height is reached or the build's max height is reached; the bot then engages.
    bool ShouldStopRushRamp(bool bTargetHeightReached, int32_t CurrentLevel, int32_t MaxLevel);
    // Height in world units of a ramp stack of Levels levels.
    float RushRampHeightUnits(int32_t Levels);
    // Levels needed to reach HeightDelta, never more than the build's max height (0 when no ramp is needed).
    int32_t RushRampLevelsToTarget(float HeightDelta, int32_t MaxFloors);
    // One chained rush step (ramp + wall + floor) at Level, or no piece when the height limit is reached.
    FBuildStep BuildRushRampStep(int32_t Level, int32_t MaxLevel, bool bEnemyAbove, int32_t Variant);
    // (defined after FBuildStep below)

    // Material reserve: the bot farms when its total is under HarvestTarget or when one of wood, stone or metal
    // is under MinPerKind, never while fighting or rotating to the circle.
    int32_t TotalMaterials(int32_t Wood, int32_t Stone, int32_t Metal);
    int32_t MostNeededMaterial(int32_t Wood, int32_t Stone, int32_t Metal, int32_t MinPerKind);
    bool NeedsMaterials(int32_t Wood, int32_t Stone, int32_t Metal, int32_t HarvestTarget, int32_t MinPerKind, bool bInCombat, bool bNeedsRotation);
    // Enough materials in one kind to pay for Pieces pieces (for a rush step: ramp + wall + floor).
    bool CanAffordRushStep(int32_t Wood, int32_t Stone, int32_t Metal, int32_t PieceCost, int32_t Pieces);
    // A rush without enough for one ramp leaves the build to fight on the ground instead of standing dry.
    bool ShouldFallBackToGroundFight(int32_t Wood, int32_t Stone, int32_t Metal, int32_t PieceCost, bool bShotgunRush);

    // Build pacing is based on the number of living players (players + bots), never on a timer.
    enum class EBuildPhase : uint8_t
    {
        None = 0,
        Light,
        Full,
        Count
    };
    EBuildPhase BuildPhaseForAlive(int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive);

    enum class EBuildFamily : uint8_t
    {
        SimpleWall = 0,
        ShortRamp,
        WallReplace,
        RampWallHighGround,
        LowHealthBox,
        FirstHitWall,
        RampHeightFire,
        FarRampWall,
        JumpFight,
        SniperPosted,
        Count
    };

    enum class EBuildPieceKind : uint8_t
    {
        Wall = 0,
        Ramp,
        Floor,
        Roof,
        Cone,
        Count
    };

    enum class EBuildOrientation : uint8_t
    {
        Forward = 0,
        Right,
        Back,
        Left,
        Count
    };

    enum class EBuildMove : uint8_t
    {
        Hold = 0,
        Push,
        PushJump
    };

    // One piece of a step, relative to the bot's cell and the way to the enemy:
    // Forward cells towards the enemy, Right cells to the right, Level grid levels up.
    // Orientation turns walls (forward/right/back/left) and flips the side of offsets.
    struct FBuildPieceSpec
    {
        EBuildPieceKind Kind = EBuildPieceKind::Wall;
        int8_t Forward = 0;
        int8_t Right = 0;
        int8_t Level = 0;
        uint8_t Orientation = 0;
    };

    struct FBuildStep
    {
        FBuildPieceSpec Pieces[BuildPatternMaxPieces];
        int32_t NumPieces = 0;
        EBuildMove Move = EBuildMove::Hold;
        float MoveSeconds = 0.15f;
        float PieceDelay = 0.08f;
    };

    struct FBuildPattern
    {
        // Index in the bot's 12 patterns, 0 to BuildPatternBookSize - 1.
        int32_t Id = 0;
        uint32_t Seed = 0;
        EBuildFamily Family = EBuildFamily::SimpleWall;
        EBuildPhase MinPhase = EBuildPhase::Light;
        int32_t TargetHeight = 1;
        uint8_t Orientation = 0;
        int32_t Order = 0;
        int32_t TimingIndex = 0;
        float Timing = 0.08f;
        FBuildStep Steps[BuildPatternMaxSteps];
        int32_t NumSteps = 0;
    };

    // The bot's seed at creation: the low byte is its slot (0-255), so two bots of a lobby never share a lane.
    uint32_t BuildSeedForBot(int32_t BotIndex, uint32_t MatchSeed);

    // Deterministic generation of pattern Index (0 to BuildPatternBookSize - 1) from a seed.
    FBuildPattern BuildPatternForSeed(uint32_t Seed, int32_t Index);

    struct FBuildFightSituation
    {
        float Health = 100.0f;
        float EnemyDistance = 0.0f;
        bool bEnemyVisible = false;
        bool bBeingShot = false;
        bool bHasWeapon = false;
        bool bHasSniper = false;
        int32_t Materials = 0;
        bool bShotgunRush = false;
        float HeightDelta = 0.0f;
    };

    struct FBuildFightDecision
    {
        bool bEngage = false;
        int32_t PatternIndex = -1;
        uint32_t Seed = 0;
        EBuildFamily Family = EBuildFamily::SimpleWall;
        float NextDecisionDelay = 0.2f;
        float PatternCooldown = 0.25f;
    };

    // Picks one of the bot's own 12 patterns for the current living-player phase.
    // Light phase: simple wall, short ramp or wall replacement. Full phase: all families, with jump fights the most
    // frequent and the low-health box rare (health <= BoxHealth and Roll < BoxChance).
    FBuildFightDecision ChooseBuildFight(const FBuildFightSituation& Situation, uint32_t Seed, int32_t PatternCounter, EBuildPhase Phase,
        int32_t Aggression, float TriggerDistance, int32_t MinMaterials, float BoxHealth, float BoxChance, float Roll);
}
