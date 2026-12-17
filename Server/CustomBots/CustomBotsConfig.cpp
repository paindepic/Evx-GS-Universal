#include "pch.h"

#include "CustomBots/CustomBotsConfig.h"
#include "Log.h"
#include "Math/UnrealMathUtility.h"

#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <cwchar>
#include <string>
#include <utility>
#include <vector>

// bots_config.json reader (docs/custom-bots/01_BRAIN_AND_STATES.md, "Configuration").
// A small JSON subset is enough for the tunables: objects, strings, numbers and booleans.
namespace
{
    struct FJsonValue
    {
        enum class EType : uint8_t
        {
            Null,
            Bool,
            Number,
            String,
            Array,
            Object,
        };

        EType Type = EType::Null;
        bool BoolValue = false;
        double NumberValue = 0.0;
        std::wstring StringValue;
        std::vector<FJsonValue> Items;
        std::vector<std::pair<std::wstring, FJsonValue>> Members;

        const FJsonValue* Find(const wchar_t* Key) const
        {
            for (const auto& Member : Members)
            {
                if (Member.first == Key)
                {
                    return &Member.second;
                }
            }
            return nullptr;
        }
    };

    class FJsonParser
    {
    public:
        explicit FJsonParser(const std::wstring& InText) : Text(InText) {}

        bool Parse(FJsonValue& OutRoot)
        {
            SkipSpace();
            if (!ParseValue(OutRoot, 0))
            {
                return false;
            }
            SkipSpace();
            return Position >= Text.size();
        }

    private:
        const std::wstring& Text;
        size_t Position = 0;

        static constexpr int32_t MaxDepth = 32;

        void SkipSpace()
        {
            while (Position < Text.size())
            {
                const wchar_t C = Text[Position];
                if (C == L' ' || C == L'\t' || C == L'\r' || C == L'\n' || C == 0xFEFF)
                {
                    ++Position;
                    continue;
                }
                break;
            }
        }

        bool ParseValue(FJsonValue& Out, int32_t Level)
        {
            if (Level > MaxDepth || Position >= Text.size())
            {
                return false;
            }
            SkipSpace();
            if (Position >= Text.size())
            {
                return false;
            }
            const wchar_t C = Text[Position];
            if (C == L'{')
            {
                return ParseObject(Out, Level + 1);
            }
            if (C == L'[')
            {
                return ParseArray(Out, Level + 1);
            }
            if (C == L'"')
            {
                Out.Type = FJsonValue::EType::String;
                return ParseString(Out.StringValue);
            }
            if (C == L't' && Text.compare(Position, 4, L"true") == 0)
            {
                Out.Type = FJsonValue::EType::Bool;
                Out.BoolValue = true;
                Position += 4;
                return true;
            }
            if (C == L'f' && Text.compare(Position, 5, L"false") == 0)
            {
                Out.Type = FJsonValue::EType::Bool;
                Out.BoolValue = false;
                Position += 5;
                return true;
            }
            if (C == L'n' && Text.compare(Position, 4, L"null") == 0)
            {
                Out.Type = FJsonValue::EType::Null;
                Position += 4;
                return true;
            }
            return ParseNumber(Out);
        }

        bool ParseObject(FJsonValue& Out, int32_t Level)
        {
            Out.Type = FJsonValue::EType::Object;
            ++Position;
            SkipSpace();
            if (Position < Text.size() && Text[Position] == L'}')
            {
                ++Position;
                return true;
            }
            for (;;)
            {
                SkipSpace();
                if (Position >= Text.size() || Text[Position] != L'"')
                {
                    return false;
                }
                std::wstring Key;
                if (!ParseString(Key))
                {
                    return false;
                }
                SkipSpace();
                if (Position >= Text.size() || Text[Position] != L':')
                {
                    return false;
                }
                ++Position;
                SkipSpace();
                FJsonValue Value;
                if (!ParseValue(Value, Level))
                {
                    return false;
                }
                Out.Members.emplace_back(std::move(Key), std::move(Value));
                SkipSpace();
                if (Position >= Text.size())
                {
                    return false;
                }
                if (Text[Position] == L',')
                {
                    ++Position;
                    continue;
                }
                if (Text[Position] == L'}')
                {
                    ++Position;
                    return true;
                }
                return false;
            }
        }

