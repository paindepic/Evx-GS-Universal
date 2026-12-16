#include "pch.h"

#include "CustomBots/CustomBotsBuildFight.h"

namespace
{
    using namespace CustomBots;

    int32_t ClampInt(int32_t Value, int32_t Min, int32_t Max)
    {
        return Value < Min ? Min : Value > Max ? Max : Value;
    }

    float ClampFloat(float Value, float Min, float Max)
    {
        return Value < Min ? Min : Value > Max ? Max : Value;
    }

    float MaxFloat(float A, float B)
    {
        return A > B ? A : B;
    }

    float MinFloat(float A, float B)
    {
        return A < B ? A : B;
    }

    int32_t ModPositive(int32_t Value, int32_t Divisor)
    {
        const int32_t Remainder = Value % Divisor;
        return Remainder < 0 ? Remainder + Divisor : Remainder;
    }

    bool HasPiece(const FBuildFightStep& Step, EBuildFightPiece Piece, int8_t Forward = 0, int8_t Right = 0, int8_t Level = 0)
    {
        for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
        {
            const FBuildFightPiece& Existing = Step.Pieces[Index];
            if (Existing.Piece == Piece && Existing.Forward == Forward && Existing.Right == Right && Existing.Level == Level)
            {
                return true;
            }
        }
        return false;
    }

    void AddPiece(FBuildFightStep& Step, EBuildFightPiece Piece, int8_t Forward = 0, int8_t Right = 0, int8_t Level = 0)
    {
        if (Step.NumPieces >= FBuildFightStep::MaxPieces || HasPiece(Step, Piece, Forward, Right, Level))
        {
            return;
        }
        FBuildFightPiece& Added = Step.Pieces[Step.NumPieces++];
        Added.Piece = Piece;
        Added.Forward = Forward;
        Added.Right = Right;
        Added.Level = Level;
    }

    void SetMove(FBuildFightStep& Step, EBuildFightMove Move, float Seconds)
    {
        Step.Move = Move;
        Step.MoveSeconds = Seconds;
    }

    // Keeps the cone last: a cone needs the walls below it when BuildPiece asks the structural grid.
    void RotateNonCone(FBuildFightStep& Step, int32_t Order)
    {
        if (Step.NumPieces <= 1)
        {
            return;
        }
        FBuildFightPiece NonCone[FBuildFightStep::MaxPieces];
        FBuildFightPiece Cones[FBuildFightStep::MaxPieces];
        int32_t NumNonCone = 0;
        int32_t NumCones = 0;
        for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
        {
            const FBuildFightPiece& Piece = Step.Pieces[Index];
            if (Piece.Piece == EBuildFightPiece::Cone)
            {
                Cones[NumCones++] = Piece;
            }
            else
            {
                NonCone[NumNonCone++] = Piece;
            }
        }
        const int32_t Shift = NumNonCone > 1 ? ModPositive(Order, NumNonCone) : 0;
        Step.NumPieces = 0;
        for (int32_t Index = 0; Index < NumNonCone; ++Index)
        {
            Step.Pieces[Step.NumPieces++] = NonCone[(Index + Shift) % NumNonCone];
        }
        for (int32_t Index = 0; Index < NumCones; ++Index)
        {
            Step.Pieces[Step.NumPieces++] = Cones[Index];
        }
    }

