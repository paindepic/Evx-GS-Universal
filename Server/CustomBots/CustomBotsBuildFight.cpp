#include "pch.h"

#include "CustomBots/CustomBotsBuildFight.h"

namespace
{
    using namespace CustomBots;

    EBuildMaterialPressure MaterialPressureOf(const FBuildFightSituation& Situation)
    {
        const bool bHeavyHit = Situation.RecentDamage >= 35.0f || Situation.bPieceHeavyDamage
            || (Situation.bBeingShot && (Situation.Health <= 60.0f || Situation.bEnemyAbove || Situation.bFireFromAbove));
        if (bHeavyHit)
        {
            return EBuildMaterialPressure::Heavy;
        }
        if (Situation.bShotgunRush || Situation.EnemyDistance <= 450.0f || Situation.bReloading)
        {
            return EBuildMaterialPressure::FastExchange;
        }
        return EBuildMaterialPressure::Sustained;
    }

    int32_t ClampInt(int32_t Value, int32_t Min, int32_t Max)
    {
        return Value < Min ? Min : Value > Max ? Max : Value;
    }

    float ClampFloat(float Value, float Min, float Max)
    {
        return Value < Min ? Min : Value > Max ? Max : Value;
    }

    int32_t ModPositive(int32_t Value, int32_t Divisor)
    {
        const int32_t Remainder = Value % Divisor;
        return Remainder < 0 ? Remainder + Divisor : Remainder;
    }

    uint32_t Hash32(uint32_t Value)
    {
        Value ^= Value >> 16;
        Value *= 0x7FEB352Du;
        Value ^= Value >> 15;
        Value *= 0x846CA68Bu;
        Value ^= Value >> 16;
        return Value;
    }

    uint32_t NextRandom(uint32_t& State)
    {
        State ^= State << 13;
        State ^= State >> 17;
        State ^= State << 5;
        return State;
    }

    bool HasPiece(const FBuildStep& Step, EBuildPieceKind Kind, int32_t Forward, int32_t Right, int32_t Level, uint8_t Orientation)
    {
        for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
        {
            const FBuildPieceSpec& Existing = Step.Pieces[Index];
            if (Existing.Kind == Kind && Existing.Forward == Forward && Existing.Right == Right && Existing.Level == Level
                && Existing.Orientation == Orientation)
            {
                return true;
            }
        }
        return false;
    }

    void AddPiece(FBuildStep& Step, EBuildPieceKind Kind, int32_t Forward, int32_t Right, int32_t Level, uint8_t Orientation)
    {
        const int32_t SafeForward = ClampInt(Forward, -1, 3);
        const int32_t SafeRight = ClampInt(Right, -2, 2);
        const int32_t SafeLevel = ClampInt(Level, 0, 4);
        const uint8_t SafeOrientation = static_cast<uint8_t>(Orientation % 4u);
        if (Step.NumPieces >= BuildPatternMaxPieces || HasPiece(Step, Kind, SafeForward, SafeRight, SafeLevel, SafeOrientation))
        {
            return;
        }
        FBuildPieceSpec& Added = Step.Pieces[Step.NumPieces++];
        Added.Kind = Kind;
        Added.Forward = static_cast<int8_t>(SafeForward);
        Added.Right = static_cast<int8_t>(SafeRight);
        Added.Level = static_cast<int8_t>(SafeLevel);
        Added.Orientation = SafeOrientation;
    }

    void SetMove(FBuildStep& Step, EBuildMove Move, float Seconds)
    {
        Step.Move = Move;
        Step.MoveSeconds = Seconds;
    }

    // A cone needs the walls below it when the structural grid is asked, so it stays last in its step.
    void MoveConesLast(FBuildStep& Step)
    {
        FBuildPieceSpec Ordered[BuildPatternMaxPieces];
        int32_t Count = 0;
        for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
        {
            if (Step.Pieces[Index].Kind != EBuildPieceKind::Cone)
            {
                Ordered[Count++] = Step.Pieces[Index];
            }
        }
        for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
        {
            if (Step.Pieces[Index].Kind == EBuildPieceKind::Cone)
            {
                Ordered[Count++] = Step.Pieces[Index];
            }
        }
        for (int32_t Index = 0; Index < Count; ++Index)
        {
            Step.Pieces[Index] = Ordered[Index];
        }
    }

    struct FPatternSeedFields
    {
        int32_t Orientation = 0;
        int32_t Side = 0;
        int32_t Order = 0;
        int32_t TimingIndex = 0;
        int32_t Levels = 1;
    };

    FPatternSeedFields FieldsOf(uint32_t Seed, int32_t Variant)
    {
        FPatternSeedFields Fields;
        const int32_t Lane = static_cast<int32_t>(Seed & 0xFFu);
        Fields.Orientation = ModPositive(Variant + Lane, 4);
        Fields.Side = ModPositive(Variant / 4 + Lane, 3) - 1;
        Fields.Order = ModPositive(Variant / 12 + Lane / 4, 4);
        Fields.TimingIndex = ModPositive(Variant / 48 + Lane / 16, 16);
        Fields.Levels = 1 + ModPositive(Variant / 5 + Lane / 8, 3);
        return Fields;
    }

    void BeginPattern(FBuildPattern& Pattern, EBuildPatternKind Kind, uint32_t Seed, int32_t Variant, EBuildPhase MinPhase)
    {
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        Pattern.Seed = Seed;
        Pattern.Kind = Kind;
        Pattern.Variant = Variant;
        Pattern.MinPhase = MinPhase;
        Pattern.Orientation = static_cast<uint8_t>(Fields.Orientation);
        Pattern.Order = Fields.Order;
        Pattern.TimingIndex = Fields.TimingIndex;
        Pattern.Timing = 0.040f + 0.006f * static_cast<float>(Fields.TimingIndex);
    }

    void FinishStep(FBuildStep& Step, EBuildPatternKind Kind, const FPatternSeedFields& Fields, int32_t StepIndex, bool bConeLast)
    {
        if (bConeLast)
        {
            MoveConesLast(Step);
        }
        const float Timing = 0.040f + 0.006f * static_cast<float>(Fields.TimingIndex);
        Step.PieceDelay = ClampFloat(Timing + 0.004f * static_cast<float>((StepIndex + Fields.Order) % 3), 0.04f, 0.14f);
        if (Step.Move != EBuildMove::Hold)
        {
            Step.MoveSeconds = ClampFloat(Step.MoveSeconds + 0.012f * static_cast<float>(Fields.TimingIndex % 4), 0.15f, 0.90f);
        }
        (void)Kind;
    }

    void FinishPattern(FBuildPattern& Pattern, uint32_t Seed, int32_t Variant)
    {
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        for (int32_t StepIndex = 0; StepIndex < Pattern.NumSteps && StepIndex < BuildPatternMaxSteps; ++StepIndex)
        {
            FBuildStep& Step = Pattern.Steps[StepIndex];
            FinishStep(Step, Pattern.Kind, Fields, StepIndex, true);
        }
    }

    void FillBox(FBuildPattern& Pattern, uint32_t Seed, int32_t Variant)
    {
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        const uint8_t StartOrientation = static_cast<uint8_t>(ModPositive(Fields.Orientation + Fields.Side + 4, 4));
        FBuildStep& Shell = Pattern.Steps[0];
        for (int32_t Index = 0; Index < 4; ++Index)
        {
            AddPiece(Shell, EBuildPieceKind::Wall, 0, 0, 0, static_cast<uint8_t>((StartOrientation + Index) % 4));
        }
        SetMove(Shell, EBuildMove::Hold, 0.12f);
        // Complete box: four walls and a roof (cone or flat roof) above the head; the floor is the existing ground.
        FBuildStep& Top = Pattern.Steps[1];
        if (ModPositive(Variant + static_cast<int32_t>(Seed & 0xFFu), 2) == 0)
        {
            AddPiece(Top, EBuildPieceKind::Cone, 0, 0, 1, StartOrientation);
        }
        else
        {
            AddPiece(Top, EBuildPieceKind::Roof, 0, 0, 1, 0);
        }
        SetMove(Top, EBuildMove::Hold, 0.12f);
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 1;
        Pattern.Orientation = StartOrientation;
    }

    void FillTower(FBuildPattern& Pattern, uint32_t Seed, int32_t Variant)
    {
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        const uint8_t Side = static_cast<uint8_t>(Fields.Side >= 0 ? 1 : 3);
        FBuildStep& Base = Pattern.Steps[0];
        AddPiece(Base, EBuildPieceKind::Wall, 0, 0, 0, 0);
        AddPiece(Base, EBuildPieceKind::Ramp, 0, 0, 0, 0);
        SetMove(Base, EBuildMove::Push, 0.34f);
        FBuildStep& Top = Pattern.Steps[1];
        AddPiece(Top, EBuildPieceKind::Floor, 1, 0, 1, 0);
        AddPiece(Top, EBuildPieceKind::Wall, 1, 0, 1, 0);
        if (Fields.Levels >= 2)
        {
            AddPiece(Top, EBuildPieceKind::Wall, 1, 0, 1, Side);
        }
        SetMove(Top, EBuildMove::Hold, 0.18f);
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 2;
    }

    void FillRush(FBuildPattern& Pattern, uint32_t Seed, int32_t Variant, int32_t MaxLevels)
    {
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        const int32_t Limit = MaxRushRampLevelsForBuild(MaxLevels);
        const int32_t Levels = ClampInt(2 + ModPositive(Variant + static_cast<int32_t>(Seed & 0xFFu), 2), 2, Limit);
        for (int32_t Level = 0; Level < Levels; ++Level)
        {
            FBuildStep& Step = Pattern.Steps[Level];
            AddPiece(Step, EBuildPieceKind::Ramp, Level, 0, Level, 0);
            const uint8_t Side = static_cast<uint8_t>((Level + Fields.Order) % 2 == 0 ? 1 : 3);
            AddPiece(Step, EBuildPieceKind::Wall, Level, 0, Level, Side);
            if (Level == Levels - 1)
            {
                AddPiece(Step, EBuildPieceKind::Floor, Level, 0, Level, 0);
            }
            SetMove(Step, EBuildMove::PushJump, 0.32f);
        }
        Pattern.NumSteps = Levels;
        Pattern.TargetHeight = Levels;
    }

    EBuildAction ActionForKind(EBuildPatternKind Kind)
    {
        switch (Kind)
        {
        case EBuildPatternKind::WallWindowEdit: return EBuildAction::EditWallWindow;
        case EBuildPatternKind::EnemyConeEdit: return EBuildAction::EditEnemyCone;
        case EBuildPatternKind::EnemyRampEdit: return EBuildAction::EditEnemyRamp;
        case EBuildPatternKind::RestoreEditedWall: return EBuildAction::RestoreEditedWall;
        case EBuildPatternKind::RepairDamaged: return EBuildAction::RepairDamaged;
        case EBuildPatternKind::AntiBox: return EBuildAction::BreakEnemyPiece;
        case EBuildPatternKind::AntiCone: return EBuildAction::EditEnemyCone;
        default: return EBuildAction::None;
        }
    }

    FBuildPattern MakePattern(EBuildPatternKind Kind, uint32_t Seed, int32_t Variant, EBuildPhase MinPhase = EBuildPhase::Light)
    {
        FBuildPattern Pattern;
        BeginPattern(Pattern, Kind, Seed, Variant, MinPhase);
        Pattern.Action = ActionForKind(Kind);
        return Pattern;
    }
}

namespace CustomBots
{
    const wchar_t* PatternKindName(EBuildPatternKind Kind)
    {
        switch (Kind)
        {
        case EBuildPatternKind::SimpleWall: return L"simple_wall";
        case EBuildPatternKind::WallRamp: return L"wall_ramp";
        case EBuildPatternKind::RampToEnemy: return L"ramp_to_enemy";
        case EBuildPatternKind::RampUp: return L"ramp_up";
        case EBuildPatternKind::RampReturn: return L"ramp_return";
        case EBuildPatternKind::CeilingBlock: return L"ceiling_block";
        case EBuildPatternKind::FloorUnder: return L"floor_under";
        case EBuildPatternKind::ConeOnSelf: return L"cone_on_self";
        case EBuildPatternKind::ConeOnEnemy: return L"cone_on_enemy";
        case EBuildPatternKind::RetreatBox: return L"retreat_box";
        case EBuildPatternKind::DefensiveTower: return L"defensive_tower";
        case EBuildPatternKind::RushRampWallRamp: return L"rush_ramp_wall_ramp";
        case EBuildPatternKind::WallWindowEdit: return L"wall_window_edit";
        case EBuildPatternKind::EnemyConeEdit: return L"enemy_cone_edit";
        case EBuildPatternKind::EnemyRampEdit: return L"enemy_ramp_edit";
        case EBuildPatternKind::RestoreEditedWall: return L"restore_edited_wall";
        case EBuildPatternKind::RepairDamaged: return L"repair_damaged";
        case EBuildPatternKind::SlowEnemy: return L"slow_enemy";
        case EBuildPatternKind::DoubleRamp: return L"double_ramp";
        case EBuildPatternKind::RampSideWall: return L"ramp_side_wall";
        case EBuildPatternKind::ConeJump: return L"cone_jump";
        case EBuildPatternKind::BoxCorner: return L"box_corner";
        case EBuildPatternKind::ExitCover: return L"exit_cover";
        case EBuildPatternKind::HeightSurplus: return L"height_surplus";
        case EBuildPatternKind::AntiBox: return L"anti_box";
        case EBuildPatternKind::AntiTunnel: return L"anti_tunnel";
        case EBuildPatternKind::CounterRamp: return L"counter_ramp";
        case EBuildPatternKind::AntiCone: return L"anti_cone";
        default: return L"none";
        }
    }

