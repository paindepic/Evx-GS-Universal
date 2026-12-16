#pragma once

#include <cstdint>

// CustomBots build fight (docs/custom-bots/06_BUILD_FIGHT.md).
// Pure decisions and a deterministic 1000-pattern library: no engine calls and no allocation on the hot path.
namespace CustomBots
{
    // 10 archetypes x 100 variants. Every bot walks its own seeded rotation over the 1000 patterns.
    constexpr int32_t BuildFightPatternCount = 1000;
    constexpr int32_t BuildFightPatternsPerArchetype = 100;

    enum class EBuildFightStyle : uint8_t
    {
        Rusher = 0,
        HighGround,
        Turtle,
        Editor,
        Count
    };
    const wchar_t* BuildFightStyleName(EBuildFightStyle Style);

    enum class EBuildFightArchetype : uint8_t
    {
        RampRush = 0,
        DoubleRamp,
        TowerRush,
        BoxTurtle,
        HighGroundRetake,
        SidePressure,
        ProtectedRush,
        BoxPeek,
        JumpPressure,
        RampWallCover,
        Count
    };
    const wchar_t* BuildFightArchetypeName(EBuildFightArchetype Archetype);

    enum class EBuildFightPiece : uint8_t
    {
        WallForward,
        WallRight,
        WallBack,
        WallLeft,
        RampForward,
        Cone
    };

    enum class EBuildFightMove : uint8_t
    {
        Hold,
        Push,
        PushJump
    };

    // One piece of a step, relative to the bot's cell and the way to the enemy:
    // Forward cells towards the enemy, Right cells to the right, Level grid levels up.
    struct FBuildFightPiece
    {
        EBuildFightPiece Piece = EBuildFightPiece::WallForward;
        int8_t Forward = 0;
        int8_t Right = 0;
        int8_t Level = 0;
    };

    struct FBuildFightStep
    {
        static constexpr int32_t MaxPieces = 8;
        FBuildFightPiece Pieces[MaxPieces];
        int32_t NumPieces = 0;
        EBuildFightMove Move = EBuildFightMove::Hold;
        float MoveSeconds = 0.15f;
        float PieceDelay = 0.08f;
    };

    struct FBuildFightPattern
    {
        static constexpr int32_t MaxSteps = 4;
        int32_t Id = 0;
        EBuildFightArchetype Archetype = EBuildFightArchetype::RampRush;
        int32_t Variant = 0;
        int32_t Order = 0;
        int32_t Side = 0;
        int32_t Extra = 0;
        FBuildFightStep Steps[MaxSteps];
        int32_t NumSteps = 0;
    };

    // PatternId in [0, 999]: Archetype = Id / 100, Variant = Id % 100.
    // The 100 variants of an archetype combine 5 choices on beat 0, 5 on beat 1 and 4 on beat 2, plus a tempo.
    FBuildFightPattern BuildFightPattern(int32_t PatternId);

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
        int32_t Materials = 0;
    };

    struct FBuildFightDecision
    {
        bool bEngage = false;
        int32_t PatternId = -1;
        EBuildFightArchetype Archetype = EBuildFightArchetype::RampRush;
        EBuildFightStyle Style = EBuildFightStyle::Rusher;
        float NextDecisionDelay = 0.2f;
        float PatternCooldown = 0.25f;
    };

    // The bot's own fighting style, spread deterministically across the lobby.
    EBuildFightStyle BuildFightStyleForBot(int32_t BotIndex, int32_t SkillLevel);

    // Decides whether to start a build fight and which of the 1000 patterns to use (in the bot's own order).
    FBuildFightDecision ChooseBuildFight(const FBuildFightSituation& Situation, int32_t BotIndex, int32_t SkillLevel, int32_t PatternCounter,
        int32_t Aggression, float TriggerDistance, int32_t MinMaterials, float TurtleHealth);
}