    void BuildBasePattern(FBuildFightPattern& Pattern)
    {
        const auto Ramp = [&Pattern](int32_t StepIndex, EBuildFightMove Move, float Seconds)
        {
            FBuildFightStep& Step = Pattern.Steps[StepIndex];
            AddPiece(Step, EBuildFightPiece::RampForward);
            SetMove(Step, Move, Seconds);
        };
        switch (Pattern.Archetype)
        {
        case EBuildFightArchetype::RampRush:
            Ramp(0, EBuildFightMove::Push, 0.64f);
            Ramp(1, EBuildFightMove::Push, 0.58f);
            Ramp(2, EBuildFightMove::PushJump, 0.58f);
            Ramp(3, EBuildFightMove::Push, 0.46f);
            Pattern.NumSteps = 4;
            break;
        case EBuildFightArchetype::DoubleRamp:
            for (int32_t StepIndex = 0; StepIndex < 3; ++StepIndex)
            {
                FBuildFightStep& Step = Pattern.Steps[StepIndex];
                AddPiece(Step, EBuildFightPiece::RampForward);
                AddPiece(Step, EBuildFightPiece::RampForward, 0, 1, 0);
                SetMove(Step, StepIndex == 2 ? EBuildFightMove::PushJump : EBuildFightMove::Push, StepIndex == 0 ? 0.64f : 0.58f);
            }
            AddPiece(Pattern.Steps[3], EBuildFightPiece::RampForward);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::RampForward, 0, -1, 0);
            SetMove(Pattern.Steps[3], EBuildFightMove::Push, 0.46f);
            Pattern.NumSteps = 4;
            break;
        case EBuildFightArchetype::TowerRush:
            Ramp(0, EBuildFightMove::Push, 0.56f);
            Ramp(1, EBuildFightMove::Push, 0.56f);
            Ramp(2, EBuildFightMove::PushJump, 0.56f);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallForward);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallLeft);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallRight);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::Cone, 0, 0, 1);
            SetMove(Pattern.Steps[3], EBuildFightMove::Hold, 0.18f);
            Pattern.NumSteps = 4;
            break;
        case EBuildFightArchetype::BoxTurtle:
            AddPiece(Pattern.Steps[1], EBuildFightPiece::RampForward);
            SetMove(Pattern.Steps[0], EBuildFightMove::Hold, 0.20f);
            SetMove(Pattern.Steps[1], EBuildFightMove::Hold, 0.12f);
            Pattern.NumSteps = 2;
            break;
        case EBuildFightArchetype::HighGroundRetake:
            Ramp(0, EBuildFightMove::Push, 0.56f);
            Ramp(1, EBuildFightMove::PushJump, 0.56f);
            Ramp(2, EBuildFightMove::Push, 0.56f);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::RampForward);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallLeft);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallRight);
            SetMove(Pattern.Steps[3], EBuildFightMove::PushJump, 0.50f);
            Pattern.NumSteps = 4;
            break;
        case EBuildFightArchetype::SidePressure:
            Ramp(0, EBuildFightMove::Push, 0.52f);
            Ramp(1, EBuildFightMove::Push, 0.46f);
            Ramp(2, EBuildFightMove::PushJump, 0.48f);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::RampForward);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallBack);
            SetMove(Pattern.Steps[3], EBuildFightMove::Push, 0.44f);
            Pattern.NumSteps = 4;
            break;
        case EBuildFightArchetype::ProtectedRush:
            Ramp(0, EBuildFightMove::Push, 0.54f);
            Ramp(1, EBuildFightMove::Push, 0.54f);
            Ramp(2, EBuildFightMove::PushJump, 0.54f);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallForward);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallLeft);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallRight);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallBack);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::Cone, 0, 0, 1);
            SetMove(Pattern.Steps[3], EBuildFightMove::Hold, 0.16f);
            Pattern.NumSteps = 4;
            break;
        case EBuildFightArchetype::BoxPeek:
            AddPiece(Pattern.Steps[1], EBuildFightPiece::RampForward);
            SetMove(Pattern.Steps[0], EBuildFightMove::Hold, 0.16f);
            SetMove(Pattern.Steps[1], EBuildFightMove::Hold, 0.12f);
            Pattern.NumSteps = 2;
            break;
        case EBuildFightArchetype::JumpPressure:
            Ramp(0, EBuildFightMove::PushJump, 0.50f);
            Ramp(1, EBuildFightMove::PushJump, 0.50f);
            Ramp(2, EBuildFightMove::PushJump, 0.50f);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::RampForward);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallLeft);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallBack);
            SetMove(Pattern.Steps[3], EBuildFightMove::PushJump, 0.46f);
            Pattern.NumSteps = 4;
            break;
        case EBuildFightArchetype::RampWallCover:
            Ramp(0, EBuildFightMove::Push, 0.55f);
            Ramp(1, EBuildFightMove::Push, 0.52f);
            Ramp(2, EBuildFightMove::Push, 0.55f);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallForward);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallLeft);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::WallBack);
            AddPiece(Pattern.Steps[3], EBuildFightPiece::Cone, 0, 0, 1);
            SetMove(Pattern.Steps[3], EBuildFightMove::Hold, 0.16f);
            Pattern.NumSteps = 4;
            break;
        default:
            Ramp(0, EBuildFightMove::Push, 0.56f);
            Pattern.NumSteps = 1;
            break;
        }
    }

    // Five distinct wall sets on a beat: none, left, right, both flanks, back.
    void AddWallModule5(FBuildFightStep& Step, int32_t Option)
    {
        if (Option == 1 || Option == 3)
        {
            AddPiece(Step, EBuildFightPiece::WallLeft);
        }
        if (Option == 2 || Option == 3)
        {
            AddPiece(Step, EBuildFightPiece::WallRight);
        }
        if (Option == 4)
        {
            AddPiece(Step, EBuildFightPiece::WallBack);
        }
    }

    // Four distinct wall sets on a beat: none, left, right, back.
    void AddWallModule4(FBuildFightStep& Step, int32_t Option)
    {
        if (Option == 1)
        {
            AddPiece(Step, EBuildFightPiece::WallLeft);
        }
        else if (Option == 2)
        {
            AddPiece(Step, EBuildFightPiece::WallRight);
        }
        else if (Option == 3)
        {
            AddPiece(Step, EBuildFightPiece::WallBack);
        }
    }

    // Four distinct ramp widths on a beat: single, wide right, wide left, triple wide.
    void AddWideRampModule4(FBuildFightStep& Step, int32_t Option)
    {
        if (Option == 1 || Option == 3)
        {
            AddPiece(Step, EBuildFightPiece::RampForward, 0, 1, 0);
        }
        if (Option == 2 || Option == 3)
        {
            AddPiece(Step, EBuildFightPiece::RampForward, 0, -1, 0);
        }
    }

    // Wall sets of the two box archetypes are disjoint: BoxTurtle holds 3-4 walls, BoxPeek a lighter 2-wall cover.
    void BuildBoxShell(FBuildFightStep& Step, bool bPeek, int32_t Option)
    {
        static constexpr bool TurtleWalls[5][4] = {
            { true, true, true, true },
            { true, true, true, false },
            { false, true, true, true },
            { true, true, false, true },
            { true, false, true, true },
        };
        static constexpr bool PeekWalls[5][4] = {
            { true, true, false, false },
            { true, false, true, false },
            { false, true, true, false },
            { true, false, false, true },
            { false, true, false, true },
        };
        const int32_t SafeOption = ClampInt(Option, 0, 4);
        const bool* Walls = bPeek ? PeekWalls[SafeOption] : TurtleWalls[SafeOption];
        if (Walls[0])
        {
            AddPiece(Step, EBuildFightPiece::WallForward);
        }
        if (Walls[1])
        {
            AddPiece(Step, EBuildFightPiece::WallLeft);
        }
        if (Walls[2])
        {
            AddPiece(Step, EBuildFightPiece::WallRight);
        }
        if (Walls[3])
        {
            AddPiece(Step, EBuildFightPiece::WallBack);
        }
        AddPiece(Step, EBuildFightPiece::Cone, 0, 0, 1);
    }

    // 100 variants = 5 choices on beat 0 x 5 on beat 1 x 4 on beat 2, so every variant of an archetype has its
    // own piece layout. Box variants also pick their shell walls from beat 0.
    void ApplyVariant(FBuildFightPattern& Pattern)
    {
        const int32_t Variant = Pattern.Variant;
        const int32_t FirstOption = Variant % 5;
        const int32_t SecondOption = (Variant / 5) % 5;
        const int32_t ThirdOption = (Variant / 25) % 4;
        Pattern.Side = FirstOption;
        Pattern.Extra = SecondOption;
        Pattern.Order = ThirdOption;
        const bool bBox = Pattern.Archetype == EBuildFightArchetype::BoxTurtle || Pattern.Archetype == EBuildFightArchetype::BoxPeek;
        if (bBox)
        {
            FBuildFightStep& Shell = Pattern.Steps[0];
            BuildBoxShell(Shell, Pattern.Archetype == EBuildFightArchetype::BoxPeek, FirstOption);
            if (FirstOption <= 1 || FirstOption == 4)
            {
                SetMove(Shell, EBuildFightMove::Hold, Pattern.Archetype == EBuildFightArchetype::BoxTurtle ? 0.20f : 0.16f);
            }
            AddWallModule5(Pattern.Steps[1], SecondOption);
            AddWideRampModule4(Pattern.Steps[1], ThirdOption);
            return;
        }
        AddWallModule5(Pattern.Steps[0], FirstOption);
        AddWallModule5(Pattern.Steps[1], SecondOption);
        AddWallModule4(Pattern.Steps[2], ThirdOption);
    }
}