    const wchar_t* PatternKindLabel(EBuildPatternKind Kind)
    {
        switch (Kind)
        {
        case EBuildPatternKind::SimpleWall: return L"mur simple";
        case EBuildPatternKind::WallRamp: return L"double mur-rampe";
        case EBuildPatternKind::RampToEnemy: return L"rampe vers l'ennemi";
        case EBuildPatternKind::RampUp: return L"rampe vers le haut";
        case EBuildPatternKind::RampReturn: return L"rampe en retour";
        case EBuildPatternKind::CeilingBlock: return L"plafond bloquant";
        case EBuildPatternKind::FloorUnder: return L"plancher sous soi";
        case EBuildPatternKind::ConeOnSelf: return L"cône sur soi";
        case EBuildPatternKind::ConeOnEnemy: return L"cône sur l'ennemi";
        case EBuildPatternKind::RetreatBox: return L"boîte de retraite";
        case EBuildPatternKind::DefensiveTower: return L"tour défensive";
        case EBuildPatternKind::RushRampWallRamp: return L"rush rampe-mur-rampe";
        case EBuildPatternKind::WallWindowEdit: return L"édition de mur (fenêtre de tir)";
        case EBuildPatternKind::EnemyConeEdit: return L"édition de cône adverse";
        case EBuildPatternKind::EnemyRampEdit: return L"édition de rampe adverse";
        case EBuildPatternKind::RestoreEditedWall: return L"repose du mur édité";
        case EBuildPatternKind::RepairDamaged: return L"réparation d'une pièce";
        case EBuildPatternKind::SlowEnemy: return L"ralentissement (mur et rampe latérale)";
        case EBuildPatternKind::DoubleRamp: return L"double rampe";
        case EBuildPatternKind::RampSideWall: return L"rampe et mur latéral";
        case EBuildPatternKind::ConeJump: return L"cône-saut";
        case EBuildPatternKind::BoxCorner: return L"coin de boîte";
        case EBuildPatternKind::ExitCover: return L"couverture de sortie";
        case EBuildPatternKind::HeightSurplus: return L"surcroît de hauteur";
        case EBuildPatternKind::AntiBox: return L"anti-boîte";
        case EBuildPatternKind::AntiTunnel: return L"anti-tunnel";
        case EBuildPatternKind::CounterRamp: return L"contre-rampe";
        case EBuildPatternKind::AntiCone: return L"anti-cône";
        default: return L"aucun";
        }
    }

    const wchar_t* PatternRarityName(EPatternRarity Rarity)
    {
        switch (Rarity)
        {
        case EPatternRarity::Common: return L"commune";
        case EPatternRarity::Rare: return L"rare";
        case EPatternRarity::Epic: return L"épique";
        default: return L"commune";
        }
    }

    EBuildPhase BuildPhaseForAlive(int32_t AlivePlayers, int32_t LightAlive, int32_t FullAlive)
    {
        const int32_t Full = FullAlive < 0 ? 0 : FullAlive;
        int32_t Light = LightAlive < 0 ? 0 : LightAlive;
        if (Light <= Full)
        {
            Light = Full + 1;
        }
        if (AlivePlayers <= 0)
        {
            return EBuildPhase::None;
        }
        if (AlivePlayers <= Full)
        {
            return EBuildPhase::Full;
        }
        if (AlivePlayers <= Light)
        {
            return EBuildPhase::Light;
        }
        return EBuildPhase::None;
    }

    int32_t MaxRushRampLevelsForBuild(int32_t MaxFloors)
    {
        return ClampInt(MaxFloors, 1, MaxBuildHeightLevels);
    }

    bool CanPlaceAtBuildLevel(int32_t Level, int32_t MaxFloors)
    {
        return Level >= 0 && Level < MaxRushRampLevelsForBuild(MaxFloors);
    }

    bool CanRaiseRushRamp(int32_t CurrentLevel, int32_t MaxLevel)
    {
        return CurrentLevel >= 0 && CurrentLevel < MaxRushRampLevelsForBuild(MaxLevel);
    }

    bool ShouldStopRushRamp(bool bTargetHeightReached, int32_t CurrentLevel, int32_t MaxLevel)
    {
        return bTargetHeightReached || !CanRaiseRushRamp(CurrentLevel, MaxLevel);
    }

    float RushRampHeightUnits(int32_t Levels)
    {
        return static_cast<float>(ClampInt(Levels, 0, MaxBuildHeightLevels)) * BuildLevelHeight;
    }

    int32_t RushRampLevelsToTarget(float HeightDelta, int32_t MaxFloors)
    {
        if (!(HeightDelta > 0.0f))
        {
            return 0;
        }
        const int32_t MaxLevels = MaxRushRampLevelsForBuild(MaxFloors);
        const int32_t Needed = static_cast<int32_t>((HeightDelta + BuildLevelHeight - 1.0f) / BuildLevelHeight);
        return ClampInt(Needed, 1, MaxLevels);
    }

    int32_t TotalMaterials(int32_t Wood, int32_t Stone, int32_t Metal)
    {
        return (Wood > 0 ? Wood : 0) + (Stone > 0 ? Stone : 0) + (Metal > 0 ? Metal : 0);
    }

    int32_t MostNeededMaterial(int32_t Wood, int32_t Stone, int32_t Metal, int32_t MinPerKind)
    {
        const int32_t Values[3] = { Wood, Stone, Metal };
        const int32_t Floor = MinPerKind > 0 ? MinPerKind : 0;
        int32_t Best = -1;
        int32_t BestValue = Floor;
        for (int32_t Kind = 0; Kind < 3; ++Kind)
        {
            if (Values[Kind] < BestValue)
            {
                BestValue = Values[Kind];
                Best = Kind;
            }
        }
        return Best;
    }

    bool NeedsMaterials(int32_t Wood, int32_t Stone, int32_t Metal, int32_t HarvestTarget, int32_t MinPerKind, bool bInCombat, bool bNeedsRotation)
    {
        if (bInCombat || bNeedsRotation)
        {
            return false;
        }
        const int32_t Target = HarvestTarget > 0 ? HarvestTarget : 0;
        return TotalMaterials(Wood, Stone, Metal) < Target || MostNeededMaterial(Wood, Stone, Metal, MinPerKind) >= 0;
    }

    bool CanAffordRushStep(int32_t Wood, int32_t Stone, int32_t Metal, int32_t PieceCost, int32_t Pieces)
    {
        const int32_t Cost = PieceCost > 0 ? PieceCost : 0;
        const int32_t Count = Pieces > 0 ? Pieces : 1;
        const int32_t Best = Wood > Stone ? (Wood > Metal ? Wood : Metal) : (Stone > Metal ? Stone : Metal);
        return Best >= Cost * Count;
    }

    bool ShouldFallBackToGroundFight(int32_t Wood, int32_t Stone, int32_t Metal, int32_t PieceCost, bool bShotgunRush)
    {
        return bShotgunRush && !CanAffordRushStep(Wood, Stone, Metal, PieceCost, 1);
    }