        bool ParseArray(FJsonValue& Out, int32_t Level)
        {
            Out.Type = FJsonValue::EType::Array;
            ++Position;
            SkipSpace();
            if (Position < Text.size() && Text[Position] == L']')
            {
                ++Position;
                return true;
            }
            for (;;)
            {
                FJsonValue Item;
                if (!ParseValue(Item, Level))
                {
                    return false;
                }
                Out.Items.emplace_back(std::move(Item));
                SkipSpace();
                if (Position >= Text.size())
                {
                    return false;
                }
                if (Text[Position] == L',')
                {
                    ++Position;
                    continue;
                }
                if (Text[Position] == L']')
                {
                    ++Position;
                    return true;
                }
                return false;
            }
        }

        bool ParseString(std::wstring& Out)
        {
            if (Position >= Text.size() || Text[Position] != L'"')
            {
                return false;
            }
            ++Position;
            while (Position < Text.size())
            {
                const wchar_t C = Text[Position++];
                if (C == L'"')
                {
                    return true;
                }
                if (C != L'\\')
                {
                    Out.push_back(C);
                    continue;
                }
                if (Position >= Text.size())
                {
                    return false;
                }
                const wchar_t Escape = Text[Position++];
                switch (Escape)
                {
                case L'"': Out.push_back(L'"'); break;
                case L'\\': Out.push_back(L'\\'); break;
                case L'/': Out.push_back(L'/'); break;
                case L'b': Out.push_back(L'\b'); break;
                case L'f': Out.push_back(L'\f'); break;
                case L'n': Out.push_back(L'\n'); break;
                case L'r': Out.push_back(L'\r'); break;
                case L't': Out.push_back(L'\t'); break;
                case L'u':
                {
                    if (Position + 4 > Text.size())
                    {
                        return false;
                    }
                    uint32_t Code = 0;
                    for (int32_t Digit = 0; Digit < 4; ++Digit)
                    {
                        const wchar_t Hex = Text[Position++];
                        Code <<= 4;
                        if (Hex >= L'0' && Hex <= L'9')
                        {
                            Code |= static_cast<uint32_t>(Hex - L'0');
                        }
                        else if (Hex >= L'a' && Hex <= L'f')
                        {
                            Code |= static_cast<uint32_t>(Hex - L'a' + 10);
                        }
                        else if (Hex >= L'A' && Hex <= L'F')
                        {
                            Code |= static_cast<uint32_t>(Hex - L'A' + 10);
                        }
                        else
                        {
                            return false;
                        }
                    }
                    Out.push_back(static_cast<wchar_t>(Code));
                    break;
                }
                default:
                    return false;
                }
            }
            return false;
        }

        bool ParseNumber(FJsonValue& Out)
        {
            const wchar_t* const Begin = Text.c_str() + Position;
            wchar_t* End = nullptr;
            const double Value = std::wcstod(Begin, &End);
            if (End == Begin)
            {
                return false;
            }
            Position += static_cast<size_t>(End - Begin);
            Out.Type = FJsonValue::EType::Number;
            Out.NumberValue = Value;
            return std::isfinite(Value);
        }
    };