namespace CustomBots
{
    const wchar_t* BuildFightStyleName(EBuildFightStyle Style)
    {
        switch (Style)
        {
        case EBuildFightStyle::Rusher:
            return L"rusher";
        case EBuildFightStyle::HighGround:
            return L"high-ground";
        case EBuildFightStyle::Turtle:
            return L"turtle";
        case EBuildFightStyle::Editor:
            return L"editor";
        default:
            return L"rusher";
        }
    }

    const wchar_t* BuildFightArchetypeName(EBuildFightArchetype Archetype)
    {
        switch (Archetype)
        {
        case EBuildFightArchetype::RampRush:
            return L"ramp-rush";
        case EBuildFightArchetype::DoubleRamp:
            return L"double-ramp";
        case EBuildFightArchetype::TowerRush:
            return L"tower-rush";
        case EBuildFightArchetype::BoxTurtle:
            return L"box-turtle";
        case EBuildFightArchetype::HighGroundRetake:
            return L"high-ground-retake";
        case EBuildFightArchetype::SidePressure:
            return L"side-pressure";
        case EBuildFightArchetype::ProtectedRush:
            return L"protected-rush";
        case EBuildFightArchetype::BoxPeek:
            return L"box-peek";
        case EBuildFightArchetype::JumpPressure:
            return L"jump-pressure";
        case EBuildFightArchetype::RampWallCover:
            return L"ramp-wall-cover";
        default:
            return L"ramp-rush";
        }
    }