    FBuildPattern BuildSimpleWallPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::SimpleWall, Seed, Variant);
        FBuildStep& Step = Pattern.Steps[0];
        AddPiece(Step, EBuildPieceKind::Wall, 0, 0, 0, 0);
        SetMove(Step, EBuildMove::Hold, 0.15f);
        Pattern.NumSteps = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildWallRampPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::WallRamp, Seed, Variant);
        FBuildStep& Step = Pattern.Steps[0];
        AddPiece(Step, EBuildPieceKind::Wall, 0, 0, 0, 0);
        AddPiece(Step, EBuildPieceKind::Ramp, 0, 0, 0, 0);
        SetMove(Step, EBuildMove::Hold, 0.15f);
        Pattern.NumSteps = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildRampToEnemyPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::RampToEnemy, Seed, Variant);
        FBuildStep& Step = Pattern.Steps[0];
        AddPiece(Step, EBuildPieceKind::Ramp, 0, 0, 0, 0);
        SetMove(Step, EBuildMove::Push, 0.34f);
        Pattern.NumSteps = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildRampUpPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::RampUp, Seed, Variant);
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        const int32_t Levels = ClampInt(1 + (Fields.Levels % 2), 1, MaxBuildHeightLevels);
        for (int32_t Level = 0; Level < Levels; ++Level)
        {
            FBuildStep& Step = Pattern.Steps[Level];
            AddPiece(Step, EBuildPieceKind::Ramp, Level, 0, Level, 0);
            SetMove(Step, EBuildMove::Push, 0.34f);
        }
        Pattern.NumSteps = Levels;
        Pattern.TargetHeight = Levels;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildRampReturnPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::RampReturn, Seed, Variant);
        FBuildStep& Step = Pattern.Steps[0];
        AddPiece(Step, EBuildPieceKind::Ramp, 0, 0, 0, 2);
        SetMove(Step, EBuildMove::Hold, 0.20f);
        Pattern.NumSteps = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildCeilingBlockPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::CeilingBlock, Seed, Variant);
        FBuildStep& Step = Pattern.Steps[0];
        AddPiece(Step, EBuildPieceKind::Roof, 0, 0, 1, 0);
        SetMove(Step, EBuildMove::Hold, 0.15f);
        Pattern.NumSteps = 1;
        Pattern.TargetHeight = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildFloorUnderPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::FloorUnder, Seed, Variant);
        FBuildStep& Step = Pattern.Steps[0];
        AddPiece(Step, EBuildPieceKind::Floor, 0, 0, 0, 0);
        SetMove(Step, EBuildMove::Hold, 0.15f);
        Pattern.NumSteps = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildConeOnSelfPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::ConeOnSelf, Seed, Variant);
        FBuildStep& Step = Pattern.Steps[0];
        AddPiece(Step, EBuildPieceKind::Cone, 0, 0, 1, 0);
        SetMove(Step, EBuildMove::Hold, 0.15f);
        Pattern.NumSteps = 1;
        Pattern.TargetHeight = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildConeOnEnemyPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::ConeOnEnemy, Seed, Variant);
        FBuildStep& Step = Pattern.Steps[0];
        AddPiece(Step, EBuildPieceKind::Cone, 1, 0, 0, 0);
        SetMove(Step, EBuildMove::Hold, 0.15f);
        Pattern.NumSteps = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildRetreatBoxPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::RetreatBox, Seed, Variant);
        FillBox(Pattern, Seed, Variant);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildDefensiveTowerPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::DefensiveTower, Seed, Variant);
        FillTower(Pattern, Seed, Variant);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildRushRampWallRampPattern(uint32_t Seed, int32_t Variant, int32_t MaxLevels)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::RushRampWallRamp, Seed, Variant);
        FillRush(Pattern, Seed, Variant, MaxLevels);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildWallWindowEditPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::WallWindowEdit, Seed, Variant, EBuildPhase::Light);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildEnemyConeEditPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::EnemyConeEdit, Seed, Variant, EBuildPhase::Light);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildEnemyRampEditPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::EnemyRampEdit, Seed, Variant, EBuildPhase::Light);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildRestoreEditedWallPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::RestoreEditedWall, Seed, Variant, EBuildPhase::Light);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildRepairDamagedPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::RepairDamaged, Seed, Variant, EBuildPhase::Light);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildSlowEnemyPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::SlowEnemy, Seed, Variant);
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        FBuildStep& First = Pattern.Steps[0];
        AddPiece(First, EBuildPieceKind::Wall, 0, 0, 0, 0);
        SetMove(First, EBuildMove::Hold, 0.12f);
        FBuildStep& Second = Pattern.Steps[1];
        if (Fields.Side >= 0)
        {
            AddPiece(Second, EBuildPieceKind::Ramp, 0, 1, 0, 1);
        }
        else
        {
            AddPiece(Second, EBuildPieceKind::Ramp, 0, -1, 0, 3);
        }
        SetMove(Second, EBuildMove::Push, 0.34f);
        Pattern.NumSteps = 2;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildDoubleRampPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::DoubleRamp, Seed, Variant);
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        const int8_t Right = Fields.Side >= 0 ? 1 : -1;
        const uint8_t Side = Fields.Side >= 0 ? 1 : 3;
        const bool bFan = ((static_cast<uint32_t>(Variant) + Seed) & 1u) == 0;
        for (int32_t Level = 0; Level < 2; ++Level)
        {
            FBuildStep& Step = Pattern.Steps[Level];
            AddPiece(Step, EBuildPieceKind::Ramp, Level, 0, Level, 0);
            AddPiece(Step, EBuildPieceKind::Ramp, bFan ? Level + 1 : Level, bFan ? 0 : Right, Level, bFan ? Side : static_cast<uint8_t>((Side + 2) % 4));
            SetMove(Step, EBuildMove::PushJump, 0.28f);
        }
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 2;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildRampSideWallPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::RampSideWall, Seed, Variant);
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        const uint8_t Side = Fields.Side >= 0 ? 1 : 3;
        const uint8_t OtherSide = Side == 1 ? 3 : 1;
        FBuildStep& First = Pattern.Steps[0];
        AddPiece(First, EBuildPieceKind::Wall, 0, 0, 0, 0);
        AddPiece(First, EBuildPieceKind::Wall, 0, 0, 0, OtherSide);
        AddPiece(First, EBuildPieceKind::Ramp, 0, 0, 0, 0);
        SetMove(First, EBuildMove::PushJump, 0.28f);
        FBuildStep& Second = Pattern.Steps[1];
        AddPiece(Second, EBuildPieceKind::Ramp, 1, 0, 1, 0);
        AddPiece(Second, EBuildPieceKind::Wall, 1, 0, 1, Side);
        SetMove(Second, EBuildMove::PushJump, 0.28f);
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 2;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildConeJumpPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::ConeJump, Seed, Variant);
        FBuildStep& First = Pattern.Steps[0];
        AddPiece(First, EBuildPieceKind::Cone, 0, 0, 1, 0);
        SetMove(First, EBuildMove::Hold, 0.10f);
        FBuildStep& Second = Pattern.Steps[1];
        AddPiece(Second, EBuildPieceKind::Ramp, 1, 0, 0, 0);
        SetMove(Second, EBuildMove::PushJump, 0.26f);
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildBoxCornerPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::BoxCorner, Seed, Variant);
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        const uint8_t Side = Fields.Side >= 0 ? 1 : 3;
        FBuildStep& First = Pattern.Steps[0];
        AddPiece(First, EBuildPieceKind::Wall, 0, 0, 0, 0);
        AddPiece(First, EBuildPieceKind::Wall, 0, 0, 0, Side);
        SetMove(First, EBuildMove::Hold, 0.10f);
        FBuildStep& Second = Pattern.Steps[1];
        AddPiece(Second, EBuildPieceKind::Roof, 0, 0, 1, 0);
        SetMove(Second, EBuildMove::Hold, 0.12f);
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildExitCoverPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::ExitCover, Seed, Variant);
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        const uint8_t Side = Fields.Side >= 0 ? 1 : 3;
        FBuildStep& First = Pattern.Steps[0];
        AddPiece(First, EBuildPieceKind::Wall, 0, 0, 0, 0);
        SetMove(First, EBuildMove::Hold, 0.10f);
        FBuildStep& Second = Pattern.Steps[1];
        AddPiece(Second, EBuildPieceKind::Wall, 0, 0, 0, Side);
        SetMove(Second, EBuildMove::Push, 0.24f);
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildHeightSurplusPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::HeightSurplus, Seed, Variant);
        for (int32_t Level = 0; Level < 2; ++Level)
        {
            FBuildStep& Step = Pattern.Steps[Level];
            AddPiece(Step, EBuildPieceKind::Ramp, Level, 0, Level, 0);
            AddPiece(Step, EBuildPieceKind::Cone, Level, 0, Level + 1, 0);
            SetMove(Step, EBuildMove::PushJump, 0.22f);
        }
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 2;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildAntiBoxPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::AntiBox, Seed, Variant, EBuildPhase::Light);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildAntiTunnelPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::AntiTunnel, Seed, Variant);
        const FPatternSeedFields Fields = FieldsOf(Seed, Variant);
        const uint8_t Side = Fields.Side >= 0 ? 1 : 3;
        const uint8_t OtherSide = Side == 1 ? 3 : 1;
        FBuildStep& First = Pattern.Steps[0];
        AddPiece(First, EBuildPieceKind::Wall, 1, 0, 0, 0);
        AddPiece(First, EBuildPieceKind::Wall, 1, 0, 0, Side);
        SetMove(First, EBuildMove::Hold, 0.10f);
        FBuildStep& Second = Pattern.Steps[1];
        AddPiece(Second, EBuildPieceKind::Ramp, 1, 0, 0, 0);
        AddPiece(Second, EBuildPieceKind::Wall, 1, 0, 0, OtherSide);
        SetMove(Second, EBuildMove::PushJump, 0.24f);
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 1;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildCounterRampPattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::CounterRamp, Seed, Variant);
        FBuildStep& First = Pattern.Steps[0];
        AddPiece(First, EBuildPieceKind::Ramp, 0, 0, 0, 0);
        AddPiece(First, EBuildPieceKind::Cone, 0, 0, 1, 0);
        SetMove(First, EBuildMove::PushJump, 0.22f);
        FBuildStep& Second = Pattern.Steps[1];
        AddPiece(Second, EBuildPieceKind::Ramp, 0, 0, 1, 0);
        SetMove(Second, EBuildMove::PushJump, 0.24f);
        Pattern.NumSteps = 2;
        Pattern.TargetHeight = 2;
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildPattern BuildAntiConePattern(uint32_t Seed, int32_t Variant)
    {
        FBuildPattern Pattern = MakePattern(EBuildPatternKind::AntiCone, Seed, Variant, EBuildPhase::Light);
        FinishPattern(Pattern, Seed, Variant);
        return Pattern;
    }

    FBuildStep BuildRushRampStep(int32_t Level, int32_t MaxLevel, bool bEnemyAbove, int32_t Variant)
    {
        FBuildStep Step;
        if (!CanRaiseRushRamp(Level, MaxLevel))
        {
            return Step;
        }
        const uint8_t Orientation = static_cast<uint8_t>(Variant & 3);
        AddPiece(Step, EBuildPieceKind::Ramp, 0, 0, Level, Orientation);
        AddPiece(Step, EBuildPieceKind::Wall, 0, 0, Level, 0);
        AddPiece(Step, EBuildPieceKind::Floor, 0, 0, Level, Orientation);
        SetMove(Step, bEnemyAbove ? EBuildMove::PushJump : EBuildMove::Push, 0.34f);
        Step.PieceDelay = 0.08f;
        return Step;
    }

    FBuildStep BuildTunnelCoverStep(uint32_t Seed)
    {
        FBuildStep Step;
        AddPiece(Step, EBuildPieceKind::Wall, 0, 0, 0, 1);
        AddPiece(Step, EBuildPieceKind::Wall, 0, 0, 0, 3);
        AddPiece(Step, EBuildPieceKind::Cone, 0, 0, 1, 0);
        AddPiece(Step, EBuildPieceKind::Wall, 0, 0, 0, 0);
        AddPiece(Step, EBuildPieceKind::Ramp, 0, 0, 0, 0);
        MoveConesLast(Step);
        SetMove(Step, EBuildMove::PushJump, 0.26f);
        Step.PieceDelay = 0.06f + 0.01f * static_cast<float>(Seed & 3u);
        return Step;
    }

    FBuildStep BuildRetakeHeightStep(int32_t Level, int32_t MaxLevel, uint32_t Seed)
    {
        FBuildStep Step;
        if (!CanPlaceAtBuildLevel(Level, MaxLevel))
        {
            return Step;
        }
        AddPiece(Step, EBuildPieceKind::Ramp, 0, 0, Level, 0);
        AddPiece(Step, EBuildPieceKind::Wall, 0, 0, Level, 0);
        AddPiece(Step, EBuildPieceKind::Cone, 0, 0, Level, 0);
        if (CanPlaceAtBuildLevel(Level + 1, MaxLevel))
        {
            AddPiece(Step, EBuildPieceKind::Cone, 0, 0, Level + 1, 0);
        }
        MoveConesLast(Step);
        SetMove(Step, EBuildMove::PushJump, 0.24f);
        Step.PieceDelay = 0.10f + 0.01f * static_cast<float>(Seed & 1u);
        return Step;
    }

    FBuildStep BuildSideWallStep(uint8_t Orientation)
    {
        FBuildStep Step;
        AddPiece(Step, EBuildPieceKind::Wall, 0, 0, 0, Orientation == 3 ? 3 : 1);
        SetMove(Step, EBuildMove::Hold, 0.08f);
        Step.PieceDelay = 0.06f;
        return Step;
    }

    EPatternRarity PatternRarityOfCombo(int32_t ComboIndex)
    {
        const int32_t Safe = ModPositive(ComboIndex, BuildPatternComboCount);
        const int32_t Bucket = (Safe / BuildPatternKindCount) % 100;
        if (Bucket < 70)
        {
            return EPatternRarity::Common;
        }
        if (Bucket < 92)
        {
            return EPatternRarity::Rare;
        }
        return EPatternRarity::Epic;
    }

    EBuildPatternKind PatternKindOfCombo(int32_t ComboIndex)
    {
        const int32_t Safe = ModPositive(ComboIndex, BuildPatternComboCount);
        return static_cast<EBuildPatternKind>(Safe % BuildPatternKindCount);
    }

    FBuildPattern BuildPatternForCombo(uint32_t Seed, int32_t ComboIndex)
    {
        const int32_t Safe = ModPositive(ComboIndex, BuildPatternComboCount);
        const EBuildPatternKind Kind = PatternKindOfCombo(Safe);
        const int32_t Variant = Safe / BuildPatternKindCount;
        FBuildPattern Pattern;
        switch (Kind)
        {
        case EBuildPatternKind::SimpleWall: Pattern = BuildSimpleWallPattern(Seed, Variant); break;
        case EBuildPatternKind::WallRamp: Pattern = BuildWallRampPattern(Seed, Variant); break;
        case EBuildPatternKind::RampToEnemy: Pattern = BuildRampToEnemyPattern(Seed, Variant); break;
        case EBuildPatternKind::RampUp: Pattern = BuildRampUpPattern(Seed, Variant); break;
        case EBuildPatternKind::RampReturn: Pattern = BuildRampReturnPattern(Seed, Variant); break;
        case EBuildPatternKind::CeilingBlock: Pattern = BuildCeilingBlockPattern(Seed, Variant); break;
        case EBuildPatternKind::FloorUnder: Pattern = BuildFloorUnderPattern(Seed, Variant); break;
        case EBuildPatternKind::ConeOnSelf: Pattern = BuildConeOnSelfPattern(Seed, Variant); break;
        case EBuildPatternKind::ConeOnEnemy: Pattern = BuildConeOnEnemyPattern(Seed, Variant); break;
        case EBuildPatternKind::RetreatBox: Pattern = BuildRetreatBoxPattern(Seed, Variant); break;
        case EBuildPatternKind::DefensiveTower: Pattern = BuildDefensiveTowerPattern(Seed, Variant); break;
        case EBuildPatternKind::RushRampWallRamp: Pattern = BuildRushRampWallRampPattern(Seed, Variant, MaxBuildHeightLevels); break;
        case EBuildPatternKind::WallWindowEdit: Pattern = BuildWallWindowEditPattern(Seed, Variant); break;
        case EBuildPatternKind::EnemyConeEdit: Pattern = BuildEnemyConeEditPattern(Seed, Variant); break;
        case EBuildPatternKind::EnemyRampEdit: Pattern = BuildEnemyRampEditPattern(Seed, Variant); break;
        case EBuildPatternKind::RestoreEditedWall: Pattern = BuildRestoreEditedWallPattern(Seed, Variant); break;
        case EBuildPatternKind::RepairDamaged: Pattern = BuildRepairDamagedPattern(Seed, Variant); break;
        case EBuildPatternKind::SlowEnemy: Pattern = BuildSlowEnemyPattern(Seed, Variant); break;
        case EBuildPatternKind::DoubleRamp: Pattern = BuildDoubleRampPattern(Seed, Variant); break;
        case EBuildPatternKind::RampSideWall: Pattern = BuildRampSideWallPattern(Seed, Variant); break;
        case EBuildPatternKind::ConeJump: Pattern = BuildConeJumpPattern(Seed, Variant); break;
        case EBuildPatternKind::BoxCorner: Pattern = BuildBoxCornerPattern(Seed, Variant); break;
        case EBuildPatternKind::ExitCover: Pattern = BuildExitCoverPattern(Seed, Variant); break;
        case EBuildPatternKind::HeightSurplus: Pattern = BuildHeightSurplusPattern(Seed, Variant); break;
        case EBuildPatternKind::AntiBox: Pattern = BuildAntiBoxPattern(Seed, Variant); break;
        case EBuildPatternKind::AntiTunnel: Pattern = BuildAntiTunnelPattern(Seed, Variant); break;
        case EBuildPatternKind::CounterRamp: Pattern = BuildCounterRampPattern(Seed, Variant); break;
        case EBuildPatternKind::AntiCone: Pattern = BuildAntiConePattern(Seed, Variant); break;
        default: Pattern = BuildSimpleWallPattern(Seed, Variant); break;
        }
        Pattern.Id = Safe;
        Pattern.Rarity = PatternRarityOfCombo(Safe);
        return Pattern;
    }

    uint32_t BuildSeedForBot(int32_t BotIndex, uint32_t MatchSeed)
    {
        const uint32_t Lane = static_cast<uint32_t>(BotIndex) & 0xFFu;
        return (MatchSeed & 0xFFFFFF00u) | Lane;
    }

    FBuildStyle BuildStyleForBot(uint32_t Seed)
    {
        FBuildStyle Style;
        Style.Seed = Seed;
        const EBuildPatternKind Mandatory[8] = { EBuildPatternKind::RetreatBox, EBuildPatternKind::RushRampWallRamp,
            EBuildPatternKind::ConeOnSelf, EBuildPatternKind::WallWindowEdit, EBuildPatternKind::EnemyConeEdit,
            EBuildPatternKind::EnemyRampEdit, EBuildPatternKind::RestoreEditedWall, EBuildPatternKind::RepairDamaged };
        EBuildPatternKind Optional[BuildPatternKindCount];
        int32_t NumOptional = 0;
        for (int32_t Index = 0; Index < BuildPatternKindCount; ++Index)
        {
            const EBuildPatternKind Kind = static_cast<EBuildPatternKind>(Index);
            bool bMandatory = false;
            for (const EBuildPatternKind Required : Mandatory)
            {
                if (Kind == Required)
                {
                    bMandatory = true;
                    break;
                }
            }
            if (!bMandatory)
            {
                Optional[NumOptional++] = Kind;
            }
        }
        uint32_t Rng = Hash32(Seed ^ 0x9E3779B9u);
        for (int32_t Index = NumOptional - 1; Index > 0; --Index)
        {
            const int32_t Swap = static_cast<int32_t>(NextRandom(Rng) % static_cast<uint32_t>(Index + 1));
            const EBuildPatternKind Temp = Optional[Index];
            Optional[Index] = Optional[Swap];
            Optional[Swap] = Temp;
        }
        EBuildPatternKind Combined[BuildStyleMaxPatterns];
        int32_t Count = 0;
        for (int32_t Index = 0; Index < 8; ++Index)
        {
            Combined[Count++] = Mandatory[Index];
        }
        const int32_t Extra = ClampInt(6 + static_cast<int32_t>(Seed % 3u), 6, BuildStyleMaxPatterns - 8);
        for (int32_t Index = 0; Index < Extra && Index < NumOptional; ++Index)
        {
            Combined[Count++] = Optional[Index];
        }
        for (int32_t Index = Count - 1; Index > 0; --Index)
        {
            const int32_t Swap = static_cast<int32_t>(NextRandom(Rng) % static_cast<uint32_t>(Index + 1));
            const EBuildPatternKind Temp = Combined[Index];
            Combined[Index] = Combined[Swap];
            Combined[Swap] = Temp;
        }
        Style.PatternCount = Count;
        for (int32_t Slot = 0; Slot < Count; ++Slot)
        {
            const int32_t Kind = static_cast<int32_t>(Combined[Slot]);
            const uint32_t Hash = Hash32(Seed ^ (static_cast<uint32_t>(Slot) * 0x9E3779B1u) ^ (static_cast<uint32_t>(Kind) * 0x85EBCA6Bu));
            const int32_t Combo = static_cast<int32_t>(Hash % static_cast<uint32_t>(BuildPatternVariantsPerKind)) * BuildPatternKindCount + Kind;
            Style.Order[Slot] = Combined[Slot];
            Style.Combos[Slot] = ClampInt(Combo, 0, BuildPatternComboCount - 1);
            Style.Rarities[Slot] = PatternRarityOfCombo(Style.Combos[Slot]);
        }
        return Style;
    }

    bool StyleHasPattern(const FBuildStyle& Style, EBuildPatternKind Kind)
    {
        return FindStylePattern(Style, Kind) >= 0;
    }

    int32_t FindStylePattern(const FBuildStyle& Style, EBuildPatternKind Kind)
    {
        for (int32_t Slot = 0; Slot < Style.PatternCount && Slot < BuildStyleMaxPatterns; ++Slot)
        {
            if (Style.Order[Slot] == Kind)
            {
                return Slot;
            }
        }
        return -1;
    }

    const wchar_t* BuildStyleRoleName(EBuildStyleRole Role)
    {
        switch (Role)
        {
        case EBuildStyleRole::Box: return L"box";
        case EBuildStyleRole::Rush: return L"rush";
        case EBuildStyleRole::ConeEdit: return L"cone-edit";
        default: return L"box";
        }
    }

    EBuildStyleRole BuildStyleRole(const FBuildStyle& Style)
    {
        const uint32_t Hash = Hash32(Style.Seed ^ 0x51ED270Bu);
        return static_cast<EBuildStyleRole>(Hash % static_cast<uint32_t>(EBuildStyleRole::Count));
    }

    FBuildStyleCombatProfile BuildStyleCombatProfile(EBuildStyleRole Role, uint32_t Seed)
    {
        struct FRoleBounds
        {
            float MinScale;
            float MaxScale;
            int32_t MinPieces;
            int32_t MaxPieces;
            float MinDefense;
            float MaxDefense;
            float MinHeal;
            float MaxHeal;
        };
        FRoleBounds Bounds;
        switch (Role)
        {
        case EBuildStyleRole::Box:
            Bounds = { 0.82f, 0.88f, 3, 4, 0.66f, 0.74f, 0.56f, 0.64f };
            break;
        case EBuildStyleRole::Rush:
            Bounds = { 1.12f, 1.18f, 1, 2, 0.26f, 0.34f, 0.21f, 0.29f };
            break;
        case EBuildStyleRole::ConeEdit:
        default:
            Role = EBuildStyleRole::ConeEdit;
            Bounds = { 0.97f, 1.03f, 2, 3, 0.46f, 0.54f, 0.36f, 0.44f };
            break;
        }
        const uint32_t Hash = Hash32(Seed ^ (static_cast<uint32_t>(Role) * 0x9E3779B1u) ^ 0x6D2B79F5u);
        const float ScaleT = static_cast<float>((Hash >> 8) & 0xFFu) / 255.0f;
        const float DefenseT = static_cast<float>((Hash >> 16) & 0xFFu) / 255.0f;
        const float HealT = static_cast<float>((Hash >> 24) & 0xFFu) / 255.0f;
        const int32_t PieceSpan = Bounds.MaxPieces - Bounds.MinPieces + 1;
        FBuildStyleCombatProfile Profile;
        Profile.Role = Role;
        Profile.EngageDistanceScale = Bounds.MinScale + (Bounds.MaxScale - Bounds.MinScale) * ScaleT;
        Profile.PiecesBeforeShot = Bounds.MinPieces + static_cast<int32_t>((Hash >> 4) % static_cast<uint32_t>(PieceSpan));
        Profile.DefenseShare = Bounds.MinDefense + (Bounds.MaxDefense - Bounds.MinDefense) * DefenseT;
        Profile.HealShare = Bounds.MinHeal + (Bounds.MaxHeal - Bounds.MinHeal) * HealT;
        return Profile;
    }

    const wchar_t* TeamBuildSupportName(ETeamBuildSupport Support)
    {
        switch (Support)
        {
        case ETeamBuildSupport::CoverDowned: return L"cover-downed";
        case ETeamBuildSupport::CoverHealing: return L"cover-healing";
        case ETeamBuildSupport::ProtectMate: return L"protect-mate";
        case ETeamBuildSupport::BreakEnemyPiece: return L"break-enemy-piece";
        case ETeamBuildSupport::HighGroundSpread: return L"high-ground-spread";
        default: return L"none";
        }
    }

    FTeamBuildDecision ChooseTeamBuildSupport(const FTeamBuildSituation& Situation, uint32_t Seed)
    {
        FTeamBuildDecision Decision;
        const uint8_t MateSide = Situation.MateEdgeSide == 3 ? 1 : 3;
        if (!Situation.bTeammateNearby)
        {
            return Decision;
        }
        if (Situation.bTeammateDown)
        {
            Decision.Support = ETeamBuildSupport::CoverDowned;
            if (!Situation.bCanPay || Situation.bMateHasCover)
            {
                return Decision;
            }
            Decision.bBuildPiece = true;
            if (Situation.bThreatNearby)
            {
                Decision.Pattern = EBuildPatternKind::RetreatBox;
                Decision.bUseBox = true;
                Decision.bProtectThreatSide = true;
            }
            else if (Situation.bThreatKnown && !Situation.bMateWallWouldBlockLine && !Situation.bOwnWallWouldBlockLine)
            {
                Decision.Pattern = EBuildPatternKind::SimpleWall;
                Decision.bProtectThreatSide = true;
            }
            else
            {
                Decision.Pattern = EBuildPatternKind::ConeOnSelf;
                Decision.bUseCone = true;
                Decision.bAvoidMateLine = true;
            }
            return Decision;
        }
        if (Situation.bTeammateHealing)
        {
            Decision.Support = ETeamBuildSupport::CoverHealing;
            if (!Situation.bCanPay || Situation.bMateHasCover)
            {
                return Decision;
            }
            Decision.bBuildPiece = true;
            if (Situation.bThreatNearby)
            {
                Decision.Pattern = EBuildPatternKind::RetreatBox;
                Decision.bUseBox = true;
                Decision.bProtectThreatSide = true;
            }
            else if (Situation.bThreatKnown && !Situation.bMateWallWouldBlockLine && !Situation.bOwnWallWouldBlockLine)
            {
                Decision.Pattern = EBuildPatternKind::SimpleWall;
                Decision.bProtectThreatSide = true;
            }
            else
            {
                Decision.Pattern = EBuildPatternKind::ConeOnSelf;
                Decision.bUseCone = true;
                Decision.bAvoidMateLine = true;
            }
            return Decision;
        }
        if (Situation.bEnemyPieceBlocksMate || Situation.bEnemyPieceBlocksSelf)
        {
            Decision.Support = ETeamBuildSupport::BreakEnemyPiece;
            Decision.bBreakEnemyPiece = true;
            Decision.bMatePieceFirst = Situation.bEnemyPieceBlocksMate;
            Decision.Pattern = Situation.bBlockingPieceIsCone ? EBuildPatternKind::EnemyConeEdit
                : Situation.bBlockingPieceIsRamp ? EBuildPatternKind::EnemyRampEdit : EBuildPatternKind::WallWindowEdit;
            return Decision;
        }
        if (Situation.bTeammateHighGround && Situation.bSelfHighGround
            && (Situation.bSameHighGroundCell || Situation.TeammateDistance <= 320.0f))
        {
            Decision.Support = ETeamBuildSupport::HighGroundSpread;
            Decision.EdgeSide = MateSide;
            Decision.bSpreadEdge = true;
            Decision.bMoveToEdge = true;
            Decision.bUseEdgeWall = Situation.bCanPay;
            Decision.bUseCone = Situation.bCanPay && ((Seed >> 1) & 1u) == 0;
            Decision.Pattern = Decision.bUseCone ? EBuildPatternKind::ConeOnSelf : EBuildPatternKind::SimpleWall;
            Decision.bBuildPiece = Decision.bUseEdgeWall || Decision.bUseCone;
            return Decision;
        }
        if (Situation.bTeammateBuilding)
        {
            Decision.Support = ETeamBuildSupport::ProtectMate;
            if (!Situation.bCanPay || Situation.bMateHasCover)
            {
                return Decision;
            }
            Decision.bBuildPiece = true;
            Decision.bProtectThreatSide = true;
            if (!Situation.bThreatKnown || Situation.bMateWallWouldBlockLine || Situation.bOwnWallWouldBlockLine)
            {
                Decision.Pattern = EBuildPatternKind::ConeOnSelf;
                Decision.bUseCone = true;
                Decision.bAvoidMateLine = true;
            }
            else
            {
                Decision.Pattern = EBuildPatternKind::SimpleWall;
            }
            return Decision;
        }
        return Decision;
    }

    namespace
    {
        EBuildPatternKind PickEditCounter(const FBuildFightSituation& Situation, const FBuildFightCombatState& State, const FBuildStyle& Style)
        {
            const bool bRushing = Situation.bEnemyRushing || State.bEnemyRushing;
            if (Situation.bEnemyConeBlocks && Situation.EnemyDistance <= 1500.0f)
            {
                if (StyleHasPattern(Style, EBuildPatternKind::AntiCone))
                {
                    return EBuildPatternKind::AntiCone;
                }
                if (StyleHasPattern(Style, EBuildPatternKind::EnemyConeEdit))
                {
                    return EBuildPatternKind::EnemyConeEdit;
                }
            }
            if (Situation.bEnemyRampBlocks && Situation.EnemyDistance <= 1500.0f)
            {
                return EBuildPatternKind::EnemyRampEdit;
            }
            if (Situation.bEnemyWallBlocks && Situation.EnemyDistance <= 2500.0f)
            {
                if (!bRushing && StyleHasPattern(Style, EBuildPatternKind::AntiBox))
                {
                    return EBuildPatternKind::AntiBox;
                }
                if (StyleHasPattern(Style, EBuildPatternKind::WallWindowEdit))
                {
                    return EBuildPatternKind::WallWindowEdit;
                }
            }
            return EBuildPatternKind::Count;
        }
    }

    bool IsPiecePatternKind(EBuildPatternKind Kind)
    {
        switch (Kind)
        {
        case EBuildPatternKind::SimpleWall:
        case EBuildPatternKind::WallRamp:
        case EBuildPatternKind::RampToEnemy:
        case EBuildPatternKind::RampUp:
        case EBuildPatternKind::RampReturn:
        case EBuildPatternKind::CeilingBlock:
        case EBuildPatternKind::FloorUnder:
        case EBuildPatternKind::ConeOnSelf:
        case EBuildPatternKind::ConeOnEnemy:
        case EBuildPatternKind::RetreatBox:
        case EBuildPatternKind::DefensiveTower:
        case EBuildPatternKind::RushRampWallRamp:
        case EBuildPatternKind::SlowEnemy:
        case EBuildPatternKind::DoubleRamp:
        case EBuildPatternKind::RampSideWall:
        case EBuildPatternKind::ConeJump:
        case EBuildPatternKind::BoxCorner:
        case EBuildPatternKind::ExitCover:
        case EBuildPatternKind::HeightSurplus:
        case EBuildPatternKind::AntiTunnel:
        case EBuildPatternKind::CounterRamp:
            return true;
        default:
            return false;
        }
    }

    bool IsCounterPatternKind(EBuildPatternKind Kind)
    {
        return Kind == EBuildPatternKind::AntiBox || Kind == EBuildPatternKind::AntiTunnel
            || Kind == EBuildPatternKind::CounterRamp || Kind == EBuildPatternKind::AntiCone;
    }

    int32_t NextBuildStyleSlot(const FBuildStyle& Style, int32_t CurrentSlot, bool bSkipBox)
    {
        const int32_t Count = ClampInt(Style.PatternCount, 0, BuildStyleMaxPatterns);
        if (Count <= 0)
        {
            return -1;
        }
        const int32_t Start = ((CurrentSlot % Count) + Count) % Count;
        for (int32_t Step = 1; Step <= Count; ++Step)
        {
            const int32_t Slot = (Start + Step) % Count;
            const EBuildPatternKind Kind = Style.Order[Slot];
            if (!IsPiecePatternKind(Kind) || (bSkipBox && Kind == EBuildPatternKind::RetreatBox))
            {
                continue;
            }
            return Slot;
        }
        return -1;
    }

    FBuildPattern BuildPatternForSeed(uint32_t Seed, int32_t Index)
    {
        const FBuildStyle Style = BuildStyleForBot(Seed);
        if (Index < 0 || Index >= Style.PatternCount)
        {
            return BuildPatternForCombo(Seed, 0);
        }
        return BuildPatternForCombo(Seed, Style.Combos[Index]);
    }

    const wchar_t* BuildMaterialPressureName(EBuildMaterialPressure Pressure)
    {
        switch (Pressure)
        {
        case EBuildMaterialPressure::FastExchange: return L"fast";
        case EBuildMaterialPressure::Sustained: return L"sustained";
        case EBuildMaterialPressure::Heavy: return L"heavy";
        default: return L"sustained";
        }
    }

    int32_t ChooseBuildMaterial(int32_t Wood, int32_t Stone, int32_t Metal, int32_t Cost, EBuildMaterialPressure Pressure,
        bool bEnemyFar, bool bEnemyHeavyArmed)
    {
        const int32_t PieceCost = Cost > 0 ? Cost : BuildPieceCost;
        const int32_t Min = BuildMaterialMinPieces > PieceCost ? BuildMaterialMinPieces : PieceCost;
        const int32_t W = Wood > 0 ? Wood : 0;
        const int32_t S = Stone > 0 ? Stone : 0;
        const int32_t M = Metal > 0 ? Metal : 0;
        if (Pressure == EBuildMaterialPressure::Heavy)
        {
            // Big damage or a heavily damaged piece: the strongest material the bot can really pay for.
            if (M >= Min) return 2;
            if (S >= Min) return 1;
            if (M >= PieceCost) return 2;
            if (S >= PieceCost) return 1;
            return W >= PieceCost ? 0 : -1;
        }
        if (Pressure == EBuildMaterialPressure::Sustained)
        {
            const bool bStrong = bEnemyFar || bEnemyHeavyArmed;
            if (bStrong && W >= 60) return 0;
            if (bStrong && S >= Min) return 1;
            if (bStrong && M >= Min) return 2;
            if (W >= Min) return 0;
            if (S >= Min) return 1;
            if (M >= Min) return 2;
        }
        else
        {
            // Fast exchange: wood first, then the first solid stock at the 30-piece threshold.
            if (W >= Min) return 0;
            if (S >= Min) return 1;
            if (M >= Min) return 2;
        }
        if (W >= PieceCost) return 0;
        if (S >= PieceCost) return 1;
        if (M >= PieceCost) return 2;
        return -1;
    }

    FBuildFightDecision ChooseBuildPattern(const FBuildFightSituation& Situation, const FBuildStyle& Style, int32_t PatternCounter,
        EBuildPhase Phase, int32_t Aggression, float TriggerDistance, int32_t MinMaterials, float BoxHealth, float BoxChance, float Roll)
    {
        FBuildFightDecision Decision;
        Decision.Seed = Style.Seed;
        if (Phase == EBuildPhase::None && !Situation.bShotgunRush)
        {
            Decision.NextDecisionDelay = 0.30f;
            return Decision;
        }
        const int32_t EffAggression = ClampInt(Aggression, 1, 10);
        int32_t Total = Situation.Materials;
        const int32_t Sum = TotalMaterials(Situation.Wood, Situation.Stone, Situation.Metal);
        if (Sum > 0)
        {
            Total = Sum;
        }
        else if (Total > 0)
        {
            Total = Total;
        }
        const int32_t NeededMaterials = ClampInt(MinMaterials, 10, 300);
        if (Total < NeededMaterials || (!Situation.bHasWeapon && !Situation.bBeingShot))
        {
            Decision.NextDecisionDelay = 0.30f;
            return Decision;
        }
        float Reach = (TriggerDistance > 0.0f ? TriggerDistance : 0.0f) * (0.55f + 0.045f * static_cast<float>(EffAggression));
        if (Situation.bBeingShot)
        {
            Reach *= 1.25f;
        }
        if (!Situation.bEnemyVisible && !Situation.bBeingShot)
        {
            Reach = Reach < 1800.0f ? Reach : 1800.0f;
        }
        if (Situation.EnemyDistance > Reach)
        {
            Decision.NextDecisionDelay = 0.20f;
            return Decision;
        }

        const float SafeRoll = ClampFloat(Roll, 0.0f, 0.9999f);
        EBuildPatternKind Preferred[24];
        int32_t NumPreferred = 0;
        const auto AddPreferred = [&Preferred, &NumPreferred](EBuildPatternKind Kind)
        {
            if (NumPreferred < 24)
            {
                Preferred[NumPreferred++] = Kind;
            }
        };
        bool bStrict = false;
        bool bForceFirst = false;
        const bool bCritical = Situation.Health <= 40.0f || (Situation.Shield <= 0.0f && Situation.Health < 100.0f);
        const bool bInFight = Situation.bBeingShot || Situation.bEnemyVisible || Situation.bEnemyRushing || Situation.EnemyDistance <= 900.0f;

        // Actions on existing pieces first: they answer a block or a damaged piece immediately.
        if (Situation.bEditedWallOpen && (Situation.bBeingShot || bCritical))
        {
            AddPreferred(EBuildPatternKind::RestoreEditedWall);
            bStrict = true;
        }
        else if (Situation.bEnemyConeBlocks && Situation.EnemyDistance <= 1500.0f)
        {
            AddPreferred(StyleHasPattern(Style, EBuildPatternKind::AntiCone) ? EBuildPatternKind::AntiCone : EBuildPatternKind::EnemyConeEdit);
            bStrict = true;
        }
        else if (Situation.bEnemyRampBlocks && Situation.EnemyDistance <= 1500.0f)
        {
            AddPreferred(StyleHasPattern(Style, EBuildPatternKind::CounterRamp) ? EBuildPatternKind::CounterRamp : EBuildPatternKind::EnemyRampEdit);
            bStrict = true;
        }
        else if (Situation.bEnemyWallBlocks && Situation.EnemyDistance <= 2500.0f)
        {
            if (Situation.bEnemyRushing && !Situation.bIndoors && StyleHasPattern(Style, EBuildPatternKind::AntiTunnel))
            {
                AddPreferred(EBuildPatternKind::AntiTunnel);
            }
            else if (!Situation.bEnemyRushing && StyleHasPattern(Style, EBuildPatternKind::AntiBox))
            {
                AddPreferred(EBuildPatternKind::AntiBox);
            }
            else
            {
                AddPreferred(EBuildPatternKind::WallWindowEdit);
            }
            bStrict = true;
        }
        else if (Situation.bDamagedPieceNearby && Situation.bBeingShot)
        {
            AddPreferred(EBuildPatternKind::RepairDamaged);
            bStrict = true;
        }

        if (!bStrict)
        {
            const float SafeBoxHealth = ClampFloat(BoxHealth > 40.0f ? BoxHealth : 40.0f, 1.0f, 100.0f);
            const bool bBox = bInFight && (Situation.Health <= SafeBoxHealth || Situation.Shield <= 0.0f)
                && SafeRoll < ClampFloat(BoxChance + (bCritical ? 0.65f : 0.35f), 0.0f, 1.0f);
            if (bBox)
            {
                AddPreferred(EBuildPatternKind::RetreatBox);
                bForceFirst = true;
            }
            if (!bBox && !bCritical && Situation.Health > SafeBoxHealth
                && (Situation.bBeingShot || Situation.bReloading) && Situation.EnemyDistance <= 900.0f)
            {
                AddPreferred(EBuildPatternKind::BoxCorner);
                AddPreferred(EBuildPatternKind::ExitCover);
            }
            if (Situation.bEnemyAbove || Situation.HeightDelta > 250.0f)
            {
                AddPreferred(EBuildPatternKind::HeightSurplus);
                AddPreferred(EBuildPatternKind::DoubleRamp);
                AddPreferred(EBuildPatternKind::ConeJump);
                AddPreferred(Situation.EnemyDistance > 1000.0f ? EBuildPatternKind::DefensiveTower : EBuildPatternKind::CeilingBlock);
                AddPreferred(EBuildPatternKind::CeilingBlock);
                AddPreferred(EBuildPatternKind::RampUp);
            }
            if (Situation.EnemyDistance <= 260.0f)
            {
                AddPreferred(EBuildPatternKind::ConeOnEnemy);
                AddPreferred(EBuildPatternKind::SlowEnemy);
                AddPreferred(EBuildPatternKind::WallRamp);
            }
            if (Situation.bOnRoof || Situation.Slope > 0.30f)
            {
                AddPreferred(EBuildPatternKind::FloorUnder);
                AddPreferred(EBuildPatternKind::SimpleWall);
            }
            if (Situation.bShotgunRush || Situation.HeldWeapon == EHeldWeapon::Shotgun)
            {
                AddPreferred(EBuildPatternKind::RushRampWallRamp);
                AddPreferred(EBuildPatternKind::RampSideWall);
                AddPreferred(EBuildPatternKind::WallRamp);
                if (!bForceFirst)
                {
                    bForceFirst = true;
                }
            }
            if (Situation.bBeingShot || Situation.bEnemyRushing)
            {
                AddPreferred(EBuildPatternKind::SlowEnemy);
                AddPreferred(EBuildPatternKind::RampSideWall);
                AddPreferred(EBuildPatternKind::WallRamp);
                AddPreferred(EBuildPatternKind::SimpleWall);
            }
            if (Situation.HeightDelta > 100.0f)
            {
                AddPreferred(EBuildPatternKind::ConeJump);
                AddPreferred(EBuildPatternKind::RampUp);
                AddPreferred(EBuildPatternKind::DefensiveTower);
            }
            if (Situation.EnemyDistance >= 1800.0f || (Situation.bHasSniper && Situation.HeldWeapon == EHeldWeapon::Sniper))
            {
                AddPreferred(EBuildPatternKind::DefensiveTower);
                AddPreferred(EBuildPatternKind::RampUp);
            }
            if (Situation.bIndoors)
            {
                AddPreferred(EBuildPatternKind::WallRamp);
                AddPreferred(EBuildPatternKind::CeilingBlock);
                AddPreferred(EBuildPatternKind::RampReturn);
            }
            if (Situation.EnemyDistance <= 600.0f)
            {
                AddPreferred(EBuildPatternKind::WallRamp);
                AddPreferred(EBuildPatternKind::ExitCover);
                AddPreferred(EBuildPatternKind::BoxCorner);
                AddPreferred(EBuildPatternKind::RampToEnemy);
                AddPreferred(EBuildPatternKind::ConeOnEnemy);
            }
            AddPreferred(EBuildPatternKind::RampToEnemy);
            AddPreferred(EBuildPatternKind::SimpleWall);
            AddPreferred(EBuildPatternKind::SlowEnemy);
            AddPreferred(EBuildPatternKind::RampUp);
            AddPreferred(EBuildPatternKind::RampReturn);
            AddPreferred(EBuildPatternKind::ConeOnSelf);
        }
        else
        {
            AddPreferred(EBuildPatternKind::ConeOnSelf);
        }

        int32_t Candidates[24];
        int32_t NumCandidates = 0;
        for (int32_t Index = 0; Index < NumPreferred && NumCandidates < 24; ++Index)
        {
            const int32_t Slot = FindStylePattern(Style, Preferred[Index]);
            if (Slot >= 0)
            {
                bool bDuplicate = false;
                for (int32_t Existing = 0; Existing < NumCandidates; ++Existing)
                {
                    if (Candidates[Existing] == Slot)
                    {
                        bDuplicate = true;
                        break;
                    }
                }
                if (!bDuplicate)
                {
                    Candidates[NumCandidates++] = Slot;
                }
            }
        }
        if (NumCandidates == 0)
        {
            Decision.NextDecisionDelay = 0.30f;
            return Decision;
        }
        int32_t Chosen = Candidates[0];
        if (!bStrict && !bForceFirst && NumCandidates > 1)
        {
            const int32_t Variety = ModPositive(PatternCounter + static_cast<int32_t>(Style.Seed & 0xFFu), 3);
            const int32_t Pick = ModPositive(Variety + static_cast<int32_t>(SafeRoll * static_cast<float>(NumCandidates > 2 ? 2 : NumCandidates)), NumCandidates > 3 ? 3 : NumCandidates);
            Chosen = Candidates[Pick < NumCandidates ? Pick : 0];
        }
        const EBuildPatternKind Kind = Style.Order[Chosen];
        const bool bNeedsPieces = IsPiecePatternKind(Kind) || Kind == EBuildPatternKind::RepairDamaged;
        int32_t MaterialKind = -1;
        if (bNeedsPieces)
        {
            const int32_t Wood = Sum > 0 ? Situation.Wood : (Situation.Materials > 0 ? Situation.Materials : 0);
            const bool bFar = Situation.EnemyDistance >= 1500.0f;
            MaterialKind = ChooseBuildMaterial(Wood, Situation.Stone, Situation.Metal, BuildPieceCost, MaterialPressureOf(Situation),
                bFar, Situation.bEnemyHeavyArmed);
            if (bNeedsPieces && MaterialKind < 0)
            {
                Decision.NextDecisionDelay = 0.25f;
                return Decision;
            }
        }
        Decision.bEngage = true;
        Decision.PatternIndex = Chosen;
        Decision.ComboIndex = Style.Combos[Chosen];
        Decision.Kind = Kind;
        Decision.Rarity = Style.Rarities[Chosen];
        Decision.Action = ActionForKind(Kind);
        Decision.MaterialKind = MaterialKind;
        Decision.PatternCooldown = ClampFloat(0.50f - 0.035f * static_cast<float>(EffAggression), 0.12f, 0.45f);
        Decision.NextDecisionDelay = 0.20f;
        return Decision;
    }

    const wchar_t* BuildFightModeName(EBuildFightMode Mode)
    {
        switch (Mode)
        {
        case EBuildFightMode::Rush: return L"rush";
        case EBuildFightMode::Defense: return L"defense";
        case EBuildFightMode::Height: return L"height";
        case EBuildFightMode::Edit: return L"edit";
        case EBuildFightMode::Repair: return L"repair";
        case EBuildFightMode::Fallback: return L"fallback";
        default: return L"none";
        }
    }

    const wchar_t* BuildFightExitReasonName(EBuildFightExitReason Reason)
    {
        switch (Reason)
        {
        case EBuildFightExitReason::NoMaterials: return L"no-materials";
        case EBuildFightExitReason::LowHealth: return L"low-health";
        case EBuildFightExitReason::OutOfReach: return L"out-of-reach";
        case EBuildFightExitReason::ThirdParty: return L"third-party";
        default: return L"none";
        }
    }

    namespace
    {
        bool HasStylePattern(const FBuildStyle& Style, EBuildPatternKind A, EBuildPatternKind B = EBuildPatternKind::Count, EBuildPatternKind C = EBuildPatternKind::Count)
        {
            return StyleHasPattern(Style, A) || (B != EBuildPatternKind::Count && StyleHasPattern(Style, B))
                || (C != EBuildPatternKind::Count && StyleHasPattern(Style, C));
        }

        EBuildPatternKind FirstStylePattern(const FBuildStyle& Style, EBuildPatternKind A, EBuildPatternKind B, EBuildPatternKind C, EBuildPatternKind D)
        {
            if (StyleHasPattern(Style, A))
            {
                return A;
            }
            if (StyleHasPattern(Style, B))
            {
                return B;
            }
            if (StyleHasPattern(Style, C))
            {
                return C;
            }
            if (StyleHasPattern(Style, D))
            {
                return D;
            }
            return EBuildPatternKind::SimpleWall;
        }
    }

    EBuildFightMode ChooseBuildFightMode(const FBuildFightSituation& Situation, const FBuildFightCombatState& State, const FBuildStyle& Style,
        float BoxHealth, float TriggerDistance)
    {
        const EBuildStyleRole Role = BuildStyleRole(Style);
        const FBuildStyleCombatProfile Profile = BuildStyleCombatProfile(Role, Style.Seed);
        const float Reach = (TriggerDistance > 0.0f ? TriggerDistance : 0.0f) * Profile.EngageDistanceScale;
        const bool bHitByEnemy = Situation.bBeingShot || (State.bSameAttacker && State.TimeSinceDamage <= 2.0f);
        const bool bEnemyKnown = Situation.bEnemyVisible || bHitByEnemy || State.bEnemyRushing || State.bDamagedPieceNearby || State.bEnemyPieceBlocks;
        if (!bEnemyKnown || Situation.EnemyDistance > Reach)
        {
            return EBuildFightMode::None;
        }
        // End of exchange: a third enemy close or low health without a heal leaves the buildfight to the brain.
        if (Situation.bThirdPartyNearby)
        {
            return EBuildFightMode::None;
        }
        const int32_t MaterialSum = TotalMaterials(Situation.Wood, Situation.Stone, Situation.Metal);
        const int32_t Available = MaterialSum > 0 ? MaterialSum : Situation.Materials;
        const bool bCanPay = Available >= BuildPieceCost;
        const float SafeBoxHealth = ClampFloat(BoxHealth > 40.0f ? BoxHealth : 40.0f, 1.0f, 100.0f);
        const bool bLowHealth = Situation.Health <= SafeBoxHealth;
        const bool bCritical = bLowHealth || Situation.Shield <= 0.0f;
        const bool bUnderFire = bHitByEnemy || Situation.bBeingShot;
        const int32_t MaxRush = ClampInt(State.MaxRushLevels, 0, MaxBuildHeightLevels);
        const bool bIndoor = Situation.bIndoors || State.bIndoors || State.bUnderRoof;

        // An open edited piece is a short attack window (one shot then restore, or restore when the window closes).
        if (State.bEditedPieceOpen && StyleHasPattern(Style, EBuildPatternKind::RestoreEditedWall))
        {
            return EBuildFightMode::Edit;
        }
        if (bLowHealth && !Situation.bHasHealItem)
        {
            return EBuildFightMode::None;
        }
        // A damaged piece under fire is repaired before any new piece, when the style can and material is left.
        if ((State.bDamagedPieceNearby || Situation.bDamagedPieceNearby) && bUnderFire && bCanPay
            && StyleHasPattern(Style, EBuildPatternKind::RepairDamaged))
        {
            return EBuildFightMode::Repair;
        }
        // Edit to shoot: an own wall or cone in the line opens a window; an enemy cone, ramp or wall is edited to break it.
        if ((State.bOwnWallBlocks || State.bOwnConeBlocks) && HasStylePattern(Style, EBuildPatternKind::WallWindowEdit, EBuildPatternKind::EnemyConeEdit))
        {
            return EBuildFightMode::Edit;
        }
        if (!bIndoor && !bCritical && bCanPay && MaxRush > 0 && State.RushLevel < MaxRush
            && Situation.bEnemyRampBlocks && StyleHasPattern(Style, EBuildPatternKind::CounterRamp))
        {
            return EBuildFightMode::Height;
        }
        if (!bIndoor && bCanPay && Situation.bEnemyWallBlocks && (Situation.bEnemyRushing || State.bEnemyRushing)
            && StyleHasPattern(Style, EBuildPatternKind::AntiTunnel))
        {
            return EBuildFightMode::Rush;
        }
        if (State.bEnemyPieceBlocks && HasStylePattern(Style, EBuildPatternKind::EnemyConeEdit, EBuildPatternKind::EnemyRampEdit, EBuildPatternKind::WallWindowEdit))
        {
            return EBuildFightMode::Edit;
        }
        // Retake height on an enemy above: climb before taking cover, unless the bot is critical or already at the cap.
        if (Situation.bEnemyAbove && !bIndoor && !bCritical && bCanPay && MaxRush > 0 && State.RushLevel < MaxRush
            && HasStylePattern(Style, EBuildPatternKind::RampUp, EBuildPatternKind::DefensiveTower, EBuildPatternKind::RushRampWallRamp))
        {
            return EBuildFightMode::Height;
        }
        if (!bCanPay)
        {
            return EBuildFightMode::Fallback;
        }
        // Style defense share: the prudent box answers a visible enemy before being hit; balanced covers while reloading.
        const float PreemptDistance = 400.0f + 900.0f * Profile.DefenseShare;
        const bool bStyleDefense = Situation.bEnemyVisible && Situation.EnemyDistance > 450.0f && !Situation.bShotgunRush
            && Situation.HeldWeapon != EHeldWeapon::Shotgun && Situation.EnemyDistance <= PreemptDistance
            && (Role == EBuildStyleRole::Box || (Role == EBuildStyleRole::ConeEdit && Situation.bReloading));
        if (bCritical || bUnderFire || bStyleDefense)
        {
            return EBuildFightMode::Defense;
        }
        // Cone/edit style plays contact: close range goes before the height climb, whatever the held weapon.
        if (Role == EBuildStyleRole::ConeEdit && Situation.EnemyDistance <= 700.0f)
        {
            return EBuildFightMode::Rush;
        }
        if (!bIndoor && MaxRush > 0 && State.RushLevel < MaxRush
            && HasStylePattern(Style, EBuildPatternKind::RampUp, EBuildPatternKind::DefensiveTower, EBuildPatternKind::RushRampWallRamp))
        {
            const bool bRifleHigh = Situation.HeldWeapon == EHeldWeapon::Rifle || Situation.HeldWeapon == EHeldWeapon::Sniper;
            const bool bFarEnough = Situation.EnemyDistance >= 450.0f || Situation.bEnemyAbove || Situation.HeightDelta > 100.0f;
            // A rush style climbs before the shotgun finish, even with the shotgun in hand.
            if (bFarEnough && (bRifleHigh || Role == EBuildStyleRole::Rush || Situation.HeldWeapon != EHeldWeapon::Shotgun || Situation.EnemyDistance >= 900.0f))
            {
                return EBuildFightMode::Height;
            }
        }
        if (State.bEnemyRushing || Situation.bEnemyRushing || Situation.bShotgunRush || Situation.HeldWeapon == EHeldWeapon::Shotgun
            || Situation.EnemyDistance <= 900.0f || (Role == EBuildStyleRole::ConeEdit && Situation.EnemyDistance <= 1200.0f))
        {
            return EBuildFightMode::Rush;
        }
        return EBuildFightMode::Fallback;
    }

    FBuildFightLoopDecision ChooseBuildFightLoop(const FBuildFightSituation& Situation, const FBuildFightCombatState& State, const FBuildStyle& Style,
        float BoxHealth, float TriggerDistance)
    {
        FBuildFightLoopDecision Loop;
        const EBuildStyleRole Role = BuildStyleRole(Style);
        const FBuildStyleCombatProfile Profile = BuildStyleCombatProfile(Role, Style.Seed);
        const float SafeBoxHealth = ClampFloat(BoxHealth > 40.0f ? BoxHealth : 40.0f, 1.0f, 100.0f);
        const bool bLowHealth = Situation.Health <= SafeBoxHealth;
        Loop.Mode = ChooseBuildFightMode(Situation, State, Style, BoxHealth, TriggerDistance);
        if (Loop.Mode == EBuildFightMode::None)
        {
            Loop.bDisengage = true;
            Loop.ExitReason = Situation.bThirdPartyNearby ? EBuildFightExitReason::ThirdParty
                : (bLowHealth && !Situation.bHasHealItem ? EBuildFightExitReason::LowHealth : EBuildFightExitReason::OutOfReach);
            return Loop;
        }
        const EBuildMaterialPressure Pressure = MaterialPressureOf(Situation);
        Loop.MaterialKind = ChooseBuildMaterial(Situation.Wood, Situation.Stone, Situation.Metal, BuildPieceCost, Pressure,
            Situation.EnemyDistance >= 1500.0f, Situation.bEnemyHeavyArmed);
        const bool bCanPay = Loop.MaterialKind >= 0;
        const bool bCritical = bLowHealth || Situation.Shield <= 0.0f;
        const bool bIndoor = Situation.bIndoors || State.bIndoors || State.bUnderRoof;
        const int32_t MaxRush = ClampInt(State.MaxRushLevels, 0, MaxBuildHeightLevels);
        const int32_t MaterialSum = TotalMaterials(Situation.Wood, Situation.Stone, Situation.Metal);
        const int32_t Available = MaterialSum > 0 ? MaterialSum : Situation.Materials;
        bool bNoBuildThisTick = false;

        // Guard the trigger: a cone on the enemy or on self goes up before the shot at contact, and a cone overhead
        // goes up first when the enemy is above or the fire comes from above.
        const bool bContact = Situation.EnemyDistance <= 300.0f;
        const bool bHasCone = HasStylePattern(Style, EBuildPatternKind::ConeOnEnemy, EBuildPatternKind::ConeOnSelf);
        const bool bOverheadThreat = !bIndoor && (Situation.bEnemyAbove || Situation.bFireFromAbove);
        const bool bConeNeeded = (Loop.Mode == EBuildFightMode::Rush || Loop.Mode == EBuildFightMode::Defense) && bContact && bHasCone
            && !State.bContactConePlaced;

        // Weapon and distance cadence: every action delay stays under 0.4 s. The shot spacing below guards the trigger
        // only; construction never waits for it.
        switch (Situation.HeldWeapon)
        {
        case EHeldWeapon::Shotgun:
            Loop.StrafeInterval = Situation.EnemyDistance <= 450.0f ? 0.24f : 0.28f;
            Loop.ShotSpacing = 0.12f;
            Loop.ThinkDelay = 0.08f;
            break;
        case EHeldWeapon::Rifle:
            Loop.StrafeInterval = 0.32f;
            Loop.ShotSpacing = 0.20f;
            Loop.ThinkDelay = 0.10f;
            break;
        case EHeldWeapon::Sniper:
            Loop.StrafeInterval = 0.38f;
            Loop.ShotSpacing = 0.24f;
            Loop.ThinkDelay = 0.12f;
            break;
        default:
            Loop.StrafeInterval = 0.30f;
            Loop.ShotSpacing = 0.16f;
            Loop.ThinkDelay = 0.09f;
            break;
        }
        Loop.MaxActionGap = 0.35f;
        Loop.HealThreshold = ClampFloat(SafeBoxHealth + 10.0f * (Profile.HealShare / 0.60f), 1.0f, 100.0f);
        // The style's pieces go up before its first shot; the shot spacing and the line of sight guard every later one.
        const bool bFirstShotReady = State.bFirstShotFired || State.PiecesPlaced >= Profile.PiecesBeforeShot;
        const bool bBlockedByPiece = State.bOwnWallBlocks || State.bOwnConeBlocks || State.bEnemyPieceBlocks;
        // Never fire without line of sight, without a weapon, through an ally or a piece, or before the spacing is due.
        const bool bShootNow = Situation.bEnemyVisible && Situation.bHasWeapon && !State.bAllyInLine && !bBlockedByPiece
            && State.TimeSinceLastShot >= Loop.ShotSpacing && (bFirstShotReady || Loop.Mode == EBuildFightMode::Fallback);
        Loop.bStrafe = true;
        Loop.bJump = Situation.bBeingShot || Situation.bEnemyRushing || (Loop.Mode == EBuildFightMode::Rush && Situation.EnemyDistance <= 450.0f);
        Loop.bHeal = Loop.Mode == EBuildFightMode::Defense && Situation.bHasHealItem
            && (bCritical || Situation.Health <= Loop.HealThreshold);
        Loop.bTakeHeight = Loop.Mode == EBuildFightMode::Height && !bIndoor && State.RushLevel < MaxRush;
        // Real pressure (heavy hit, critical health or heavy piece damage) or a material shortage is the only reason to
        // come down from high ground; otherwise the bot keeps the height and its cone, edge walls and counter-ramps.
        const bool bRealPressure = bCritical || Situation.RecentDamage >= 35.0f || Situation.bPieceHeavyDamage
            || (Situation.bBeingShot && Situation.Health <= 60.0f);
        const bool bMaterialShortage = !bCanPay || Available < BuildMaterialMinPieces;
        Loop.bDescend = Loop.Mode == EBuildFightMode::Rush && State.RushLevel > 0 && Situation.EnemyDistance <= 450.0f
            && (bRealPressure || bMaterialShortage);
        const bool bEnemyHidden = !Situation.bEnemyVisible;
        const bool bEnemyKnownInFight = Situation.bBeingShot || (State.bSameAttacker && State.TimeSinceDamage <= 2.0f) || State.bEnemyRushing
            || State.bEnemyPieceBlocks || State.bDamagedPieceNearby || Situation.bEnemyRushing;
        Loop.bPursue = bCanPay && !bCritical && !bIndoor && (Situation.bEnemyFleeing || Situation.bEnemyAbove)
            && (Loop.Mode == EBuildFightMode::Height || Loop.Mode == EBuildFightMode::Rush || Loop.Mode == EBuildFightMode::Defense);
        Loop.bHoldHeight = State.RushLevel > 0 && !Loop.bDescend && !Situation.bEnemyFleeing && !Situation.bEnemyAbove && !bIndoor
            && (Loop.Mode == EBuildFightMode::Height || Loop.Mode == EBuildFightMode::Defense || Loop.Mode == EBuildFightMode::Rush);
        Loop.bSeekAngle = !bCritical && (State.bEnemyPieceBlocks || (bEnemyHidden && bEnemyKnownInFight));

        switch (Loop.Mode)
        {
        case EBuildFightMode::Edit:
            Loop.bStrafe = true;
            Loop.bJump = Situation.bBeingShot;
            Loop.bSeekAngle = !bCritical && (State.bEnemyPieceBlocks || (bEnemyHidden && bEnemyKnownInFight));
            if (State.bEditedPieceOpen && StyleHasPattern(Style, EBuildPatternKind::RestoreEditedWall))
            {
                if (State.bShotSinceEdit || State.TimeSinceEdit > 0.45f)
                {
                    Loop.Pattern = EBuildPatternKind::RestoreEditedWall;
                    Loop.bRestore = true;
                    Loop.bShoot = false;
                    return Loop;
                }
                // Short attack window before the wall goes back: one shot when the line and the weapon cadence allow it.
                Loop.Pattern = EBuildPatternKind::WallWindowEdit;
                Loop.bAttackWindow = true;
                if (!bFirstShotReady)
                {
                    // The style still owes pieces before its first shot: place the next piece of the style during the
                    // window instead of waiting behind a restored wall with an empty queue.
                    const int32_t FirstSlot = NextBuildStyleSlot(Style, -1, false);
                    Loop.Pattern = FirstSlot >= 0 ? Style.Order[FirstSlot] : EBuildPatternKind::SimpleWall;
                    Loop.bBuildPiece = true;
                    Loop.bShoot = false;
                    return Loop;
                }
                Loop.bShoot = Situation.bEnemyVisible && Situation.bHasWeapon && !State.bAllyInLine && !bBlockedByPiece
                    && State.TimeSinceLastShot >= Loop.ShotSpacing;
                return Loop;
            }
            Loop.bShoot = bShootNow;
            if (State.bOwnConeBlocks)
            {
                Loop.Pattern = EBuildPatternKind::EnemyConeEdit;
                Loop.bEdit = true;
                Loop.bEditOwnCone = true;
                return Loop;
            }
            if (State.bEnemyPieceBlocks)
            {
                const EBuildPatternKind Counter = PickEditCounter(Situation, State, Style);
                if (Counter != EBuildPatternKind::Count)
                {
                    Loop.Pattern = Counter;
                    Loop.bEdit = true;
                    Loop.bBreakEnemyPiece = Counter == EBuildPatternKind::AntiCone || Counter == EBuildPatternKind::AntiBox
                        || Counter == EBuildPatternKind::EnemyRampEdit || State.bEnemyRushing;
                    return Loop;
                }
                Loop.Pattern = EBuildPatternKind::WallWindowEdit;
                Loop.bEdit = true;
                Loop.bBreakEnemyPiece = Situation.bEnemyConeBlocks || Situation.bEnemyRampBlocks || Situation.bEnemyWallBlocks;
                return Loop;
            }
            if (State.bOwnWallBlocks)
            {
                Loop.Pattern = EBuildPatternKind::WallWindowEdit;
                Loop.bEdit = true;
                return Loop;
            }
            {
                const EBuildPatternKind Counter = PickEditCounter(Situation, State, Style);
                Loop.bEdit = true;
                Loop.bBreakEnemyPiece = Situation.bEnemyConeBlocks || Situation.bEnemyRampBlocks || Situation.bEnemyWallBlocks;
                Loop.Pattern = Counter != EBuildPatternKind::Count ? Counter : EBuildPatternKind::WallWindowEdit;
                return Loop;
            }
        case EBuildFightMode::Repair:
            Loop.Pattern = EBuildPatternKind::RepairDamaged;
            Loop.bRepair = true;
            Loop.bShoot = bShootNow;
            Loop.bStrafe = true;
            Loop.bJump = Situation.bBeingShot;
            return Loop;
        default:
            break;
        }

        if (bOverheadThreat && !State.bOverheadConePlaced && bCanPay && !Loop.bHeal && StyleHasPattern(Style, EBuildPatternKind::ConeOnSelf))
        {
            Loop.Pattern = EBuildPatternKind::ConeOnSelf;
            Loop.bOverheadCone = true;
            Loop.bConeRequired = true;
            Loop.bBuildPiece = true;
            Loop.bShoot = false;
            return Loop;
        }
        if (bConeNeeded && bCanPay)
        {
            Loop.Pattern = StyleHasPattern(Style, EBuildPatternKind::ConeOnEnemy) ? EBuildPatternKind::ConeOnEnemy : EBuildPatternKind::ConeOnSelf;
            Loop.bConeRequired = true;
            Loop.bBuildPiece = true;
            Loop.bShoot = false;
            return Loop;
        }
        Loop.bShoot = bShootNow;

        if (Loop.Mode == EBuildFightMode::Defense)
        {
            if (Loop.bHeal && StyleHasPattern(Style, EBuildPatternKind::RetreatBox))
            {
                Loop.Pattern = EBuildPatternKind::RetreatBox;
            }
            else if (Loop.bSeekAngle && bCanPay && !bIndoor)
            {
                // Enemy sheltered or behind a fresh piece: ramp, wall, cone or tunnel to regain a shooting angle.
                Loop.bHoldHeight = false;
                Loop.bTakeHeight = State.RushLevel < MaxRush;
                if (Role == EBuildStyleRole::Rush && StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp))
                {
                    Loop.Pattern = EBuildPatternKind::RushRampWallRamp;
                    Loop.bTunnel = !bCritical && bCanPay;
                }
                else if (Role == EBuildStyleRole::Box)
                {
                    Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::RampToEnemy, EBuildPatternKind::WallRamp, EBuildPatternKind::DefensiveTower, EBuildPatternKind::SimpleWall);
                }
                else
                {
                    Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::RampToEnemy, EBuildPatternKind::WallRamp, EBuildPatternKind::ConeOnSelf, EBuildPatternKind::SimpleWall);
                }
            }
            else if (Loop.bHoldHeight)
            {
                // High ground kept: overhead cone, edge wall and lateral ramp / counter-ramp, no descent.
                Loop.bTakeHeight = false;
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::SlowEnemy, EBuildPatternKind::WallRamp, EBuildPatternKind::ConeOnSelf, EBuildPatternKind::CeilingBlock);
            }
            else if (!bCritical && Situation.bReloading && Situation.Health > SafeBoxHealth && Situation.EnemyDistance <= 900.0f
                && StyleHasPattern(Style, EBuildPatternKind::BoxCorner))
            {
                // Reloading under partial cover: two perpendicular walls then a roof protect the exposed side.
                Loop.Pattern = EBuildPatternKind::BoxCorner;
            }
            else if (!bCritical && Situation.bBeingShot && Situation.EnemyDistance <= 650.0f
                && StyleHasPattern(Style, EBuildPatternKind::ExitCover))
            {
                // Covered exit: a wall goes up in front, then a lateral wall covers the sideways move out of the box.
                Loop.Pattern = EBuildPatternKind::ExitCover;
            }
            else if (Loop.bPursue && !bIndoor)
            {
                // Chasing under fire: ramp and lateral protection stay between the bot and the enemy.
                Loop.bHoldHeight = false;
                Loop.bTakeHeight = State.RushLevel < MaxRush;
                if (Role == EBuildStyleRole::Rush && StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp))
                {
                    Loop.Pattern = EBuildPatternKind::RushRampWallRamp;
                    Loop.bTunnel = !bCritical && bCanPay;
                }
                else
                {
                    Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::RampToEnemy, EBuildPatternKind::WallRamp, EBuildPatternKind::RushRampWallRamp, EBuildPatternKind::SimpleWall);
                }
            }
            else if (bCritical && StyleHasPattern(Style, EBuildPatternKind::RetreatBox))
            {
                Loop.Pattern = EBuildPatternKind::RetreatBox;
            }
            else if (bIndoor)
            {
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::SimpleWall, EBuildPatternKind::ConeOnSelf, EBuildPatternKind::CeilingBlock, EBuildPatternKind::FloorUnder);
            }
            else if (Role == EBuildStyleRole::Box && StyleHasPattern(Style, EBuildPatternKind::RetreatBox))
            {
                // Box style: holds the box and fires from it under fire, before the health is critical.
                Loop.Pattern = EBuildPatternKind::RetreatBox;
            }
            else if (Role == EBuildStyleRole::Rush && StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp))
            {
                // Rush style under fire: advances under a tunnel (side walls, roof, front wall and ramp).
                Loop.Pattern = EBuildPatternKind::RushRampWallRamp;
                Loop.bTunnel = !bCritical && bCanPay;
            }
            else if (Role == EBuildStyleRole::ConeEdit && StyleHasPattern(Style, EBuildPatternKind::ConeOnSelf))
            {
                // Cone/edit style: closes the distance behind a cone.
                Loop.Pattern = EBuildPatternKind::ConeOnSelf;
            }
            else if (State.bEnemyRushing && StyleHasPattern(Style, EBuildPatternKind::ConeOnSelf))
            {
                Loop.Pattern = EBuildPatternKind::ConeOnSelf;
            }
            else
            {
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::SlowEnemy, EBuildPatternKind::SimpleWall, EBuildPatternKind::WallRamp, EBuildPatternKind::ConeOnSelf);
            }
        }
        else if (Loop.Mode == EBuildFightMode::Height)
        {
            if (bIndoor || State.RushLevel >= MaxRush)
            {
                Loop.bTakeHeight = false;
                Loop.Pattern = EBuildPatternKind::CeilingBlock;
            }
            else if (Situation.bEnemyRampBlocks && StyleHasPattern(Style, EBuildPatternKind::CounterRamp))
            {
                // Counter-ramp: a cone over the enemy ramp then a ramp above it to retake the height.
                Loop.bTakeHeight = true;
                Loop.Pattern = EBuildPatternKind::CounterRamp;
            }
            else if (Situation.bEnemyAbove && State.RushLevel > 0 && StyleHasPattern(Style, EBuildPatternKind::HeightSurplus))
            {
                // Enemy gains ground over an existing ramp: a cone goes above the ramp first.
                Loop.bTakeHeight = true;
                Loop.Pattern = EBuildPatternKind::HeightSurplus;
            }
            else if ((Situation.bEnemyAbove || Situation.HeightDelta > 100.0f) && StyleHasPattern(Style, EBuildPatternKind::DoubleRamp))
            {
                // Two ramps side by side or fanned climb faster toward the enemy height.
                Loop.bTakeHeight = true;
                Loop.Pattern = EBuildPatternKind::DoubleRamp;
            }
            else if ((Situation.bEnemyAbove || Situation.HeightDelta > 100.0f) && StyleHasPattern(Style, EBuildPatternKind::ConeJump))
            {
                // Cone then ramp when only the quick level change is in the style.
                Loop.bTakeHeight = true;
                Loop.Pattern = EBuildPatternKind::ConeJump;
            }
            else if (Situation.bEnemyFleeing && !Situation.bEnemyAbove)
            {
                // Enemy backing off: ramp and follow on the same level, lateral protection stays up.
                Loop.bTakeHeight = State.RushLevel < MaxRush;
                Loop.bPursue = true;
                if (Role == EBuildStyleRole::Rush && StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp))
                {
                    Loop.Pattern = EBuildPatternKind::RushRampWallRamp;
                }
                else
                {
                    Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::RampToEnemy, EBuildPatternKind::WallRamp, EBuildPatternKind::RushRampWallRamp, EBuildPatternKind::DefensiveTower);
                }
            }
            else if (Role == EBuildStyleRole::Rush && StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp))
            {
                Loop.Pattern = EBuildPatternKind::RushRampWallRamp;
            }
            else if (Role == EBuildStyleRole::Box && StyleHasPattern(Style, EBuildPatternKind::DefensiveTower))
            {
                Loop.Pattern = EBuildPatternKind::DefensiveTower;
            }
            else if (Role == EBuildStyleRole::ConeEdit && StyleHasPattern(Style, EBuildPatternKind::RampToEnemy))
            {
                Loop.Pattern = EBuildPatternKind::RampToEnemy;
            }
            else
            {
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::RampUp, EBuildPatternKind::DefensiveTower, EBuildPatternKind::RampToEnemy, EBuildPatternKind::SimpleWall);
            }
            if (!bIndoor && State.RushLevel < MaxRush && bCanPay && (Situation.bEnemyAbove || Situation.bFireFromAbove))
            {
                // Retake height: climb with ramp and wall, cone under the feet and overhead protection.
                Loop.bRetakeHeight = true;
                Loop.ClimbDelay = Situation.HeldWeapon == EHeldWeapon::Shotgun ? 0.14f : 0.10f;
            }
        }
        else if (Loop.Mode == EBuildFightMode::Rush)
        {
            if (State.bEnemyPieceBlocks && State.bEnemyRushing)
            {
                if (Situation.bEnemyWallBlocks && !bIndoor && StyleHasPattern(Style, EBuildPatternKind::AntiTunnel))
                {
                    // Anti-tunnel: a wall plus a ramp cut the tunnel the enemy is building toward the bot.
                    Loop.bEdit = false;
                    Loop.bBreakEnemyPiece = false;
                    Loop.Pattern = EBuildPatternKind::AntiTunnel;
                }
                else
                {
                    const EBuildPatternKind Counter = PickEditCounter(Situation, State, Style);
                    Loop.bEdit = true;
                    Loop.bBreakEnemyPiece = true;
                    Loop.Pattern = Counter != EBuildPatternKind::Count ? Counter : EBuildPatternKind::WallWindowEdit;
                }
            }
            else if (Loop.bDescend)
            {
                // Real pressure or a material shortage at close range: drop to the shotgun, no new piece.
                bNoBuildThisTick = true;
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::RushRampWallRamp, EBuildPatternKind::ConeOnSelf, EBuildPatternKind::SimpleWall, EBuildPatternKind::SlowEnemy);
            }
            else if (bIndoor || MaxRush == 0)
            {
                Loop.bTakeHeight = false;
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::SimpleWall, EBuildPatternKind::ConeOnSelf, EBuildPatternKind::ConeOnEnemy, EBuildPatternKind::SlowEnemy);
            }
            else if (Loop.bHoldHeight)
            {
                // High ground kept: cone above, edge walls and counter-ramps before any contact shot.
                Loop.bTakeHeight = false;
                Loop.bHoldHeight = true;
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::SlowEnemy, EBuildPatternKind::WallRamp, EBuildPatternKind::ConeOnSelf, EBuildPatternKind::CeilingBlock);
            }
            else if (Situation.bEnemyFleeing)
            {
                // Enemy running: follow with a ramp and a lateral wall instead of stopping in place.
                Loop.bTakeHeight = State.RushLevel < MaxRush;
                Loop.bPursue = true;
                Loop.Pattern = Role == EBuildStyleRole::Rush && StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp)
                    ? EBuildPatternKind::RushRampWallRamp
                    : FirstStylePattern(Style, EBuildPatternKind::RampToEnemy, EBuildPatternKind::WallRamp, EBuildPatternKind::RushRampWallRamp, EBuildPatternKind::SimpleWall);
            }
            else if (!bIndoor && State.RushLevel < MaxRush && !State.bEnemyPieceBlocks && Situation.HeightDelta <= 100.0f
                && (Situation.bBeingShot || Situation.bEnemyRushing || Situation.bShotgunRush) && Situation.EnemyDistance > 300.0f
                && StyleHasPattern(Style, EBuildPatternKind::RampSideWall))
            {
                // Exposed rush: the ramp and its lateral wall go up together.
                Loop.bTakeHeight = true;
                Loop.Pattern = EBuildPatternKind::RampSideWall;
            }
            else if (Role == EBuildStyleRole::ConeEdit && Situation.EnemyDistance <= 450.0f && State.bContactConePlaced)
            {
                // Cone/edit style at contact: no new ramp, the cone and the weapon finish the exchange.
                bNoBuildThisTick = true;
                Loop.Pattern = StyleHasPattern(Style, EBuildPatternKind::ConeOnEnemy) ? EBuildPatternKind::ConeOnEnemy : EBuildPatternKind::ConeOnSelf;
            }
            else if (Role == EBuildStyleRole::Rush && Situation.EnemyDistance <= 450.0f)
            {
                // Rush style at contact: shotgun finish without a ramp behind the bot.
                bNoBuildThisTick = true;
                Loop.Pattern = StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp) ? EBuildPatternKind::RushRampWallRamp : EBuildPatternKind::SimpleWall;
            }
            else if (Role == EBuildStyleRole::Rush && StyleHasPattern(Style, EBuildPatternKind::RushRampWallRamp))
            {
                Loop.bTakeHeight = State.RushLevel < MaxRush;
                Loop.Pattern = EBuildPatternKind::RushRampWallRamp;
            }
            else
            {
                Loop.bTakeHeight = State.RushLevel < MaxRush;
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::RushRampWallRamp, EBuildPatternKind::RampToEnemy, EBuildPatternKind::WallRamp, EBuildPatternKind::SimpleWall);
            }
        }
        else
        {
            if (bIndoor)
            {
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::SimpleWall, EBuildPatternKind::ConeOnSelf, EBuildPatternKind::CeilingBlock, EBuildPatternKind::FloorUnder);
            }
            else
            {
                Loop.Pattern = FirstStylePattern(Style, EBuildPatternKind::SlowEnemy, EBuildPatternKind::RampToEnemy, EBuildPatternKind::SimpleWall, EBuildPatternKind::WallRamp);
            }
        }

        if (State.bBoxClosed && !bCritical && !Loop.bHeal && Loop.Mode != EBuildFightMode::Edit
            && Loop.Mode != EBuildFightMode::Repair)
        {
            // Leave the box cleanly: open the front wall and push out of the cell instead of staying trapped.
            Loop.bBoxExit = true;
            Loop.bDescend = true;
            Loop.bEdit = true;
            Loop.bBreakEnemyPiece = false;
            Loop.bEditOwnCone = false;
            Loop.bTakeHeight = false;
            Loop.bHoldHeight = false;
            Loop.bTunnel = false;
            Loop.bRetakeHeight = false;
            Loop.Pattern = StyleHasPattern(Style, EBuildPatternKind::ExitCover) ? EBuildPatternKind::ExitCover : EBuildPatternKind::WallWindowEdit;
            Loop.bBuildPiece = false;
            Loop.bShoot = bShootNow;
            return Loop;
        }
        const bool bPiecePattern = !Loop.bEdit && IsPiecePatternKind(Loop.Pattern);
        Loop.bBuildPiece = bPiecePattern && !bNoBuildThisTick;
        if (!bCanPay)
        {
            Loop.bBuildPiece = false;
            Loop.bTakeHeight = false;
            Loop.bRetakeHeight = false;
            Loop.bTunnel = false;
            Loop.bOverheadCone = false;
            Loop.bSideWall = false;
            Loop.bConeRequired = false;
            Loop.bHoldHeight = false;
            Loop.bPursue = false;
            Loop.bSeekAngle = false;
        }
        Loop.bSideWall = Loop.bBuildPiece && bCanPay && !Loop.bOverheadCone && !Loop.bTunnel
            && (!Loop.bRetakeHeight || Loop.bPursue)
            && ((Loop.Pattern != EBuildPatternKind::RetreatBox || Loop.bHeal) && Loop.Pattern != EBuildPatternKind::BoxCorner
                && Loop.Pattern != EBuildPatternKind::ExitCover)
            && (Situation.bReloading || (Loop.bHeal && Loop.Pattern == EBuildPatternKind::RetreatBox)
                || ((Loop.Mode == EBuildFightMode::Rush || Loop.Mode == EBuildFightMode::Height) && Situation.bEnemyVisible && !bIndoor)
                || Loop.bSeekAngle || Loop.bPursue || Loop.bHoldHeight);
        Loop.SideWallOrientation = (Style.Seed & 1u) ? 1 : 3;
        if (!bCanPay)
        {
            Loop.bDisengage = true;
            Loop.ExitReason = EBuildFightExitReason::NoMaterials;
        }
        return Loop;
    }
}
