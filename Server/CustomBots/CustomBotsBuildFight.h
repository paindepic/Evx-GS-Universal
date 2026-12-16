#pragma once

#include <cstdint>

// CustomBots build fight (docs/custom-bots/06_BUILD_FIGHT.md).
// Pure decisions and a deterministic grammar: no engine calls and no allocation on the hot path.
// Each bot gets a seed at creation and knows only a small book of patterns generated from it.
namespace CustomBots
{
    // A bot's book: 12 patterns out of the computed grammar (more than a billion combinations).
    constexpr int32_t BuildPatternBookSize = 12;
    constexpr int32_t BuildPatternMaxSteps = 4;
    constexpr int32_t BuildPatternMaxPieces = 8;

    // Build pacing is based on the number of living players (players + bots), never on a timer.
    enum class EBuildPhase : uint8_t
    {
        None = 0,
        Light,
        Full,
        Count
    };
    const wchar_t* BuildPhaseName(EBuildPhase Phase);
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
    const wchar_t* BuildFamilyName(EBuildFamily Family);

    enum class EBuildPieceKind : uint8_t
    {
        Wall = 0,
        Ramp,
        Floor,
        Roof,
        Cone,
        Count
    };
    const wchar_t* BuildPieceKindName(EBuildPieceKind Kind);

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
        // Index in the bot's book, 0 to BuildPatternBookSize - 1.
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

    struct FBuildPatternBook
    {
        uint32_t Seed = 0;
        int32_t Count = 0;
        FBuildPattern Patterns[BuildPatternBookSize];
    };

    // The bot's seed at creation: the low byte is its slot (0-255), so two bots of a lobby never share a lane.
    uint32_t BuildSeedForBot(int32_t BotIndex, uint32_t MatchSeed);

    // Computed size of the grammar (piece kinds x orientations x offsets x levels x heights x timings x families x
    // orders x step counts x move modes x piece counts), not a table of written patterns.
    uint64_t BuildGrammarCombinationCount();

    // Deterministic pattern generation from a seed and a book index.
    FBuildPattern BuildPatternForSeed(uint32_t Seed, int32_t Index);
    FBuildPatternBook BuildPatternBook(uint32_t Seed);

    // Content hash of a pattern (seed excluded) for tests and logs.
    uint64_t BuildPatternSignature(const FBuildPattern& Pattern);

    struct FBuildFightSituation
    {
        float Health = 100.0f;
        float Shield = 0.0f;
        float EnemyDistance = 0.0f;
        float EnemyHeight = 0.0f;
        bool bEnemyVisible = false;
        bool bBeingShot = false;
        bool bEnemyBoxedIn = false;
        bool bHasWeapon = false;
        bool bHasSniper = false;
        int32_t Materials = 0;
    };

    struct FBuildFightDecision
    {
        bool bEngage = false;
        int32_t PatternIndex = -1;
        uint32_t Seed = 0;
        EBuildFamily Family = EBuildFamily::SimpleWall;
        EBuildPhase Phase = EBuildPhase::None;
        float NextDecisionDelay = 0.2f;
        float PatternCooldown = 0.25f;
    };

    // Picks one of the bot's own book patterns for the current living-player phase.
    // Light phase: simple wall, short ramp or wall replacement. Full phase: all families, with jump fights the most
    // frequent and the low-health box rare (health <= BoxHealth and Roll < BoxChance).
    FBuildFightDecision ChooseBuildFight(const FBuildFightSituation& Situation, uint32_t Seed, int32_t PatternCounter, EBuildPhase Phase,
        int32_t Aggression, float TriggerDistance, int32_t MinMaterials, float BoxHealth, float BoxChance, float Roll);
}