    FBuildFightPattern BuildFightPattern(int32_t PatternId)
    {
        const int32_t SafeId = ClampInt(PatternId, 0, BuildFightPatternCount - 1);
        FBuildFightPattern Pattern;
        Pattern.Id = SafeId;
        Pattern.Archetype = static_cast<EBuildFightArchetype>(SafeId / BuildFightPatternsPerArchetype);
        Pattern.Variant = SafeId % BuildFightPatternsPerArchetype;
        BuildBasePattern(Pattern);
        ApplyVariant(Pattern);
        const bool bBox = Pattern.Archetype == EBuildFightArchetype::BoxTurtle || Pattern.Archetype == EBuildFightArchetype::BoxPeek;
        // Five tempos (0.060 to 0.092 s per piece, plus a small in-step variation) and the piece order of each step.
        const float BaseDelay = (bBox ? 0.060f : 0.068f) + 0.008f * static_cast<float>(Pattern.Variant % 5);
        for (int32_t StepIndex = 0; StepIndex < Pattern.NumSteps && StepIndex < FBuildFightPattern::MaxSteps; ++StepIndex)
        {
            FBuildFightStep& Step = Pattern.Steps[StepIndex];
            RotateNonCone(Step, Pattern.Order);
            Step.PieceDelay = BaseDelay + 0.006f * static_cast<float>((StepIndex + Pattern.Order) % 3);
            if (Step.Move != EBuildFightMove::Hold)
            {
                Step.MoveSeconds = ClampFloat(Step.MoveSeconds + 0.015f * static_cast<float>(Pattern.Order), 0.20f, 0.90f);
            }
        }
        return Pattern;
    }

    EBuildFightStyle BuildFightStyleForBot(int32_t BotIndex, int32_t SkillLevel)
    {
        static constexpr EBuildFightStyle Styles[4] = {
            EBuildFightStyle::Rusher,
            EBuildFightStyle::HighGround,
            EBuildFightStyle::Editor,
            EBuildFightStyle::Turtle,
        };
        const int32_t Index = ModPositive(BotIndex * 7 + SkillLevel * 3 + 1, 4);
        return Styles[Index];
    }