    bool ReadFileText(const FString& Path, std::wstring& OutText)
    {
        const HANDLE File = CreateFileW(*Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (File == INVALID_HANDLE_VALUE)
        {
            return false;
        }
        LARGE_INTEGER Size = {};
        if (!GetFileSizeEx(File, &Size) || Size.QuadPart <= 0 || Size.QuadPart > 1024 * 1024)
        {
            CloseHandle(File);
            return false;
        }
        std::vector<char> Bytes(static_cast<size_t>(Size.QuadPart));
        DWORD Read = 0;
        const BOOL bRead = ReadFile(File, Bytes.data(), static_cast<DWORD>(Bytes.size()), &Read, nullptr);
        CloseHandle(File);
        if (!bRead || Read == 0)
        {
            return false;
        }
        const char* Data = Bytes.data();
        int32_t Length = static_cast<int32_t>(Read);
        if (Length >= 3 && static_cast<uint8_t>(Data[0]) == 0xEF && static_cast<uint8_t>(Data[1]) == 0xBB && static_cast<uint8_t>(Data[2]) == 0xBF)
        {
            Data += 3;
            Length -= 3;
        }
        const int32_t WideLength = MultiByteToWideChar(CP_UTF8, 0, Data, Length, nullptr, 0);
        if (WideLength > 0)
        {
            OutText.assign(static_cast<size_t>(WideLength), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, Data, Length, OutText.data(), WideLength);
            return true;
        }
        OutText.assign(Data, Data + Length);
        return true;
    }

    FString ConfigFilePath()
    {
        wchar_t EnvPath[1024] = {};
        const DWORD EnvLength = GetEnvironmentVariableW(L"BOTS_CONFIG_PATH", EnvPath, 1024);
        if (EnvLength > 0 && EnvLength < 1024)
        {
            return FString(EnvPath);
        }
        HMODULE Module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&CustomBots::LoadConfig), &Module))
        {
            return FString(L"bots_config.json");
        }
        wchar_t ModulePath[MAX_PATH] = {};
        const DWORD Length = GetModuleFileNameW(Module, ModulePath, MAX_PATH);
        if (Length == 0 || Length >= MAX_PATH)
        {
            return FString(L"bots_config.json");
        }
        FString Directory(ModulePath);
        for (int32_t Index = Directory.Len() - 1; Index >= 0; --Index)
        {
            if ((*Directory)[Index] == L'\\' || (*Directory)[Index] == L'/')
            {
                FString ConfigPath(std::wstring_view(*Directory, static_cast<size_t>(Index + 1)));
                ConfigPath += L"bots_config.json";
                return ConfigPath;
            }
        }
        return FString(L"bots_config.json");
    }

    bool ReadBool(const FJsonValue* Object, const wchar_t* Key, bool Default)
    {
        const FJsonValue* const Value = Object ? Object->Find(Key) : nullptr;
        return Value && Value->Type == FJsonValue::EType::Bool ? Value->BoolValue : Default;
    }

    int32_t ReadInt(const FJsonValue* Object, const wchar_t* Key, int32_t Default)
    {
        const FJsonValue* const Value = Object ? Object->Find(Key) : nullptr;
        return Value && Value->Type == FJsonValue::EType::Number ? static_cast<int32_t>(Value->NumberValue) : Default;
    }

    float ReadFloat(const FJsonValue* Object, const wchar_t* Key, float Default)
    {
        const FJsonValue* const Value = Object ? Object->Find(Key) : nullptr;
        return Value && Value->Type == FJsonValue::EType::Number ? static_cast<float>(Value->NumberValue) : Default;
    }

    const FJsonValue* Section(const FJsonValue& Root, const wchar_t* Name)
    {
        const FJsonValue* const Value = Root.Find(Name);
        return Value && Value->Type == FJsonValue::EType::Object ? Value : nullptr;
    }

    void ApplyJson(CustomBots::FConfig& Config, const FJsonValue& Root)
    {
        Config.bEnabled = ReadBool(&Root, L"enabled", Config.bEnabled);
        Config.bDebugLog = ReadBool(&Root, L"debugLog", Config.bDebugLog);
        // "debug": true (or {"enabled": true}) turns on both the transition log and the overhead labels; it takes
        // precedence over the legacy debugLog and team.debugOverheadLabels keys.
        bool bDebugOverheadSet = false;
        if (const FJsonValue* const Debug = Root.Find(L"debug"))
        {
            if (Debug->Type == FJsonValue::EType::Bool)
            {
                Config.bDebugLog = Debug->BoolValue;
                Config.bDebugOverheadLabels = Debug->BoolValue;
                bDebugOverheadSet = true;
            }
            else if (Debug->Type == FJsonValue::EType::Object)
            {
                const bool bDebugEnabled = ReadBool(Debug, L"enabled", Config.bDebugLog);
                Config.bDebugLog = bDebugEnabled;
                Config.bDebugOverheadLabels = ReadBool(Debug, L"overheadLabels", bDebugEnabled);
                bDebugOverheadSet = true;
            }
        }

        if (const FJsonValue* const Bots = Section(Root, L"bots"))
        {
            Config.BotsCount = FMath::Clamp(ReadInt(Bots, L"count", Config.BotsCount), 0, 100);
            Config.MaxSpawnsPerTick = FMath::Clamp(ReadInt(Bots, L"maxSpawnsPerTick", Config.MaxSpawnsPerTick), 1, 4);
        }

        if (const FJsonValue* const Brain = Section(Root, L"brain"))
        {
            Config.ThinkIntervalSeconds = FMath::Max(ReadFloat(Brain, L"thinkIntervalSeconds", Config.ThinkIntervalSeconds), 0.01f);
            Config.FrameBudgetMs = FMath::Max(ReadFloat(Brain, L"frameBudgetMs", Config.FrameBudgetMs), 0.25f);
            Config.MaxBots = FMath::Clamp(ReadInt(Brain, L"maxBots", Config.MaxBots), 1, 256);
        }
        if (const FJsonValue* const Difficulty = Section(Root, L"difficulty"))
        {
            Config.bDifficultyMixEnabled = ReadBool(Difficulty, L"enabled", Config.bDifficultyMixEnabled);
            Config.MediumPercent = FMath::Max(ReadInt(Difficulty, L"mediumPercent", Config.MediumPercent), 0);
            Config.GoodPercent = FMath::Max(ReadInt(Difficulty, L"goodPercent", Config.GoodPercent), 0);
            Config.ElitePercent = FMath::Max(ReadInt(Difficulty, L"elitePercent", Config.ElitePercent), 0);
            Config.MediumSkillLevel = FMath::Clamp(ReadInt(Difficulty, L"mediumSkillLevel", Config.MediumSkillLevel), 1, 10);
            Config.GoodSkillLevel = FMath::Clamp(ReadInt(Difficulty, L"goodSkillLevel", Config.GoodSkillLevel), 1, 10);
            Config.EliteSkillLevel = FMath::Clamp(ReadInt(Difficulty, L"eliteSkillLevel", Config.EliteSkillLevel), 1, 10);
        }
        if (const FJsonValue* const Navigation = Section(Root, L"navigation"))
        {
            Config.OptimalJumpGlideSpeed = FMath::Max(ReadFloat(Navigation, L"optimalJumpGlideSpeed", Config.OptimalJumpGlideSpeed), 1.0f);
            Config.OptimalJumpFallTime = FMath::Max(ReadFloat(Navigation, L"optimalJumpFallTime", Config.OptimalJumpFallTime), 0.1f);
            Config.DiveFarDistance = FMath::Max(ReadFloat(Navigation, L"diveFarDistance", Config.DiveFarDistance), 0.0f);
            Config.bBreakRoofOnLanding = ReadBool(Navigation, L"breakRoofOnLanding", Config.bBreakRoofOnLanding);
            Config.SprintJumpInterval = FMath::Max(ReadFloat(Navigation, L"sprintJumpInterval", Config.SprintJumpInterval), 0.1f);
            Config.LookAroundPeriod = FMath::Max(ReadFloat(Navigation, L"lookAroundPeriod", Config.LookAroundPeriod), 0.5f);
            Config.LookAroundYaw = FMath::Clamp(ReadFloat(Navigation, L"lookAroundYaw", Config.LookAroundYaw), 0.0f, 90.0f);
            Config.MaterialHarvestTarget = FMath::Max(ReadFloat(Navigation, L"materialHarvestTarget", Config.MaterialHarvestTarget), 0.0f);
            Config.CliffCheckDistance = FMath::Max(ReadFloat(Navigation, L"cliffCheckDistance", Config.CliffCheckDistance), 10.0f);
        }
        if (const FJsonValue* const Combat = Section(Root, L"combat"))
        {
            Config.VisionConeDegrees = FMath::Clamp(ReadFloat(Combat, L"visionConeDegrees", Config.VisionConeDegrees), 10.0f, 360.0f);
            Config.VisionRange = FMath::Max(ReadFloat(Combat, L"visionRange", Config.VisionRange), 100.0f);
            Config.TargetMemorySeconds = FMath::Max(ReadFloat(Combat, L"targetMemorySeconds", Config.TargetMemorySeconds), 0.0f);
            Config.HearingRadius = FMath::Max(ReadFloat(Combat, L"hearingRadius", Config.HearingRadius), 0.0f);
            Config.ShotReactionRadius = FMath::Clamp(ReadFloat(Combat, L"shotReactionRadius", Config.ShotReactionRadius), 0.0f, Config.HearingRadius);
            Config.ReactionDelaySeconds = FMath::Clamp(ReadFloat(Combat, L"reactionDelaySeconds", Config.ReactionDelaySeconds), 0.1f, 1.5f);
            Config.bTurboBuildDefensive = ReadBool(Combat, L"turboBuildDefensive", Config.bTurboBuildDefensive);
            Config.TurboBuildWindow = FMath::Max(ReadFloat(Combat, L"turboBuildWindow", Config.TurboBuildWindow), 0.0f);
            Config.TurboBuildCooldown = FMath::Max(ReadFloat(Combat, L"turboBuildCooldown", Config.TurboBuildCooldown), 0.0f);
            Config.MaxRampFloors = FMath::Clamp(ReadInt(Combat, L"maxRampFloors", Config.MaxRampFloors), 1, 3);
            Config.ShotgunRange = FMath::Max(ReadFloat(Combat, L"shotgunRange", Config.ShotgunRange), 1.0f);
            Config.bComboCrouch = ReadBool(Combat, L"comboCrouch", Config.bComboCrouch);
            Config.bMeleeJump = ReadBool(Combat, L"meleeJump", Config.bMeleeJump);
            Config.bBoxTakeEnabled = ReadBool(Combat, L"boxTakeEnabled", Config.bBoxTakeEnabled);
            Config.bResetEdits = ReadBool(Combat, L"resetEdits", Config.bResetEdits);
            Config.BoxTakeMaxDistance = FMath::Max(ReadFloat(Combat, L"boxTakeMaxDistance", Config.BoxTakeMaxDistance), 0.0f);
            Config.bBoxEditEnabled = ReadBool(Combat, L"boxEditEnabled", Config.bBoxEditEnabled);
            Config.BoxEditMaxDistance = FMath::Max(ReadFloat(Combat, L"boxEditMaxDistance", Config.BoxEditMaxDistance), 0.0f);
            Config.bBoxEditEnemyWalls = ReadBool(Combat, L"boxEditEnemyWalls", Config.bBoxEditEnemyWalls);
            Config.bBoxEditTriangle = ReadBool(Combat, L"boxEditTriangle", Config.bBoxEditTriangle);
            Config.bBuildFightEnabled = ReadBool(Combat, L"buildFightEnabled", Config.bBuildFightEnabled);
            Config.BuildFightAggression = FMath::Clamp(ReadInt(Combat, L"buildFightAggression", Config.BuildFightAggression), 1, 10);
            Config.BuildFightTriggerDistance = FMath::Clamp(ReadFloat(Combat, L"buildFightTriggerDistance", Config.BuildFightTriggerDistance), 500.0f, 10000.0f);
            Config.BuildFightMinMaterials = FMath::Clamp(ReadInt(Combat, L"buildFightMinMaterials", Config.BuildFightMinMaterials), 10, 300);
            Config.BuildFightTurtleHealth = FMath::Clamp(ReadFloat(Combat, L"buildFightTurtleHealth", Config.BuildFightTurtleHealth), 1.0f, 100.0f);
            Config.BuildFightBoxChance = FMath::Clamp(ReadFloat(Combat, L"buildFightBoxChance", Config.BuildFightBoxChance), 0.0f, 1.0f);
            Config.BuildSeed = static_cast<uint32_t>(FMath::Max(ReadInt(Combat, L"buildSeed", static_cast<int32_t>(Config.BuildSeed)), 0));
            Config.BuildPhaseFullAlive = FMath::Clamp(ReadInt(Combat, L"buildPhaseFullAlive", Config.BuildPhaseFullAlive), 0, 255);
            Config.BuildPhaseLightAlive = FMath::Clamp(ReadInt(Combat, L"buildPhaseLightAlive", Config.BuildPhaseLightAlive), Config.BuildPhaseFullAlive + 1, 256);
            Config.bBossHuntingEnabled = ReadBool(Combat, L"bossHuntingEnabled", Config.bBossHuntingEnabled);
            Config.BossHuntRange = FMath::Clamp(ReadFloat(Combat, L"bossHuntRange", Config.BossHuntRange), 2000.0f, 100000.0f);
            Config.BossMaxHunters = FMath::Clamp(ReadInt(Combat, L"bossMaxHunters", Config.BossMaxHunters), 1, 12);
            Config.UnarmedMeleeRange = FMath::Clamp(ReadFloat(Combat, L"unarmedMeleeRange", Config.UnarmedMeleeRange), 100.0f, 2000.0f);
        }
        if (const FJsonValue* const Survival = Section(Root, L"survival"))
        {
            Config.HealBandageThreshold = FMath::Clamp(ReadFloat(Survival, L"healBandageThreshold", Config.HealBandageThreshold), 0.0f, 100.0f);
            Config.HealMedkitThreshold = FMath::Clamp(ReadFloat(Survival, L"healMedkitThreshold", Config.HealMedkitThreshold), 0.0f, 100.0f);
            Config.ShieldPotionThreshold = FMath::Clamp(ReadFloat(Survival, L"shieldPotionThreshold", Config.ShieldPotionThreshold), 0.0f, 100.0f);
            Config.bCriticalRetreat = ReadBool(Survival, L"criticalRetreat", Config.bCriticalRetreat);
            Config.CriticalRetreatHealth = FMath::Clamp(ReadFloat(Survival, L"criticalRetreatHealth", Config.CriticalRetreatHealth), 1.0f, 100.0f);
            Config.CriticalRetreatShield = FMath::Clamp(ReadFloat(Survival, L"criticalRetreatShield", Config.CriticalRetreatShield), 0.0f, 100.0f);
            Config.StormContactDistance = FMath::Clamp(ReadFloat(Survival, L"stormContactDistance", Config.StormContactDistance), 100.0f, 3000.0f);
            Config.VehicleMinDistance = FMath::Max(ReadFloat(Survival, L"vehicleMinDistance", Config.VehicleMinDistance), 0.0f);
            Config.bEndgameTarp = ReadBool(Survival, L"endgameTarp", Config.bEndgameTarp);
            Config.EndgameTarpMinPhase = FMath::Max(ReadInt(Survival, L"endgameTarpMinPhase", Config.EndgameTarpMinPhase), 0);
            Config.SafeZoneEdgeBuffer = FMath::Max(ReadFloat(Survival, L"safeZoneEdgeBuffer", Config.SafeZoneEdgeBuffer), 0.0f);
            Config.bUtilitiesEnabled = ReadBool(Survival, L"utilitiesEnabled", Config.bUtilitiesEnabled);
            Config.UtilityCooldown = FMath::Max(ReadFloat(Survival, L"utilityCooldown", Config.UtilityCooldown), 0.1f);
            Config.UtilityEnemyRadius = FMath::Max(ReadFloat(Survival, L"utilityEnemyRadius", Config.UtilityEnemyRadius), 100.0f);
            Config.BoogieBombRadius = FMath::Max(ReadFloat(Survival, L"boogieBombRadius", Config.BoogieBombRadius), 100.0f);
            Config.bTrapsEnabled = ReadBool(Survival, L"trapsEnabled", Config.bTrapsEnabled);
            Config.TrapPlaceDistance = FMath::Clamp(ReadFloat(Survival, L"trapPlaceDistance", Config.TrapPlaceDistance), 100.0f, 3000.0f);
            Config.TrapCooldown = FMath::Max(ReadFloat(Survival, L"trapCooldown", Config.TrapCooldown), 0.5f);
        }
        if (const FJsonValue* const Team = Section(Root, L"team"))
        {
            Config.TeamSize = FMath::Clamp(ReadInt(Team, L"teamSize", Config.TeamSize), 0, 4);
            Config.RegroupRadius = FMath::Max(ReadFloat(Team, L"regroupRadius", Config.RegroupRadius), 100.0f);
            Config.ReviveSearchRadius = FMath::Max(ReadFloat(Team, L"reviveSearchRadius", Config.ReviveSearchRadius), 100.0f);
            Config.ReviveSafeEnemyDistance = FMath::Clamp(ReadFloat(Team, L"reviveSafeEnemyDistance", Config.ReviveSafeEnemyDistance), 500.0f, 15000.0f);
            Config.DownedGraceSeconds = FMath::Clamp(ReadFloat(Team, L"downedGraceSeconds", Config.DownedGraceSeconds), 0.0f, 60.0f);
            Config.DownedReviveGraceSeconds = FMath::Clamp(ReadFloat(Team, L"downedReviveGraceSeconds", Config.DownedReviveGraceSeconds), 0.0f, 120.0f);
            Config.EmoteSafeDistance = FMath::Max(ReadFloat(Team, L"emoteSafeDistance", Config.EmoteSafeDistance), 0.0f);
            Config.EmoteCombatQuietTime = FMath::Max(ReadFloat(Team, L"emoteCombatQuietTime", Config.EmoteCombatQuietTime), 0.0f);
            Config.bTestBotCommandEnabled = ReadBool(Team, L"testBotCommandEnabled", Config.bTestBotCommandEnabled);
            if (!bDebugOverheadSet)
            {
                Config.bDebugOverheadLabels = ReadBool(Team, L"debugOverheadLabels", Config.bDebugOverheadLabels);
            }
        }
    }

    CustomBots::FConfig GConfig;
    bool GLoaded = false;
}

