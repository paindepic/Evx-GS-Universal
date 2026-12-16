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

    // The low byte of the seed is the bot's lane. Every pattern carries this lane in its orientation, offsets,
    // target height, timing and order, so two different lanes never produce the same piece layout.
    struct FLane
    {
        uint8_t Orientation = 0;
        int8_t RightOffset = 0;
        int8_t ForwardOffset = 0;
        int32_t TimingIndex = 0;
        int32_t TargetHeight = 1;
        int32_t Order = 0;
    };

    FLane LaneOf(uint32_t Seed)
    {
        // 4 x 5 x 2 x 8 x 4 x 4 = 5120 lanes; 53 is coprime to 5120, so lanes 0-255 spread over every field.
        uint32_t Code = ((Seed & 0xFFu) * 53u) % 5120u;
        FLane Result;
        Result.Orientation = static_cast<uint8_t>(Code % 4u);
        Code /= 4u;
        Result.RightOffset = static_cast<int8_t>(static_cast<int32_t>(Code % 5u) - 2);
        Code /= 5u;
        Result.ForwardOffset = static_cast<int8_t>(Code % 2u);
        Code /= 2u;
        Result.TimingIndex = static_cast<int32_t>(Code % 8u) + 8 * static_cast<int32_t>((Seed >> 8) & 1u);
        Code /= 8u;
        Result.TargetHeight = 1 + static_cast<int32_t>(Code % 4u);
        Code /= 4u;
        Result.Order = static_cast<int32_t>(Code % 4u);
        return Result;
    }

    EBuildFamily FamilyForBookIndex(int32_t Index)
    {
        static const EBuildFamily Families[BuildPatternBookSize] = {
            EBuildFamily::SimpleWall,
            EBuildFamily::ShortRamp,
            EBuildFamily::WallReplace,
            EBuildFamily::RampWallHighGround,
            EBuildFamily::LowHealthBox,
            EBuildFamily::FirstHitWall,
            EBuildFamily::RampHeightFire,
            EBuildFamily::FarRampWall,
            EBuildFamily::JumpFight,
            EBuildFamily::JumpFight,
            EBuildFamily::SniperPosted,
            EBuildFamily::RampHeightFire,
        };
        return Families[ClampInt(Index, 0, BuildPatternBookSize - 1)];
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

    // Keeps the cone last: a cone needs the walls below it when BuildPiece asks the structural grid.
    void RotateNonCone(FBuildStep& Step, int32_t Order)
    {
        if (Step.NumPieces <= 1)
        {
            return;
        }
        FBuildPieceSpec NonCone[BuildPatternMaxPieces];
        FBuildPieceSpec Cones[BuildPatternMaxPieces];
        int32_t NumNonCone = 0;
        int32_t NumCones = 0;
        for (int32_t Index = 0; Index < Step.NumPieces; ++Index)
        {
            const FBuildPieceSpec& Piece = Step.Pieces[Index];
            if (Piece.Kind == EBuildPieceKind::Cone)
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

    void BuildFamilyPattern(FBuildPattern& Pattern, const FLane& Lane)
    {
        const int32_t Fwd = Lane.ForwardOffset;
        const int32_t Right = Lane.RightOffset;
        const uint8_t Orientation = Lane.Orientation;
        const int32_t Height = Lane.TargetHeight;
        switch (Pattern.Family)
        {
        case EBuildFamily::SimpleWall:
        {
            FBuildStep& Step = Pattern.Steps[0];
            AddPiece(Step, EBuildPieceKind::Wall, Fwd, Right, 0, Orientation);
            SetMove(Step, EBuildMove::Hold, 0.15f);
            Pattern.NumSteps = 1;
            break;
        }
        case EBuildFamily::ShortRamp:
        {
            FBuildStep& Step = Pattern.Steps[0];
            AddPiece(Step, EBuildPieceKind::Ramp, Fwd, Right, 0, Orientation);
            SetMove(Step, EBuildMove::Push, 0.35f);
            Pattern.NumSteps = 1;
            break;
        }
        case EBuildFamily::WallReplace:
        {
            AddPiece(Pattern.Steps[0], EBuildPieceKind::Wall, 0, Right, 0, Orientation);
            SetMove(Pattern.Steps[0], EBuildMove::Hold, 0.12f);
            AddPiece(Pattern.Steps[1], EBuildPieceKind::Wall, 0, Right, 0, Orientation);
            AddPiece(Pattern.Steps[1], EBuildPieceKind::Floor, 0, Right, 0, Orientation);
            SetMove(Pattern.Steps[1], EBuildMove::Hold, 0.12f);
            Pattern.NumSteps = 2;
            break;
        }
        case EBuildFamily::RampWallHighGround:
        {
            const int32_t Steps = 2 + (Height % 2);
            for (int32_t Index = 0; Index < Steps; ++Index)
            {
                AddPiece(Pattern.Steps[Index], EBuildPieceKind::Ramp, Index, Right, Index, Orientation);
                SetMove(Pattern.Steps[Index], EBuildMove::Push, 0.42f);
            }
            FBuildStep& Top = Pattern.Steps[Steps];
            AddPiece(Top, EBuildPieceKind::Wall, Steps, Right, Steps, Orientation);
            AddPiece(Top, EBuildPieceKind::Roof, Steps, Right, Steps + 1, Orientation);
            SetMove(Top, EBuildMove::Hold, 0.20f);
            Pattern.NumSteps = Steps + 1;
            Pattern.TargetHeight = Steps;
            break;
        }
        case EBuildFamily::LowHealthBox:
        {
            // The box still surrounds the bot, but its wall order, height and floor follow the bot's lane, so two
            // bots boxing at the same moment do not place the same pieces in the same order.
            const uint8_t StartOrientation = static_cast<uint8_t>((static_cast<int32_t>(Orientation) + static_cast<int32_t>(Right) + 2) % 4);
            const int32_t Levels = 1 + (Height % 2);
            FBuildStep& Shell = Pattern.Steps[0];
            for (int32_t Index = 0; Index < 4; ++Index)
            {
                AddPiece(Shell, EBuildPieceKind::Wall, 0, 0, 0, static_cast<uint8_t>((StartOrientation + Index) % 4));
            }
            if (Fwd > 0)
            {
                AddPiece(Shell, EBuildPieceKind::Floor, 0, 0, 0, StartOrientation);
            }
            SetMove(Shell, EBuildMove::Hold, 0.12f);
            int32_t StepIndex = 1;
            if (Levels > 1)
            {
                FBuildStep& Upper = Pattern.Steps[StepIndex++];
                for (int32_t Index = 0; Index < 4; ++Index)
                {
                    AddPiece(Upper, EBuildPieceKind::Wall, 0, 0, 1, static_cast<uint8_t>((StartOrientation + Index) % 4));
                }
                SetMove(Upper, EBuildMove::Hold, 0.12f);
            }
            FBuildStep& Top = Pattern.Steps[StepIndex++];
            AddPiece(Top, EBuildPieceKind::Cone, 0, 0, Levels, StartOrientation);
            SetMove(Top, EBuildMove::Hold, 0.12f);
            Pattern.NumSteps = StepIndex;
            Pattern.TargetHeight = Levels;
            Pattern.Orientation = StartOrientation;
            break;
        }
        case EBuildFamily::FirstHitWall:
        {
            AddPiece(Pattern.Steps[0], EBuildPieceKind::Wall, 0, Right, 0, Orientation);
            SetMove(Pattern.Steps[0], EBuildMove::Hold, 0.10f);
            AddPiece(Pattern.Steps[1], EBuildPieceKind::Wall, 0, Right, 0, Orientation);
            SetMove(Pattern.Steps[1], EBuildMove::Hold, 0.10f);
            Pattern.NumSteps = 2;
            break;
        }
        case EBuildFamily::RampHeightFire:
        {
            for (int32_t Index = 0; Index < 3; ++Index)
            {
                AddPiece(Pattern.Steps[Index], EBuildPieceKind::Ramp, Index, Right, Index, Orientation);
                if (Index == 1)
                {
                    AddPiece(Pattern.Steps[Index], EBuildPieceKind::Wall, Index, Right, Index, static_cast<uint8_t>((Orientation + 1u) % 4u));
                }
                if (Index == 2)
                {
                    AddPiece(Pattern.Steps[Index], EBuildPieceKind::Floor, Index, Right, Index, Orientation);
                }
                SetMove(Pattern.Steps[Index], EBuildMove::Push, 0.34f);
            }
            Pattern.NumSteps = 3;
            Pattern.TargetHeight = 3;
            break;
        }
        case EBuildFamily::FarRampWall:
        {
            for (int32_t Index = 0; Index < 3; ++Index)
            {
                AddPiece(Pattern.Steps[Index], EBuildPieceKind::Ramp, Index, Right, Index, Orientation);
                SetMove(Pattern.Steps[Index], EBuildMove::Push, 0.40f);
            }
            FBuildStep& Top = Pattern.Steps[3];
            AddPiece(Top, EBuildPieceKind::Wall, 3, Right, 3, Orientation);
            AddPiece(Top, EBuildPieceKind::Cone, 3, Right, 4, 0);
            AddPiece(Top, EBuildPieceKind::Floor, 3, Right, 3, Orientation);
            SetMove(Top, EBuildMove::Hold, 0.18f);
            Pattern.NumSteps = 4;
            Pattern.TargetHeight = 4;
            break;
        }
        case EBuildFamily::JumpFight:
        {
            FBuildStep& First = Pattern.Steps[0];
            AddPiece(First, EBuildPieceKind::Ramp, 0, Right, 0, Orientation);
            AddPiece(First, EBuildPieceKind::Wall, 0, Right, 0, static_cast<uint8_t>((Orientation + 1u) % 4u));
            SetMove(First, EBuildMove::PushJump, 0.32f);
            FBuildStep& Second = Pattern.Steps[1];
            AddPiece(Second, EBuildPieceKind::Ramp, 1, Right, 1, Orientation);
            AddPiece(Second, EBuildPieceKind::Floor, 1, Right, 1, Orientation);
            AddPiece(Second, EBuildPieceKind::Wall, 1, Right, 1, static_cast<uint8_t>((Orientation + 3u) % 4u));
            SetMove(Second, EBuildMove::PushJump, 0.32f);
            Pattern.NumSteps = 2;
            Pattern.TargetHeight = 2;
            break;
        }
        case EBuildFamily::SniperPosted:
        {
            FBuildStep& First = Pattern.Steps[0];
            AddPiece(First, EBuildPieceKind::Ramp, 0, Right, 0, Orientation);
            SetMove(First, EBuildMove::Push, 0.35f);
            FBuildStep& Second = Pattern.Steps[1];
            AddPiece(Second, EBuildPieceKind::Wall, 1, Right, 1, Orientation);
            AddPiece(Second, EBuildPieceKind::Roof, 1, Right, 2, Orientation);
            AddPiece(Second, EBuildPieceKind::Floor, 1, Right, 1, Orientation);
            SetMove(Second, EBuildMove::Hold, 0.18f);
            Pattern.NumSteps = 2;
            Pattern.TargetHeight = 2;
            break;
        }
        default:
            AddPiece(Pattern.Steps[0], EBuildPieceKind::Wall, Fwd, Right, 0, Orientation);
            SetMove(Pattern.Steps[0], EBuildMove::Hold, 0.15f);
            Pattern.NumSteps = 1;
            break;
        }
    }

    int32_t FindPatternIndex(uint32_t Seed, EBuildFamily Family, int32_t Variant)
    {
        int32_t Matches[BuildPatternBookSize];
        int32_t Count = 0;
        for (int32_t Index = 0; Index < BuildPatternBookSize; ++Index)
        {
            if (FamilyForBookIndex(Index) == Family)
            {
                Matches[Count++] = Index;
            }
        }
        if (Count == 0)
        {
            return -1;
        }
        return Matches[ModPositive(Variant, Count)];
    }
}

namespace CustomBots
{
    const wchar_t* BuildPhaseName(EBuildPhase Phase)
    {
        switch (Phase)
        {
        case EBuildPhase::None:
            return L"none";
        case EBuildPhase::Light:
            return L"light";
        case EBuildPhase::Full:
            return L"full";
        default:
            return L"none";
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

    const wchar_t* BuildFamilyName(EBuildFamily Family)
    {
        switch (Family)
        {
        case EBuildFamily::SimpleWall:
            return L"simple-wall";
        case EBuildFamily::ShortRamp:
            return L"short-ramp";
        case EBuildFamily::WallReplace:
            return L"wall-replace";
        case EBuildFamily::RampWallHighGround:
            return L"ramp-wall-high-ground";
        case EBuildFamily::LowHealthBox:
            return L"low-health-box";
        case EBuildFamily::FirstHitWall:
            return L"first-hit-wall";
        case EBuildFamily::RampHeightFire:
            return L"ramp-height-fire";
        case EBuildFamily::FarRampWall:
            return L"far-ramp-wall";
        case EBuildFamily::JumpFight:
            return L"jump-fight";
        case EBuildFamily::SniperPosted:
            return L"sniper-posted";
        default:
            return L"simple-wall";
        }
    }

    const wchar_t* BuildPieceKindName(EBuildPieceKind Kind)
    {
        switch (Kind)
        {
        case EBuildPieceKind::Wall:
            return L"wall";
        case EBuildPieceKind::Ramp:
            return L"ramp";
        case EBuildPieceKind::Floor:
            return L"floor";
        case EBuildPieceKind::Roof:
            return L"roof";
        case EBuildPieceKind::Cone:
            return L"cone";
        default:
            return L"wall";
        }
    }

    uint32_t BuildSeedForBot(int32_t BotIndex, uint32_t MatchSeed)
    {
        const uint32_t Lane = static_cast<uint32_t>(BotIndex) & 0xFFu;
        return (MatchSeed & 0xFFFFFF00u) | Lane;
    }

    uint64_t BuildGrammarCombinationCount()
    {
        // 5 piece kinds x 4 orientations x 5 forward offsets x 5 right offsets x 3 levels x 4 target heights x
        // 16 timings x 10 families x 24 orders x 4 step counts x 3 move modes x 5 piece counts.
        return 5ull * 4ull * 5ull * 5ull * 3ull * 4ull * 16ull * 10ull * 24ull * 4ull * 3ull * 5ull;
    }

    FBuildPattern BuildPatternForSeed(uint32_t Seed, int32_t Index)
    {
        const int32_t SafeIndex = ClampInt(Index, 0, BuildPatternBookSize - 1);
        FBuildPattern Pattern;
        Pattern.Id = SafeIndex;
        Pattern.Seed = Seed;
        Pattern.Family = FamilyForBookIndex(SafeIndex);
        Pattern.MinPhase = SafeIndex < 3 ? EBuildPhase::Light : EBuildPhase::Full;
        const FLane Lane = LaneOf(Seed);
        Pattern.Orientation = Lane.Orientation;
        Pattern.TargetHeight = Lane.TargetHeight;
        Pattern.Order = Lane.Order;
        Pattern.TimingIndex = Lane.TimingIndex;
        Pattern.Timing = 0.040f + 0.006f * static_cast<float>(Lane.TimingIndex);
        BuildFamilyPattern(Pattern, Lane);
        for (int32_t StepIndex = 0; StepIndex < Pattern.NumSteps && StepIndex < BuildPatternMaxSteps; ++StepIndex)
        {
            FBuildStep& Step = Pattern.Steps[StepIndex];
            RotateNonCone(Step, Lane.Order);
            Step.PieceDelay = ClampFloat(Pattern.Timing + 0.004f * static_cast<float>((StepIndex + Lane.Order) % 3), 0.04f, 0.14f);
            if (Step.Move != EBuildMove::Hold)
            {
                Step.MoveSeconds = ClampFloat(Step.MoveSeconds + 0.012f * static_cast<float>(Lane.TimingIndex % 4), 0.15f, 0.90f);
            }
        }
        return Pattern;
    }

    FBuildPatternBook BuildPatternBook(uint32_t Seed)
    {
        FBuildPatternBook Book;
        Book.Seed = Seed;
        Book.Count = BuildPatternBookSize;
        for (int32_t Index = 0; Index < BuildPatternBookSize; ++Index)
        {
            Book.Patterns[Index] = BuildPatternForSeed(Seed, Index);
        }
        return Book;
    }

    uint64_t BuildPatternSignature(const FBuildPattern& Pattern)
    {
        uint64_t Hash = 1469598103934665603ull;
        const auto Mix = [&Hash](uint64_t Value)
        {
            Hash ^= Value;
            Hash *= 1099511628211ull;
        };
        Mix(static_cast<uint64_t>(Pattern.Id));
        Mix(static_cast<uint64_t>(Pattern.Family));
        Mix(static_cast<uint64_t>(Pattern.MinPhase));
        Mix(static_cast<uint64_t>(Pattern.TargetHeight));
        Mix(static_cast<uint64_t>(Pattern.Orientation));
        Mix(static_cast<uint64_t>(Pattern.Order));
        Mix(static_cast<uint64_t>(Pattern.TimingIndex));
        Mix(static_cast<uint64_t>(Pattern.Timing * 10000.0f));
        Mix(static_cast<uint64_t>(Pattern.NumSteps));
        for (int32_t StepIndex = 0; StepIndex < Pattern.NumSteps && StepIndex < BuildPatternMaxSteps; ++StepIndex)
        {
            const FBuildStep& Step = Pattern.Steps[StepIndex];
            Mix(static_cast<uint64_t>(Step.Move));
            Mix(static_cast<uint64_t>(Step.MoveSeconds * 1000.0f));
            Mix(static_cast<uint64_t>(Step.PieceDelay * 10000.0f));
            Mix(static_cast<uint64_t>(Step.NumPieces));
            for (int32_t PieceIndex = 0; PieceIndex < Step.NumPieces && PieceIndex < BuildPatternMaxPieces; ++PieceIndex)
            {
                const FBuildPieceSpec& Piece = Step.Pieces[PieceIndex];
                Mix(static_cast<uint64_t>(Piece.Kind));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(Piece.Forward) + 16));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(Piece.Right) + 16));
                Mix(static_cast<uint64_t>(static_cast<int64_t>(Piece.Level) + 16));
                Mix(static_cast<uint64_t>(Piece.Orientation));
            }
        }
        return Hash;
    }

    FBuildFightDecision ChooseBuildFight(const FBuildFightSituation& Situation, uint32_t Seed, int32_t PatternCounter, EBuildPhase Phase,
        int32_t Aggression, float TriggerDistance, int32_t MinMaterials, float BoxHealth, float BoxChance, float Roll)
    {
        FBuildFightDecision Decision;
        Decision.Seed = Seed;
        Decision.Phase = Phase;
        if (Phase == EBuildPhase::None)
        {
            Decision.NextDecisionDelay = 0.30f;
            return Decision;
        }
        const int32_t EffAggression = ClampInt(Aggression, 1, 10);
        const int32_t NeededMaterials = ClampInt(MinMaterials, 10, 300);
        if (Situation.Materials < NeededMaterials || (!Situation.bHasWeapon && !Situation.bBeingShot))
        {
            Decision.NextDecisionDelay = 0.30f;
            return Decision;
        }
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

        EBuildFamily Family = EBuildFamily::JumpFight;
        if (Phase == EBuildPhase::Light)
        {
            if (Situation.bBeingShot)
            {
                Family = EBuildFamily::WallReplace;
            }
            else if (Situation.EnemyDistance <= 1200.0f)
            {
                Family = EBuildFamily::SimpleWall;
            }
            else
            {
                Family = EBuildFamily::ShortRamp;
            }
            Decision.PatternCooldown = 0.35f;
            Decision.NextDecisionDelay = 0.20f;
        }
        else
        {
            const float SafeBoxHealth = ClampFloat(BoxHealth, 1.0f, 100.0f);
            const float SafeBoxChance = ClampFloat(BoxChance, 0.0f, 1.0f);
            if (Situation.bHasSniper && Situation.bEnemyVisible && Situation.EnemyDistance >= 2000.0f)
            {
                Family = EBuildFamily::SniperPosted;
            }
            else if (Situation.Health <= SafeBoxHealth && Roll < SafeBoxChance)
            {
                Family = EBuildFamily::LowHealthBox;
            }
            else
            {
                struct FWeight
                {
                    EBuildFamily Family;
                    float Weight;
                };
                FWeight Weights[5];
                int32_t NumWeights = 0;
                Weights[NumWeights++] = { EBuildFamily::JumpFight, 45.0f };
                Weights[NumWeights++] = { EBuildFamily::RampHeightFire, 15.0f };
                Weights[NumWeights++] = { EBuildFamily::RampWallHighGround, 12.0f };
                if (Situation.EnemyDistance >= 1800.0f || Situation.bEnemyVisible)
                {
                    Weights[NumWeights++] = { EBuildFamily::FarRampWall, 10.0f };
                }
                if (Situation.bBeingShot)
                {
                    Weights[NumWeights++] = { EBuildFamily::FirstHitWall, 8.0f };
                }
                float Total = 0.0f;
                for (int32_t Index = 0; Index < NumWeights; ++Index)
                {
                    Total += Weights[Index].Weight;
                }
                float Pick = ClampFloat(Roll, 0.0f, 0.9999f) * Total;
                Family = Weights[NumWeights - 1].Family;
                for (int32_t Index = 0; Index < NumWeights; ++Index)
                {
                    if (Pick < Weights[Index].Weight)
                    {
                        Family = Weights[Index].Family;
                        break;
                    }
                    Pick -= Weights[Index].Weight;
                }
            }
            Decision.PatternCooldown = ClampFloat(0.50f - 0.035f * static_cast<float>(EffAggression), 0.12f, 0.45f);
            Decision.NextDecisionDelay = 0.20f;
        }

        int32_t Index = FindPatternIndex(Seed, Family, PatternCounter + static_cast<int32_t>(Seed & 1u));
        if (Index < 0)
        {
            Family = EBuildFamily::JumpFight;
            Index = FindPatternIndex(Seed, Family, PatternCounter);
        }
        if (Index < 0)
        {
            Index = 0;
        }
        Decision.Family = Family;
        Decision.PatternIndex = Index;
        Decision.bEngage = true;
        return Decision;
    }
}