    FBuildFightDecision ChooseBuildFight(const FBuildFightSituation& Situation, int32_t BotIndex, int32_t SkillLevel, int32_t PatternCounter,
        int32_t Aggression, float TriggerDistance, int32_t MinMaterials, float TurtleHealth)
    {
        FBuildFightDecision Decision;
        Decision.Style = BuildFightStyleForBot(BotIndex, SkillLevel);
        const int32_t EffAggression = ClampInt(Aggression, 1, 10);
        const int32_t NeededMaterials = ClampInt(MinMaterials, 10, 300);
        if (Situation.Materials < NeededMaterials || (!Situation.bHasWeapon && !Situation.bBeingShot))
        {
            Decision.NextDecisionDelay = 0.30f;
            return Decision;
        }
        // Aggression widens the reach; an enemy firing at the bot is chased further. A hidden enemy is not chased
        // across the whole reach: the bot pushes it normally and keeps its materials for a fight it can see.
        float Reach = MaxFloat(TriggerDistance, 0.0f) * (0.55f + 0.045f * static_cast<float>(EffAggression));
        if (Situation.bBeingShot)
        {
            Reach *= 1.25f;
        }
        if (!Situation.bEnemyVisible && !Situation.bBeingShot)
        {
            Reach = MinFloat(Reach, 1800.0f);
        }
        if (Situation.EnemyDistance > Reach)
        {
            Decision.NextDecisionDelay = 0.20f;
            return Decision;
        }

        EBuildFightArchetype Candidates[6];
        int32_t NumCandidates = 0;
        const auto Add = [&Candidates, &NumCandidates](EBuildFightArchetype Archetype)
        {
            for (int32_t Index = 0; Index < NumCandidates; ++Index)
            {
                if (Candidates[Index] == Archetype)
                {
                    return;
                }
            }
            if (NumCandidates < static_cast<int32_t>(sizeof(Candidates) / sizeof(Candidates[0])))
            {
                Candidates[NumCandidates++] = Archetype;
            }
        };
        const float LowHealth = ClampFloat(TurtleHealth, 1.0f, 100.0f);
        if (!Situation.bHasWeapon)
        {
            Add(EBuildFightArchetype::BoxTurtle);
            Add(EBuildFightArchetype::BoxPeek);
        }
        else if (Situation.Health <= LowHealth && (Situation.bBeingShot || Situation.EnemyDistance <= 1200.0f))
        {
            Add(EBuildFightArchetype::BoxTurtle);
            Add(EBuildFightArchetype::BoxPeek);
            Add(EBuildFightArchetype::ProtectedRush);
        }
        else if (Situation.EnemyHeight > 140.0f)
        {
            Add(EBuildFightArchetype::HighGroundRetake);
            switch (Decision.Style)
            {
            case EBuildFightStyle::Rusher:
                Add(EBuildFightArchetype::RampRush);
                Add(EBuildFightArchetype::ProtectedRush);
                break;
            case EBuildFightStyle::HighGround:
                Add(EBuildFightArchetype::TowerRush);
                Add(EBuildFightArchetype::DoubleRamp);
                break;
            case EBuildFightStyle::Turtle:
                Add(EBuildFightArchetype::TowerRush);
                Add(EBuildFightArchetype::BoxPeek);
                break;
            default:
                Add(EBuildFightArchetype::RampRush);
                Add(EBuildFightArchetype::JumpPressure);
                break;
            }
        }
        else if (Situation.bEnemyBoxedIn && Situation.EnemyDistance <= 1400.0f)
        {
            Add(EBuildFightArchetype::BoxPeek);
            Add(EBuildFightArchetype::ProtectedRush);
            Add(EBuildFightArchetype::JumpPressure);
        }
        else if (Situation.EnemyDistance > 1800.0f)
        {
            switch (Decision.Style)
            {
            case EBuildFightStyle::Rusher:
                Add(EBuildFightArchetype::RampRush);
                Add(EBuildFightArchetype::DoubleRamp);
                Add(EBuildFightArchetype::ProtectedRush);
                break;
            case EBuildFightStyle::HighGround:
                Add(EBuildFightArchetype::TowerRush);
                Add(EBuildFightArchetype::DoubleRamp);
                Add(EBuildFightArchetype::ProtectedRush);
                break;
            case EBuildFightStyle::Turtle:
                Add(EBuildFightArchetype::ProtectedRush);
                Add(EBuildFightArchetype::TowerRush);
                Add(EBuildFightArchetype::RampWallCover);
                break;
            default:
                Add(EBuildFightArchetype::ProtectedRush);
                Add(EBuildFightArchetype::RampWallCover);
                Add(EBuildFightArchetype::RampRush);
                break;
            }
        }
        else if (Situation.EnemyDistance > 750.0f)
        {
            if (Situation.bBeingShot)
            {
                Add(EBuildFightArchetype::BoxPeek);
                Add(EBuildFightArchetype::ProtectedRush);
            }
            switch (Decision.Style)
            {
            case EBuildFightStyle::Rusher:
                Add(EBuildFightArchetype::JumpPressure);
                Add(EBuildFightArchetype::RampRush);
                Add(EBuildFightArchetype::ProtectedRush);
                Add(EBuildFightArchetype::SidePressure);
                break;
            case EBuildFightStyle::HighGround:
                Add(EBuildFightArchetype::DoubleRamp);
                Add(EBuildFightArchetype::TowerRush);
                Add(EBuildFightArchetype::JumpPressure);
                break;
            case EBuildFightStyle::Turtle:
                Add(EBuildFightArchetype::ProtectedRush);
                Add(EBuildFightArchetype::BoxPeek);
                Add(EBuildFightArchetype::RampWallCover);
                break;
            default:
                Add(EBuildFightArchetype::BoxPeek);
                Add(EBuildFightArchetype::ProtectedRush);
                Add(EBuildFightArchetype::SidePressure);
                break;
            }
        }
        else
        {
            if (Situation.bBeingShot && (Decision.Style == EBuildFightStyle::Turtle || EffAggression <= 4))
            {
                Add(EBuildFightArchetype::BoxTurtle);
                Add(EBuildFightArchetype::BoxPeek);
            }
            switch (Decision.Style)
            {
            case EBuildFightStyle::Rusher:
                Add(EBuildFightArchetype::JumpPressure);
                Add(EBuildFightArchetype::ProtectedRush);
                Add(EBuildFightArchetype::SidePressure);
                Add(EBuildFightArchetype::RampWallCover);
                break;
            case EBuildFightStyle::HighGround:
                Add(EBuildFightArchetype::HighGroundRetake);
                Add(EBuildFightArchetype::JumpPressure);
                Add(EBuildFightArchetype::DoubleRamp);
                break;
            case EBuildFightStyle::Turtle:
                Add(EBuildFightArchetype::BoxPeek);
                Add(EBuildFightArchetype::BoxTurtle);
                Add(EBuildFightArchetype::ProtectedRush);
                break;
            default:
                Add(EBuildFightArchetype::BoxPeek);
                Add(EBuildFightArchetype::SidePressure);
                Add(EBuildFightArchetype::JumpPressure);
                Add(EBuildFightArchetype::RampWallCover);
                break;
            }
        }
        if (NumCandidates == 0)
        {
            Add(EBuildFightArchetype::ProtectedRush);
        }

        // Each bot has its own seed and permutation over the 100 variants of an archetype (37 is coprime with 100),
        // so over 10 archetypes every bot can play all 1000 patterns, in a different order from the others.
        const int32_t Seed = ModPositive(BotIndex * 37 + SkillLevel * 11 + 13, BuildFightPatternsPerArchetype);
        const int32_t Counter = ModPositive(PatternCounter, BuildFightPatternsPerArchetype);
        const int32_t Variant = ModPositive(Seed + Counter * 37, BuildFightPatternsPerArchetype);
        const int32_t CandidateIndex = ModPositive(PatternCounter + BotIndex, NumCandidates);
        Decision.Archetype = Candidates[CandidateIndex];
        Decision.PatternId = static_cast<int32_t>(Decision.Archetype) * BuildFightPatternsPerArchetype + Variant;
        Decision.bEngage = true;
        Decision.PatternCooldown = ClampFloat(0.50f - 0.035f * static_cast<float>(EffAggression), 0.12f, 0.45f);
        Decision.NextDecisionDelay = 0.20f;
        return Decision;
    }
}
