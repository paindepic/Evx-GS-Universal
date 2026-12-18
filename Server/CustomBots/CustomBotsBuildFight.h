#pragma once

#include <cstdint>

// CustomBots build pattern library (docs/custom-bots/06_BUILD_FIGHT.md).
// Pure decisions and geometry: no engine calls and no allocation on the hot path.
namespace CustomBots
{
    constexpr int32_t BuildPatternMaxSteps = 4;
    constexpr int32_t BuildPatternMaxPieces = 8;
    constexpr int32_t BuildStyleMaxPatterns = 16;
    constexpr int32_t BuildPatternVariantsPerKind = 555;
    constexpr int32_t BuildPatternKindCount = 28;
    constexpr int32_t BuildPatternComboCount = BuildPatternKindCount * BuildPatternVariantsPerKind;
    constexpr int32_t BuildMaterialMinPieces = 30;
    constexpr int32_t BuildPieceCost = 10;
    // One building level is 384 uu (the player building grid). A rush ramp never passes the build's height limit.
    constexpr float BuildLevelHeight = 384.0f;
    constexpr int32_t MaxBuildHeightLevels = 3;

    int32_t MaxRushRampLevelsForBuild(int32_t MaxFloors);
    bool CanPlaceAtBuildLevel(int32_t Level, int32_t MaxFloors);
    bool CanRaiseRushRamp(int32_t CurrentLevel, int32_t MaxLevel);
    bool ShouldStopRushRamp(bool bTargetHeightReached, int32_t CurrentLevel, int32_t MaxLevel);
    float RushRampHeightUnits(int32_t Levels);
    int32_t RushRampLevelsToTarget(float HeightDelta, int32_t MaxFloors);

    struct FBuildStep;

    // Material reserve: the bot farms when its total is under HarvestTarget or when one of wood, stone or metal
    // is under MinPerKind, never while fighting or rotating to the circle.
    int32_t TotalMaterials(int32_t Wood, int32_t Stone, int32_t Metal);
    int32_t MostNeededMaterial(int32_t Wood, int32_t Stone, int32_t Metal, int32_t MinPerKind);
    bool NeedsMaterials(int32_t Wood, int32_t Stone, int32_t Metal, int32_t HarvestTarget, int32_t MinPerKind, bool bInCombat, bool bNeedsRotation);
    bool CanAffordRushStep(int32_t Wood, int32_t Stone, int32_t Metal, int32_t PieceCost, int32_t Pieces);
    bool ShouldFallBackToGroundFight(int32_t Wood, int32_t Stone, int32_t Metal, int32_t PieceCost, bool bShotgunRush);

    enum class EBuildPhase : uint8_t
    {
        None = 0,
        Light,
        Full,
        Count
    };
    EBuildPhase BuildPhaseForAlive(int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive);

    // The 28 patterns of the library: 18 pieces/actions from v2.6.0, 6 extended constructions and 4 counter-constructions.
    enum class EBuildPatternKind : uint8_t
    {
        SimpleWall = 0,
        WallRamp,          // double mur-rampe
        RampToEnemy,
        RampUp,
        RampReturn,
        CeilingBlock,
        FloorUnder,
        ConeOnSelf,
        ConeOnEnemy,
        RetreatBox,        // 4 walls + ramp or cone
        DefensiveTower,    // wall, ramp, floor, wall
        RushRampWallRamp,  // continuous ramp-wall-ramp, 2 to 3 levels cap
        WallWindowEdit,
        EnemyConeEdit,
        EnemyRampEdit,
        RestoreEditedWall,
        RepairDamaged,
        SlowEnemy,         // wall between the bot and the enemy, then lateral ramp
        // Extended constructions (v2.12.0): faster height, exposed rush, quick level change, partial box, exit cover,
        // extra height over an existing ramp.
        DoubleRamp,
        RampSideWall,
        ConeJump,
        BoxCorner,
        ExitCover,
        HeightSurplus,
        // Counter-constructions (v2.12.0): answer the real enemy piece already detected.
        AntiBox,
        AntiTunnel,
        CounterRamp,
        AntiCone,
        Count
    };
    const wchar_t* PatternKindName(EBuildPatternKind Kind);
    const wchar_t* PatternKindLabel(EBuildPatternKind Kind);
    bool IsPiecePatternKind(EBuildPatternKind Kind);
    bool IsCounterPatternKind(EBuildPatternKind Kind);