namespace CustomBots
{
    bool ReloadConfig()
    {
        const bool bHadConfig = GLoaded;
        GLoaded = true;
        const FString Path = ConfigFilePath();
        std::wstring Text;
        if (!ReadFileText(Path, Text))
        {
            if (bHadConfig && !GConfig.SourcePath.IsEmpty())
            {
                Log::Warning(L"CustomBots: reload failed, {} is missing or unreadable; previous configuration kept", *Path);
                return false;
            }
            GConfig = FConfig();
            GConfig.SourcePath.Reset();
            Log::Info(L"CustomBots: no bots_config.json next to Core.dll, defaults in use (enabled {}, think {} s, budget {} ms, difficulty mix {} %/{} %/{} %)",
                GConfig.bEnabled, GConfig.ThinkIntervalSeconds, GConfig.FrameBudgetMs, GConfig.MediumPercent, GConfig.GoodPercent, GConfig.ElitePercent);
            return false;
        }
        FJsonValue Root;
        FJsonParser Parser(Text);
        if (!Parser.Parse(Root) || Root.Type != FJsonValue::EType::Object)
        {
            if (bHadConfig && !GConfig.SourcePath.IsEmpty())
            {
                Log::Warning(L"CustomBots: reload failed, {} is not valid JSON; previous configuration kept", *Path);
                return false;
            }
            GConfig = FConfig();
            GConfig.SourcePath.Reset();
            Log::Warning(L"CustomBots: bots_config.json is not valid JSON; defaults in use");
            return false;
        }
        FConfig Loaded = FConfig();
        Loaded.SourcePath = Path;
        ApplyJson(Loaded, Root);
        GConfig = Loaded;
        Log::Info(L"CustomBots: loaded {} (enabled {}, think {} s, budget {} ms, difficulty mix {} %/{} %/{} %)",
            *GConfig.SourcePath, GConfig.bEnabled, GConfig.ThinkIntervalSeconds, GConfig.FrameBudgetMs, GConfig.MediumPercent, GConfig.GoodPercent, GConfig.ElitePercent);
        return true;
    }

    void LoadConfig()
    {
        if (GLoaded)
        {
            return;
        }
        ReloadConfig();
    }

    const FConfig& GetConfig()
    {
        if (!GLoaded)
        {
            LoadConfig();
        }
        return GConfig;
    }
}