    enum class EBuildAction : uint8_t
    {
        None = 0,
        EditWallWindow,
        EditEnemyCone,
        EditEnemyRamp,
        RestoreEditedWall,
        RepairDamaged,
        EditOwnCone,
        BreakEnemyPiece
    };

    enum class EPatternRarity : uint8_t
    {
        Common = 0,
        Rare,
        Epic
    };
    const wchar_t* PatternRarityName(EPatternRarity Rarity);

    enum class EBuildPieceKind : uint8_t
    {
        Wall = 0,
        Ramp,
        Floor,
        Roof,
        Cone,
        Count
    };

    // Orientation turns walls (forward/right/back/left) and ramps (forward/right/back/left).
    enum class EBuildMove : uint8_t
    {
        Hold = 0,
        Push,
        PushJump
    };

    // One piece relative to the bot's cell: Forward cells towards the enemy, Right cells to the right, Level levels up.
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
        // Combination index in the 15540-pattern library, 0 to BuildPatternComboCount - 1.
        int32_t Id = 0;
        uint32_t Seed = 0;
        EBuildPatternKind Kind = EBuildPatternKind::SimpleWall;
        EPatternRarity Rarity = EPatternRarity::Common;
        EBuildPhase MinPhase = EBuildPhase::Light;
        EBuildAction Action = EBuildAction::None;
        int32_t TargetHeight = 1;
        uint8_t Orientation = 0;
        int32_t Order = 0;
        int32_t TimingIndex = 0;
        float Timing = 0.08f;
        int32_t Variant = 0;
        FBuildStep Steps[BuildPatternMaxSteps];
        int32_t NumSteps = 0;
    };

    // Pure builders: one per pattern. Variant selects offsets/order/timing; the height cap bounds every ramp climb.
    FBuildPattern BuildSimpleWallPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildWallRampPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildRampToEnemyPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildRampUpPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildRampReturnPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildCeilingBlockPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildFloorUnderPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildConeOnSelfPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildConeOnEnemyPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildRetreatBoxPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildDefensiveTowerPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildRushRampWallRampPattern(uint32_t Seed, int32_t Variant, int32_t MaxLevels);
    FBuildPattern BuildWallWindowEditPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildEnemyConeEditPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildEnemyRampEditPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildRestoreEditedWallPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildRepairDamagedPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildSlowEnemyPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildDoubleRampPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildRampSideWallPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildConeJumpPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildBoxCornerPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildExitCoverPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildHeightSurplusPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildAntiBoxPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildAntiTunnelPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildCounterRampPattern(uint32_t Seed, int32_t Variant);
    FBuildPattern BuildAntiConePattern(uint32_t Seed, int32_t Variant);

    // One combination of the 15540-combination library, deterministic and allocation-free.
    EPatternRarity PatternRarityOfCombo(int32_t ComboIndex);
    EBuildPatternKind PatternKindOfCombo(int32_t ComboIndex);
    FBuildPattern BuildPatternForCombo(uint32_t Seed, int32_t ComboIndex);
    // Pattern of the bot's own style at Index (0 to Style.PatternCount - 1).
    uint32_t BuildSeedForBot(int32_t BotIndex, uint32_t MatchSeed);
    FBuildPattern BuildPatternForSeed(uint32_t Seed, int32_t Index);

    // One bot's subset and preferred order, drawn from the match seed and its index.
    struct FBuildStyle
    {
        uint32_t Seed = 0;
        int32_t PatternCount = 0;
        EBuildPatternKind Order[BuildStyleMaxPatterns] = {};
        int32_t Combos[BuildStyleMaxPatterns] = {};
        EPatternRarity Rarities[BuildStyleMaxPatterns] = {};
        int32_t MaterialOrder[3] = { 0, 1, 2 };
    };
    // Every style keeps at least one box, one rush and one cone; two bots get different subsets/orders.
    FBuildStyle BuildStyleForBot(uint32_t Seed);
    bool StyleHasPattern(const FBuildStyle& Style, EBuildPatternKind Kind);
    int32_t FindStylePattern(const FBuildStyle& Style, EBuildPatternKind Kind);

    // Combat role of a style: box (defends and shoots from the box), rush (takes height, then finishes with the
    // shotgun) or cone/edit (plays contact). Derived from the seed so two styles differ in the same situation.
    enum class EBuildStyleRole : uint8_t
    {
        Box = 0,
        Rush,
        ConeEdit,
        Count
    };
    const wchar_t* BuildStyleRoleName(EBuildStyleRole Role);
    EBuildStyleRole BuildStyleRole(const FBuildStyle& Style);

    // Combat profile derived from the existing style role (no new style, no duplicated data): aggressive Rush engages
    // farther and builds fewer pieces before its first shot; balanced ConeEdit sits in between; prudent Box engages
    // closer, builds more pieces first and gives more decisions to defense and healing.
    struct FBuildStyleCombatProfile
    {
        EBuildStyleRole Role = EBuildStyleRole::ConeEdit;
        float EngageDistanceScale = 1.0f;
        int32_t PiecesBeforeShot = 2;
        float DefenseShare = 0.50f;
        float HealShare = 0.40f;
    };
    // The style seed (already derived from the match seed and the bot index) gives each bot a stable, bounded variation
    // around its role: two bots of the same role differ in engagement reach, pieces before the first shot and heal share,
    // while staying inside their role's bounds. No per-bot config and no duplicated style data.
    FBuildStyleCombatProfile BuildStyleCombatProfile(EBuildStyleRole Role, uint32_t Seed);

    // Team build support (v2.11.0): duo coordination and downed/healing cover use the same pieces and queue.
    enum class ETeamBuildSupport : uint8_t
    {
        None = 0,
        CoverDowned,
        CoverHealing,
        ProtectMate,
        BreakEnemyPiece,
        HighGroundSpread,
        Count
    };
    const wchar_t* TeamBuildSupportName(ETeamBuildSupport Support);

    struct FTeamBuildSituation
    {
        bool bTeammateNearby = false;
        float TeammateDistance = 0.0f;
        bool bTeammateBuilding = false;
        bool bTeammateDown = false;
        bool bTeammateHealing = false;
        bool bTeammateHighGround = false;
        bool bSelfHighGround = false;
        bool bSameHighGroundCell = false;
        bool bMateHasCover = false;
        bool bThreatKnown = false;
        bool bThreatNearby = false;
        bool bMateWallWouldBlockLine = false;
        bool bOwnWallWouldBlockLine = false;
        bool bEnemyPieceBlocksMate = false;
        bool bEnemyPieceBlocksSelf = false;
        bool bBlockingPieceIsCone = false;
        bool bBlockingPieceIsRamp = false;
        bool bCanPay = false;
        uint8_t MateEdgeSide = 1;
    };

    struct FTeamBuildDecision
    {
        ETeamBuildSupport Support = ETeamBuildSupport::None;
        EBuildPatternKind Pattern = EBuildPatternKind::SimpleWall;
        bool bBuildPiece = false;
        bool bUseBox = false;
        bool bUseCone = false;
        bool bUseEdgeWall = false;
        bool bProtectThreatSide = false;
        bool bAvoidMateLine = false;
        bool bBreakEnemyPiece = false;
        bool bMatePieceFirst = false;
        bool bSpreadEdge = false;
        bool bMoveToEdge = false;
        uint8_t EdgeSide = 1;
    };
    // Pure team decision: cover a downed or healing teammate first, break an enemy piece that blocks the mate or the
    // bot's fire, split two teammates on high ground across different edges, then protect a building teammate on the
    // threat side without crossing the mate's firing line or movement.
    FTeamBuildDecision ChooseTeamBuildSupport(const FTeamBuildSituation& Situation, uint32_t Seed);
    // Next piece pattern of the style after CurrentSlot (wraps once); skips action patterns, and the box when asked.
    int32_t NextBuildStyleSlot(const FBuildStyle& Style, int32_t CurrentSlot, bool bSkipBox);

    enum class EHeldWeapon : uint8_t
    {
        None = 0,
        Shotgun,
        Rifle,
        Sniper,
        Explosive,
        Pickaxe
    };

    struct FBuildFightSituation
    {
        float Health = 100.0f;
        float Shield = 0.0f;
        float EnemyDistance = 0.0f;
        float HeightDelta = 0.0f;
        float Slope = 0.0f;
        bool bEnemyVisible = false;
        bool bBeingShot = false;
        bool bHasWeapon = false;
        bool bHasSniper = false;
        bool bHasShotgun = false;
        bool bHasHealItem = false;
        bool bShotgunRush = false;
        bool bEnemyAbove = false;
        bool bEnemyRushing = false;
        bool bEnemyHeavyArmed = false;
        bool bIndoors = false;
        bool bOnRoof = false;
        bool bDamagedPieceNearby = false;
        bool bEditedWallOpen = false;
        bool bEnemyWallBlocks = false;
        bool bOwnWallBlocks = false;
        bool bOwnConeBlocks = false;
        bool bEnemyConeBlocks = false;
        bool bEnemyRampBlocks = false;
        // Advanced buildfight inputs (v2.9.0): incoming fire from above, reload, recent damage taken and a heavily
        // damaged own piece nearby (see docs/custom-bots/06_BUILD_FIGHT.md).
        bool bFireFromAbove = false;
        bool bReloading = false;
        float RecentDamage = 0.0f;
        bool bPieceHeavyDamage = false;
        // Combat decisions (v2.10.0): a third enemy is close, and the current enemy is moving away from the bot.
        bool bThirdPartyNearby = false;
        bool bEnemyFleeing = false;
        EHeldWeapon HeldWeapon = EHeldWeapon::None;
        int32_t Materials = 0;
        int32_t Wood = 0;
        int32_t Stone = 0;
        int32_t Metal = 0;
    };

    struct FBuildFightDecision
    {
        bool bEngage = false;
        int32_t PatternIndex = -1;
        int32_t ComboIndex = -1;
        uint32_t Seed = 0;
        EBuildPatternKind Kind = EBuildPatternKind::SimpleWall;
        EPatternRarity Rarity = EPatternRarity::Common;
        EBuildAction Action = EBuildAction::None;
        int32_t MaterialKind = -1;
        float NextDecisionDelay = 0.2f;
        float PatternCooldown = 0.25f;
    };

    // Tactical material (v2.9.0): fast exchanges use wood, sustained pressure keeps stone/brick or metal for heavy
    // damage and a damaged piece; the choice always stays inside the counts that can pay the cost.
    enum class EBuildMaterialPressure : uint8_t
    {
        FastExchange = 0,
        Sustained,
        Heavy,
        Count
    };
    const wchar_t* BuildMaterialPressureName(EBuildMaterialPressure Pressure);
    int32_t ChooseBuildMaterial(int32_t Wood, int32_t Stone, int32_t Metal, int32_t Cost, EBuildMaterialPressure Pressure,
        bool bEnemyFar, bool bEnemyHeavyArmed);

    // Picks a style pattern from the situation: distance, height, terrain, health/shield, held weapon, materials and
    // the match seed. Roll is in [0, 1) and only breaks ties for variety. No engine call.
    FBuildFightDecision ChooseBuildPattern(const FBuildFightSituation& Situation, const FBuildStyle& Style, int32_t PatternCounter,
        EBuildPhase Phase, int32_t Aggression, float TriggerDistance, int32_t MinMaterials, float BoxHealth, float BoxChance, float Roll);

    // Rush step helper (ramp + wall + floor) at Level, capped by the build height limit.
    FBuildStep BuildRushRampStep(int32_t Level, int32_t MaxLevel, bool bEnemyAbove, int32_t Variant);

    // Buildfight combat loop (docs/custom-bots/03_COMBAT_AND_TURBO_BUILDING.md and 06_BUILD_FIGHT.md).
    // The mode is chosen on every tick from the situation, the bot style and the combat memory; the loop decision
    // keeps the bot shooting between bursts, moving, jumping and editing while a piece goes up.
    enum class EBuildFightMode : uint8_t
    {
        None = 0,
        Rush,
        Defense,
        Height,
        Edit,
        Repair,
        Fallback,
        Count
    };
    const wchar_t* BuildFightModeName(EBuildFightMode Mode);

    struct FBuildFightCombatState
    {
        float TimeSinceLastShot = 10.0f;
        float TimeSinceDamage = 10.0f;
        bool bSameAttacker = false;
        bool bEnemyRushing = false;
        bool bIndoors = false;
        bool bUnderRoof = false;
        bool bOwnWallBlocks = false;
        bool bOwnConeBlocks = false;
        bool bEnemyPieceBlocks = false;
        bool bEditedPieceOpen = false;
        bool bShotSinceEdit = false;
        bool bDamagedPieceNearby = false;
        bool bContactConePlaced = false;
        bool bOverheadConePlaced = false;
        bool bBoxClosed = false;
        bool bAllyInLine = false;
        // First shot waits for the style's pieces; default true keeps a fight already started firing.
        bool bFirstShotFired = true;
        int32_t PiecesPlaced = 0;
        float TimeSinceEdit = 0.0f;
        int32_t RushLevel = 0;
        int32_t MaxRushLevels = MaxBuildHeightLevels;
    };

    // End-of-exchange exit (v2.10.0): the loop stops building and the brain resumes its existing action (rotation,
    // heal, loot or objective) with no piece left in the queue.
    enum class EBuildFightExitReason : uint8_t
    {
        None = 0,
        NoMaterials,
        LowHealth,
        OutOfReach,
        ThirdParty,
        Count
    };
    const wchar_t* BuildFightExitReasonName(EBuildFightExitReason Reason);

    struct FBuildFightLoopDecision
    {
        EBuildFightMode Mode = EBuildFightMode::None;
        bool bBuildPiece = false;
        EBuildPatternKind Pattern = EBuildPatternKind::SimpleWall;
        bool bShoot = false;
        bool bJump = false;
        bool bStrafe = false;
        bool bTakeHeight = false;
        bool bDescend = false;
        bool bEdit = false;
        bool bEditOwnCone = false;
        bool bRestore = false;
        bool bRepair = false;
        bool bBreakEnemyPiece = false;
        bool bHeal = false;
        bool bConeRequired = false;
        // Advanced techniques (v2.9.0), composed from the existing pieces patterns and the same build queue.
        bool bTunnel = false;
        bool bRetakeHeight = false;
        bool bOverheadCone = false;
        bool bSideWall = false;
        bool bBoxExit = false;
        // Combat decisions (v2.10.0): attack window through an edited piece, line-of-sight angle search, construction
        // pursuit, high ground kept, clean end-of-exchange exit with its reason and the style heal threshold.
        bool bAttackWindow = false;
        bool bSeekAngle = false;
        bool bPursue = false;
        bool bHoldHeight = false;
        bool bDisengage = false;
        EBuildFightExitReason ExitReason = EBuildFightExitReason::None;
        float HealThreshold = 0.0f;
        uint8_t SideWallOrientation = 1;
        float ClimbDelay = 0.10f;
        int32_t MaterialKind = -1;
        float StrafeInterval = 0.32f;
        float ShotSpacing = 0.16f;
        float ThinkDelay = 0.10f;
        float MaxActionGap = 0.35f;
    };

    // Pure mode decision: None outside the trigger reach, then Repair, Edit, Defense (40 HP or no shield, or hit by
    // the same enemy), Height (capped by MaxBuildHeightLevels, never indoors or under a roof), Rush (shotgun or contact)
    // and Fallback (no material or no preferred style pattern). No engine call.
    EBuildFightMode ChooseBuildFightMode(const FBuildFightSituation& Situation, const FBuildFightCombatState& State, const FBuildStyle& Style,
        float BoxHealth, float TriggerDistance);

    // Pure per-tick loop decision: keeps firing with line of sight, no ally in line and ShotSpacing elapsed since the last
    // shot, builds a piece without waiting for the shot spacing (except a contact cone that goes up before the shot),
    // jumps and strafes under fire, edits or restores a wall, breaks an enemy rush piece, repairs a damaged piece and
    // descends at contact. Style role changes the pattern chosen in the same situation; every delay stays under 0.4 s.
    FBuildFightLoopDecision ChooseBuildFightLoop(const FBuildFightSituation& Situation, const FBuildFightCombatState& State, const FBuildStyle& Style,
        float BoxHealth, float TriggerDistance);

    // Advanced buildfight steps (v2.9.0). Each composes the existing piece kinds for the buildfight queue: tunnel
    // (two side walls, roof, front wall and ramp), retake height (ramp, wall, cone under the feet and overhead cone
    // under the height cap), and one lateral wall on the exposed side (orientation 1 right or 3 left).
    FBuildStep BuildTunnelCoverStep(uint32_t Seed);
    FBuildStep BuildRetakeHeightStep(int32_t Level, int32_t MaxLevel, uint32_t Seed);
    FBuildStep BuildSideWallStep(uint8_t Orientation);
}
